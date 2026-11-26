// Fill out your copyright notice in the Description page of Project Settings.


#include "PlayerCharacter.h"

#include "BackToZaraysk/Audio/BTZWeaponAudioLibrary.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Components/EquipmentComponent.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/EquipmentSlotType.h"
#include "BackToZaraysk/GameData/Items/FirearmBase.h"
#include "Net/UnrealNetwork.h"
#include "Net/Core/PushModel/PushModel.h"
#include "BackToZaraysk/Characters/Controllers/BTZPlayerController.h"
#include "GameFramework/Controller.h"
#include "../Components/MovementComponents/BTZBaseCharMovementComponent.h"
#include "../Components/ObstacleClimbingComponent.h"
#include "../Components/StrafeComponent.h"
#include "Animation/AnimBlueprintGeneratedClass.h"
#include "GameFramework/PlayerController.h"
#include "Curves/CurveFloat.h"
#include "WaterSubsystem.h"
#include "WaterBodyComponent.h"

namespace
{
	/** Стрейф и назад: в 1.5 раза медленнее, чем вперёд (множитель 1/1.5). */
	constexpr float NonForwardMoveSpeedScale = 1.0f / 1.5f;
}

APlayerCharacter::APlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Faction = EBTZFactionId::Player;
	Species = EBTZSpeciesId::Human;

    bUseControllerRotationPitch = false;
    bUseControllerRotationYaw = true;
	bUseControllerRotationRoll = false;

	CameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	CameraComponent->SetupAttachment(GetMesh(), HeadSocketName);
	CameraComponent->bUsePawnControlRotation = true;

    GetCharacterMovement()->bOrientRotationToMovement = 0; // First-person: character rotates with controller
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 540.f, 0.0f);

    //SkeletalMeshComponent = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Player mesh"));
	//SkeletalMeshComponent->SetupAttachment(RootComponent);

    InventoryComponent = CreateDefaultSubobject<UInventoryComponent>(TEXT("InventoryComponent"));
    if (!InventoryComponent)
    {
        UE_LOG(LogTemp, Error, TEXT("PlayerCharacter: Failed to create InventoryComponent!"));
    }

    EquipmentComponent = CreateDefaultSubobject<UEquipmentComponent>(TEXT("EquipmentComponent"));
    if (!EquipmentComponent)
    {
        UE_LOG(LogTemp, Error, TEXT("PlayerCharacter: Failed to create EquipmentComponent!"));
    }

    ObstacleClimbingComponent = CreateDefaultSubobject<UObstacleClimbingComponent>(TEXT("ObstacleClimbingComponent"));

    StrafeComponent = CreateDefaultSubobject<UStrafeComponent>(TEXT("StrafeComponent"));

    // Значения по умолчанию для карманов: четыре мини-грида 1x1 клетка.
    PocketMiniGridCount = 4;
    PocketMiniGridSizes.SetNum(PocketMiniGridCount);
    for (int32 i = 0; i < PocketMiniGridCount; ++i)
    {
        PocketMiniGridSizes[i] = FIntPoint(1, 1);
    }

}

void APlayerCharacter::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyCameraOffsetToHeadSocket();
}

void APlayerCharacter::ApplyCameraOffsetToHeadSocket()
{
	if (!CameraComponent || !GetMesh())
	{
		return;
	}
	CameraComponent->SetupAttachment(GetMesh(), HeadSocketName);
	CameraComponent->SetRelativeTransform(FTransform(CameraRotationFromHeadSocket, CameraOffsetFromHeadSocket));
}

void APlayerCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APlayerCharacter, HolsterWeaponCarryState);
	DOREPLIFETIME(APlayerCharacter, bHolsterWeaponAnimAlt);
	DOREPLIFETIME(APlayerCharacter, RepLeanTargetAngleDeg);
	DOREPLIFETIME(APlayerCharacter, RepBonePose);
}

