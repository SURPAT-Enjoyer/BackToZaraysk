// Fill out your copyright notice in the Description page of Project Settings.


#include "BTZBaseCharMovementComponent.h"
#include "../../Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Health/BTZHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"

bool UBTZBaseCharMovementComponent::IsProning()
{
	//CharacterOwner->GetCapsuleComponent()->SetCapsuleSize(ProneCapsuleRadius, ProneCapsuleHalfHeight);
	return bIsProning;	
}

void UBTZBaseCharMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	const FVector PreMoveLocation = UpdatedComponent ? UpdatedComponent->GetComponentLocation() : FVector::ZeroVector;

	// В prone мы гасим вход/скорость в том направлении, где sweep “упирается” в вертикальную поверхность.
	// Это блокирует движение, но не отменяет prone (как ты просил).
	if (bIsProning)
	{
		ProneBlockVerticalSurfaceAccum += DeltaTime;
		if (ProneBlockVerticalSurfaceAccum >= ProneBlockVerticalSurfaceCheckInterval)
		{
			ProneBlockVerticalSurfaceAccum = 0.0f;

			if (ACharacter* Character = GetCharacterOwner())
			{
				UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
				if (Capsule && GetWorld())
				{
					// Направление движения берём из Velocity (обычно именно оно определяет фактическое движение в prone).
					// Если скорость почти нулевая, используем Acceleration.
					FVector Dir = Velocity;
					Dir.Z = 0.0f;
					if (Dir.IsNearlyZero())
					{
						Dir = Acceleration;
						Dir.Z = 0.0f;
					}

					if (!Dir.IsNearlyZero())
					{
						Dir = Dir.GetSafeNormal();

						// Используем trace-channel, соответствующий collision object type капсулы.
						// Так sweep попадёт в те же “категории”, что и реальное столкновение капсулы.
						const ECollisionChannel TraceChannel = Capsule->GetCollisionObjectType();
						const float CapsuleRadius = Capsule->GetScaledCapsuleRadius() * ProneBlockVerticalSurfaceSphereRadiusMult;
						const float CapsuleHalfHeight = Capsule->GetScaledCapsuleHalfHeight();

						if (CapsuleRadius > KINDA_SMALL_NUMBER)
						{
							const float ProbeOffset = FMath::Max(0.0f, DefaultCapsuleHalfHeight * ProneForwardProbeStandingHalfHeightFactor);
							const FVector Start = Capsule->GetComponentLocation() + Dir * ProbeOffset;
							const FVector End = Start + Dir * ProneBlockVerticalSurfaceTraceDistance;

							FCollisionQueryParams Params(SCENE_QUERY_STAT(ProneBlockVerticalSurfaceSweep), false, Character);
							FHitResult Hit;
							const bool bHit = GetWorld()->SweepSingleByChannel(
								Hit,
								Start,
								End,
								FQuat::Identity,
								TraceChannel,
								FCollisionShape::MakeCapsule(CapsuleRadius, CapsuleHalfHeight),
								Params
							);

							if (bHit)
							{
								const float NormalZAbs = FMath::Abs(Hit.ImpactNormal.Z);
								const float IntoWall = FVector::DotProduct(Dir, Hit.ImpactNormal);

								// Вертикальная поверхность: нормаль почти горизонтальная => |N.Z| маленький.
								// IntoWall: двигаемся в стену => dot отрицательный (normal направлена наружу).
								if (NormalZAbs <= ProneBlockVerticalSurfaceNormalZAbsMax && IntoWall < 0.0f)
								{
									// Block movement: cancel desired accel/velocity along XY.
									Acceleration.X = 0.0f;
									Acceleration.Y = 0.0f;

									Velocity.X = 0.0f;
									Velocity.Y = 0.0f;
								}
							}
						}
					}
				}
			}
		}
	}

	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Post-move (capsule-based): блокируем движение ТОЛЬКО об вертикальные поверхности.
	// Вместо OverlapBlockingTest (который цепляет пол/terrain) делаем Sweep по дельте хода и
	// фильтруем хиты по нормали (|N.Z| маленький) + "двигаемся в стену" (dot < 0).
	if (bIsProning && bProneBlockUsingStandingCapsuleOverlap)
	{
		if (ACharacter* Character = GetCharacterOwner())
		{
			if (UCapsuleComponent* Capsule = Character->GetCapsuleComponent())
			{
				if (UWorld* World = GetWorld())
				{
					const float StandingHalf = DefaultCapsuleHalfHeight; // scaled, cached in BeginPlay
					const float Radius = Capsule->GetScaledCapsuleRadius();
					if (StandingHalf > KINDA_SMALL_NUMBER && Radius > KINDA_SMALL_NUMBER)
					{
						if (UpdatedComponent)
						{
							const FVector PostMoveLocation = UpdatedComponent->GetComponentLocation();
							FVector Delta = PostMoveLocation - PreMoveLocation;
							Delta.Z = 0.0f;
							if (!Delta.IsNearlyZero())
							{
								const FVector MoveDir = Delta.GetSafeNormal();
								const float ProbeOffset = FMath::Max(0.0f, DefaultCapsuleHalfHeight * ProneForwardProbeStandingHalfHeightFactor);
								const FVector PreProbeLocation = PreMoveLocation + MoveDir * ProbeOffset;
								const FVector PostProbeLocation = PostMoveLocation + MoveDir * ProbeOffset;

								FCollisionQueryParams Params(SCENE_QUERY_STAT(ProneStandingCapsuleSweep), false, Character);
								const ECollisionChannel TraceChannel = Capsule->GetCollisionObjectType();
								const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, StandingHalf);

								TArray<FHitResult> Hits;
								const bool bHitAny = World->SweepMultiByChannel(
									Hits,
									PreProbeLocation,
									PostProbeLocation,
									Capsule->GetComponentQuat(),
									TraceChannel,
									Shape,
									Params
								);

								bool bBlock = false;
								if (bHitAny)
								{
									for (const FHitResult& H : Hits)
									{
										if (!H.bBlockingHit)
										{
											continue;
										}

										UPrimitiveComponent* OtherComp = H.GetComponent();
										if (!OtherComp || OtherComp->GetOwner() == Character)
										{
											continue;
										}

										// Ignore terrain/landscape (без зависимости от Landscape модуля)
										{
											const FString CompClassName = OtherComp->GetClass() ? OtherComp->GetClass()->GetName() : FString();
											const AActor* OtherOwner = OtherComp->GetOwner();
											const FString OwnerClassName = OtherOwner && OtherOwner->GetClass() ? OtherOwner->GetClass()->GetName() : FString();
											if (CompClassName.Contains(TEXT("Landscape")) || OwnerClassName.Contains(TEXT("Landscape")))
											{
												continue;
											}
										}

										const float NormalZAbs = FMath::Abs(H.ImpactNormal.Z);
										const float IntoWall = FVector::DotProduct(MoveDir, H.ImpactNormal);
										if (NormalZAbs <= ProneBlockVerticalSurfaceNormalZAbsMax && IntoWall < 0.0f)
										{
											bBlock = true;
											break;
										}
									}
								}

								if (bBlock)
								{
									FVector Revert = PreMoveLocation;
									Revert.Z = PostMoveLocation.Z; // не ломаем подъёмы/ступени

									FHitResult Hit;
									UpdatedComponent->MoveComponent(
										Revert - PostMoveLocation,
										UpdatedComponent->GetComponentQuat(),
										false,
										&Hit,
										MOVECOMP_NoFlags,
										ETeleportType::TeleportPhysics
									);

									Acceleration.X = 0.0f;
									Acceleration.Y = 0.0f;
									Velocity.X = 0.0f;
									Velocity.Y = 0.0f;
								}
							}
						}
					}
				}
			}
		}
	}

	// Post-move: если меш (а не капсула) пересёкся с любыми статическими мешами (кроме terrain) —
	// откатываем XY назад, не отменяя prone.
	if (bIsProning && bProneBlockOnMeshOverlap)
	{
		if (ACharacter* Character = GetCharacterOwner())
		{
			if (USkeletalMeshComponent* Mesh = Character->GetMesh())
			{
				if (UWorld* World = GetWorld())
				{
					const FBoxSphereBounds B = Mesh->Bounds; // world-space
					const FVector Ext = B.BoxExtent * ProneMeshOverlapInflateMult;
					if (Ext.X > KINDA_SMALL_NUMBER && Ext.Y > KINDA_SMALL_NUMBER && Ext.Z > KINDA_SMALL_NUMBER)
					{
						FCollisionObjectQueryParams ObjParams;
						ObjParams.AddObjectTypesToQuery(ECC_WorldStatic);

						FCollisionQueryParams Params(SCENE_QUERY_STAT(ProneMeshOverlap), false, Character);
						TArray<FOverlapResult> Overlaps;

						const bool bAny = World->OverlapMultiByObjectType(
							Overlaps,
							B.Origin,
							FQuat::Identity,
							ObjParams,
							FCollisionShape::MakeBox(Ext),
							Params
						);

						bool bHitNonTerrain = false;
						if (bAny)
						{
							for (const FOverlapResult& R : Overlaps)
							{
								UPrimitiveComponent* OtherComp = R.GetComponent();
								if (!OtherComp || OtherComp->GetOwner() == Character)
								{
									continue;
								}

								// Ignore terrain/landscape collision (без зависимости от Landscape модуля)
								{
									const FString CompClassName = OtherComp->GetClass() ? OtherComp->GetClass()->GetName() : FString();
									const AActor* OtherOwner = OtherComp->GetOwner();
									const FString OwnerClassName = OtherOwner && OtherOwner->GetClass() ? OtherOwner->GetClass()->GetName() : FString();
									if (CompClassName.Contains(TEXT("Landscape")) || OwnerClassName.Contains(TEXT("Landscape")))
									{
										continue;
									}
								}

								// Only care about blocking overlaps (matching capsule-style "can't go through")
								if (OtherComp->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
								{
									continue;
								}

								bHitNonTerrain = true;
								break;
							}
						}

						if (bHitNonTerrain && UpdatedComponent)
						{
							const FVector PostMoveLocation = UpdatedComponent->GetComponentLocation();
							FVector Revert = PreMoveLocation;
							Revert.Z = PostMoveLocation.Z; // keep vertical movement (stairs / slopes)

							FHitResult Hit;
							UpdatedComponent->MoveComponent(
								Revert - PostMoveLocation,
								UpdatedComponent->GetComponentQuat(),
								false,
								&Hit,
								MOVECOMP_NoFlags,
								ETeleportType::TeleportPhysics
							);

							Acceleration.X = 0.0f;
							Acceleration.Y = 0.0f;
							Velocity.X = 0.0f;
							Velocity.Y = 0.0f;
						}
					}
				}
			}
		}
	}
}

