#include "BackToZaraysk/Ballistics/BTZDebugBulletFlight.h"

#include "BackToZaraysk/Audio/BTZImpactAudioLibrary.h"
#include "BackToZaraysk/Ballistics/BallisticsDragModels.h"
#include "BackToZaraysk/Ballistics/BallisticsSurfaceSettings.h"
#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/GameData/Items/ArmorBase.h"
#include "BackToZaraysk/Health/BTZHealthComponent.h"
#include "BackToZaraysk/Health/BTZBodyPartBoneMapAsset.h"
#include "BackToZaraysk/Health/BTZDamageSettings.h"
#include "BackToZaraysk/Debug/BTZDebugGlobals.h"
#include "DrawDebugHelpers.h"
#include "Net/UnrealNetwork.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"

namespace
{
static ABTZBaseCharacter* ResolveCharacterFromHit(const FHitResult& Hit)
{
	if (ABTZBaseCharacter* Direct = Cast<ABTZBaseCharacter>(Hit.GetActor()))
	{
		return Direct;
	}
	if (const UPrimitiveComponent* Comp = Hit.GetComponent())
	{
		if (AActor* Owner = Comp->GetOwner())
		{
			if (ABTZBaseCharacter* FromOwner = Cast<ABTZBaseCharacter>(Owner))
			{
				return FromOwner;
			}
		}
	}
	return nullptr;
}

static bool PickNearestHit(const FHitResult& A, const bool bA, const FHitResult& B, const bool bB, FHitResult& OutHit)
{
	if (bA && bB)
	{
		OutHit = (A.Distance <= B.Distance) ? A : B;
		return true;
	}
	if (bA)
	{
		OutHit = A;
		return true;
	}
	if (bB)
	{
		OutHit = B;
		return true;
	}
	return false;
}
}

ABTZDebugBulletFlight::ABTZDebugBulletFlight()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// Movement is visual-only; we animate by local tick using replicated trajectory points.
	SetReplicateMovement(false);
}

void ABTZDebugBulletFlight::BeginPlay()
{
	Super::BeginPlay();
	bBegunPlay = true;

	TrySimulateServerIfReady();
	DrawArtifactsIfNeeded();
}

void ABTZDebugBulletFlight::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!BTZDebug::IsEnabled())
	{
		return;
	}

	if (!bTrajectoryReady || TrajectoryPointsCm.Num() <= 0)
	{
		return;
	}

	ElapsedSeconds += DeltaSeconds;
	const int32 Idx = FMath::Clamp((int32)FMath::FloorToInt(ElapsedSeconds / SimStepDtSeconds), 0, TrajectoryPointsCm.Num() - 1);
	const FVector PosCm = FVector(TrajectoryPointsCm[Idx]);

	// Red "bullet" marker that marches along trajectory.
	DrawDebugSphere(GetWorld(), PosCm, BulletRadiusCm, 10, FColor::Red, false, DebugLifeTimeSeconds, 0, 1.0f);

	if (Idx >= TrajectoryPointsCm.Num() - 1)
	{
		SetActorTickEnabled(false);
	}
}