void APlayerCharacter::Multicast_PlayFirearmAnim_Implementation(EEquipmentSlotType Slot, EFirearmAnimEvent Event)
{
	if (!EquipmentComponent)
	{
		return;
	}
	if (!InventoryComponent)
	{
		return;
	}

	UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(InventoryComponent->GetEquippedItem(Slot));
	if (!Firearm)
	{
		return;
	}

	UBTZWeaponAudioLibrary::PlayFirearmReload(this, Slot, Firearm);

	TSubclassOf<AActor> PickupCls = Firearm->PickupActorClass;
	UClass* AsClass = PickupCls ? PickupCls.Get() : nullptr;
	if (!AsClass || !AsClass->IsChildOf(AFirearmBase::StaticClass()))
	{
		return;
	}
	const AFirearmBase* CDO = Cast<AFirearmBase>(AsClass->GetDefaultObject());
	if (!CDO)
	{
		return;
	}

	const UAnimSequence* Seq = nullptr;
	switch (Event)
	{
	case EFirearmAnimEvent::InsertMagFull: Seq = CDO->AnimInsertMagFull; break;
	case EFirearmAnimEvent::InsertMagPartly: Seq = CDO->AnimInsertMagPartly; break;
	case EFirearmAnimEvent::ReloadFull: Seq = CDO->AnimReloadFull; break;
	case EFirearmAnimEvent::ReloadPartly: Seq = CDO->AnimReloadPartly; break;
	default: break;
	}
	if (!Seq)
	{
		switch (Event)
		{
		case EFirearmAnimEvent::InsertMagFull: Seq = CDO->AnimReloadFull; break;
		case EFirearmAnimEvent::InsertMagPartly: Seq = CDO->AnimReloadPartly; break;
		default: break;
		}
	}
	if (!Seq)
	{
		return; // fallback: do nothing
	}

	// Requested behavior: play on the whole character (3P mesh). Force priority over AnimBP by
	// temporarily switching the mesh to SingleNode animation mode.
	USkeletalMeshComponent* TargetMesh = GetMesh();
	if (!TargetMesh)
	{
		return;
	}

	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(FirearmAnimOverrideTimerHandle);
	}

	// Save current animation mode/class once per override.
	SavedAnimModeForOverride = TargetMesh->GetAnimationMode();
	SavedAnimClassForOverride = TargetMesh->GetAnimClass();

	TargetMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	TargetMesh->PlayAnimation(const_cast<UAnimSequence*>(Seq), false);

	const float Duration = FMath::Max(0.05f, Seq->GetPlayLength());
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().SetTimer(
			FirearmAnimOverrideTimerHandle,
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				USkeletalMeshComponent* M = GetMesh();
				if (!M) return;
				M->SetAnimationMode(SavedAnimModeForOverride);
				if (SavedAnimModeForOverride == EAnimationMode::AnimationBlueprint && SavedAnimClassForOverride)
				{
					M->SetAnimInstanceClass(SavedAnimClassForOverride);
				}
			}),
			Duration,
			false);
	}
}

void APlayerCharacter::Multicast_PlayWeaponShotSound_Implementation(const EEquipmentSlotType Slot)
{
	if (!InventoryComponent)
	{
		return;
	}

	UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(InventoryComponent->GetEquippedItem(Slot));
	UBTZWeaponAudioLibrary::PlayFirearmShot(this, Slot, Firearm);
}

void APlayerCharacter::Multicast_PlayWeaponDryFireSound_Implementation(const EEquipmentSlotType Slot)
{
	if (!InventoryComponent)
	{
		return;
	}

	UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(InventoryComponent->GetEquippedItem(Slot));
	UBTZWeaponAudioLibrary::PlayFirearmDryFire(this, Slot, Firearm);
}

void APlayerCharacter::Multicast_PlayWeaponBoltSound_Implementation(const EEquipmentSlotType Slot)
{
	if (!InventoryComponent)
	{
		return;
	}

	UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(InventoryComponent->GetEquippedItem(Slot));
	UBTZWeaponAudioLibrary::PlayFirearmBolt(this, Slot, Firearm);
}

void APlayerCharacter::OnRep_LeanTarget()
{
	TargetLeanAngleDeg = RepLeanTargetAngleDeg;
}

void APlayerCharacter::OnRep_BonePose()
{
}

void APlayerCharacter::OnRep_HolsterWeaponCarryState()
{
	PushHolsterWeaponCarryVisual();
}

void APlayerCharacter::OnRep_HolsterWeaponAnimAlt()
{
}

void APlayerCharacter::PushHolsterWeaponCarryVisual()
{
	if (EquipmentComponent)
	{
		EquipmentComponent->ApplyWeaponCarryVisual(Holster, HolsterWeaponCarryState);
	}
}

void APlayerCharacter::AuthorityResetHolsterWeaponCarryState()
{
	if (!HasAuthority())
	{
		return;
	}
	HolsterWeaponCarryState = EWeaponCarryState::Holstered;
	bHolsterWeaponAnimAlt = false;
	PushHolsterWeaponCarryVisual();

	// Bots (and remote pawns) can be dormant; ensure state replicates immediately.
	FlushNetDormancy();
	ForceNetUpdate();
}

void APlayerCharacter::ServerAuthorityToggleHolsterWeaponCarry()
{
	if (!HasAuthority())
	{
		return;
	}
	if (!InventoryComponent || !EquipmentComponent)
	{
		return;
	}
	UEquippableItemData* Eq = InventoryComponent->GetEquippedItem(Holster);
	if (!Eq || !Eq->IsA(UWeaponBaseItemData::StaticClass()))
	{
		return;
	}
	HolsterWeaponCarryState = (HolsterWeaponCarryState == EWeaponCarryState::Holstered)
		? EWeaponCarryState::InHands
		: EWeaponCarryState::Holstered;
	PushHolsterWeaponCarryVisual();

	// Make sure simulated proxies receive the carry-state change (bots often go dormant).
	FlushNetDormancy();
	ForceNetUpdate();
}