float UBTZBaseCharMovementComponent::GetMaxSpeed() const
{
	float Result = Super::GetMaxSpeed();
	if (bIsSprinting && !bIsOutOfStamina)
	{
		Result = SprintSpeed;
	}
	if (bIsOutOfStamina)
	{
		Result = TiredSpeed;
	}
	if (!bIsOutOfStamina && !bIsSprinting)
	{
		Result = RunSpeed;
	}
	if (bIsProning)
	{
		Result = ProneSpeed;
	}
	if (!bIsProning && IsCrouching())
	{
		Result = CrouchSpeed;
	}

	// Directional speed tuning: apply only to normal locomotion (run/sprint),
	// not to prone/crouch/tired/swimming/flying etc.
	const bool bIsNormalGroundLocomotion =
		!bIsOutOfStamina &&
		!bIsProning &&
		!IsCrouching() &&
		(Result == RunSpeed || Result == SprintSpeed);

	if (bIsNormalGroundLocomotion)
	{
		const ACharacter* Character = GetCharacterOwner();
		if (Character)
		{
			FVector MoveDir2D = Acceleration;
			MoveDir2D.Z = 0.0f;
			if (MoveDir2D.IsNearlyZero())
			{
				MoveDir2D = Velocity;
				MoveDir2D.Z = 0.0f;
			}

			if (!MoveDir2D.IsNearlyZero())
			{
				MoveDir2D = MoveDir2D.GetSafeNormal();
				const FVector Forward2D = Character->GetActorForwardVector().GetSafeNormal2D();
				const FVector Right2D = Character->GetActorRightVector().GetSafeNormal2D();

				const float ForwardDot = FVector::DotProduct(MoveDir2D, Forward2D);
				const float RightDotAbs = FMath::Abs(FVector::DotProduct(MoveDir2D, Right2D));

				// Treat "forward" as: moving generally forward (positive dot) and forward component dominates.
				const bool bForwardIntent = (ForwardDot > 0.0f) && (ForwardDot >= RightDotAbs);

				Result *= bForwardIntent ? ForwardMoveSpeedMultiplier : StrafeBackMoveSpeedMultiplier;
			}
		}
	}

	// Medical debuffs (pain/fracture).
	if (const ABTZBaseCharacter* BTZChar = Cast<ABTZBaseCharacter>(GetCharacterOwner()))
	{
		if (const UBTZHealthComponent* HC = BTZChar->HealthComponent)
		{
			Result *= FMath::Clamp(HC->GetMedicalMovementSpeedMultiplier(), 0.f, 10.f);
		}
	}
	return Result;
}