void ABTZDebugBulletFlight::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ABTZDebugBulletFlight, StartCm);
	DOREPLIFETIME(ABTZDebugBulletFlight, DirWorldUnit);
	DOREPLIFETIME(ABTZDebugBulletFlight, SpeedMps);
	DOREPLIFETIME(ABTZDebugBulletFlight, DamageHuman);
	DOREPLIFETIME(ABTZDebugBulletFlight, BleedingChance);
	DOREPLIFETIME(ABTZDebugBulletFlight, FractureChance);
	DOREPLIFETIME(ABTZDebugBulletFlight, ContusionChance);
	DOREPLIFETIME(ABTZDebugBulletFlight, BallisticCoefficient);
	DOREPLIFETIME(ABTZDebugBulletFlight, BallisticModel);
	DOREPLIFETIME(ABTZDebugBulletFlight, BulletDiameterMm);
	DOREPLIFETIME(ABTZDebugBulletFlight, BulletLengthMm);
	DOREPLIFETIME(ABTZDebugBulletFlight, BulletWeightKg);
	DOREPLIFETIME(ABTZDebugBulletFlight, MagnusCoef);
	DOREPLIFETIME(ABTZDebugBulletFlight, TwistRateMmPerTurn);
	DOREPLIFETIME(ABTZDebugBulletFlight, RicochetChance);
	DOREPLIFETIME(ABTZDebugBulletFlight, RicochetMinAngleDeg);
	DOREPLIFETIME(ABTZDebugBulletFlight, RicochetMaxAngleDeg);
	DOREPLIFETIME(ABTZDebugBulletFlight, RicochetEnergyLoss);
	DOREPLIFETIME(ABTZDebugBulletFlight, PenetrationMmRHA);
	DOREPLIFETIME(ABTZDebugBulletFlight, PenetrationEnergyLossPerCm);
	DOREPLIFETIME(ABTZDebugBulletFlight, Atmosphere);
	DOREPLIFETIME(ABTZDebugBulletFlight, TrajectoryPointsCm);
	DOREPLIFETIME(ABTZDebugBulletFlight, ImpactPointsCm);
	DOREPLIFETIME(ABTZDebugBulletFlight, ImpactSurfaceTypes);
	DOREPLIFETIME(ABTZDebugBulletFlight, ImpactOnCharacterFlags);
	DOREPLIFETIME(ABTZDebugBulletFlight, RicochetIncidenceDegs);
	DOREPLIFETIME(ABTZDebugBulletFlight, bRicochetAccepted);
	DOREPLIFETIME(ABTZDebugBulletFlight, bTrajectoryReady);
	DOREPLIFETIME(ABTZDebugBulletFlight, TraceChannel);
}

void ABTZDebugBulletFlight::InitFromShotServer(
	const FVector& InStartCm,
	const FVector& InDirWorldUnit,
	const float InSpeedMps,
	const FShotAmmoProperties& InShot,
	const float InTwistRateMmPerTurn,
	const FBallisticsAtmosphere& InAtmosphere,
	const ECollisionChannel InTraceChannel,
	const AActor* InIgnoreActor)
{
	if (!HasAuthority())
	{
		return;
	}

	StartCm = InStartCm;
	DirWorldUnit = InDirWorldUnit.GetSafeNormal();
	SpeedMps = InSpeedMps;
	DamageHuman = FMath::Max(0.f, InShot.DamageHuman);
	BleedingChance = FMath::Clamp(InShot.BleedingChance, 0.f, 1.f);
	FractureChance = FMath::Clamp(InShot.FractureChance, 0.f, 1.f);
	ContusionChance = FMath::Clamp(InShot.ContusionChance, 0.f, 1.f);

	BallisticCoefficient = FMath::Max(0.f, InShot.BallisticCoefficient);
	BallisticModel = InShot.BallisticModel;
	BulletDiameterMm = FMath::Max(0.f, InShot.BulletDiameterMm);
	BulletLengthMm = FMath::Max(0.f, InShot.BulletLengthMm);
	BulletWeightKg = FMath::Max(0.f, InShot.WeightKg);
	MagnusCoef = FMath::Max(0.f, InShot.MagnusCoef);
	TwistRateMmPerTurn = FMath::Max(0.f, InTwistRateMmPerTurn);

	if (BTZDebug::IsEnabled())
	{
		UE_LOG(LogTemp, Warning, TEXT("BTZBulletInit: speed=%.2f start=%s dir=%s muzzle=%.2f dmg=%.2f bc=%.4f model=%d dia=%.3f len=%.3f w=%.6f magnus=%.4f pen=%.2f penLoss=%.3f twist=%.2f"),
			SpeedMps,
			*StartCm.ToCompactString(),
			*DirWorldUnit.ToCompactString(),
			InShot.MuzzleVelocity,
			InShot.DamageHuman,
			InShot.BallisticCoefficient,
			(int32)InShot.BallisticModel,
			InShot.BulletDiameterMm,
			InShot.BulletLengthMm,
			InShot.WeightKg,
			InShot.MagnusCoef,
			InShot.PenetrationMmRHA,
			InShot.PenetrationEnergyLossPerCm,
			InTwistRateMmPerTurn);
	}

	RicochetChance = FMath::Clamp(InShot.RicochetChance, 0.f, 1.f);
	RicochetMinAngleDeg = FMath::Clamp(InShot.RicochetMinAngleDeg, 0.f, 90.f);
	RicochetMaxAngleDeg = FMath::Clamp(InShot.RicochetMaxAngleDeg, 0.f, 90.f);
	RicochetEnergyLoss = FMath::Clamp(InShot.RicochetEnergyLoss, 0.f, 1.f);

	PenetrationMmRHA = FMath::Max(0.f, InShot.PenetrationMmRHA);
	PenetrationEnergyLossPerCm = FMath::Max(0.f, InShot.PenetrationEnergyLossPerCm);

	Atmosphere = InAtmosphere;

	TraceChannel = InTraceChannel;
	IgnoreActor = const_cast<AActor*>(InIgnoreActor);

	bHasShotParams = true;
	if (bBegunPlay)
	{
		TrySimulateServerIfReady();
	}
}