void APlayerCharacter::ServerAuthorityToggleHolsterWeaponAnimAlt()
{
	if (!HasAuthority())
	{
		return;
	}
	if (!InventoryComponent)
	{
		return;
	}
	UEquippableItemData* Eq = InventoryComponent->GetEquippedItem(Holster);
	if (!Eq || !Eq->IsA(UWeaponBaseItemData::StaticClass()))
	{
		return;
	}
	// EWeaponCarryState только Holstered / InHands — оба допустимы для H (разный смысл в AnimBP).
	bHolsterWeaponAnimAlt = !bHolsterWeaponAnimAlt;
}

void APlayerCharacter::MoveForward(float Value)
{
	if (IsKnockedDown())
	{
		return;
	}
	if (!FMath::IsNearlyZero(Value, 1e-6f))
	{
		// КРИТИЧЕСКИ ВАЖНО: Блокировка движения во время лазания!
		if (ObstacleClimbingComponent && ObstacleClimbingComponent->bIsClimbing)
		{
			return;
		}
		
		// ИСПРАВЛЕНО: Полная блокировка движения во время стрейфа
		if (StrafeComponent && StrafeComponent->bIsStrafing)
		{
			// Во время стрейфа полностью блокируем обычное движение
			return;
		}

		// While swimming: move in full camera direction (with pitch) in 3D.
		if (bSwimmingActive)
		{
			const FRotator ControlRot = GetControlRotation();
			const FVector Forward = ControlRot.Vector().GetSafeNormal();
			const float Scale = (Value < 0.0f) ? NonForwardMoveSpeedScale : 1.0f;
			AddMovementInput(Forward, Value * Scale);
		}
		else
		{
			FRotator YawRotator(0.0f, GetControlRotation().Yaw, 0.0f);
			FVector ForwardVector = YawRotator.RotateVector(FVector::ForwardVector);
			const float Scale = (Value < 0.0f) ? NonForwardMoveSpeedScale : 1.0f;
			AddMovementInput(ForwardVector, Value * Scale);
		}
	}
}

void APlayerCharacter::MoveRight(float Value)
{
	if (IsKnockedDown())
	{
		return;
	}
	if (!FMath::IsNearlyZero(Value, 1e-6f))
	{
		// КРИТИЧЕСКИ ВАЖНО: Блокировка движения во время лазания!
		if (ObstacleClimbingComponent && ObstacleClimbingComponent->bIsClimbing)
		{
			return;
		}
		
		// ИСПРАВЛЕНО: Полная блокировка движения во время стрейфа
		if (StrafeComponent && StrafeComponent->bIsStrafing)
		{
			// Во время стрейфа полностью блокируем обычное движение
			return;
		}

		if (bSwimmingActive)
		{
			const FRotator ControlRot = GetControlRotation();
			const FVector Forward = ControlRot.Vector().GetSafeNormal();
			const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal(); // right-handed
			AddMovementInput(Right, Value * NonForwardMoveSpeedScale);
		}
		else
		{
			FRotator YawRotator(0.0f, GetControlRotation().Yaw, 0.0f);
			FVector RightVector = YawRotator.RotateVector(FVector::RightVector);
			AddMovementInput(RightVector, Value * NonForwardMoveSpeedScale);
		}
	}
}
void APlayerCharacter::Turn(float Value)
{
	// КРИТИЧЕСКИ ВАЖНО: Блокируем поворот во время лазания!
	if (ObstacleClimbingComponent && ObstacleClimbingComponent->bIsClimbing)
	{
		return;
	}
	
	AddControllerYawInput(Value);
}

void APlayerCharacter::LookUp(float Value)
{
	// КРИТИЧЕСКИ ВАЖНО: Блокируем взгляд вверх/вниз во время лазания!
	if (ObstacleClimbingComponent && ObstacleClimbingComponent->bIsClimbing)
	{
		return;
	}
	
	AddControllerPitchInput(Value);
}

void APlayerCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
}

void APlayerCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
}

bool APlayerCharacter::CanJumpInternal_Implementation() const
{
	return bIsCrouched || Super::CanJumpInternal_Implementation();
}

void APlayerCharacter::OnJumped_Implementation()
{
	if (bIsCrouched)
	{
		UnCrouch();
	}
}

void APlayerCharacter::StartSprint()
{
	ABTZBaseCharacter::StartSprint();
	BeginCameraMove();
}

void APlayerCharacter::StopSprint()
{
	ABTZBaseCharacter::StopSprint();
	EndCameraMove();
}

void APlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (NetReplicatedBoneNames.Num() == 0)
	{
		NetReplicatedBoneNames = {
			FName(TEXT("pelvis")),
			FName(TEXT("spine_01")), FName(TEXT("spine_02")), FName(TEXT("spine_03")), FName(TEXT("spine_04")), FName(TEXT("spine_05")),
			FName(TEXT("neck_01")), FName(TEXT("head")),
			FName(TEXT("clavicle_l")), FName(TEXT("upperarm_l")), FName(TEXT("lowerarm_l")), FName(TEXT("hand_l")),
			FName(TEXT("clavicle_r")), FName(TEXT("upperarm_r")), FName(TEXT("lowerarm_r")), FName(TEXT("hand_r")),
			FName(TEXT("thigh_l")), FName(TEXT("calf_l")), FName(TEXT("foot_l")),
			FName(TEXT("thigh_r")), FName(TEXT("calf_r")), FName(TEXT("foot_r")),
		};
	}

	if (USkeletalMeshComponent* Skel = GetMesh())
	{
		Skel->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

		// Снимаем/применяем позу вне зависимости от базового класса AnimInstance (BP может не наследоваться от нашего C++).
		const TWeakObjectPtr<APlayerCharacter> WeakThis(this);
		BoneFinalizedDelegateHandle = Skel->RegisterOnBoneTransformsFinalizedDelegate(
			FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateLambda([WeakThis]()
			{
				if (!WeakThis.IsValid())
				{
					return;
				}
				if (USkeletalMeshComponent* S = WeakThis->GetMesh())
				{
					WeakThis->NetPostEvaluate_HandleSkelPose(S);
				}
			}));
	}

	CurrentStamina = MaxStamina;
	if (CameraComponent)
	{
		CachedBaseCameraFOV = CameraComponent->FieldOfView;
		ApplyCameraOffsetToHeadSocket();
	}

    // Настройка IK для ног персонажа
    if (GetMesh() && bEnableFootIK)
    {
        // Устанавливаем сокеты для ног
        LeftFootSocketName = FName(TEXT("foot_l"));
        RightFootSocketName = FName(TEXT("foot_r"));
        
        // Настройка параметров IK
        IKTraceExtendDistance = 30.0f;
        IKInterpSpeed = FootIKBlendSpeed; // Используем настраиваемую скорость
        IKTraceDistance = 120.0f; // Расстояние трассировки для ног
        
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green, 
                FString::Printf(TEXT("PlayerCharacter: IK system initialized (Strength: %.1f, Speed: %.1f)"), 
                    FootIKStrength, FootIKBlendSpeed));
        }
    }
    
	if (IsValid(CameraCurve))
	{
		FOnTimelineFloat TimelineCallback;
		TimelineCallback.BindUFunction(this, FName("UpdateCameraMove"));
		CameraMoveTimeline.AddInterpFloat(CameraCurve, TimelineCallback);
	}

}

void APlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (USkeletalMeshComponent* Skel = GetMesh())
	{
		if (BoneFinalizedDelegateHandle.IsValid())
		{
			Skel->UnregisterOnBoneTransformsFinalizedDelegate(BoneFinalizedDelegateHandle);
			BoneFinalizedDelegateHandle.Reset();
		}
	}
	Super::EndPlay(EndPlayReason);
}
void APlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	CameraMoveTimeline.TickTimeline(DeltaTime);

	// === Swimming detection via Water plugin (no PhysicsVolume) ===
	if (bEnableSwimming)
	{
		UWorld* World = GetWorld();
		UWaterSubsystem* WaterSubsystem = World ? UWaterSubsystem::GetWaterSubsystem(World) : nullptr;

		bool bInAnyWater = false;
		float WaterSurfaceZ = 0.0f;
		float ImmersionDepth = 0.0f;

		if (WaterSubsystem && UWaterSubsystem::GetWaterBodyManager(World))
		{
			const FVector QueryLoc = GetActorLocation();

			float BestImmersion = 0.0f;
			float BestSurfaceZ = 0.0f;

			UWaterSubsystem::GetWaterBodyManager(World)->ForEachWaterBodyComponent([&](UWaterBodyComponent* Comp)
			{
				if (!Comp) return true;
				const auto QueryResult = Comp->TryQueryWaterInfoClosestToWorldLocation(
					QueryLoc,
					EWaterBodyQueryFlags::ComputeLocation | EWaterBodyQueryFlags::ComputeImmersionDepth | EWaterBodyQueryFlags::IncludeWaves
				);
				if (!QueryResult.HasValue())
				{
					return true;
				}
				const FWaterBodyQueryResult& R = QueryResult.GetValue();
				const float D = R.GetImmersionDepth();
				if (D > BestImmersion)
				{
					BestImmersion = D;
					BestSurfaceZ = R.GetWaterSurfaceLocation().Z;
				}
				return true;
			});

			if (BestImmersion > 0.0f)
			{
				bInAnyWater = true;
				ImmersionDepth = BestImmersion;
				WaterSurfaceZ = BestSurfaceZ;
			}
		}

		// Chest-deep check: water surface above chest socket
		bool bChestDeep = false;
		float ChestZ = 0.0f;
		if (USkeletalMeshComponent* Skel = GetMesh())
		{
			if (Skel->DoesSocketExist(ChestSocketName))
			{
				ChestZ = Skel->GetSocketLocation(ChestSocketName).Z;
			}
		}
		if (ChestZ <= 0.0f)
		{
			// Fallback: approximate chest around capsule center + 20cm
			if (UCapsuleComponent* Cap = GetCapsuleComponent())
			{
				ChestZ = GetActorLocation().Z + 20.0f;
			}
			else
			{
				ChestZ = GetActorLocation().Z + 20.0f;
			}
		}
		if (bInAnyWater && WaterSurfaceZ > ChestZ)
		{
			bChestDeep = true;
		}

		UBTZBaseCharMovementComponent* Move = Cast<UBTZBaseCharMovementComponent>(GetCharacterMovement());
		const bool bShouldSwim = bInAnyWater && bChestDeep;

		if (bShouldSwim && !bSwimmingActive)
		{
			bSwimmingActive = true;
			LastWaterSurfaceZ = WaterSurfaceZ;
			bLastWasInAnyWater = true;

			if (Move)
			{
				Move->EnterSwimmingCapsule();
				// Use full 3D movement while in water (no PhysicsVolume): MOVE_Flying behaves like swimming for controls.
				SavedGravityScale = Move->GravityScale;
				Move->GravityScale = 0.0f;
				Move->SetMovementMode(MOVE_Flying);
			}
		}
		else if (!bShouldSwim && bSwimmingActive)
		{
			bSwimmingActive = false;
			LastWaterSurfaceZ = WaterSurfaceZ;
			bLastWasInAnyWater = bInAnyWater;

			if (Move)
			{
				Move->ExitSwimmingCapsule();
				Move->GravityScale = SavedGravityScale;
				// Restore to walking if grounded, otherwise falling
				Move->SetMovementMode(Move->IsMovingOnGround() ? MOVE_Walking : MOVE_Falling);
			}
		}
		else
		{
			LastWaterSurfaceZ = WaterSurfaceZ;
			bLastWasInAnyWater = bInAnyWater;
		}

		// Dive / surface controls (Ctrl / Space) while swimming
		if (bSwimmingActive && Move && Move->MovementMode == MOVE_Flying)
		{
			float ZInput = 0.0f;
			if (bSwimSurfaceHeld) ZInput += 1.0f;
			if (bSwimDiveHeld) ZInput -= 1.0f;

			// Passive buoyancy (when player isn't explicitly controlling vertical movement)
			if (FMath::IsNearlyZero(ZInput) && !FMath::IsNearlyZero(Buoyancy))
			{
				// Constant buoyancy (no increase with depth)
				ZInput += Buoyancy * 0.5f;
			}

			if (!FMath::IsNearlyZero(ZInput))
			{
				AddMovementInput(FVector::UpVector, ZInput * SwimVerticalInputScale);
			}
		}
	}
	
    // IK переменные управляются базовым классом - синхронизация не нужна

    // У других клиентов роль SimulatedProxy: держим цель наклона равной реплицированной (на случай пропуска OnRep).
    if (GetLocalRole() == ROLE_SimulatedProxy)
    {
        TargetLeanAngleDeg = RepLeanTargetAngleDeg;
    }

    // Lean interpolation (визуал в ABP/материалах; камера остаётся в кости head 0,0,0)
    CurrentLeanAngleDeg = FMath::FInterpTo(CurrentLeanAngleDeg, TargetLeanAngleDeg, DeltaTime, LeanInterpSpeed);
    float TargetSideOffset = (TargetLeanAngleDeg / MaxLeanAngleDeg) * MaxLeanSideOffsetCm;
    CurrentLeanSideOffset = FMath::FInterpTo(CurrentLeanSideOffset, TargetSideOffset, DeltaTime, LeanInterpSpeed);

    // Передаём угол наклона в анимграф через параметры на SkeletalMesh (Animation Blueprint может читать их как AnimBP variables)
    if (USkeletalMeshComponent* Skel = GetMesh())
    {
        // Эти имена должны совпасть с переменными в ABP_Player (Float)
        Skel->SetScalarParameterValueOnMaterials(TEXT("LeanAngleDeg"), CurrentLeanAngleDeg);
    }

	// === Recoil: spring weapon visuals back (local player or bot multicast kick). ===
	if (IsLocallyControlled() || ActiveRecoilVisualComp.IsValid())
	{
		if (USceneComponent* Comp = ActiveRecoilVisualComp.Get())
		{
			RecoilWeaponOffsetCm = FMath::VInterpTo(RecoilWeaponOffsetCm, FVector::ZeroVector, DeltaTime, RecoilReturnSpeed);
			RecoilWeaponRotDeg = FMath::RInterpTo(RecoilWeaponRotDeg, FRotator::ZeroRotator, DeltaTime, RecoilReturnSpeed);

			if (const FTransform* Base = RecoilBaseRelXfByComp.Find(Comp))
			{
				const FTransform Add(FQuat(RecoilWeaponRotDeg), RecoilWeaponOffsetCm);
				// Apply recoil in the weapon component's local space (stable "up").
				const FTransform NewRel = (*Base) * Add;
				Comp->SetRelativeTransform(NewRel);
			}

			if (RecoilWeaponOffsetCm.IsNearlyZero(0.02f) && RecoilWeaponRotDeg.IsNearlyZero(0.02f))
			{
				if (const FTransform* Base = RecoilBaseRelXfByComp.Find(Comp))
				{
					Comp->SetRelativeTransform(*Base);
				}
				ActiveRecoilVisualComp = nullptr;
			}
		}
	}

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(0, 1.0f, FColor::Yellow, FString::Printf(TEXT("Stamina: %.2f"), CurrentStamina));
	}
}