bool UBTZBaseCharMovementComponent::CanAttemptJump() const
{
	if (bIsOutOfStamina || bIsProning || MovementMode == MOVE_Swimming || MovementMode == MOVE_Flying)
	{
		return false;
	}
	else
	{
		return Super::CanAttemptJump();
	}
}

void UBTZBaseCharMovementComponent::EnterSwimmingCapsule()
{
	if (bSwimmingCapsuleActive)
	{
		return;
	}

	UCapsuleComponent* Capsule = GetCharacterOwner() ? GetCharacterOwner()->GetCapsuleComponent() : nullptr;
	if (!Capsule)
	{
		return;
	}

	const float OldHalf = Capsule->GetUnscaledCapsuleHalfHeight();
	// В prone/swimming мы уменьшаем только высоту капсулы.
	// Радиус оставляем стоячим (текущим), чтобы капсула не “пропускала” стены,
	// а mesh не начинал клиппить, при этом состояние prone не отменяем.
	const float OldRadius = Capsule->GetUnscaledCapsuleRadius();
	Capsule->SetCapsuleSize(OldRadius, ProneCapsuleHalfHeight, true);

	const float HalfDelta = ProneCapsuleHalfHeight - OldHalf; // unscaled delta
	const float ScaledHalfDelta = HalfDelta * Capsule->GetShapeScale();
	if (!FMath::IsNearlyZero(ScaledHalfDelta))
	{
		FHitResult Hit;
		const FVector Offset = FVector(0.f, 0.f, ScaledHalfDelta);
		MoveUpdatedComponent(Offset, UpdatedComponent->GetComponentQuat(), true, &Hit);
	}

	// Lift mesh similarly to prone to avoid clipping
	if (ACharacter* Character = GetCharacterOwner())
	{
		if (USkeletalMeshComponent* Mesh = Character->GetMesh())
		{
			const float MeshLift = (OldHalf - ProneCapsuleHalfHeight) + ProneMeshExtraZOffset; // positive when shrinking
			if (!FMath::IsNearlyZero(MeshLift))
			{
				FVector RelLoc = Mesh->GetRelativeLocation();
				RelLoc.Z += MeshLift;
				Mesh->SetRelativeLocation(RelLoc);
				SwimmingMeshAppliedLift = MeshLift;
			}
		}
	}

	bSwimmingCapsuleActive = true;
}