void ABTZDebugBulletFlight::OnRep_Trajectory()
{
	PlayNewImpactSounds();
	DrawArtifactsIfNeeded();
}

void ABTZDebugBulletFlight::TrySimulateServerIfReady()
{
	if (!HasAuthority() || !bHasShotParams || bTrajectoryReady)
	{
		return;
	}

	SimulateServer();
	DrawArtifactsIfNeeded();
}

static FVector ToCm(const FVector& InMeters)
{
	return InMeters * 100.f;
}

static FVector ToMeters(const FVector& InCm)
{
	return InCm / 100.f;
}

static EBTZBodyPart GuessBodyPartFromHit(const FHitResult& Hit)
{
	// Prefer data-driven mapping if configured.
	if (!Hit.BoneName.IsNone())
	{
		if (const UBTZDamageSettings* Settings = GetDefault<UBTZDamageSettings>())
		{
			if (!Settings->BoneMapAsset.IsNull())
			{
				if (const UBTZBodyPartBoneMapAsset* Map = Cast<UBTZBodyPartBoneMapAsset>(Settings->BoneMapAsset.LoadSynchronous()))
				{
					EBTZBodyPart Mapped = EBTZBodyPart::Thorax;
					if (Map->TryResolve(Hit.BoneName, Mapped))
					{
						return Mapped;
					}
				}
			}
		}
	}

	const FString Bone = Hit.BoneName.ToString().ToLower();
	if (Bone.Contains(TEXT("head")) || Bone.Contains(TEXT("neck")))
	{
		return EBTZBodyPart::Head;
	}
	if (Bone.Contains(TEXT("thigh")) || Bone.Contains(TEXT("calf")) || Bone.Contains(TEXT("foot")) || Bone.Contains(TEXT("leg")))
	{
		if (Bone.Contains(TEXT("_l")) || Bone.Contains(TEXT("left")) || Bone.Contains(TEXT("l_")))
		{
			return EBTZBodyPart::LeftLeg;
		}
		if (Bone.Contains(TEXT("_r")) || Bone.Contains(TEXT("right")) || Bone.Contains(TEXT("r_")))
		{
			return EBTZBodyPart::RightLeg;
		}
		return EBTZBodyPart::LeftLeg;
	}
	if (Bone.Contains(TEXT("arm")) || Bone.Contains(TEXT("hand")) || Bone.Contains(TEXT("clav")) || Bone.Contains(TEXT("upperarm")) || Bone.Contains(TEXT("lowerarm")))
	{
		if (Bone.Contains(TEXT("_l")) || Bone.Contains(TEXT("left")) || Bone.Contains(TEXT("l_")))
		{
			return EBTZBodyPart::LeftArm;
		}
		if (Bone.Contains(TEXT("_r")) || Bone.Contains(TEXT("right")) || Bone.Contains(TEXT("r_")))
		{
			return EBTZBodyPart::RightArm;
		}
		return EBTZBodyPart::LeftArm;
	}
	if (Bone.Contains(TEXT("pelvis")) || Bone.Contains(TEXT("spine_01")) || Bone.Contains(TEXT("spine_00")) || Bone.Contains(TEXT("stomach")))
	{
		return EBTZBodyPart::Stomach;
	}
	if (Bone.Contains(TEXT("spine")) || Bone.Contains(TEXT("chest")) || Bone.Contains(TEXT("thorax")))
	{
		return EBTZBodyPart::Thorax;
	}
	return EBTZBodyPart::Thorax;
}

