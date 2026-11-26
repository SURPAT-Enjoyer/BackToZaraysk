// Fill out your copyright notice in the Description page of Project Settings.


#include "BTZBaseCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimBlueprintGeneratedClass.h"
#include "Animations/BTZBaseCharacterAnimInstance.h"
#include "PlayerCharacter.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "Perception/AIPerceptionStimuliSourceComponent.h"
#include "Perception/AISense_Sight.h"
#include "Perception/AISense_Hearing.h"
#include "BackToZaraysk/Health/BTZHealthComponent.h"
#include "BackToZaraysk/Health/BTZKnockdownSettings.h"
#include "BackToZaraysk/Faction/BTZFactionLibrary.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "Engine/ActorChannel.h"
#include "Engine/Texture2D.h"

ABTZBaseCharacter::ABTZBaseCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UBTZBaseCharMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	bReplicates = true;
	SetReplicateMovement(true);
	// Inventory items replicate as registered subobjects (UInventoryItemData runtime instances).
	bReplicateUsingRegisteredSubObjectList = true;

	BTZBaseCharMovementComponent = StaticCast<UBTZBaseCharMovementComponent*>(GetCharacterMovement());

	// Убираем масштабирование для более точных IK расчетов
	IKScale = 1.0f;

    // Trace / IK socket names must match ABP usage.
    // We use the mannequin convention bones: ik_foot_l / ik_foot_r.
    LeftFootSocketName = FName(TEXT("ik_foot_l"));
    RightFootSocketName = FName(TEXT("ik_foot_r"));

    // Set default IK parameters
    IKTraceExtendDistance = 30.0f;
    IKInterpSpeed = 12.0f; // Оптимальная скорость интерполяции для плавного IK

	HealthComponent = CreateDefaultSubobject<UBTZHealthComponent>(TEXT("HealthComponent"));

	PerceptionStimuliSource = CreateDefaultSubobject<UAIPerceptionStimuliSourceComponent>(TEXT("PerceptionStimuliSource"));
	if (PerceptionStimuliSource)
	{
		PerceptionStimuliSource->bAutoRegister = true;
		PerceptionStimuliSource->RegisterForSense(UAISense_Sight::StaticClass());
		PerceptionStimuliSource->RegisterForSense(UAISense_Hearing::StaticClass());
	}
}

void ABTZBaseCharacter::ChangeCrouchState()
{
	if (BTZBaseCharMovementComponent->IsCrouching())
	{
		UnCrouch();
		//UnProne();
        // debug off
	}
	else
	{
		Crouch();
		//UnProne();
        // debug off
	}
}

void ABTZBaseCharacter::ChangeProneState()
{
	if (!BTZBaseCharMovementComponent)
	{
		return;
	}

	const bool bWant = !BTZBaseCharMovementComponent->IsProning();

	if (HasAuthority())
	{
		if (bWant)
		{
			BTZBaseCharMovementComponent->Prone();
		}
		else
		{
			BTZBaseCharMovementComponent->UnProne();
		}
	}
	else
	{
		// Optimistic local prone so owning client does not wait for replication.
		if (bWant)
		{
			BTZBaseCharMovementComponent->Prone();
		}
		else
		{
			BTZBaseCharMovementComponent->UnProne();
		}
		Server_SetProning(bWant);
	}
}

void ABTZBaseCharacter::OnRep_Proning()
{
	if (!BTZBaseCharMovementComponent)
	{
		return;
	}
	if (BTZBaseCharMovementComponent->IsProning() != bProning)
	{
		if (bProning)
		{
			BTZBaseCharMovementComponent->Prone();
		}
		else
		{
			BTZBaseCharMovementComponent->UnProne();
		}
	}
}

void ABTZBaseCharacter::Server_SetProning_Implementation(bool bWantProning)
{
	if (!BTZBaseCharMovementComponent)
	{
		return;
	}
	if (BTZBaseCharMovementComponent->IsProning() == bWantProning)
	{
		return;
	}
	if (bWantProning)
	{
		BTZBaseCharMovementComponent->Prone();
	}
	else
	{
		BTZBaseCharMovementComponent->UnProne();
	}
}

void ABTZBaseCharacter::StartSprint()
{
	bIsSprintRequested = true;
	if (!HasAuthority())
	{
		Server_SetSprintRequested(true);
	}
	if (bIsCrouched)
	{
		UnCrouch();
	}
}

void ABTZBaseCharacter::StopSprint()
{
	bIsSprintRequested = false;
	if (!HasAuthority())
	{
		Server_SetSprintRequested(false);
	}
}

void ABTZBaseCharacter::Server_SetSprintRequested_Implementation(bool bRequested)
{
	bIsSprintRequested = bRequested;
}

UTexture2D* ABTZBaseCharacter::ResolveCharacterIconFromActor(const AActor* Actor)
{
	const ABTZBaseCharacter* Character = Cast<ABTZBaseCharacter>(Actor);
	return Character ? Character->CharacterIcon : nullptr;
}

void ABTZBaseCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ABTZBaseCharacter, CurrentStamina);
	DOREPLIFETIME(ABTZBaseCharacter, bIsSprintRequested);
	DOREPLIFETIME(ABTZBaseCharacter, bProning);
	DOREPLIFETIME(ABTZBaseCharacter, bIsDead);
	DOREPLIFETIME(ABTZBaseCharacter, LifeState);
	DOREPLIFETIME(ABTZBaseCharacter, Faction);
	DOREPLIFETIME(ABTZBaseCharacter, Species);
	DOREPLIFETIME(ABTZBaseCharacter, bOverrideOutgoingAttitude);
	DOREPLIFETIME(ABTZBaseCharacter, OutgoingAttitudeOverride);
	DOREPLIFETIME(ABTZBaseCharacter, CorpseLootStorage);
}

bool ABTZBaseCharacter::ReplicateSubobjects(UActorChannel* Channel, FOutBunch* Bunch, FReplicationFlags* RepFlags)
{
	bool bWrote = Super::ReplicateSubobjects(Channel, Bunch, RepFlags);

	if (CorpseLootStorage)
	{
		bWrote |= Channel->ReplicateSubobject(CorpseLootStorage, *Bunch, *RepFlags);
		for (UInventoryItemData* It : RegisteredCorpseLootItems)
		{
			if (It)
			{
				bWrote |= Channel->ReplicateSubobject(It, *Bunch, *RepFlags);
			}
		}
	}

	return bWrote;
}