void UBTZBaseCharMovementComponent::ExitSwimmingCapsule()
{
	if (!bSwimmingCapsuleActive)
	{
		return;
	}

	UCapsuleComponent* Capsule = GetCharacterOwner() ? GetCharacterOwner()->GetCapsuleComponent() : nullptr;
	if (!Capsule)
	{
		bSwimmingCapsuleActive = false;
		return;
	}

	// Restore capsule to crouch or standing dimensions keeping capsule bottom at same height
	const float OldHalf = Capsule->GetUnscaledCapsuleHalfHeight();
	float TargetRadius = Capsule->GetUnscaledCapsuleRadius();
	float TargetHalf = OldHalf;

	if (IsCrouching())
	{
		TargetRadius = Capsule->GetUnscaledCapsuleRadius();
		TargetHalf = GetCrouchedHalfHeight();
	}
	else
	{
		TargetRadius = DefaultCapsuleRadius;
		TargetHalf = DefaultCapsuleHalfHeight;
	}

	Capsule->SetCapsuleSize(TargetRadius, TargetHalf, true);

	const float HalfDelta = TargetHalf - OldHalf; // unscaled delta
	const float ScaledHalfDelta = HalfDelta * Capsule->GetShapeScale();
	if (!FMath::IsNearlyZero(ScaledHalfDelta) && UpdatedComponent)
	{
		FHitResult Hit;
		const FVector Offset = FVector(0.f, 0.f, ScaledHalfDelta);
		MoveUpdatedComponent(Offset, UpdatedComponent->GetComponentQuat(), true, &Hit);
	}

	// Restore mesh lift applied on enter
	if (ACharacter* Character = GetCharacterOwner())
	{
		if (USkeletalMeshComponent* Mesh = Character->GetMesh())
		{
			if (!FMath::IsNearlyZero(SwimmingMeshAppliedLift))
			{
				FVector RelLoc = Mesh->GetRelativeLocation();
				RelLoc.Z -= SwimmingMeshAppliedLift;
				Mesh->SetRelativeLocation(RelLoc);
				SwimmingMeshAppliedLift = 0.0f;
			}
		}
	}

	bSwimmingCapsuleActive = false;
}