void ABTZDebugBulletFlight::SimulateServer()
{
	TrajectoryPointsCm.Reset();
	TrajectoryPointsCm.Reserve((int32)(MaxSimTimeSeconds / SimStepDtSeconds) + 4);
	ImpactPointsCm.Reset();
	ImpactSurfaceTypes.Reset();
	ImpactOnCharacterFlags.Reset();
	RicochetIncidenceDegs.Reset();
	bRicochetAccepted.Reset();

	// Convert to meters for physics integration.
	FVector PosM = ToMeters(StartCm);
	FVector VelMps = DirWorldUnit * FMath::Max(0.f, SpeedMps);

	const float MassKg = FMath::Max(0.001f, BulletWeightKg);
	const float BulletDiameterM = FMath::Max(0.001f, BulletDiameterMm * 0.001f);
	const float RadiusM = BulletDiameterM * 0.5f;
	const float AreaM2 = PI * RadiusM * RadiusM;

	const float Rho = FMath::Max(0.f, Atmosphere.GetAirDensityKgPerM3());
	const float SpeedOfSound = FMath::Max(1.f, Atmosphere.GetSpeedOfSoundMps());
	// Variant: Atmosphere currently stores only wind speed magnitude; use +X as world wind direction for now.
	const FVector WindMps(Atmosphere.WindSpeedMps, 0.f, 0.f);

	// First point.
	TrajectoryPointsCm.Add(FVector_NetQuantize10(StartCm));

	UWorld* World = GetWorld();
	if (!World)
	{
		bTrajectoryReady = 1;
		return;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(BTZDebugBulletFlight), true);
	if (IgnoreActor)
	{
		Params.AddIgnoredActor(IgnoreActor);
	}

	float Time = 0.f;
	int32 RicochetCount = 0;
	const int32 MaxRicochets = 4;

	// Deterministic-ish seed per shot instance.
	FRandomStream RandStream(GetUniqueID() ^ (uint32)StartCm.X ^ (uint32)StartCm.Y ^ (uint32)StartCm.Z);

	for (int32 Step = 0; Step < 20000; ++Step)
	{
		Time += SimStepDtSeconds;
		if (Time > MaxSimTimeSeconds)
		{
			break;
		}

		const float Speed = VelMps.Size();
		if (Speed <= 1e-3f)
		{
			break;
		}

		// Relative air velocity (wind).
		const FVector Vrel = VelMps - WindMps;
		const float SpeedRel = Vrel.Size();
		if (SpeedRel <= 1e-6f)
		{
			// If relative air speed is ~0, drag and Magnus are ~0.
		}

		const float CdModel = Ballistics::ComputeCd(BallisticModel, SpeedRel, SpeedOfSound);

		// "BC" is treated as inverse-drag scaling for this lightweight approximation.
		// Higher BC => less deceleration from drag.
		// We clamp BC to avoid pathological values exploding drag and instantly zeroing speed.
		const float BcSafe = FMath::Max(0.05f, BallisticCoefficient);
		const float BcScale = 1.f / BcSafe;

		const float DragAccelMag = 0.5f * Rho * CdModel * BcScale * (AreaM2 / MassKg) * SpeedRel * SpeedRel;
		const FVector DragAccel = (SpeedRel > 1e-6f) ? (-(Vrel / SpeedRel) * DragAccelMag) : FVector::ZeroVector;

		// Magnus force (simplified):
		// - spin axis is fixed to initial barrel direction (DirWorldUnit)
		// - spin rate omega depends on twist rate and current speed
		// - acceleration direction is proportional to (SpinAxis x Vrel)
		FVector MagnusAccel = FVector::ZeroVector;
		if (MagnusCoef > 0.f && TwistRateMmPerTurn > 0.f && SpeedRel > 1e-3f)
		{
			const float TwistMPerTurn = FMath::Max(1e-4f, TwistRateMmPerTurn * 0.001f);
			const float OmegaRadPerSec = (SpeedRel / TwistMPerTurn) * (2.f * PI);

			// Optional scaling by bullet slenderness (L/D).
			const float Ld = (BulletLengthMm > 0.f && BulletDiameterMm > 0.f) ? (BulletLengthMm / BulletDiameterMm) : 1.f;
			const float Slender = FMath::Clamp(Ld, 0.5f, 8.f);

			const FVector SpinAxis = DirWorldUnit.GetSafeNormal();
			const FVector Lift = FVector::CrossProduct(SpinAxis, Vrel); // magnitude ~ |Vrel|

			// MagnusCoef is treated as tuning factor to convert omega*V into acceleration.
			MagnusAccel = Lift * (MagnusCoef * OmegaRadPerSec * Slender / FMath::Max(1.f, 1000.f));
		}

		const FVector GravAccel(0.f, 0.f, -GravityMps2);

		const FVector Accel = DragAccel + GravAccel + MagnusAccel;

		const FVector PrevPosM = PosM;

		// Semi-implicit Euler: update velocity then position.
		VelMps += Accel * SimStepDtSeconds;
		PosM += VelMps * SimStepDtSeconds;

		const FVector PrevCm = ToCm(PrevPosM);
		const FVector NextCm = ToCm(PosM);

		// Collision along the segment.
		// We trace world geometry on TraceChannel (Visibility by default), but characters often don't block Visibility.
		// So we also trace Pawns and pick the nearest hit.
		FHitResult HitWorld;
		FHitResult HitPawn;
		FHitResult HitPhysics;
		const bool bHitWorld = World->LineTraceSingleByChannel(HitWorld, PrevCm, NextCm, TraceChannel, Params);
		const bool bHitPawn = World->LineTraceSingleByChannel(HitPawn, PrevCm, NextCm, ECC_Pawn, Params);
		const bool bHitPhysics = World->LineTraceSingleByChannel(HitPhysics, PrevCm, NextCm, ECC_PhysicsBody, Params);

		FHitResult Hit;
		bool bHit = false;
		if (bHitPawn && bHitPhysics)
		{
			bHit = PickNearestHit(HitPawn, true, HitPhysics, true, Hit);
		}
		else if (bHitPawn)
		{
			Hit = HitPawn;
			bHit = true;
		}
		else if (bHitPhysics)
		{
			Hit = HitPhysics;
			bHit = true;
		}
		if (bHit && bHitWorld && HitWorld.Distance < Hit.Distance)
		{
			Hit = HitWorld;
		}
		else if (!bHit && bHitWorld)
		{
			Hit = HitWorld;
			bHit = true;
		}

		if (bHit)
		{
			const FVector HitCm = Hit.ImpactPoint;
			TrajectoryPointsCm.Add(FVector_NetQuantize10(HitCm));
			ImpactPointsCm.Add(FVector_NetQuantize10(HitCm));

			const EPhysicalSurface Surface = UPhysicalMaterial::DetermineSurfaceType(Hit.PhysMaterial.Get());
			ImpactSurfaceTypes.Add(static_cast<uint8>(Surface));
			ImpactOnCharacterFlags.Add(ResolveCharacterFromHit(Hit) ? 1 : 0);

			// --- Damage event (first iteration) ---
			if (ABTZBaseCharacter* Char = ResolveCharacterFromHit(Hit))
			{
				// Armor is a stub for now.
				if (Cast<AArmorBase>(Hit.GetActor()))
				{
					// TODO: armor durability / blunt damage later.
				}
				else if (Char->HealthComponent && DamageHuman > 0.f)
				{
					FBTZDamageSpec Spec;
					Spec.DamageHuman = DamageHuman;
					Spec.BleedingChance = BleedingChance;
					Spec.FractureChance = FractureChance;
					Spec.PainChance = ContusionChance;
					const EBTZBodyPart Part = GuessBodyPartFromHit(Hit);
					Char->HealthComponent->AuthorityApplyDamage(Part, Spec, this);
				}
			}

			// Stop ricochet loop if velocity is tiny.
			if (RicochetCount >= MaxRicochets)
			{
				break;
			}

			// Decide ricochet: probability + impact angle window.
			const FVector VelDir = VelMps.GetSafeNormal();
			const FVector Normal = Hit.ImpactNormal.GetSafeNormal();

			// Angle relative to surface normal.
			// Hit.ImpactNormal can be oriented either side -> use abs() to make angle stable in [0..90].
			const float CosTheta = FVector::DotProduct(-VelDir, Normal);
			const float IncidenceRad = FMath::Acos(FMath::Clamp(FMath::Abs(CosTheta), 0.f, 1.f));
			const float IncidenceDeg = FMath::RadiansToDegrees(IncidenceRad);

			// Project settings (RicochetMinAngleDeg/MaxAngleDeg) are intended as "grazing" angle
			// relative to the surface plane, not the normal.
			// grazing = 90 - incidence
			const float GrazingDeg = 90.f - IncidenceDeg;

			// Surface-dependent modifiers (PhysicalMaterial -> SurfaceType -> settings).
			const UBallisticsSurfaceSettings* SurfSettings = GetDefault<UBallisticsSurfaceSettings>();
			const FBallisticsSurfaceRicochetParams& SurfRic = SurfSettings ? SurfSettings->GetRicochetParams(Surface) : FBallisticsSurfaceRicochetParams();
			const FBallisticsSurfacePenetrationParams& SurfPen = SurfSettings ? SurfSettings->GetPenetrationParams(Surface) : FBallisticsSurfacePenetrationParams();
			const FBallisticsSurfaceImpulseParams& SurfImp = SurfSettings ? SurfSettings->GetImpulseParams(Surface) : FBallisticsSurfaceImpulseParams();

			const float MinAngle = SurfRic.bOverrideAngleWindow ? SurfRic.MinGrazingAngleDeg : RicochetMinAngleDeg;
			const float MaxAngle = SurfRic.bOverrideAngleWindow ? SurfRic.MaxGrazingAngleDeg : RicochetMaxAngleDeg;
			const bool bAngleOk =
				(GrazingDeg >= FMath::Min(MinAngle, MaxAngle)) &&
				(GrazingDeg <= FMath::Max(MinAngle, MaxAngle));

			const bool bSpeedOk = (Speed >= FMath::Max(0.f, SurfRic.MinSpeedMps));

			const float Roll = RandStream.FRand(); // 0..1
			const float FinalChance = FMath::Clamp(RicochetChance * FMath::Max(0.f, SurfRic.ChanceMultiplier), 0.f, 1.f);
			const bool bTryRicochet = bSpeedOk && bAngleOk && (Roll <= FinalChance) && (FinalChance > 0.f);

			// Store grazing angle for debug display (matches bAngleOk window).
			RicochetIncidenceDegs.Add(GrazingDeg);
			bRicochetAccepted.Add(bTryRicochet ? 1u : 0u);

			// Apply impulse to physics objects on any hit (ricochet/penetration/stop).
			if (SurfImp.bApplyImpulse)
			{
				if (UPrimitiveComponent* Prim = Hit.GetComponent())
				{
					if (Prim->IsSimulatingPhysics())
					{
						const FVector MomentumKgMps = VelDir * (MassKg * Speed); // kg*m/s
						const float Transfer = FMath::Clamp(SurfImp.MomentumTransfer, 0.f, 1.f);
						const float Scale = FMath::Max(0.f, SurfImp.ImpulseScale);

						// UE impulse units are kg*cm/s (because distance is cm).
						const FVector ImpulseKgCmps = MomentumKgMps * 100.f * Transfer * Scale;
						Prim->AddImpulseAtLocation(ImpulseKgCmps, Hit.ImpactPoint, Hit.BoneName);
					}
				}
			}

			if (!bTryRicochet)
			{
				// --- Penetration (variant A) ---
				bool bPenetrated = false;
				if (SurfPen.bCanPenetrate)
				{
					// Effective path length in material (cm) using incidence to normal.
					const float CosInc = FMath::Clamp(FMath::Abs(CosTheta), 1e-3f, 1.f);
					const float PathCm = FMath::Max(0.f, SurfPen.ThicknessCm) / CosInc;

					// Capability vs requirement in mm RHA.
					const float CapabilityMmRha = FMath::Max(0.f, PenetrationMmRHA);
					const float RequiredMmRha = FMath::Max(0.f, SurfPen.ResistanceMmRhaPerCm) * PathCm;

					const bool bCanByRha = (CapabilityMmRha <= 0.f) ? false : (CapabilityMmRha >= RequiredMmRha);

					if (bCanByRha && PathCm > 0.f)
					{
						// Energy loss: interpret ammo PenetrationEnergyLossPerCm as fraction of current energy lost per cm.
						const float LossPerCm = FMath::Clamp(
							FMath::Max(0.f, PenetrationEnergyLossPerCm) * FMath::Max(0.f, SurfPen.EnergyLossMultiplier),
							0.f,
							0.95f);
						const float EnergyMul = FMath::Pow(1.f - LossPerCm, PathCm);

						const float EnergyJ = 0.5f * MassKg * Speed * Speed;
						const float EnergyAfterJ = FMath::Max(0.f, EnergyJ * EnergyMul);
						const float SpeedAfter = FMath::Sqrt(2.f * EnergyAfterJ / MassKg);

						if (SpeedAfter >= FMath::Max(0.f, SurfPen.MinExitSpeedMps))
						{
							// Apply deflection after penetration.
							const float DefDeg = FMath::Clamp(SurfPen.DeflectionConeHalfAngleDeg, 0.f, 45.f);
							FVector NewDir = VelDir;
							if (DefDeg > 0.f)
							{
								NewDir = RandStream.VRandCone(NewDir, FMath::DegreesToRadians(DefDeg)).GetSafeNormal();
							}

							VelMps = NewDir * SpeedAfter;
							PosM = ToMeters(HitCm);
							// Advance a bit to avoid re-hitting the same surface.
							PosM += NewDir * 0.02f; // 2cm in meters space
							bPenetrated = true;
						}
					}
				}

				if (!bPenetrated)
				{
					break; // bullet stops at first non-ricochet, non-penetration impact
				}

				// Continue after penetration.
				if (TrajectoryPointsCm.Num() >= 512)
				{
					break;
				}
				continue;
			}

			// Reflect direction and apply energy loss.
			FVector ReflectedDir = VelDir.MirrorByVector(Normal).GetSafeNormal();

			const float Loss = FMath::Clamp(RicochetEnergyLoss * FMath::Max(0.f, SurfRic.EnergyLossMultiplier), 0.f, 0.95f);
			const float SpeedAfter = Speed * (1.f - Loss);

			// Roughness: randomize reflected direction in a cone.
			const float RoughDeg = FMath::Clamp(SurfRic.RoughnessConeHalfAngleDeg, 0.f, 45.f);
			if (RoughDeg > 0.f)
			{
				ReflectedDir = RandStream.VRandCone(ReflectedDir, FMath::DegreesToRadians(RoughDeg)).GetSafeNormal();
			}

			VelMps = ReflectedDir * FMath::Max(0.f, SpeedAfter);
			PosM = ToMeters(HitCm);

			// Advance a bit to avoid immediately re-hitting the same surface.
			PosM += ReflectedDir * 0.01f; // 1cm in meters space
			++RicochetCount;

			// Safety cap: keep replication small-ish.
			if (TrajectoryPointsCm.Num() >= 512)
			{
				break;
			}
			continue; // next simulation step from the reflected position
		}

		TrajectoryPointsCm.Add(FVector_NetQuantize10(NextCm));

		// Safety cap to keep replication small-ish.
		if (TrajectoryPointsCm.Num() >= 256)
		{
			break;
		}
	}

	bTrajectoryReady = 1;
	PlayNewImpactSounds();

	// Ensure actor starts at the muzzle.
	SetActorLocation(StartCm, false, nullptr, ETeleportType::TeleportPhysics);
}