UEquipModBaseItemData* ABTZBaseCharacter::EnsureCorpseLootStorage()
{
	if (!HasAuthority())
	{
		return CorpseLootStorage;
	}

	auto IsTemplateObj = [](const UObject* Obj) -> bool
	{
		if (!Obj) return true;
		if (Obj->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject | RF_DefaultSubObject))
		{
			return true;
		}
		const UObject* Outer = Obj->GetOuter();
		if (Outer && Outer->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
		{
			return true;
		}
		return false;
	};

	if (!CorpseLootStorage || IsTemplateObj(CorpseLootStorage) || CorpseLootStorage->GetOuter() != this)
	{
		UEquipModBaseItemData* NewStorage = NewObject<UEquipModBaseItemData>(this, UEquipModBaseItemData::StaticClass());
		if (NewStorage)
		{
			const FName UniqueName = MakeUniqueObjectName(this, NewStorage->GetClass(), TEXT("CorpseLootStorage"));
			NewStorage->Rename(*UniqueName.ToString(), this, REN_DoNotDirty | REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
			CorpseLootStorage = NewStorage;
			AddReplicatedSubObject(CorpseLootStorage);
			RegisteredCorpseLootItems.Reset();
		}
	}

	if (CorpseLootStorage)
	{
		CorpseLootStorage->DisplayName = FText::FromString(TEXT("Труп"));
		CorpseLootStorage->bHasAdditionalStorage = true;
		CorpseLootStorage->AdditionalGrids = CorpseLootGridSizes;
		if (CorpseLootStorage->AdditionalGrids.Num() == 0)
		{
			CorpseLootStorage->AdditionalGrids.Add(FIntPoint(8, 6));
		}
		for (FIntPoint& P : CorpseLootStorage->AdditionalGrids)
		{
			P.X = FMath::Max(1, P.X);
			P.Y = FMath::Max(1, P.Y);
		}
		CorpseLootStorage->AdditionalGridSize = CorpseLootStorage->AdditionalGrids[0];
	}

	return CorpseLootStorage;
}

void ABTZBaseCharacter::RegisterCorpseLootItem(UInventoryItemData* Item)
{
	if (!HasAuthority() || !Item)
	{
		return;
	}
	if (RegisteredCorpseLootItems.Contains(Item))
	{
		return;
	}
	RegisteredCorpseLootItems.Add(Item);
	AddReplicatedSubObject(Item);
}

void ABTZBaseCharacter::UnregisterCorpseLootItem(UInventoryItemData* Item)
{
	if (!HasAuthority() || !Item)
	{
		return;
	}
	if (RegisteredCorpseLootItems.Remove(Item) > 0)
	{
		RemoveReplicatedSubObject(Item);
	}
}

void ABTZBaseCharacter::SyncCorpseLootReplication()
{
	if (!HasAuthority())
	{
		return;
	}
	EnsureCorpseLootStorage();
	if (!CorpseLootStorage)
	{
		return;
	}
	for (UInventoryItemData* It : CorpseLootStorage->PersistentStorage)
	{
		RegisterCorpseLootItem(It);
	}
	AddReplicatedSubObject(CorpseLootStorage);
	ForceNetUpdate();
}

EBTZAttitude ABTZBaseCharacter::GetAttitudeTowards(const ABTZBaseCharacter* Other) const
{
	return UBTZFactionLibrary::QueryAttitudeBetweenCharacters(this, Other);
}

FGenericTeamId ABTZBaseCharacter::GetGenericTeamId() const
{
	return FGenericTeamId(static_cast<uint8>(Faction));
}

void ABTZBaseCharacter::SetGenericTeamId(const FGenericTeamId& TeamID)
{
	Faction = static_cast<EBTZFactionId>(TeamID.GetId());
}

ETeamAttitude::Type ABTZBaseCharacter::GetTeamAttitudeTowards(const AActor& Other) const
{
	const EBTZAttitude Attitude = UBTZFactionLibrary::QueryAttitude(this, &Other);
	switch (Attitude)
	{
	case EBTZAttitude::Friendly:
		return ETeamAttitude::Friendly;
	case EBTZAttitude::Hostile:
		return ETeamAttitude::Hostile;
	default:
		return ETeamAttitude::Neutral;
	}
}

void ABTZBaseCharacter::AuthorityInitializeAsCorpse()
{
	if (!HasAuthority() || LifeState == EBTZLifeState::Dead)
	{
		return;
	}

	AuthoritySetLifeState(EBTZLifeState::Dead);
	if (UInventoryComponent* Inv = FindComponentByClass<UInventoryComponent>())
	{
		Inv->AuthorityPrepareCorpseLootReplication();
	}
	ForceNetUpdate();
	ApplyDeathRagdoll();
}

void ABTZBaseCharacter::AuthoritySetLifeState(const EBTZLifeState NewState)
{
	if (!HasAuthority())
	{
		return;
	}
	LifeState = NewState;
	bIsDead = (LifeState == EBTZLifeState::Dead);
}

void ABTZBaseCharacter::AuthorityEnterKnockdown(AActor* DamageCauser)
{
	if (!HasAuthority() || LifeState != EBTZLifeState::Alive)
	{
		return;
	}

	AuthoritySetLifeState(EBTZLifeState::Knockdown);
	ForceNetUpdate();
	ApplyKnockdownRagdoll();

	const UBTZKnockdownSettings* Settings = GetDefault<UBTZKnockdownSettings>();
	const float Duration = Settings ? Settings->KnockdownDurationSec : 30.f;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(KnockdownDeathTimerHandle);
		World->GetTimerManager().SetTimer(
			KnockdownDeathTimerHandle,
			this,
			&ABTZBaseCharacter::OnKnockdownTimerExpired,
			Duration,
			false);
	}
}

void ABTZBaseCharacter::OnKnockdownTimerExpired()
{
	AuthorityFinalizeDeathFromKnockdown();
}

void ABTZBaseCharacter::AuthorityFinalizeDeathFromKnockdown()
{
	if (!HasAuthority() || LifeState != EBTZLifeState::Knockdown)
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(KnockdownDeathTimerHandle);
	}
	AuthorityDie(nullptr);
}

void ABTZBaseCharacter::AuthorityReviveFromKnockdown(AActor* Rescuer)
{
	if (!HasAuthority() || LifeState != EBTZLifeState::Knockdown)
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(KnockdownDeathTimerHandle);
	}

	const UBTZKnockdownSettings* Settings = GetDefault<UBTZKnockdownSettings>();
	const float HealthRatio = Settings ? Settings->ReviveHealthRatio : 0.35f;
	if (HealthComponent)
	{
		HealthComponent->AuthorityRestoreAfterRevive(HealthRatio);
	}

	AuthoritySetLifeState(EBTZLifeState::Alive);
	ForceNetUpdate();
	ExitKnockdownRagdoll();
	if (Cast<APlayerController>(GetController()))
	{
		Client_ApplyKnockdownReviveOnOwner();
	}
}