void UBTZBaseCharMovementComponent::RefreshGroundMovementInertia()
{
	const bool bSprintFeel = bIsSprinting && !bIsOutOfStamina;
	if (bSprintFeel)
	{
		MaxAcceleration = SprintMaxAcceleration;
		BrakingDecelerationWalking = SprintBrakingDecelerationWalking;
		GroundFriction = SprintGroundFriction;
	}
	else
	{
		MaxAcceleration = WalkMaxAcceleration;
		BrakingDecelerationWalking = WalkBrakingDecelerationWalking;
		GroundFriction = WalkGroundFriction;
	}
}

void UBTZBaseCharMovementComponent::StartSprint()
{
	bIsSprinting = true;
	bForceMaxAccel = 1;
	RefreshGroundMovementInertia();
}

void UBTZBaseCharMovementComponent::StopSprint()
{
	bIsSprinting = false;
	bForceMaxAccel = 0;
	RefreshGroundMovementInertia();
}

void UBTZBaseCharMovementComponent::SetIsOutOfStamina(bool bIsOutOfStamina_In)
{
	bIsOutOfStamina = bIsOutOfStamina_In;
	RefreshGroundMovementInertia();
}
/*
void UBTZBaseCharMovementComponent::OnProne()
{
	//BTZBaseCharacter = StaticCast<ABTZBaseCharacter*>(GetCharacter());
	
}*/

//void UBTZBaseCharMovementComponent::Crouch(bool bClientSimulation)
//{
//	Super::Crouch(bClientSimulation);
//	//bIsProning = false;
//}

FCollisionShape UBTZBaseCharMovementComponent::GetCollisionShape()
{

	float LocalProneCapsuleHalfHeight = 30.0f;
	DefaultCapsuleRadius = GetCharacterOwner()->GetCapsuleComponent()->GetScaledCapsuleRadius();
	DefaultCapsuleHalfHeight = GetCharacterOwner()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	float HalfHeightAdjust = (DefaultCapsuleHalfHeight - LocalProneCapsuleHalfHeight);
	const float ComponentScale = GetCharacterOwner()->GetCapsuleComponent()->GetShapeScale();
	float ScaledHalfHeightAdjust = HalfHeightAdjust * ComponentScale;
	const float SweepInflation = UE_KINDA_SMALL_NUMBER * 10.f;
	StandingCapsuleShape = GetPawnCapsuleCollisionShape(SHRINK_HeightCustom, -SweepInflation - ScaledHalfHeightAdjust);
	return StandingCapsuleShape;
}

void UBTZBaseCharMovementComponent::Crouch(bool bClientSimulation)
{
	if (IsProning())
	{
		UnProne();
	}
    // Before calling Super, cache old half height
    UCapsuleComponent* Capsule = GetCharacterOwner()->GetCapsuleComponent();
    const float OldHalf = Capsule ? Capsule->GetUnscaledCapsuleHalfHeight() : 0.0f;
    Super::Crouch(bClientSimulation);
    // After crouch, lift mesh to visually follow capsule change
    if (ACharacter* Character = GetCharacterOwner())
    {
        if (USkeletalMeshComponent* Mesh = Character->GetMesh())
        {
            const float NewHalf = Character->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
            const float MeshLift = (OldHalf - NewHalf) + CrouchMeshExtraZOffset; // positive when shrinking
            if (!FMath::IsNearlyZero(MeshLift))
            {
                FVector RelLoc = Mesh->GetRelativeLocation();
                RelLoc.Z += MeshLift;
                Mesh->SetRelativeLocation(RelLoc);
                CrouchMeshAppliedLift = MeshLift;
            }
        }
    }
}