void ABTZDebugBulletFlight::PlayNewImpactSounds()
{
	const int32 ImpactCount = ImpactPointsCm.Num();
	for (int32 Index = LastPlayedImpactSoundCount; Index < ImpactCount; ++Index)
	{
		const FVector Location = FVector(ImpactPointsCm[Index]);
		if (Location.IsNearlyZero(0.01f))
		{
			continue;
		}

		const EPhysicalSurface Surface = ImpactSurfaceTypes.IsValidIndex(Index)
			? static_cast<EPhysicalSurface>(ImpactSurfaceTypes[Index])
			: SurfaceType_Default;
		const bool bHitCharacter = ImpactOnCharacterFlags.IsValidIndex(Index) && ImpactOnCharacterFlags[Index] != 0;
		UBTZImpactAudioLibrary::PlayBulletImpact(this, Location, Surface, bHitCharacter);
	}

	LastPlayedImpactSoundCount = ImpactCount;
}

void ABTZDebugBulletFlight::DrawArtifactsIfNeeded()
{
	if (TrajectoryPointsCm.Num() <= 1)
	{
		return;
	}

	if (!bTraceDrawn)
	{
		DrawTraceLine();
		bTraceDrawn = true;
	}

	if (!bImpactDrawn && ImpactPointsCm.Num() > 0)
	{
		DrawImpactSpheres();
		bImpactDrawn = true;
	}
}