void ABTZBaseCharacter::Client_ApplyKnockdownReviveOnOwner_Implementation()
{
	if (!IsLocallyControlled())
	{
		return;
	}
	ExitKnockdownRagdoll();
}

void ABTZBaseCharacter::AuthorityDie(AActor* DamageCauser)
{
	if (!HasAuthority())
	{
		return;
	}
	if (LifeState == EBTZLifeState::Dead)
	{
		return;
	}

	if (LifeState == EBTZLifeState::Knockdown)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(KnockdownDeathTimerHandle);
		}
	}

	AuthorityInitializeAsCorpse();
}

void ABTZBaseCharacter::OnRep_IsDead()
{
	if (bIsDead)
	{
		ApplyDeathRagdoll();
	}
}

void ABTZBaseCharacter::OnRep_LifeState()
{
	switch (LifeState)
	{
	case EBTZLifeState::Knockdown:
		ApplyKnockdownRagdoll();
		break;
	case EBTZLifeState::Dead:
		ApplyDeathRagdoll();
		break;
	case EBTZLifeState::Alive:
	default:
		ExitKnockdownRagdoll();
		break;
	}
}

void ABTZBaseCharacter::ApplyKnockdownRagdoll()
{
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->DisableMovement();
	}

	if (IsLocallyControlled())
	{
		if (AController* C = GetController())
		{
			C->SetIgnoreMoveInput(true);
			C->SetIgnoreLookInput(true);
		}
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			PC->DisableInput(PC);
		}
	}

	if (USkeletalMeshComponent* Skel = GetMesh())
	{
		Skel->SetCollisionProfileName(TEXT("Ragdoll"));
		Skel->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Skel->SetSimulatePhysics(true);
		Skel->WakeAllRigidBodies();
		Skel->bBlendPhysics = true;
	}

	// Knockdown body should be passable for everyone (bots/players).
	if (UCapsuleComponent* Cap = GetCapsuleComponent())
	{
		Cap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void ABTZBaseCharacter::CacheDefaultMeshRelativeTransform()
{
	if (const USkeletalMeshComponent* Skel = GetMesh())
	{
		DefaultMeshRelativeLocation = Skel->GetRelativeLocation();
		DefaultMeshRelativeRotation = Skel->GetRelativeRotation();
		bCachedDefaultMeshTransform = true;
	}
}

void ABTZBaseCharacter::SnapActorToRagdollExitPose(USkeletalMeshComponent* Skel)
{
	if (!Skel)
	{
		return;
	}

	UCapsuleComponent* Cap = GetCapsuleComponent();
	if (!Cap)
	{
		return;
	}

	const FBox SkelBounds = Skel->Bounds.GetBox();
	if (!SkelBounds.IsValid)
	{
		return;
	}

	const FVector BoundsCenter = SkelBounds.GetCenter();
	const float FeetZ = SkelBounds.Min.Z;
	const float CapsuleHalfHeight = Cap->GetScaledCapsuleHalfHeight();

	FVector NewActorLoc(BoundsCenter.X, BoundsCenter.Y, FeetZ + CapsuleHalfHeight);

	if (UWorld* World = GetWorld())
	{
		const FVector TraceStart(BoundsCenter.X, BoundsCenter.Y, SkelBounds.Max.Z + 50.f);
		const FVector TraceEnd(BoundsCenter.X, BoundsCenter.Y, FeetZ - 200.f);
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(KnockdownReviveSnap), false, this);
		if (World->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ECC_Visibility, Params))
		{
			NewActorLoc.Z = Hit.ImpactPoint.Z + CapsuleHalfHeight;
		}
	}

	FRotator NewActorRot(0.f, GetActorRotation().Yaw, 0.f);
	if (AController* C = GetController())
	{
		NewActorRot.Yaw = C->GetControlRotation().Yaw;
	}

	SetActorLocationAndRotation(NewActorLoc, NewActorRot, false, nullptr, ETeleportType::TeleportPhysics);
}

void ABTZBaseCharacter::ExitKnockdownRagdoll()
{
	USkeletalMeshComponent* Skel = GetMesh();
	if (!Skel)
	{
		return;
	}

	if (!bCachedDefaultMeshTransform)
	{
		CacheDefaultMeshRelativeTransform();
	}

	const bool bWasRagdollPhysics = Skel->IsSimulatingPhysics();
	if (bWasRagdollPhysics)
	{
		SnapActorToRagdollExitPose(Skel);
	}

	Skel->SetSimulatePhysics(false);
	Skel->SetAllBodiesSimulatePhysics(false);
	Skel->SetCollisionProfileName(TEXT("CharacterMesh"));
	Skel->bBlendPhysics = false;

	if (bCachedDefaultMeshTransform)
	{
		Skel->SetRelativeLocationAndRotation(DefaultMeshRelativeLocation, DefaultMeshRelativeRotation);
	}
	Skel->ResetAnimInstanceDynamics(ETeleportType::TeleportPhysics);
	Skel->RefreshBoneTransforms();

	if (UCapsuleComponent* Cap = GetCapsuleComponent())
	{
		Cap->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->SetMovementMode(MOVE_Walking);
	}

	if (IsLocallyControlled())
	{
		if (AController* C = GetController())
		{
			C->SetIgnoreMoveInput(false);
			C->SetIgnoreLookInput(false);
		}
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			PC->EnableInput(PC);
		}
	}
}

void ABTZBaseCharacter::ApplyDeathRagdoll()
{
	// Stop movement.
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->DisableMovement();
	}

	// Block input for owning player.
	if (IsLocallyControlled())
	{
		if (AController* C = GetController())
		{
			C->SetIgnoreMoveInput(true);
			C->SetIgnoreLookInput(true);
		}
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			PC->DisableInput(PC);
		}
	}

	// Ragdoll.
	if (USkeletalMeshComponent* Skel = GetMesh())
	{
		Skel->SetCollisionProfileName(TEXT("Ragdoll"));
		Skel->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Skel->SetSimulatePhysics(true);
		Skel->WakeAllRigidBodies();
		Skel->bBlendPhysics = true;
	}
	// Capsule should not block once ragdolled.
	if (UCapsuleComponent* Cap = GetCapsuleComponent())
	{
		Cap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}