void UBTZBaseCharMovementComponent::UnCrouch(bool bClientSimulation)
{
	if (IsProning())
	{
		UnProne();
	}
    // Before uncrouch, restore mesh offset applied in crouch
    if (ACharacter* Character = GetCharacterOwner())
    {
        if (USkeletalMeshComponent* Mesh = Character->GetMesh())
        {
            if (!FMath::IsNearlyZero(CrouchMeshAppliedLift))
            {
                FVector RelLoc = Mesh->GetRelativeLocation();
                RelLoc.Z -= CrouchMeshAppliedLift;
                Mesh->SetRelativeLocation(RelLoc);
                CrouchMeshAppliedLift = 0.0f;
            }
        }
    }
    Super::UnCrouch(bClientSimulation);
}

void UBTZBaseCharMovementComponent::UnProne()
{
	// Restore capsule to crouch or standing dimensions keeping capsule bottom at same height via swept move
	UCapsuleComponent* Capsule = GetCharacterOwner()->GetCapsuleComponent();
	const float OldHalf = Capsule->GetUnscaledCapsuleHalfHeight();
	float TargetRadius = Capsule->GetUnscaledCapsuleRadius();
	float TargetHalf = OldHalf;

	if (IsCrouching())
	{
		TargetRadius = Capsule->GetUnscaledCapsuleRadius();
		TargetHalf = GetCrouchedHalfHeight();
	}
	else
	{
		TargetRadius = DefaultCapsuleRadius;
		TargetHalf = DefaultCapsuleHalfHeight;
	}

	Capsule->SetCapsuleSize(TargetRadius, TargetHalf, true);

	const float HalfDelta = TargetHalf - OldHalf; // unscaled delta
	const float ScaledHalfDelta = HalfDelta * Capsule->GetShapeScale();
	if (!FMath::IsNearlyZero(ScaledHalfDelta) && UpdatedComponent)
	{
		FHitResult Hit;
		const FVector Offset = FVector(0.f, 0.f, ScaledHalfDelta);
		MoveUpdatedComponent(Offset, UpdatedComponent->GetComponentQuat(), true, &Hit);
	}
    // Restore mesh offset relative by removing the previously applied prone lift
    if (ACharacter* Character = GetCharacterOwner())
    {
        if (USkeletalMeshComponent* Mesh = Character->GetMesh())
        {
            if (!FMath::IsNearlyZero(ProneMeshAppliedLift))
            {
                FVector RelLoc = Mesh->GetRelativeLocation();
                RelLoc.Z -= ProneMeshAppliedLift;
                Mesh->SetRelativeLocation(RelLoc);
                ProneMeshAppliedLift = 0.0f;
            }
        }
    }
	bIsProning = false;
}