void APlayerCharacter::ApplyWeaponRecoilVisual(
	EEquipmentSlotType SlotType,
	const float VerticalRecoil,
	const float HorizontalRecoil,
	const bool bKickController)
{
	const float HorzSign = (FMath::FRand() < 0.5f) ? -1.0f : 1.0f;
	const float V = FMath::Max(0.0f, VerticalRecoil);
	const float H = FMath::Max(0.0f, HorizontalRecoil);

	if (bKickController && IsLocallyControlled())
	{
		if (AController* C = GetController())
		{
			const float CamPitchKick = V * RecoilCameraPitchScale;
			const float CamYawKick = H * RecoilCameraYawScale * HorzSign;
			AddControllerPitchInput(-CamPitchKick);
			AddControllerYawInput(CamYawKick);
		}
	}

	if (EquipmentComponent)
	{
		if (USceneComponent* VisualComp = EquipmentComponent->GetEquipmentVisualComponent(SlotType))
		{
			ActiveRecoilVisualComp = VisualComp;
			if (!RecoilBaseRelXfByComp.Contains(VisualComp))
			{
				RecoilBaseRelXfByComp.Add(VisualComp, VisualComp->GetRelativeTransform());
			}

			RecoilWeaponRotDeg.Pitch += -(V * RecoilWeaponPitchScale);
			RecoilWeaponRotDeg.Yaw += (H * RecoilWeaponYawScale * HorzSign);
			RecoilWeaponOffsetCm += FVector(
				-RecoilWeaponBackKickCm * V,
				RecoilWeaponSideShiftCm * H * HorzSign,
				RecoilWeaponUpKickCm * V);
		}
	}
}

void APlayerCharacter::ApplyLocalRecoil(EEquipmentSlotType SlotType, float VerticalRecoil, float HorizontalRecoil)
{
	if (!IsLocallyControlled())
	{
		return;
	}
	ApplyWeaponRecoilVisual(SlotType, VerticalRecoil, HorizontalRecoil, true);
}

void APlayerCharacter::AuthorityApplyBotWeaponRecoil(
	EEquipmentSlotType SlotType,
	const float VerticalRecoil,
	const float HorizontalRecoil)
{
	if (!HasAuthority())
	{
		return;
	}
	Multicast_ApplyBotWeaponRecoil(SlotType, VerticalRecoil, HorizontalRecoil);
}

void APlayerCharacter::Multicast_ApplyBotWeaponRecoil_Implementation(
	EEquipmentSlotType SlotType,
	const float VerticalRecoil,
	const float HorizontalRecoil)
{
	ApplyWeaponRecoilVisual(SlotType, VerticalRecoil, HorizontalRecoil, false);
}

// Input setup reverted externally per project settings

// Удалено: UpdateAnimationBlueprintIK

void APlayerCharacter::UpdateCameraMove(float Value)
{
	if (!BTZBaseCharMovementComponent->IsProning() && CameraComponent)
	{
		const float FOV = FMath::Lerp(CachedBaseCameraFOV, SprintCameraFOVAtFullSprint, Value);
		CameraComponent->SetFieldOfView(FOV);
	}
}

void APlayerCharacter::AuthoritySetLeanTarget(float AngleDeg)
{
	if (!HasAuthority())
	{
		return;
	}
	const float Clamped = FMath::Clamp(AngleDeg, -MaxLeanAngleDeg, MaxLeanAngleDeg);
	RepLeanTargetAngleDeg = Clamped;
	TargetLeanAngleDeg = Clamped;
	MARK_PROPERTY_DIRTY_FROM_NAME(APlayerCharacter, RepLeanTargetAngleDeg, this);
	ForceNetUpdate();
}

void APlayerCharacter::SetLeanTarget(float AngleDeg)
{
	const float Clamped = FMath::Clamp(AngleDeg, -MaxLeanAngleDeg, MaxLeanAngleDeg);
	TargetLeanAngleDeg = Clamped;
	if (HasAuthority())
	{
		AuthoritySetLeanTarget(Clamped);
	}
	else if (ABTZPlayerController* BTZPC = Cast<ABTZPlayerController>(GetController()))
	{
		BTZPC->Server_SetLeanTarget(Clamped);
	}
}