void ABTZBaseCharacter::BeginPlay()
{
	Super::BeginPlay();
	CacheDefaultMeshRelativeTransform();
	if (HasAuthority())
	{
		CurrentStamina = MaxStamina;
	}
	//Capsule = GetCapsuleComponent();
    // debug off
	// ИСПРАВЛЕНО: Оптимизированное расстояние трассировки для лучшего обнаружения
	// Используем большее расстояние для более надежного обнаружения неровностей
	IKTraceDistance = 100.0f; // Увеличено для лучшего обнаружения земли

	// Startup guard: clear IK offsets/hit cache so PIE start doesn't apply stale effector targets.
	IKLeftFootOffset = 0.0f;
	IKRightFootOffset = 0.0f;
	LastLeftFootHitZ = 0.0f;
	LastRightFootHitZ = 0.0f;
	bLastLeftFootHadHit = false;
	bLastRightFootHadHit = false;

	if (bDebugFootIK && GEngine && GetMesh())
	{
		// Users can disable on-screen messages via console command (DisableAllScreenMessages).
		// For IK debugging we force-enable them so we always see HIT/MISS diagnostics.
		GEngine->bEnableOnScreenDebugMessages = true;
		GEngine->bEnableOnScreenDebugMessagesDisplay = true;

		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			const bool bIsBTZ = (Cast<UBTZBaseCharacterAnimInstance>(AnimInstance) != nullptr);
			GEngine->AddOnScreenDebugMessage(901, 8.0f, FColor::Cyan,
				FString::Printf(TEXT("IK Debug: AnimInstance=%s (BTZ=%s)"),
					*AnimInstance->GetClass()->GetName(),
					bIsBTZ ? TEXT("YES") : TEXT("NO")));
			UE_LOG(LogTemp, Warning, TEXT("IK Debug: AnimInstance=%s (BTZ=%s)"),
				*AnimInstance->GetClass()->GetName(),
				bIsBTZ ? TEXT("YES") : TEXT("NO"));
		}
		else
		{
			GEngine->AddOnScreenDebugMessage(901, 8.0f, FColor::Red, TEXT("IK Debug: Mesh has no AnimInstance"));
			UE_LOG(LogTemp, Warning, TEXT("IK Debug: Mesh has no AnimInstance"));
		}
	}
}

void ABTZBaseCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Keep replicated prone flag in sync on the server (e.g. Crouch() calls UnProne() without an RPC).
	if (HasAuthority() && BTZBaseCharMovementComponent && bProning != BTZBaseCharMovementComponent->IsProning())
	{
		bProning = BTZBaseCharMovementComponent->IsProning();
	}

	BTZBaseCharMovementComponent->GetMaxSpeed();
	TryChangeSprintState(DeltaTime);
    // debug off
	// Восстанавливаем выносливость только когда персонаж не спринтует и не падает (только сервер)
	if (HasAuthority())
	{
		if (!BTZBaseCharMovementComponent->IsSprinting() && !BTZBaseCharMovementComponent->IsFalling())
		{
			CurrentStamina += StaminaRestoreVelocity * DeltaTime;
			CurrentStamina = FMath::Clamp(CurrentStamina, 0.0f, MaxStamina);
		}
	}

	// ИСПРАВЛЕНО: Улучшенная логика ИК
	bool bIsOnGround = GetCharacterMovement()->IsMovingOnGround();
	bool bIsMoving = GetVelocity().Size() > 10.0f; // Движется ли персонаж
	
	// Получаем сырые смещения
	float RawLeftOffset = GetIKOffsetForFoot(true);
	float RawRightOffset = GetIKOffsetForFoot(false);

	// Idle settle on flat ground:
	// when character is almost stopped and both feet are near-flat, steer offsets to zero
	// so post-move pose returns to the same neutral idle placement.
	if (bIsOnGround && !bIsMoving)
	{
		const bool bNearFlatLeft = FMath::Abs(RawLeftOffset) <= 6.0f;
		const bool bNearFlatRight = FMath::Abs(RawRightOffset) <= 6.0f;
		const bool bFeetLevel = FMath::Abs(RawLeftOffset - RawRightOffset) <= 3.0f;
		if (bNearFlatLeft && bNearFlatRight && bFeetLevel)
		{
			RawLeftOffset = 0.0f;
			RawRightOffset = 0.0f;
		}
	}

	const float RawDeltaAfterIdle = FMath::Abs(RawLeftOffset - RawRightOffset);
	const float MaxAbsRawAfterIdle = FMath::Max(FMath::Abs(RawLeftOffset), FMath::Abs(RawRightOffset));

	const bool bInstantStairIK = bIsOnGround && (RawDeltaAfterIdle >= StairFeetRawDeltaCm
		|| (MaxAbsRawAfterIdle >= StairAsymmetricSingleFootAbsCm && RawDeltaAfterIdle >= StairAsymmetricMinRawDeltaCm));
	if (!bIsOnGround)
	{
		bFootIKStairSticky = false;
	}
	else
	{
		if (bInstantStairIK)
		{
			bFootIKStairSticky = true;
		}
		else if (MaxAbsRawAfterIdle < StairIKExitMaxFootAbsCm && RawDeltaAfterIdle < StairIKExitMaxDeltaCm)
		{
			bFootIKStairSticky = false;
		}
	}
	const bool bStairLikeFeetTick = bFootIKStairSticky;
	
	// Определяем скорость интерполяции в зависимости от состояния
	float CurrentIKSpeed;
	if (bIsOnGround)
	{
		if (bIsMoving)
		{
			CurrentIKSpeed = IKInterpSpeed;
		}
		else if (bStairLikeFeetTick)
		{
			CurrentIKSpeed = IKInterpSpeed * FootIKIdleInterpMulStairs;
		}
		else
		{
			CurrentIKSpeed = IKInterpSpeed * FootIKIdleInterpMul;
		}
	}
	else
	{
		CurrentIKSpeed = IKInterpSpeed * 0.7f; // В воздухе тоже работает, но медленнее
	}

	const float Speed2D = GetVelocity().Size2D();

	if (bIsOnGround && bIsMoving && Speed2D >= RunIKSmoothSpeedThreshold && !bStairLikeFeetTick)
	{
		CurrentIKSpeed *= RunIKInterpSpeedScale;
	}

	// Применяем ИК с улучшенной логикой
	if (bIsOnGround)
	{
		// На земле - применяем рассчитанные смещения
		IKLeftFootOffset = FMath::FInterpTo(IKLeftFootOffset, RawLeftOffset, DeltaTime, CurrentIKSpeed);
		// Right foot often shows more run jitter (asymmetry in gait/trace); smooth slightly more at sprint.
		const bool bRunSmoothRight = bIsMoving && Speed2D >= RunIKSmoothSpeedThreshold && !bStairLikeFeetTick;
		// Keep closer to left foot responsiveness — too much extra lag on R-only reads as twitch vs animation.
		const float RightSpeed = bRunSmoothRight ? CurrentIKSpeed * 0.84f : CurrentIKSpeed;
		IKRightFootOffset = FMath::FInterpTo(IKRightFootOffset, RawRightOffset, DeltaTime, RightSpeed);
	}
	else
	{
		// В воздухе - не сбрасываем полностью, а интерполируем к нулю медленнее
		IKLeftFootOffset = FMath::FInterpTo(IKLeftFootOffset, 0.0f, DeltaTime, CurrentIKSpeed * 0.5f);
		IKRightFootOffset = FMath::FInterpTo(IKRightFootOffset, 0.0f, DeltaTime, CurrentIKSpeed * 0.5f);
	}

	// Передача IK данных в Animation Blueprint (только если не используется кастомный AnimInstance)
	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	if (!Cast<UBTZBaseCharacterAnimInstance>(AnimInstance))
	{
		UpdateAnimationBlueprintIK();
	}

	// Debug IK - show raw and interpolated values
	if (bDebugFootIK && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(902, 10.0f, FColor::Yellow,
			FString::Printf(TEXT("IK Debug: L=%.2f R=%.2f OnGround=%d Vel=%.1f"),
				IKLeftFootOffset, IKRightFootOffset,
				GetCharacterMovement() ? (int32)GetCharacterMovement()->IsMovingOnGround() : 0,
				GetVelocity().Size()));
		UE_LOG(LogTemp, Warning, TEXT("IK Debug Tick: L=%.2f R=%.2f OnGround=%d Vel=%.1f"),
			IKLeftFootOffset, IKRightFootOffset,
			GetCharacterMovement() ? (int32)GetCharacterMovement()->IsMovingOnGround() : 0,
			GetVelocity().Size());
	}
}