void ABTZDebugBulletFlight::DrawTraceLine()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (TrajectoryPointsCm.Num() < 2)
	{
		return;
	}

	// Thin polyline: skip some points to reduce debug spam.
	const int32 Step = 2;
	for (int32 i = 0; i + Step < TrajectoryPointsCm.Num(); i += Step)
	{
		const FVector A = FVector(TrajectoryPointsCm[i]);
		const FVector B = FVector(TrajectoryPointsCm[FMath::Min(i + Step, TrajectoryPointsCm.Num() - 1)]);
		DrawDebugLine(World, A, B, FColor(80, 180, 255), false, MaxSimTimeSeconds, 0, TraceLineThickness);
	}
}

void ABTZDebugBulletFlight::DrawImpactSpheres()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (int32 i = 0; i < ImpactPointsCm.Num(); ++i)
	{
		const FVector P = FVector(ImpactPointsCm[i]);
		if (P.IsNearlyZero(0.01f))
		{
			continue;
		}

		const float AngleDeg = (i < RicochetIncidenceDegs.Num()) ? RicochetIncidenceDegs[i] : -1.f;
		const uint8 bAcc = (i < bRicochetAccepted.Num()) ? bRicochetAccepted[i] : 0u;
		const bool bRic = (bAcc != 0);

		DrawDebugSphere(
			World,
			P,
			ImpactSphereRadiusCm,
			14,
			bRic ? FColor::Green : FColor::Red,
			false,
			MaxSimTimeSeconds,
			0,
			1.0f);

		DrawDebugString(
			World,
			P + FVector(0.f, 0.f, 8.f),
			FString::Printf(TEXT("graz=%.1f acc=%d"), AngleDeg, (int32)bAcc),
			nullptr,
			bRic ? FColor::Green : FColor::Orange,
			MaxSimTimeSeconds,
			true);
	}
}