void APlayerCharacter::ResetLean()
{
	SetLeanTarget(0.0f);
}

void APlayerCharacter::NetPostEvaluate_HandleSkelPose(USkeletalMeshComponent* Skel)
{
	if (!Skel || !bReplicateBonePoseToRemotes || NetReplicatedBoneNames.Num() == 0)
	{
		return;
	}

	// === 1) Локальный игрок (AutonomousProxy): отправляем позу на сервер, сервер реплицирует остальным ===
	// Это гарантирует, что даже чисто-клиентские анимационные модификации (lean Q/E) будут видны всем.
	if (!HasAuthority() && IsLocallyControlled())
	{
		const UWorld* World = GetWorld();
		if (!World)
		{
			return;
		}
		const double Now = World->GetTimeSeconds();
		const float Hz = FMath::Clamp(NetSkelPoseSendHz, 4.f, 60.f);
		const double MinDt = 1.0 / static_cast<double>(Hz);
		if (Now - LastNetSkelPoseSendTimeSeconds < MinDt)
		{
			// Но всё равно даём локальному визуалу жить — просто не шлём по сети так часто
		}
		else
		{
			TArray<FBoneRotationCSNet> NewRots;
			NewRots.Reserve(NetReplicatedBoneNames.Num());
			for (const FName& BN : NetReplicatedBoneNames)
			{
				if (BN.IsNone() || Skel->GetBoneIndex(BN) == INDEX_NONE)
				{
					NewRots.Add(FBoneRotationCSNet());
					continue;
				}
				const FQuat Q = Skel->GetBoneQuaternion(BN, EBoneSpaces::ComponentSpace);
				NewRots.Add(FBoneRotationCSNet::FromRotator(Q.Rotator()));
			}

			bool bChanged = (LastSentNetBoneScratch.Num() != NewRots.Num());
			if (!bChanged)
			{
				for (int32 i = 0; i < NewRots.Num(); ++i)
				{
					if (NewRots[i].Pitch != LastSentNetBoneScratch[i].Pitch
						|| NewRots[i].Yaw != LastSentNetBoneScratch[i].Yaw
						|| NewRots[i].Roll != LastSentNetBoneScratch[i].Roll)
					{
						bChanged = true;
						break;
					}
				}
			}
			if (bChanged)
			{
				LastNetSkelPoseSendTimeSeconds = Now;
				LastSentNetBoneScratch = NewRots;
				FRepCharacterBonePose Pose;
				Pose.BoneRots = MoveTemp(NewRots);
				Pose.Seq = RepBonePose.Seq + 1;
				Server_UpdateBonePose(Pose);
			}
		}
	}

	// === 2) Сервер: фиксируем реплицируемое состояние (dedicated/listen) ===
	// Для удалённых игроков на listen-сервере мы также должны ПРИМЕНЯТЬ RepBonePose к мешу,
	// иначе сервер (как зритель) не увидит клиентскую позу.
	if (HasAuthority())
	{
		const UWorld* World = GetWorld();
		if (!World)
		{
			return;
		}
		const double Now = World->GetTimeSeconds();
		const float Hz = FMath::Clamp(NetSkelPoseSendHz, 4.f, 60.f);
		const double MinDt = 1.0 / static_cast<double>(Hz);
		if (Now - LastNetSkelPoseSendTimeSeconds < MinDt)
		{
			return;
		}

		TArray<FBoneRotationCSNet> NewRots;
		NewRots.Reserve(NetReplicatedBoneNames.Num());
		for (const FName& BN : NetReplicatedBoneNames)
		{
			if (BN.IsNone() || Skel->GetBoneIndex(BN) == INDEX_NONE)
			{
				NewRots.Add(FBoneRotationCSNet());
				continue;
			}
			const FQuat Q = Skel->GetBoneQuaternion(BN, EBoneSpaces::ComponentSpace);
			NewRots.Add(FBoneRotationCSNet::FromRotator(Q.Rotator()));
		}

		bool bChanged = (RepBonePose.BoneRots.Num() != NewRots.Num()) || (LastSentNetBoneScratch.Num() != NewRots.Num());
		if (!bChanged)
		{
			for (int32 i = 0; i < NewRots.Num(); ++i)
			{
				if (NewRots[i].Pitch != LastSentNetBoneScratch[i].Pitch
					|| NewRots[i].Yaw != LastSentNetBoneScratch[i].Yaw
					|| NewRots[i].Roll != LastSentNetBoneScratch[i].Roll)
				{
					bChanged = true;
					break;
				}
			}
		}
		if (!bChanged)
		{
			return;
		}

		LastNetSkelPoseSendTimeSeconds = Now;
		RepBonePose.BoneRots = NewRots;
		++RepBonePose.Seq;
		LastSentNetBoneScratch = RepBonePose.BoneRots;
		MARK_PROPERTY_DIRTY_FROM_NAME(APlayerCharacter, RepBonePose, this);
		ForceNetUpdate();
		// не return: ниже может потребоваться применение на listen сервере
	}

	const bool bShouldApplyPoseForViewer =
		(!HasAuthority() && GetLocalRole() == ROLE_SimulatedProxy) ||
		(HasAuthority() && !IsLocallyControlled()); // listen server viewing remote clients

	if (!bShouldApplyPoseForViewer)
	{
		return;
	}

	TArray<FTransform>& CS = Skel->GetEditableComponentSpaceTransforms();
	if (CS.Num() == 0)
	{
		return;
	}

	const int32 N = FMath::Min(NetReplicatedBoneNames.Num(), RepBonePose.BoneRots.Num());
	for (int32 i = 0; i < N; ++i)
	{
		const FName BN = NetReplicatedBoneNames[i];
		if (BN.IsNone())
		{
			continue;
		}
		const int32 BoneIdx = Skel->GetBoneIndex(BN);
		if (BoneIdx == INDEX_NONE || !CS.IsValidIndex(BoneIdx))
		{
			continue;
		}
		const FRotator R = RepBonePose.BoneRots[i].ToRotator();
		CS[BoneIdx].SetRotation(R.Quaternion());
	}
}