void ABTZBaseCharacter::OnSprintStart_Implementation()
{
	UE_LOG(LogTemp, Log, TEXT("ABTZBaseCharacter::OnSprintStart_Implementation()"));
}

void ABTZBaseCharacter::OnSprintEnd_Implementation()
{
	UE_LOG(LogTemp, Log, TEXT("ABTZBaseCharacter::OnSprintEnd_Implementation()"));
}

bool ABTZBaseCharacter::CanSprint()
{
	return true;
}

void ABTZBaseCharacter::OnProneStart()
{
	//Capsule = CharacterOwner->GetCapsuleComponent();
	//SetCapsuleSize(1, 1);
	//GEngine->AddOnScreenDebugMessage(0, 1.0f, FColor::Yellow, FString::Printf(TEXT("%.2f"), Capsule));
}

void ABTZBaseCharacter::TryChangeSprintState(float DeltaTime)
{
	if (HasAuthority())
	{
		if ((BTZBaseCharMovementComponent->IsSprinting() || BTZBaseCharMovementComponent->IsFalling()) && !BTZBaseCharMovementComponent->IsProning())
		{
			CurrentStamina -= SprintStaminaConsumptionVelocity * DeltaTime;
			CurrentStamina = FMath::Clamp(CurrentStamina, 0.0f, MaxStamina);
		}
	}
	if (HasAuthority())
	{
		if (CurrentStamina <= StaminaTiredThreshold)
		{
			BTZBaseCharMovementComponent->SetIsOutOfStamina(true);
		}
	}
	if (CurrentStamina >= StaminaCanSprintAndJumpThreshold && !BTZBaseCharMovementComponent->IsProning())
	{
		if (HasAuthority())
		{
			BTZBaseCharMovementComponent->SetIsOutOfStamina(false);
		}
		if (bIsSprintRequested && !BTZBaseCharMovementComponent->IsSprinting() && CanSprint())
		{
			BTZBaseCharMovementComponent->StartSprint();
			OnSprintStart();
		}
	}
	if (!bIsSprintRequested && BTZBaseCharMovementComponent->IsSprinting())
	{
		BTZBaseCharMovementComponent->StopSprint();
		OnSprintEnd();
	}
}

FVector ABTZBaseCharacter::GetFootTraceOriginWorld(bool bLeft) const
{
	// Stable trace origin:
	// - XY follows the foot socket (good stair edge detection)
	// - Z comes from capsule baseline (prevents idle "dancing" on flat ground)
	const USkeletalMeshComponent* MeshComp = GetMesh();
	if (!MeshComp)
	{
		return GetActorLocation();
	}

	FName FootName = bLeft ? LeftFootSocketName : RightFootSocketName;
	if (FootName.IsNone())
	{
		return GetActorLocation();
	}

	// Avoid feedback loop when IK socket is used for tracing.
	// If current trace socket is ik_foot_*, prefer the deforming foot bone for XY sampling.
	if (FootName == FName(TEXT("ik_foot_l")))
	{
		FootName = FName(TEXT("foot_l"));
	}
	else if (FootName == FName(TEXT("ik_foot_r")))
	{
		FootName = FName(TEXT("foot_r"));
	}

	const FVector FootWorld = MeshComp->GetSocketLocation(FootName);

	FVector Origin = FootWorld;
	Origin.X += FootTraceForwardOffsetCm;
	Origin.Y += (bLeft ? -FootTraceLateralOffsetCm : FootTraceLateralOffsetCm);

	// Z: blend stabilized (max capsule, foot) when nearly still vs per-foot Z when moving.
	// If both feet always share capsule Z while walking, traces move in sync -> legs bob together with IK.
	if (const UCapsuleComponent* CapsuleComp = GetCapsuleComponent())
	{
		const float CapsuleBottomZ =
			CapsuleComp->GetComponentLocation().Z - CapsuleComp->GetScaledCapsuleHalfHeight();
		const float CapsuleBaseZ = CapsuleBottomZ + FootTraceBaseAboveCapsuleBottomCm;
		const float FootBasedZ = FootWorld.Z - FootTraceSocketToFootBottomOffsetCm;
		const float ZStabilized = FMath::Max(CapsuleBaseZ, FootBasedZ);

		const float Speed2D = GetVelocity().Size2D();
		const float EndSpd = FMath::Max(FootTraceZPerFootBlendEndSpeed, FootTraceZPerFootBlendStartSpeed + 1.0f);
		const float ZBlend = FMath::GetMappedRangeValueClamped(
			FVector2D(FootTraceZPerFootBlendStartSpeed, EndSpd),
			FVector2D(0.0f, 1.0f),
			Speed2D
		);
		Origin.Z = FMath::Lerp(ZStabilized, FootBasedZ, ZBlend);
	}
	else
	{
		// Fallback: preserve old behavior if capsule is unavailable.
		Origin.Z = FootWorld.Z - FootTraceSocketToFootBottomOffsetCm;
	}
	return Origin;
}