void UBTZBaseCharMovementComponent::Prone()
{
	// Prevent entering prone when a near vertical obstacle is directly in front
	// (standing/crouching case): this avoids immediate mesh clipping into the wall.
	if (!bIsProning)
	{
		if (ACharacter* Character = GetCharacterOwner())
		{
			UCapsuleComponent* CapsuleForProbe = Character->GetCapsuleComponent();
			UWorld* World = GetWorld();
			if (CapsuleForProbe && World)
			{
				const FVector Forward = Character->GetActorForwardVector().GetSafeNormal2D();
				if (!Forward.IsNearlyZero())
				{
					const float ProbeDistance = FMath::Max(0.0f, DefaultCapsuleHalfHeight * ProneForwardProbeStandingHalfHeightFactor);
					const FVector Start = CapsuleForProbe->GetComponentLocation();
					const FVector End = Start + Forward * ProbeDistance;
					const float ProbeRadius = CapsuleForProbe->GetScaledCapsuleRadius();
					const float ProbeHalf = FMath::Max(DefaultCapsuleHalfHeight, CapsuleForProbe->GetScaledCapsuleHalfHeight());

					if (ProbeRadius > KINDA_SMALL_NUMBER && ProbeHalf > KINDA_SMALL_NUMBER)
					{
						FCollisionQueryParams Params(SCENE_QUERY_STAT(ProneEnterFrontObstacleSweep), false, Character);
						const ECollisionChannel TraceChannel = CapsuleForProbe->GetCollisionObjectType();
						TArray<FHitResult> Hits;
						const bool bHitAny = World->SweepMultiByChannel(
							Hits,
							Start,
							End,
							CapsuleForProbe->GetComponentQuat(),
							TraceChannel,
							FCollisionShape::MakeCapsule(ProbeRadius, ProbeHalf),
							Params
						);

						if (bHitAny)
						{
							for (const FHitResult& H : Hits)
							{
								if (!H.bBlockingHit)
								{
									continue;
								}
								UPrimitiveComponent* OtherComp = H.GetComponent();
								if (!OtherComp || OtherComp->GetOwner() == Character)
								{
									continue;
								}
								// Ignore terrain/landscape for this guard.
								{
									const FString CompClassName = OtherComp->GetClass() ? OtherComp->GetClass()->GetName() : FString();
									const AActor* OtherOwner = OtherComp->GetOwner();
									const FString OwnerClassName = OtherOwner && OtherOwner->GetClass() ? OtherOwner->GetClass()->GetName() : FString();
									if (CompClassName.Contains(TEXT("Landscape")) || OwnerClassName.Contains(TEXT("Landscape")))
									{
										continue;
									}
								}

								const float NormalZAbs = FMath::Abs(H.ImpactNormal.Z);
								const float IntoWall = FVector::DotProduct(Forward, H.ImpactNormal);
								if (NormalZAbs <= ProneBlockVerticalSurfaceNormalZAbsMax && IntoWall < 0.0f)
								{
									return; // front obstacle: don't enter prone
								}
							}
						}
					}
				}
			}
		}
	}

	StopSprint();
	UCapsuleComponent* Capsule = GetCharacterOwner()->GetCapsuleComponent();
	const float OldHalf = Capsule->GetUnscaledCapsuleHalfHeight();
	// В prone уменьшаем только half-height, но радиус подбираем так,
	// чтобы поперечный габарит визуального меша попадал внутрь капсулы.
	// Это убирает ситуацию "mesh залезает в стену до момента столкновения капсулы"
	// без отмены prone.
	float TargetRadius = Capsule->GetUnscaledCapsuleRadius();
	if (ACharacter* Character = GetCharacterOwner())
	{
		if (USkeletalMeshComponent* Mesh = Character->GetMesh())
		{
			const FVector Ext = Mesh->Bounds.BoxExtent; // world
			const float MeshMaxXY = FMath::Max(Ext.X, Ext.Y);
			const float ShapeScale = Capsule->GetShapeScale();
			const float MeshUnscaledMaxXY = (ShapeScale > KINDA_SMALL_NUMBER) ? (MeshMaxXY / ShapeScale) : MeshMaxXY;
			TargetRadius = FMath::Max(TargetRadius, MeshUnscaledMaxXY);
		}
	}
	Capsule->SetCapsuleSize(TargetRadius, ProneCapsuleHalfHeight, true);
	const float HalfDelta = ProneCapsuleHalfHeight - OldHalf; // unscaled delta
	const float ScaledHalfDelta = HalfDelta * Capsule->GetShapeScale();
	if (!FMath::IsNearlyZero(ScaledHalfDelta))
	{
		FHitResult Hit;
		const FVector Offset = FVector(0.f, 0.f, ScaledHalfDelta);
		MoveUpdatedComponent(Offset, UpdatedComponent->GetComponentQuat(), true, &Hit);
	}
    // Raise mesh to avoid clipping into ground in prone: lift by (capsule half-height delta) + extra offset from current relative location
    if (ACharacter* Character = GetCharacterOwner())
    {
        if (USkeletalMeshComponent* Mesh = Character->GetMesh())
        {
            const float NewHalf = ProneCapsuleHalfHeight;
            const float MeshLift = (OldHalf - NewHalf) + ProneMeshExtraZOffset; // positive when shrinking
            if (!FMath::IsNearlyZero(MeshLift))
            {
                FVector RelLoc = Mesh->GetRelativeLocation();
                RelLoc.Z += MeshLift;
                Mesh->SetRelativeLocation(RelLoc);
                ProneMeshAppliedLift = MeshLift;
            }
        }
    }
	bIsProning = true;
}

void UBTZBaseCharMovementComponent::BeginPlay()
{
	Super::BeginPlay();
	BTZCharacterOwner = GetCharacterOwner();
	DefaultCapsuleRadius = GetCharacterOwner()->GetCapsuleComponent()->GetScaledCapsuleRadius();
	DefaultCapsuleHalfHeight = GetCharacterOwner()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	RefreshGroundMovementInertia();
    // no default mesh caching needed anymore
}