void APlayerCharacter::Server_UpdateBonePose_Implementation(const FRepCharacterBonePose& Pose)
{
	if (!HasAuthority() || !bReplicateBonePoseToRemotes)
	{
		return;
	}
	if (Pose.BoneRots.Num() == 0)
	{
		return;
	}
	// Защита от несогласованного набора костей (не даём клиенту прислать «тонну»).
	const int32 MaxBones = FMath::Max(1, NetReplicatedBoneNames.Num());
	if (Pose.BoneRots.Num() > MaxBones)
	{
		return;
	}
	RepBonePose = Pose;
	MARK_PROPERTY_DIRTY_FROM_NAME(APlayerCharacter, RepBonePose, this);
	ForceNetUpdate();
}

void APlayerCharacter::TryClimbObstacle()
{
    if (!ObstacleClimbingComponent)
    {
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Red, TEXT("PlayerCharacter: No obstacle climbing component!"));
        }
        return;
    }

    if (HasAuthority())
    {
        ObstacleClimbingComponent->TryClimb();
    }
    else
    {
        Server_TryClimbObstacle();
    }
}

void APlayerCharacter::Server_TryClimbObstacle_Implementation()
{
	if (ObstacleClimbingComponent)
	{
		ObstacleClimbingComponent->TryClimb();
	}
}

void APlayerCharacter::CancelClimbObstacle()
{
	if (!ObstacleClimbingComponent || !ObstacleClimbingComponent->bIsClimbing)
	{
		return;
	}

	if (HasAuthority())
	{
		ObstacleClimbingComponent->CancelClimb();
	}
	else
	{
		Server_CancelClimbObstacle();
	}
}

void APlayerCharacter::Server_CancelClimbObstacle_Implementation()
{
	if (ObstacleClimbingComponent && ObstacleClimbingComponent->bIsClimbing)
	{
		ObstacleClimbingComponent->CancelClimb();
	}
}

void APlayerCharacter::Client_SetClimbInputLock_Implementation(bool bLock)
{
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (bLock)
		{
			PC->SetIgnoreMoveInput(true);
			PC->SetIgnoreLookInput(true);
		}
		else
		{
			PC->ResetIgnoreMoveInput();
			PC->ResetIgnoreLookInput();
		}
	}
}

// Strafe Implementation (delegated to StrafeComponent)
void APlayerCharacter::StrafeRight()
{
    if (StrafeComponent)
    {
        StrafeComponent->TryStrafe(EStrafeType::Right);
    }
}

void APlayerCharacter::StrafeLeft()
{
    if (StrafeComponent)
    {
        StrafeComponent->TryStrafe(EStrafeType::Left);
    }
}

bool APlayerCharacter::CanStrafe() const
{
    if (StrafeComponent)
    {
        return StrafeComponent->CanStrafe();
    }
    return false;
}

// Input handling implementation (delegated to StrafeComponent)
void APlayerCharacter::HandleAInput(bool bPressed)
{
    if (StrafeComponent)
    {
        StrafeComponent->HandleAInput(bPressed);
    }
}

void APlayerCharacter::HandleDInput(bool bPressed)
{
    if (StrafeComponent)
    {
        StrafeComponent->HandleDInput(bPressed);
    }
}

void APlayerCharacter::HandleSpaceInput(bool bPressed)
{
    // ИСПРАВЛЕНО: Добавлена обработка Space для стрейфа
    if (StrafeComponent)
    {
        StrafeComponent->HandleSpaceInput(bPressed);
    }
    
    // Дополнительно можно обработать прыжок, если не в режиме стрейфа
    if (!bPressed && StrafeComponent && !StrafeComponent->bIsStrafing)
    {
        // Обычный прыжок, если не стрейфим
        Jump();
    }
}