float ABTZBaseCharacter::GetIKOffsetForFoot(bool bLeft)
{
	float Result = 0.0f;

	const bool bIsDebugFoot = bDebugFootIK && bLeft;
	FVector OriginWorld = GetFootTraceOriginWorld(bLeft);
	float FootSocketZ = OriginWorld.Z;

	// Ankle/foot bone Z for debug and stair UP/DOWN choice (not ik_foot — it follows IK).
	if (USkeletalMeshComponent* MeshComp = GetMesh())
	{
		FName ElevName = bLeft ? LeftFootSocketName : RightFootSocketName;
		if (ElevName == FName(TEXT("ik_foot_l"))) ElevName = FName(TEXT("foot_l"));
		else if (ElevName == FName(TEXT("ik_foot_r"))) ElevName = FName(TEXT("foot_r"));
		if (!ElevName.IsNone())
		{
			FootSocketZ = MeshComp->GetSocketLocation(ElevName).Z;
		}
	}

	float FootElevVsCapsuleCm = 0.0f;
	if (const UCapsuleComponent* CapElev = GetCapsuleComponent())
	{
		const float CapB = CapElev->GetComponentLocation().Z - CapElev->GetScaledCapsuleHalfHeight();
		const float CapBaseZ = CapB + FootTraceBaseAboveCapsuleBottomCm;
		FootElevVsCapsuleCm = FootSocketZ - CapBaseZ;
	}

    // ИСПРАВЛЕНО: Оптимизированная трассировка для лучшего обнаружения земли
    // Начинаем немного выше сокета и трассируем вниз
	const float StartZ = OriginWorld.Z + FootTraceStartAboveCm;
	const float EndZ = OriginWorld.Z - IKTraceDistance;
	FVector TraceStart(OriginWorld.X, OriginWorld.Y, StartZ);
	FVector TraceEnd(OriginWorld.X, OriginWorld.Y, EndZ);

    // Debug trace visualization
    // debug off
    
	FHitResult HitResult = FHitResult();
	FHitResult HitResultDown = FHitResult();
	FHitResult HitResultUp = FHitResult();
	// ВАЖНО: разные ассеты по-разному отвечают на complex/simple.
	// Поэтому делаем попытки по каналам и по режимам complex/simple.
	const ECollisionChannel ChannelsToTry[] = { ECC_Visibility, ECC_WorldStatic, ECC_WorldDynamic };

	// Исключаем персонажа из трассировки
	TArray<AActor*> ActorsToIgnore;
	ActorsToIgnore.Add(this);

	UWorld* World = GetWorld();
	if (!World)
	{
		return Result;
	}

	const auto DoTrace = [&](ECollisionChannel Channel, const FVector& Start, const FVector& End, bool bTraceComplex) -> bool
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(FootIKTrace), bTraceComplex);
		Params.AddIgnoredActors(ActorsToIgnore);
		return World->LineTraceSingleByChannel(HitResult, Start, End, Channel, Params);
	};

	// Two-direction trace:
	// - Down: Start(high) -> End(low)
	// - Up:   Start(low)  -> End(high)
	// When the foot is clipped into the surface, the first intersection depends on direction,
	// so we pick the hit closer to OriginZ to get the "correct side" of the mesh.
	const FVector TraceStartLow = TraceEnd;
	const FVector TraceEndHigh = TraceStart;

	bool bHitDown = false;
	bool bHitUp = false;
	ECollisionChannel HitChannelDown = ECC_Visibility;
	ECollisionChannel HitChannelUp = ECC_Visibility;
	bool bHitComplexDown = true;
	bool bHitComplexUp = true;

	// Down trace
	for (ECollisionChannel Ch : ChannelsToTry)
	{
		if (DoTrace(Ch, TraceStart, TraceEnd, true))
		{
			bHitDown = true;
			HitResultDown = HitResult;
			HitChannelDown = Ch;
			bHitComplexDown = true;
			break;
		}
		if (DoTrace(Ch, TraceStart, TraceEnd, false))
		{
			bHitDown = true;
			HitResultDown = HitResult;
			HitChannelDown = Ch;
			bHitComplexDown = false;
			break;
		}
	}

	// Up trace (reverse direction)
	for (ECollisionChannel Ch : ChannelsToTry)
	{
		if (DoTrace(Ch, TraceStartLow, TraceEndHigh, true))
		{
			bHitUp = true;
			HitResultUp = HitResult;
			HitChannelUp = Ch;
			bHitComplexUp = true;
			break;
		}
		if (DoTrace(Ch, TraceStartLow, TraceEndHigh, false))
		{
			bHitUp = true;
			HitResultUp = HitResult;
			HitChannelUp = Ch;
			bHitComplexUp = false;
			break;
		}
	}

	if (bHitDown || bHitUp)
	{
		const float RawDown = bHitDown ? (HitResultDown.ImpactPoint.Z - OriginWorld.Z) : FLT_MAX;
		const float RawUp = bHitUp ? (HitResultUp.ImpactPoint.Z - OriginWorld.Z) : FLT_MAX;

		// Choose hit:
		// - If penetrating: prefer UP only if it exists (to help exit geometry).
		//   If only DOWN exists, we will still apply a penetration lift below.
		// - If NOT penetrating and we have BOTH hits: choose the hit with smaller abs(raw)
		//   (closest to OriginZ). This avoids choosing the "wrong side" hit on thin/double-sided meshes.
		bool bChooseUp = false;

		// Penetration test:
		// If the foot trace origin is currently inside world collision (clipping),
		// prefer the UP hit to move the foot out.
		bool bIsPenetrating = false;
		{
			const FCollisionShape Sphere = FCollisionShape::MakeSphere(FootPenetrationTestRadiusCm);
			FCollisionQueryParams Params(SCENE_QUERY_STAT(FootIKOverlap), false);
			Params.AddIgnoredActors(ActorsToIgnore);

			for (ECollisionChannel Ch : ChannelsToTry)
			{
				if (World->OverlapBlockingTestByChannel(OriginWorld, FQuat::Identity, Ch, Sphere, Params))
				{
					bIsPenetrating = true;
					break;
				}
			}
		}

		if (bIsPenetrating)
		{
			bChooseUp = bHitUp; // only true when UP exists
		}
		else
		{
			if (bHitDown && bHitUp)
			{
				// On stairs the raised foot needs the contact closest to the trace plane, not always DOWN.
				const float Speed2D = GetVelocity().Size2D();
				const bool bIsMovingNow = Speed2D > 25.0f;
				const bool bFootRaisedOnStair = FootElevVsCapsuleCm > 10.0f;
				if (bIsMovingNow && !bFootRaisedOnStair)
				{
					bChooseUp = false;
				}
				else if (!bIsMovingNow && !bFootRaisedOnStair)
				{
					// Стоим на месте, стопа не «высоко» на ступеньке: DOWN даёт опору пола под ногой.
					// Иначе min(|Up|,|Down|) часто цепляет торец/низ ступеньки — нога уходит на мыски.
					bChooseUp = false;
				}
				else
				{
					bChooseUp = FMath::Abs(RawUp) < FMath::Abs(RawDown);
				}
			}
			else if (bHitUp && !bHitDown)
			{
				bChooseUp = true;
			}
		}

		float ChosenRawOffset = bChooseUp ? RawUp : RawDown;
		const float ChosenHitZ = bChooseUp ? HitResultUp.ImpactPoint.Z : HitResultDown.ImpactPoint.Z;
			const bool bChosenComplex = bChooseUp ? bHitComplexUp : bHitComplexDown;
			const ECollisionChannel ChosenHitChannel = bChooseUp ? HitChannelUp : HitChannelDown;

		// If we are penetrating, bias result upward to resolve "utopanie"
		// even when only DOWN hit is available.
		if (bIsPenetrating)
		{
			ChosenRawOffset += FootPenetrationResolveLiftCm;
		}

		// FLAT: suppress micro jitter when offset is within +/- epsilon.
		{
			const bool bOffsetSmall = FMath::Abs(ChosenRawOffset) <= FootFlatOffsetEpsilonCm;
			const float PrevHitZ = bLeft ? LastLeftFootHitZ : LastRightFootHitZ;
			const bool bPrevHadHit = bLeft ? bLastLeftFootHadHit : bLastRightFootHadHit;

			const float Speed2D = GetVelocity().Size2D();
			const bool bIsNearlyStopped = Speed2D <= FootFlatMaxSpeedCmPerSec;

			// Require hit stability to consider it truly flat.
			const bool bHitStable =
				bPrevHadHit &&
				FMath::Abs(ChosenHitZ - PrevHitZ) <= FootFlatHitZDeltaEpsilonCm;

			const bool bSkipFlatRaisedFoot = FootElevVsCapsuleCm > FootFlatSkipFootElevAboveCapsuleCm;
			if (!bIsPenetrating && bIsNearlyStopped && bOffsetSmall && bHitStable && !bSkipFlatRaisedFoot)
			{
				ChosenRawOffset = 0.0f;
			}
		}

		// Visual debug:
		// - Red line: DOWN trace
		// - Blue line: UP trace
		// - Green/Cyan spheres: raw hits
		// - Yellow sphere: chosen contact
		if (bDebugFootIK && World)
		{
			DrawDebugLine(World, TraceStart, TraceEnd, FColor::Red, false, 0.15f, 0, 0.7f);			// DOWN
			DrawDebugLine(World, TraceEnd, TraceStart, FColor::Blue, false, 0.15f, 0, 0.7f);			// UP

			if (bHitDown && HitResultDown.bBlockingHit)
			{
				DrawDebugSphere(World, HitResultDown.ImpactPoint, 2.0f, 10, FColor::Green, false, 0.15f, 0);
			}
			if (bHitUp && HitResultUp.bBlockingHit)
			{
				DrawDebugSphere(World, HitResultUp.ImpactPoint, 2.0f, 10, FColor::Cyan, false, 0.15f, 0);
			}

			const FVector ContactPoint =
				bChooseUp
					? (HitResultUp.bBlockingHit ? HitResultUp.ImpactPoint : HitResultUp.Location)
					: (HitResultDown.bBlockingHit ? HitResultDown.ImpactPoint : HitResultDown.Location);

			DrawDebugSphere(World, ContactPoint, 2.4f, 10, FColor::Yellow, false, 0.15f, 0);
		}

		Result = ChosenRawOffset;

        // Clamp result to reasonable bounds (cm).
        // Slightly wider range helps full step response on medium/high stairs.
        Result = FMath::Clamp(Result, -60.0f, 60.0f);

		if (bDebugFootIK && GEngine)
		{
			const FName FootName = bLeft ? LeftFootSocketName : RightFootSocketName;
			GEngine->AddOnScreenDebugMessage(
				bLeft ? 930 : 931,
				0.0f,
				bLeft ? FColor::Green : FColor::Emerald,
				FString::Printf(
					TEXT("IKTrace %s Foot=%s OriginZ=%.1f FootZ=%.1f StartZ=%.1f DownHitZ=%.2f UpHitZ=%.2f DownRaw=%.2f UpRaw=%.2f Pen=%d Ch=%s Raw=%.2f Clamped=%.2f"),
					bLeft ? TEXT("L") : TEXT("R"),
					*FootName.ToString(),
					OriginWorld.Z,
					FootSocketZ,
					TraceStart.Z,
					bHitDown ? HitResultDown.ImpactPoint.Z : -9999.0f,
					bHitUp ? HitResultUp.ImpactPoint.Z : -9999.0f,
					bHitDown ? RawDown : 0.0f,
					bHitUp ? RawUp : 0.0f,
					bIsPenetrating ? 1 : 0,
					bChooseUp ? TEXT("UP") : TEXT("DOWN"),
					ChosenRawOffset,
					Result
				)
			);
		}

		// store last hit z
		if (bLeft)
		{
			LastLeftFootHitZ = ChosenHitZ;
			bLastLeftFootHadHit = true;
		}
		else
		{
			LastRightFootHitZ = ChosenHitZ;
			bLastRightFootHadHit = true;
		}

		if (bIsDebugFoot && GEngine)
		{
			const TCHAR* ChName =
				(ChosenHitChannel == ECC_Visibility) ? TEXT("Visibility") :
				(ChosenHitChannel == ECC_WorldStatic) ? TEXT("WorldStatic") :
				(ChosenHitChannel == ECC_WorldDynamic) ? TEXT("WorldDynamic") :
				TEXT("Other");
			GEngine->AddOnScreenDebugMessage(910, 10.0f, FColor::Green,
				FString::Printf(TEXT("IK Trace HIT (%s, %s) Ch=%s Raw=%.2f Clamped=%.2f HitZ=%.2f FootZ=%.2f"),
					ChName,
					bChosenComplex ? TEXT("complex") : TEXT("simple"),
					bChooseUp ? TEXT("UP") : TEXT("DOWN"),
					ChosenRawOffset, Result,
					ChosenHitZ, OriginWorld.Z));
			UE_LOG(LogTemp, Warning, TEXT("IK Trace HIT (%s, %s) Ch=%s Raw=%.2f Clamped=%.2f HitZ=%.2f FootZ=%.2f"),
				ChName,
				bChosenComplex ? TEXT("complex") : TEXT("simple"),
				bChooseUp ? TEXT("UP") : TEXT("DOWN"),
				ChosenRawOffset, Result,
				ChosenHitZ, OriginWorld.Z);
		}
	}
    else
    {
		// FLAT: no hits in either direction => suppress IK noise on flat ground.
		if (bLeft) bLastLeftFootHadHit = false; else bLastRightFootHadHit = false;
		Result = 0.0f;

		if (bIsDebugFoot && GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				910,
				10.0f,
				FColor::Red,
				FString::Printf(TEXT("IK Trace FLAT (no UP/DOWN hit) StartZ=%.2f EndZ=%.2f SockZ=%.2f Dist=%.1f"),
					TraceStart.Z, TraceEnd.Z, OriginWorld.Z, IKTraceDistance));
			UE_LOG(LogTemp, Warning, TEXT("IK Trace FLAT (no UP/DOWN hit) StartZ=%.2f EndZ=%.2f SockZ=%.2f Dist=%.1f"),
				TraceStart.Z, TraceEnd.Z, OriginWorld.Z, IKTraceDistance);
		}
    }

	return Result;
}

void ABTZBaseCharacter::UpdateAnimationBlueprintIK()
{
	// Получаем AnimInstance
	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	if (!AnimInstance)
	{
		return;
	}

	// Репликация/синхронизация наклона: даже если AnimBP не наследуется от нашего C++ AnimInstance,
	// подаём в него общие переменные по стандартным именам.
	// ВАЖНО: сами значения (CurrentLeanAngleDeg/SideOffset) должны считаться на всех машинах в APlayerCharacter.
	auto TryWriteLeanFloats = [&](float LeanAngleDeg, float LeanSideOffsetCm)
	{
		if (UAnimBlueprintGeneratedClass* AnimBPClass = Cast<UAnimBlueprintGeneratedClass>(AnimInstance->GetClass()))
		{
			if (FProperty* LeanAngleProp = AnimBPClass->FindPropertyByName(TEXT("LeanAngleDeg")))
			{
				if (float* Ptr = LeanAngleProp->ContainerPtrToValuePtr<float>(AnimInstance))
				{
					*Ptr = LeanAngleDeg;
				}
			}
			if (FProperty* LeanSideProp = AnimBPClass->FindPropertyByName(TEXT("LeanSideOffsetCm")))
			{
				if (float* Ptr = LeanSideProp->ContainerPtrToValuePtr<float>(AnimInstance))
				{
					*Ptr = LeanSideOffsetCm;
				}
			}
		}
	};
	if (APlayerCharacter* PC = Cast<APlayerCharacter>(this))
	{
		TryWriteLeanFloats(PC->GetCurrentLeanAngleDeg(), PC->GetCurrentLeanSideOffsetCm());
	}

	// Проверяем, является ли это нашим кастомным AnimInstance
	UBTZBaseCharacterAnimInstance* BTZAnimInstance = Cast<UBTZBaseCharacterAnimInstance>(AnimInstance);
	if (BTZAnimInstance)
	{
		// Если это наш AnimInstance, IK данные уже обновляются в NativeUpdateAnimation
		// Ничего дополнительного делать не нужно
		return;
	}

	// Для других AnimInstance - используем стандартный метод поиска свойств
	UAnimBlueprintGeneratedClass* AnimBPClass = Cast<UAnimBlueprintGeneratedClass>(AnimInstance->GetClass());
	if (!AnimBPClass)
	{
		return;
	}

	// Находим свойства для IK - используем стандартные имена
	FProperty* LeftFootProperty = AnimBPClass->FindPropertyByName(TEXT("LeftFootEffectorLocation"));
	FProperty* RightFootProperty = AnimBPClass->FindPropertyByName(TEXT("RightFootEffectorLocation"));

	if (LeftFootProperty && RightFootProperty)
	{
		// Получаем указатели на свойства
		FVector* LeftFootPtr = LeftFootProperty->ContainerPtrToValuePtr<FVector>(AnimInstance);
		FVector* RightFootPtr = RightFootProperty->ContainerPtrToValuePtr<FVector>(AnimInstance);

		if (LeftFootPtr && RightFootPtr)
		{
			// Устанавливаем значения IK
			LeftFootPtr->Z = IKLeftFootOffset;
			RightFootPtr->Z = IKRightFootOffset;

            // debug off
		}
	}
	else
	{
		// Альтернативный метод - попробуем вызвать Blueprint функции
		UFunction* SetLeftFootIK = AnimInstance->GetClass()->FindFunctionByName(TEXT("SetLeftFootIK"));
		UFunction* SetRightFootIK = AnimInstance->GetClass()->FindFunctionByName(TEXT("SetRightFootIK"));
		
		if (SetLeftFootIK && SetRightFootIK)
		{
			// Вызываем Blueprint функции
			AnimInstance->ProcessEvent(SetLeftFootIK, &IKLeftFootOffset);
			AnimInstance->ProcessEvent(SetRightFootIK, &IKRightFootOffset);
			
            // debug off
		}
		else
		{
            // debug off
		}
	}
}

void ABTZBaseCharacter::TryClimbObstacle()
{
	// Базовая реализация - ничего не делает
	// Переопределяется в PlayerCharacter
}

void ABTZBaseCharacter::Turn(float Value)
{
	// Блокируем поворот если активен FreeLook
	if (bRotationBlocked) return;
	
	// Стандартный поворот персонажа
	AddControllerYawInput(Value);
}

void ABTZBaseCharacter::LookUp(float Value)
{
	// Блокируем поворот если активен FreeLook
	if (bRotationBlocked) return;
	
	// Стандартный поворот камеры
	AddControllerPitchInput(Value);
}

void ABTZBaseCharacter::SetRotationBlocked(bool bBlocked)
{
	bRotationBlocked = bBlocked;
	
    // debug off
}

void ABTZBaseCharacter::SetHeadRotation(float Yaw, float Pitch)
{
	// Сохраняем значения поворота головы в градусах
	HeadYawRotation = Yaw;
	HeadPitchRotation = Pitch;
	
	// Применяем поворот головы через Transform (Modify) Bone
    // debug off
}

void ABTZBaseCharacter::ResetHeadRotation()
{
	HeadYawRotation = 0.0f;
	HeadPitchRotation = 0.0f;
	
    // debug off
}