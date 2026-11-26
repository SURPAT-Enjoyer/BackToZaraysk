#include "BTZBotCombatComponent.h"

#include "BTZAIController.h"
#include "BTZBotCharacter.h"
#include "BTZBotCombatVisibility.h"

#include "BackToZaraysk/Ballistics/BTZDebugBulletFlight.h"
#include "BackToZaraysk/Ballistics/BallisticsAtmosphere.h"
#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Characters/PlayerCharacter.h"
#include "BackToZaraysk/Components/EquipmentComponent.h"
#include "BackToZaraysk/Faction/BTZFactionLibrary.h"
#include "BackToZaraysk/Inventory/BTZInventoryAuthorityService.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/GameData/Items/FirearmBase.h"
#include "BackToZaraysk/GameData/Items/AmmoBase.h"
#include "BackToZaraysk/GameData/Items/WpnModBase.h"

#include "Perception/AISense_Sight.h"
#include "Perception/AIPerceptionComponent.h"
#include "NavigationSystem.h"

UBTZBotCombatComponent::UBTZBotCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UBTZBotCombatComponent::BeginPlay()
{
	Super::BeginPlay();
	CombatTickAccum = 0.f;
	FireRateRngSalt = FMath::Rand();
	BotShotSpreadSalt = FMath::Rand();
	NextAllowedShotTimeSeconds = 0.f;
	FireBurstShotsRemaining = 0;
	AimDriftPitchDeg = 0.f;
	AimDriftYawDeg = 0.f;
}

void UBTZBotCombatComponent::ApplyBehaviorCombatTuning(const FBTZBotBehaviorCombatTuning& Tuning)
{
	if (!bBehaviorCombatBaseCached)
	{
		BaseDesiredRetreatDistanceCm = DesiredRetreatDistanceCm;
		BaseBotAccuracyMoaMultiplier = BotAccuracyMoaMultiplier;
		BaseBotExtraAccuracyMoa = BotExtraAccuracyMoa;
		BaseBotMinAccuracyMoa = BotMinAccuracyMoa;
		BaseFireIntervalScaleMin = FireIntervalScaleMin;
		BaseFireIntervalScaleMax = FireIntervalScaleMax;
		BaseFireBurstShotsMin = FireBurstShotsMin;
		BaseFireBurstShotsMax = FireBurstShotsMax;
		BaseFireBurstPauseChance = FireBurstPauseChance;
		bBehaviorCombatBaseCached = true;
	}

	DesiredRetreatDistanceCm = FMath::Max(250.f, BaseDesiredRetreatDistanceCm * Tuning.RetreatDistanceMul);
	BotAccuracyMoaMultiplier = FMath::Max(0.1f, BaseBotAccuracyMoaMultiplier * Tuning.BotAccuracyMoaMultiplierMul);
	BotExtraAccuracyMoa = FMath::Max(0.f, BaseBotExtraAccuracyMoa + Tuning.BotExtraAccuracyMoaAdd);
	BotMinAccuracyMoa = FMath::Max(0.f, BaseBotMinAccuracyMoa * Tuning.BotMinAccuracyMoaMul);
	FireIntervalScaleMin = FMath::Max(0.25f, BaseFireIntervalScaleMin * Tuning.FireIntervalScaleMinMul);
	FireIntervalScaleMax = FMath::Max(FireIntervalScaleMin, BaseFireIntervalScaleMax * Tuning.FireIntervalScaleMaxMul);
	FireBurstShotsMin = FMath::Max(1, BaseFireBurstShotsMin + Tuning.FireBurstShotsMinOffset);
	FireBurstShotsMax = FMath::Max(FireBurstShotsMin, BaseFireBurstShotsMax + Tuning.FireBurstShotsMaxOffset);
	FireBurstPauseChance = FMath::Clamp(BaseFireBurstPauseChance * Tuning.FireBurstPauseChanceMul, 0.f, 1.f);
}

bool UBTZBotCombatComponent::IsAnyMagazineLoadCycleActive(APlayerCharacter* Char) const
{
	if (!Char || !Char->InventoryComponent)
	{
		return false;
	}
	UInventoryComponent* Inv = Char->InventoryComponent;
	auto MagLoading = [](const UWpnModMagBaseItemData* Mag) -> bool
	{
		return Mag && Mag->bCycleActive && Mag->bCycleLoading;
	};
	EEquipmentSlotType Slot = EEquipmentSlotType::None;
	if (UFirearmBaseItemData* Firearm = GetActiveFirearm(const_cast<APlayerCharacter*>(Char), Slot))
	{
		if (MagLoading(FindInstalledMagazine(Firearm)))
		{
			return true;
		}
	}
	auto ScanArr = [&](const auto& Arr) -> bool
	{
		for (UInventoryItemData* It : Arr)
		{
			if (MagLoading(Cast<UWpnModMagBaseItemData>(It)))
			{
				return true;
			}
		}
		return false;
	};
	if (ScanArr(Inv->BeltStorageItems)) return true;
	if (ScanArr(Inv->Pocket1Items)) return true;
	if (ScanArr(Inv->Pocket2Items)) return true;
	if (ScanArr(Inv->Pocket3Items)) return true;
	if (ScanArr(Inv->Pocket4Items)) return true;
	for (const TPair<TObjectPtr<UInventoryItemData>, int32>& Pair : Inv->ItemPositions)
	{
		if (MagLoading(Cast<UWpnModMagBaseItemData>(Pair.Key.Get())))
		{
			return true;
		}
	}
	return false;
}

bool UBTZBotCombatComponent::CanTakeNextShotNow() const
{
	const UWorld* W = GetWorld();
	if (!W)
	{
		return false;
	}
	return W->GetTimeSeconds() >= NextAllowedShotTimeSeconds;
}

float UBTZBotCombatComponent::ComputeNextShotIntervalSeconds(const UFirearmBaseItemData* Firearm) const
{
	float BaseInterval = 0.12f;
	if (Firearm)
	{
		float FinalRate = (Firearm->FinalStats.Rapidity > 0.f) ? Firearm->FinalStats.Rapidity : Firearm->Rapidity;
		const float EffectiveRPM = (FinalRate > 0.f && FinalRate <= 60.f) ? (FinalRate * 60.f) : FinalRate;
		if (EffectiveRPM > 0.f)
		{
			BaseInterval = 60.f / FMath::Max(1.f, EffectiveRPM);
		}
	}
	const uint32 Seed = FireRateRngSalt
		^ (Firearm ? static_cast<uint32>(Firearm->GetUniqueID()) : 0u)
		^ static_cast<uint32>(GetWorld() ? GetWorld()->GetTimeSeconds() * 1000.f : 0.f);
	FRandomStream Rng(Seed);
	const float ScaleMin = FMath::Max(1.f, FireIntervalScaleMin);
	const float ScaleMax = FMath::Max(ScaleMin, FireIntervalScaleMax);
	const float Scale = Rng.FRandRange(ScaleMin, ScaleMax);
	return FMath::Max(0.04f, BaseInterval * Scale);
}

bool UBTZBotCombatComponent::IsServer() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->HasAuthority();
}

void UBTZBotCombatComponent::TickAimDriftDecay(const float DeltaSeconds)
{
	if (!IsServer() || DeltaSeconds <= 0.f)
	{
		return;
	}
	const float Speed = FMath::Max(0.1f, AimDriftRecoverySpeed);
	AimDriftPitchDeg = FMath::FInterpTo(AimDriftPitchDeg, 0.f, DeltaSeconds, Speed);
	AimDriftYawDeg = FMath::FInterpTo(AimDriftYawDeg, 0.f, DeltaSeconds, Speed);
}

float UBTZBotCombatComponent::ComputeBotFinalMoa(const UFirearmBaseItemData* Firearm) const
{
	if (!Firearm)
	{
		return FMath::Max(0.f, BotMinAccuracyMoa);
	}
	float FinalMoa = (Firearm->FinalStats.AccuracyMoa > 0.f) ? Firearm->FinalStats.AccuracyMoa : Firearm->AccuracyMoa;
	const float CondNorm = FMath::Clamp((float)Firearm->ConditionPercent, 0.f, 100.f) / 100.f;
	const float Wear = 1.f - CondNorm;
	FinalMoa *= (1.f + Wear * 2.0f);
	FinalMoa *= FMath::Max(0.1f, BotAccuracyMoaMultiplier);
	FinalMoa += FMath::Max(0.f, BotExtraAccuracyMoa);
	return FMath::Max(FMath::Max(0.f, BotMinAccuracyMoa), FinalMoa);
}

bool UBTZBotCombatComponent::ComputeBarrelShotOriginAndDirection(
	USceneComponent* WeaponVisual,
	FVector& OutStartCm,
	FVector& OutBarrelDir)
{
	if (!WeaponVisual)
	{
		return false;
	}
	FVector Loc = WeaponVisual->GetComponentLocation();
	FVector Fwd = WeaponVisual->GetForwardVector().GetSafeNormal();
	bool bHasShotSocket = false;
	FTransform ShotSockXf = FTransform::Identity;
	if (USkeletalMeshComponent* Sk = Cast<USkeletalMeshComponent>(WeaponVisual))
	{
		const FName Candidates[] = {
			FName(TEXT("barrel")), FName(TEXT("Barrel")),
			FName(TEXT("muzzleDevice")), FName(TEXT("MuzzleDevice")),
			FName(TEXT("Muzzle")), FName(TEXT("muzzle")),
			FName(TEXT("MuzzleSocket")), FName(TEXT("muzzle_socket"))
		};
		for (FName SName : Candidates)
		{
			if (Sk->DoesSocketExist(SName))
			{
				ShotSockXf = Sk->GetSocketTransform(SName, RTS_World);
				Loc = ShotSockXf.GetLocation();
				bHasShotSocket = true;
				break;
			}
		}
	}
	OutStartCm = bHasShotSocket ? ShotSockXf.GetLocation() : (Loc + Fwd * 3.f);
	OutBarrelDir = bHasShotSocket
		? (-ShotSockXf.GetUnitAxis(EAxis::Y)).GetSafeNormal()
		: Fwd;
	return !OutBarrelDir.IsNearlyZero();
}

FVector UBTZBotCombatComponent::ApplyBotAimDriftToDirection(const FVector& BarrelDir) const
{
	if (BarrelDir.IsNearlyZero())
	{
		return BarrelDir;
	}
	if (FMath::IsNearlyZero(AimDriftPitchDeg) && FMath::IsNearlyZero(AimDriftYawDeg))
	{
		return BarrelDir.GetSafeNormal();
	}
	FRotator AimRot = BarrelDir.Rotation();
	AimRot.Pitch = FMath::Clamp(AimRot.Pitch + AimDriftPitchDeg, -89.f, 89.f);
	AimRot.Yaw += AimDriftYawDeg;
	return AimRot.Vector().GetSafeNormal();
}

FVector UBTZBotCombatComponent::ApplyBotSpreadToDirection(
	const FVector& Dir,
	const UFirearmBaseItemData* Firearm) const
{
	FVector ShotDir = Dir.GetSafeNormal();
	if (ShotDir.IsNearlyZero())
	{
		return ShotDir;
	}
	const float FinalMoa = ComputeBotFinalMoa(Firearm);
	if (FinalMoa <= 0.f)
	{
		return ShotDir;
	}
	const float ConeHalfAngleRad = FMath::Clamp((FinalMoa * PI / 10800.f) * 0.5f, 0.f, FMath::DegreesToRadians(15.f));
	static uint32 ShotCounter = 0;
	++ShotCounter;
	FRandomStream SpreadRand(
		BotShotSpreadSalt
		^ static_cast<uint32>(GetUniqueID())
		^ (Firearm ? static_cast<uint32>(Firearm->GetUniqueID()) : 0u)
		^ ShotCounter);
	return SpreadRand.VRandCone(ShotDir, ConeHalfAngleRad).GetSafeNormal();
}

void UBTZBotCombatComponent::ApplyBotShotRecoil(
	APlayerCharacter* Char,
	const EEquipmentSlotType Slot,
	const UFirearmBaseItemData* Firearm)
{
	if (!Char || !Firearm || !IsServer())
	{
		return;
	}
	const float V = (Firearm->FinalStats.VerticalRecoil > 0.f) ? Firearm->FinalStats.VerticalRecoil : Firearm->VerticalRecoil;
	const float H = (Firearm->FinalStats.HorizontalRecoil > 0.f) ? Firearm->FinalStats.HorizontalRecoil : Firearm->HorizontalRecoil;
	static uint32 RecoilCounter = 0;
	++RecoilCounter;
	FRandomStream RecoilRand(
		FireRateRngSalt ^ static_cast<uint32>(Firearm->GetUniqueID()) ^ RecoilCounter);
	const float HorzSign = RecoilRand.FRand() < 0.5f ? -1.f : 1.f;

	AimDriftPitchDeg = FMath::Clamp(
		AimDriftPitchDeg - V * BotRecoilDriftPitchScale,
		-BotMaxAimDriftPitchDeg,
		BotMaxAimDriftPitchDeg);
	AimDriftYawDeg = FMath::Clamp(
		AimDriftYawDeg + H * HorzSign * BotRecoilDriftYawScale,
		-BotMaxAimDriftYawDeg,
		BotMaxAimDriftYawDeg);

	const float VisualScale = FMath::Max(0.f, BotRecoilVisualScale);
	Char->AuthorityApplyBotWeaponRecoil(Slot, V * VisualScale, H * VisualScale);
}

APlayerCharacter* UBTZBotCombatComponent::GetBotChar() const
{
	return Cast<APlayerCharacter>(GetOwner());
}

UInventoryComponent* UBTZBotCombatComponent::GetInv() const
{
	if (APlayerCharacter* C = GetBotChar())
	{
		return C->InventoryComponent;
	}
	return nullptr;
}

UFirearmBaseItemData* UBTZBotCombatComponent::GetActiveFirearm(APlayerCharacter* Char, EEquipmentSlotType& OutSlot)
{
	OutSlot = EEquipmentSlotType::None;
	if (!Char || !Char->InventoryComponent)
	{
		return nullptr;
	}
	UInventoryComponent* Inv = Char->InventoryComponent;
	if (UFirearmBaseItemData* F = Cast<UFirearmBaseItemData>(Inv->GetEquippedItem(PrimaryWeapon)))
	{
		OutSlot = PrimaryWeapon;
		return F;
	}
	if (UFirearmBaseItemData* F = Cast<UFirearmBaseItemData>(Inv->GetEquippedItem(Holster)))
	{
		OutSlot = Holster;
		return F;
	}
	if (UFirearmBaseItemData* F = Cast<UFirearmBaseItemData>(Inv->GetEquippedItem(WeaponBack)))
	{
		OutSlot = WeaponBack;
		return F;
	}
	return nullptr;
}

UWpnModMagBaseItemData* UBTZBotCombatComponent::FindInstalledMagazine(UFirearmBaseItemData* Firearm)
{
	if (!Firearm)
	{
		return nullptr;
	}
	for (const FInstalledWeaponMod& Iw : Firearm->InstalledWeaponMods)
	{
		if (UWpnModMagBaseItemData* Mag = Cast<UWpnModMagBaseItemData>(Iw.ModItemData))
		{
			return Mag;
		}
	}
	return nullptr;
}

static void ApplyAmmoSnapshotFromMagazineToFirearm(UFirearmBaseItemData* Firearm, const UWpnModMagBaseItemData* Mag)
{
	if (!Firearm || !Mag)
	{
		return;
	}
	if (Mag->LoadedAmmoItemDataClassPath.IsValid())
	{
		Firearm->LoadedAmmoItemDataClassPath = Mag->LoadedAmmoItemDataClassPath;
	}
	Firearm->LoadedAmmo_AddRecoil = Mag->LoadedAmmo_AddRecoil;
	Firearm->LoadedAmmo_AddAccuracy = Mag->LoadedAmmo_AddAccuracy;
	Firearm->LoadedAmmo_AddRapidity = Mag->LoadedAmmo_AddRapidity;
	Firearm->LoadedAmmo_MuzzleVelocity = Mag->LoadedAmmo_MuzzleVelocity;
	Firearm->LoadedAmmo_AddHeat = Mag->LoadedAmmo_AddHeat;
	Firearm->LoadedAmmo_WearoutFactor = Mag->LoadedAmmo_WearoutFactor;
	Firearm->LoadedAmmo_WearoutChance = Mag->LoadedAmmo_WearoutChance;
	Firearm->LoadedAmmo_JamChance = Mag->LoadedAmmo_JamChance;
	Firearm->LoadedAmmo_RicochetChance = Mag->LoadedAmmo_RicochetChance;
	Firearm->LoadedAmmo_RicochetMinAngleDeg = Mag->LoadedAmmo_RicochetMinAngleDeg;
	Firearm->LoadedAmmo_RicochetMaxAngleDeg = Mag->LoadedAmmo_RicochetMaxAngleDeg;
	Firearm->LoadedAmmo_RicochetEnergyLoss = Mag->LoadedAmmo_RicochetEnergyLoss;
	Firearm->LoadedAmmo_DamageHuman = Mag->LoadedAmmo_DamageHuman;
	Firearm->LoadedAmmo_WeightKg = Mag->LoadedAmmo_WeightKg;
	Firearm->LoadedAmmo_BulletDiameterMm = Mag->LoadedAmmo_BulletDiameterMm;
	Firearm->LoadedAmmo_BulletLengthMm = Mag->LoadedAmmo_BulletLengthMm;
	Firearm->LoadedAmmo_MagnusCoef = Mag->LoadedAmmo_MagnusCoef;
	Firearm->LoadedAmmo_BallisticModel = Mag->LoadedAmmo_BallisticModel;
	Firearm->LoadedAmmo_BallisticCoefficient = Mag->LoadedAmmo_BallisticCoefficient;
	Firearm->LoadedAmmo_PenetrationMmRHA = Mag->LoadedAmmo_PenetrationMmRHA;
	Firearm->LoadedAmmo_PenetrationEnergyLossPerCm = Mag->LoadedAmmo_PenetrationEnergyLossPerCm;
}

void UBTZBotCombatComponent::TickComponent(
	const float DeltaTime,
	const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!IsServer())
	{
		return;
	}

	if (const ABTZBaseCharacter* OwnerChar = Cast<ABTZBaseCharacter>(GetOwner()))
	{
		if (OwnerChar->IsDead())
		{
			return;
		}
	}

	TickAimDriftDecay(DeltaTime);

	CombatTickAccum += DeltaTime;
	if (CombatTickAccum < CombatTickInterval)
	{
		return;
	}
	const float Slice = CombatTickAccum;
	CombatTickAccum = 0.f;

	TickCombat(Slice);
}

void UBTZBotCombatComponent::TickCombat(const float DeltaSeconds)
{
	APlayerCharacter* Char = GetBotChar();
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}

	ABTZAIController* AIC = Cast<ABTZAIController>(Char->GetController());
	if (!AIC)
	{
		return;
	}

	if (AIC->IsInLootState())
	{
		return;
	}

	// Combat only when the AI controller exists; exact state gating is handled by job/mind layers.

	EnsureWeaponInHandsLikePlayer(Char);

	// Opportunistic magazine maintenance is a downtime action; do not top-off mags while actively fighting.
	MagazineMaintainAccum += DeltaSeconds;
	const bool bInCombat = AIC->IsCombatEngagedOrSearching();
	if (!bInCombat)
	{
		if (!bReloadInProgress && MagazineMaintainInterval > 0.f && MagazineMaintainAccum >= MagazineMaintainInterval)
		{
			MagazineMaintainAccum = 0.f;
			UBTZInventoryAuthorityService::AuthorityOptimizeBotInventory(this, Char);
			TryTopUpAnyMagazine(Char);
			EEquipmentSlotType DowntimeSlot = EEquipmentSlotType::None;
			if (UFirearmBaseItemData* DowntimeFirearm = GetActiveFirearm(Char, DowntimeSlot))
			{
				if (DowntimeFirearm->CurrentChamberCapacity <= 0 && !IsAnyMagazineLoadCycleActive(Char))
				{
					TryStartReloadLikePlayer(Char);
				}
			}
		}
		return;
	}

	EEquipmentSlotType Slot = EEquipmentSlotType::None;
	UFirearmBaseItemData* Firearm = GetActiveFirearm(Char, Slot);

	// A chambered round is always usable, even if the installed/spare magazines are empty.
	if (Firearm && Firearm->CurrentChamberCapacity > 0)
	{
		TryFireAtVisibleTarget(Char);
		return;
	}

	if (IsAnyMagazineLoadCycleActive(Char))
	{
		return;
	}

	// If we have no non-empty mags after the chamber is empty, retreat and try to load magazines.
	if (!HasAnyNonEmptyMagazineLikePlayer(Char))
	{
		RetreatAndLoadMagazinesIfEmpty(Char);
		return;
	}

	// Reload when chamber is empty.
	if (Firearm && !bReloadInProgress && Firearm->CurrentChamberCapacity <= 0)
	{
		if (TryStartReloadLikePlayer(Char))
		{
			return;
		}
		// Loose ammo stacks are not usable until loaded into a magazine.
		if (TryStartMagazineLoadCycle(Char))
		{
			return;
		}
		return;
	}

	if (!bReloadInProgress && MagazineMaintainInterval > 0.f && MagazineMaintainAccum >= MagazineMaintainInterval)
	{
		MagazineMaintainAccum = 0.f;
		if (Firearm && Firearm->CurrentChamberCapacity <= 0)
		{
			if (!TryStartReloadLikePlayer(Char))
			{
				TryStartMagazineLoadCycle(Char);
			}
		}
	}
}

void UBTZBotCombatComponent::EnsureWeaponInHandsLikePlayer(APlayerCharacter* Char)
{
	if (!Char || !Char->InventoryComponent || !Char->EquipmentComponent)
	{
		return;
	}

	// For now we mimic the player's holster carry toggle: if the bot is in combat and has a holster weapon,
	// force it into "InHands" so the visual attaches to the in-hand socket.
	if (Char->InventoryComponent->GetEquippedItem(Holster) && Char->GetHolsterWeaponCarryState() != EWeaponCarryState::InHands)
	{
		Char->ServerAuthorityToggleHolsterWeaponCarry();
	}
}

bool UBTZBotCombatComponent::TryFireAtVisibleTarget(APlayerCharacter* Char)
{
	ABTZAIController* AIC = Cast<ABTZAIController>(Char ? Char->GetController() : nullptr);
	if (!AIC)
	{
		return false;
	}

	AActor* Target = AIC->GetFocusActor();
	const FVector MyLoc = Char->GetActorLocation();

	const float ThreatSightHalfAngle = AIC->GetPeripheralSightHalfAngleDegrees();

	auto CanSeeTarget = [&](AActor* T) -> bool
	{
		return IsValid(T) && UBTZBotCombatVisibility::BotHasLineOfSightToTarget(Char, T);
	};

	auto CanFireAtTarget = [&](AActor* T) -> bool
	{
		ABTZBaseCharacter* Other = Cast<ABTZBaseCharacter>(T);
		if (!Other || Other->IsDead() || Other->IsKnockedDown())
		{
			return false;
		}
		if (const ABTZBotCharacter* OtherBot = Cast<ABTZBotCharacter>(Other))
		{
			if (OtherBot->IsContinuumSuspended())
			{
				return false;
			}
		}
		if (!UBTZFactionLibrary::ShouldTreatAsCombatTarget(Char, Other))
		{
			return false;
		}
		return UBTZBotCombatVisibility::CanBotFireAtCombatTarget(
			Char,
			Other,
			MaxFireDistanceCm,
			0.f,
			CloseEngageMaxDistanceCm,
			ThreatSightHalfAngle)
			|| AIC->CanUseLeanPeekAtTarget(Other);
	};

	// If focus is missing or not a valid combat target, pick best perceived hostile by sight.
	if (!IsValid(Target) || !CanFireAtTarget(Target))
	{
		Target = nullptr;
		if (AActor* Tracked = AIC->GetTrackedCombatTarget())
		{
			if (CanFireAtTarget(Tracked))
			{
				Target = Tracked;
			}
		}
	}
	if (!IsValid(Target) || !CanFireAtTarget(Target))
	{
		Target = nullptr;
		if (UAIPerceptionComponent* Perception = AIC->GetPerceptionComponent())
		{
			TArray<AActor*> Seen;
			Perception->GetCurrentlyPerceivedActors(UAISense_Sight::StaticClass(), Seen);
			float BestDist2 = TNumericLimits<float>::Max();
			for (AActor* A : Seen)
			{
				if (!CanFireAtTarget(A))
				{
					continue;
				}
				const float D2 = FVector::DistSquared(MyLoc, A->GetActorLocation());
				if (D2 < BestDist2)
				{
					BestDist2 = D2;
					Target = A;
				}
			}
		}
	}

	if (IsValid(Target))
	{
		if (CanSeeTarget(Target))
		{
			AIC->AuthorityNoteCombatTarget(Target);
		}
		else
		{
			AIC->AuthorityRememberCombatTargetPosition(Target);
			AIC->AuthorityAimAtLastKnownTarget();
		}
	}
	else if (!AIC->GetLastKnownTargetLocation().IsNearlyZero())
	{
		AIC->AuthorityAimAtLastKnownTarget();
		return false;
	}

	if (!IsValid(Target) || !CanFireAtTarget(Target))
	{
		return false;
	}

	if (!CanTakeNextShotNow())
	{
		return false;
	}

	AIC->AuthorityFaceCombatTarget(Target);
	return AuthorityFireOnceLikePlayer(Char, Target);
}

bool UBTZBotCombatComponent::AuthorityFireOnceLikePlayer(APlayerCharacter* Char, AActor* Target)
{
	// This is a bot-adapted version of ABTZPlayerController::Server_FireOnce_Implementation,
	// without client-only recoil notification and without inventory UI refresh.
	if (!Char || !Char->InventoryComponent)
	{
		return false;
	}
	UInventoryComponent* Inv = Char->InventoryComponent;
	EEquipmentSlotType Slot = EEquipmentSlotType::None;
	UFirearmBaseItemData* Firearm = GetActiveFirearm(Char, Slot);
	if (!Firearm)
	{
		return false;
	}

	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	if (!CanTakeNextShotNow())
	{
		return false;
	}
	if (Firearm->bJammed)
	{
		return false;
	}

	const int32 Chambers = FMath::Max(0, Firearm->Chambers);
	const int32 ChamberCap = FMath::Max(1, Firearm->ChamberCapacity);
	const int32 TotalCap = Chambers * ChamberCap;
	Firearm->CurrentChamberCapacity = FMath::Clamp(Firearm->CurrentChamberCapacity, 0, TotalCap);
	if (Firearm->CurrentChamberCapacity <= 0)
	{
		return false;
	}

	// Malfunction chance.
	{
		const float WearNorm = 1.f - (FMath::Clamp((float)Firearm->ConditionPercent, 0.f, 100.f) / 100.f);
		const float HeatNorm = FMath::Clamp(Firearm->CurrentHeat / 100.f, 0.f, 1.f);
		const float BaseJam = FMath::Clamp((Firearm->FinalStats.JamChance > 0.f) ? Firearm->FinalStats.JamChance : Firearm->JamRate, 0.f, 1.f);

		const float EffectiveJam = FMath::Clamp(BaseJam + WearNorm * 0.25f + HeatNorm * 0.15f, 0.f, 0.95f);
		if (EffectiveJam > 0.f)
		{
			static uint32 JamCounter = 0;
			++JamCounter;
			FRandomStream JamRand((uint32)GetUniqueID() ^ (uint32)Firearm->GetUniqueID() ^ JamCounter);
			if (JamRand.FRand() <= EffectiveJam)
			{
				Firearm->bJammed = true;
				Inv->PushInventoryReplicationNow();
				return false;
			}
		}
	}

	// Consume one round from chamber.
	const FSoftClassPath ShotedAmmo = Firearm->LoadedAmmoItemDataClassPath;
	Firearm->CurrentChamberCapacity -= 1;
	Firearm->LastShotServerTimeSeconds = Now;
	Char->Multicast_PlayWeaponShotSound(Slot);

	// Variable cadence: next shot after scaled interval; occasional pause after a burst.
	if (FireBurstShotsRemaining <= 0)
	{
		const uint32 BurstSeed = FireRateRngSalt ^ static_cast<uint32>(Firearm->GetUniqueID()) ^ 0x42555253u;
		FRandomStream BurstRng(BurstSeed + static_cast<uint32>(Now * 10.f));
		FireBurstShotsRemaining = BurstRng.RandRange(
			FMath::Max(1, FireBurstShotsMin),
			FMath::Max(FMath::Max(1, FireBurstShotsMin), FireBurstShotsMax));
		if (BurstRng.FRand() < FireBurstPauseChance)
		{
			NextAllowedShotTimeSeconds = Now + BurstRng.FRandRange(FireBurstPauseMinSeconds, FireBurstPauseMaxSeconds);
			FireBurstShotsRemaining = 0;
		}
	}
	if (FireBurstShotsRemaining > 0)
	{
		--FireBurstShotsRemaining;
	}
	if (NextAllowedShotTimeSeconds <= Now)
	{
		NextAllowedShotTimeSeconds = Now + ComputeNextShotIntervalSeconds(Firearm);
	}

	// Heat.
	{
		const float HeatAdd = FMath::Clamp((Firearm->FinalStats.HeatFactor > 0.f) ? Firearm->FinalStats.HeatFactor : Firearm->HeatFactor, 0.f, 100.f);
		Firearm->CurrentHeat = FMath::Clamp(Firearm->CurrentHeat + HeatAdd, 0.f, 100.f);
	}

	// Wearout.
	{
		const float HeatNorm = FMath::Clamp(Firearm->CurrentHeat / 100.f, 0.f, 1.f);
		const float BaseChance = FMath::Clamp((Firearm->FinalStats.WearoutChance > 0.f) ? Firearm->FinalStats.WearoutChance : Firearm->WearoutChance, 0.f, 1.f);
		const float BaseFactor = FMath::Max(0.f, (Firearm->FinalStats.WearoutFactor > 0.f) ? Firearm->FinalStats.WearoutFactor : Firearm->WearoutFactor);
		const float EffectiveChance = FMath::Clamp(BaseChance * (1.f + HeatNorm * 1.5f), 0.f, 1.f);

		if (EffectiveChance > 0.f && BaseFactor > 0.f)
		{
			static uint32 WearCounter = 0;
			++WearCounter;
			FRandomStream WearRand((uint32)GetUniqueID() ^ (uint32)Firearm->GetUniqueID() ^ WearCounter);
			if (WearRand.FRand() <= EffectiveChance)
			{
				const float Delta = BaseFactor * (1.f + HeatNorm);
				const int32 DeltaInt = FMath::Max(1, FMath::RoundToInt(Delta));
				Firearm->ConditionPercent = FMath::Clamp(Firearm->ConditionPercent - DeltaInt, 0, 100);
			}
		}
	}

	// Feed from magazine after shot.
	if (UWpnModMagBaseItemData* Mag = FindInstalledMagazine(Firearm))
	{
		if (Mag->CurrentCapacity > 0)
		{
			Mag->CurrentCapacity -= 1;
			Firearm->CurrentChamberCapacity = FMath::Clamp(Firearm->CurrentChamberCapacity + 1, 0, TotalCap);
			ApplyAmmoSnapshotFromMagazineToFirearm(Firearm, Mag);
		}
	}

	// Spawn bullet sim actor (same as player).
	if (UEquipmentComponent* Eq = Char->FindComponentByClass<UEquipmentComponent>())
	{
		if (USceneComponent* Visual = Eq->GetEquipmentVisualComponent(Slot))
		{
			FVector StartCm = FVector::ZeroVector;
			FVector BarrelDir = FVector::ForwardVector;
			if (!ComputeBarrelShotOriginAndDirection(Visual, StartCm, BarrelDir))
			{
				Inv->PushInventoryReplicationNow();
				return false;
			}

			// Same as player: bullet leaves along barrel axis, then bot aim drift + extra MOA spread.
			FVector ShotDir = ApplyBotSpreadToDirection(ApplyBotAimDriftToDirection(BarrelDir), Firearm);
			ApplyBotShotRecoil(Char, Slot, Firearm);

			// Snapshot ammo.
			FShotAmmoProperties ShotProps;
			if (UClass* AmmoCls = Cast<UClass>(ShotedAmmo.TryLoad()))
			{
				if (const UAmmoBaseItemData* AmmoCDO = Cast<UAmmoBaseItemData>(AmmoCls->GetDefaultObject()))
				{
					ShotProps = AmmoCDO->MakeShotAmmoProperties();
				}
			}

			UE_LOG(LogTemp, Warning, TEXT("BTZBotFire: ammoClassPath='%s' firearmLoaded: muzzle=%.2f dmg=%.2f bc=%.4f model=%d dia=%.3f len=%.3f w=%.6f magnus=%.4f pen=%.2f penLoss=%.3f chambers=%d/%d"),
				*Firearm->LoadedAmmoItemDataClassPath.ToString(),
				Firearm->LoadedAmmo_MuzzleVelocity,
				Firearm->LoadedAmmo_DamageHuman,
				Firearm->LoadedAmmo_BallisticCoefficient,
				(int32)Firearm->LoadedAmmo_BallisticModel,
				Firearm->LoadedAmmo_BulletDiameterMm,
				Firearm->LoadedAmmo_BulletLengthMm,
				Firearm->LoadedAmmo_WeightKg,
				Firearm->LoadedAmmo_MagnusCoef,
				Firearm->LoadedAmmo_PenetrationMmRHA,
				Firearm->LoadedAmmo_PenetrationEnergyLossPerCm,
				Firearm->CurrentChamberCapacity,
				TotalCap);

			ShotProps.RicochetChance = Firearm->LoadedAmmo_RicochetChance;
			ShotProps.RicochetMinAngleDeg = Firearm->LoadedAmmo_RicochetMinAngleDeg;
			ShotProps.RicochetMaxAngleDeg = Firearm->LoadedAmmo_RicochetMaxAngleDeg;
			ShotProps.RicochetEnergyLoss = Firearm->LoadedAmmo_RicochetEnergyLoss;
			// Override muzzle velocity from the runtime loaded ammo instance (Ammo CDO can be generic with placeholder velocity).
			// Keep mod-based muzzle-velocity adjustments for later parity if needed; for now the critical fix is to NOT keep CDO's 1 m/s.
			{
				float Vel = 0.f;
				if (Firearm->LoadedAmmo_MuzzleVelocity > 0.f)
				{
					Vel = Firearm->LoadedAmmo_MuzzleVelocity;
				}
				else if (Firearm->MuzzleVelocityMps > 0.f)
				{
					Vel = (float)Firearm->MuzzleVelocityMps;
				}
				if (Vel > 0.f)
				{
					ShotProps.MuzzleVelocity = Vel;
				}
			}
			if (Firearm->LoadedAmmo_DamageHuman > 0.f) ShotProps.DamageHuman = Firearm->LoadedAmmo_DamageHuman;
			if (Firearm->LoadedAmmo_WeightKg > 0.f) ShotProps.WeightKg = Firearm->LoadedAmmo_WeightKg;
			if (Firearm->LoadedAmmo_BulletDiameterMm > 0.f) ShotProps.BulletDiameterMm = Firearm->LoadedAmmo_BulletDiameterMm;
			if (Firearm->LoadedAmmo_BulletLengthMm > 0.f) ShotProps.BulletLengthMm = Firearm->LoadedAmmo_BulletLengthMm;
			if (Firearm->LoadedAmmo_MagnusCoef > 0.f) ShotProps.MagnusCoef = Firearm->LoadedAmmo_MagnusCoef;
			ShotProps.BallisticModel = Firearm->LoadedAmmo_BallisticModel;
			if (Firearm->LoadedAmmo_BallisticCoefficient > 0.f) ShotProps.BallisticCoefficient = Firearm->LoadedAmmo_BallisticCoefficient;
			if (Firearm->LoadedAmmo_PenetrationMmRHA > 0.f) ShotProps.PenetrationMmRHA = Firearm->LoadedAmmo_PenetrationMmRHA;
			if (Firearm->LoadedAmmo_PenetrationEnergyLossPerCm > 0.f) ShotProps.PenetrationEnergyLossPerCm = Firearm->LoadedAmmo_PenetrationEnergyLossPerCm;
			if (ShotProps.WeightKg <= 0.f) ShotProps.WeightKg = 0.001f;
			if (ShotProps.BulletDiameterMm <= 0.f) ShotProps.BulletDiameterMm = 8.f;
			if (ShotProps.BallisticCoefficient <= 0.f) ShotProps.BallisticCoefficient = 1.f;

			UE_LOG(LogTemp, Warning, TEXT("BTZBotFire: shotProps: muzzle=%.2f dmg=%.2f bc=%.4f model=%d dia=%.3f len=%.3f w=%.6f magnus=%.4f pen=%.2f penLoss=%.3f"),
				ShotProps.MuzzleVelocity,
				ShotProps.DamageHuman,
				ShotProps.BallisticCoefficient,
				(int32)ShotProps.BallisticModel,
				ShotProps.BulletDiameterMm,
				ShotProps.BulletLengthMm,
				ShotProps.WeightKg,
				ShotProps.MagnusCoef,
				ShotProps.PenetrationMmRHA,
				ShotProps.PenetrationEnergyLossPerCm);

			FBallisticsAtmosphere Atmos;
			Atmos.WindSpeedMps = 0.f;

			FActorSpawnParameters SpawnParams;
			SpawnParams.Owner = Char;
			SpawnParams.Instigator = Char;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FTransform SpawnTM(ShotDir.Rotation(), StartCm);
			if (ABTZDebugBulletFlight* Bullet = GetWorld()->SpawnActor<ABTZDebugBulletFlight>(
				ABTZDebugBulletFlight::StaticClass(), SpawnTM, SpawnParams))
			{
				const float InitialSpeedMps = ShotProps.MuzzleVelocity;
				Bullet->InitFromShotServer(StartCm, ShotDir, InitialSpeedMps, ShotProps, Firearm->TwistRateMmPerTurn, Atmos, ECC_Visibility, Char);
			}
		}
	}

	Inv->PushInventoryReplicationNow();
	return true;
}

bool UBTZBotCombatComponent::TryStartReloadLikePlayer(APlayerCharacter* Char)
{
	if (!Char || !Char->InventoryComponent || bReloadInProgress)
	{
		return false;
	}
	UInventoryComponent* Inv = Char->InventoryComponent;

	EEquipmentSlotType Slot = EEquipmentSlotType::None;
	UFirearmBaseItemData* Firearm = GetActiveFirearm(Char, Slot);
	if (!Firearm || !Firearm->bIsModdable)
	{
		return false;
	}

	UWpnModMagBaseItemData* InstalledMagBefore = FindInstalledMagazine(Firearm);
	if (InstalledMagBefore)
	{
		if (InstalledMagBefore->Caliber == EFirearmCaliber::None && Firearm->Caliber != EFirearmCaliber::None)
		{
			InstalledMagBefore->Caliber = Firearm->Caliber;
		}
	}

	USkeletalMeshComponent* WeaponSk = nullptr;
	if (UEquipmentComponent* Eq = Char->FindComponentByClass<UEquipmentComponent>())
	{
		if (USceneComponent* Visual = Eq->GetEquipmentVisualComponent(Slot))
		{
			WeaponSk = Cast<USkeletalMeshComponent>(Visual);
		}
	}

	struct FCandidate
	{
		UWpnModMagBaseItemData* Mag = nullptr;
		FName Socket = NAME_None;
		bool bFull = false;
		int32 Cur = 0;
		int32 Cap = 0;
	};
	FCandidate Best;

	auto ConsiderMag = [&](UWpnModMagBaseItemData* Mag)
	{
		if (!Mag) return;
		if (Mag->AmmoCapacity <= 0) return;
		if (Mag->Caliber == EFirearmCaliber::None && Firearm->Caliber != EFirearmCaliber::None)
		{
			Mag->Caliber = Firearm->Caliber;
		}
		if (Firearm->Caliber != EFirearmCaliber::None
			&& Mag->Caliber != EFirearmCaliber::None
			&& Mag->Caliber != Firearm->Caliber)
		{
			return;
		}
		if (Mag->CurrentCapacity <= 0)
		{
			return;
		}

		FName Sock = NAME_None;
		if (WeaponSk)
		{
			for (const FName& N : Mag->AvailableSocketNames)
			{
				if (!N.IsNone() && WeaponSk->DoesSocketExist(N))
				{
					Sock = N;
					break;
				}
			}
		}
		if (Sock.IsNone())
		{
			for (const FName& N : Mag->AvailableSocketNames)
			{
				if (!N.IsNone() && Firearm->CanInstallWeaponMod(N, Mag))
				{
					Sock = N;
					break;
				}
			}
			if (Sock.IsNone())
			{
				static const FName FallbackSockets[] = {
					FName(TEXT("mag")), FName(TEXT("Mag")),
					FName(TEXT("magazine")), FName(TEXT("Magazine"))
				};
				for (FName N : FallbackSockets)
				{
					if (Firearm->CanInstallWeaponMod(N, Mag))
					{
						Sock = N;
						break;
					}
				}
			}
		}
		if (Sock.IsNone()) return;

		const bool bFull = (Mag->CurrentCapacity >= Mag->AmmoCapacity);
		const int32 Cur = Mag->CurrentCapacity;
		const int32 Cap = Mag->AmmoCapacity;
		if (!Best.Mag || (bFull && !Best.bFull) || (bFull == Best.bFull && Cur > Best.Cur))
		{
			Best.Mag = Mag;
			Best.Socket = Sock;
			Best.bFull = bFull;
			Best.Cur = Cur;
			Best.Cap = Cap;
		}
	};

	auto ScanEquipStorage = [&](EEquipmentSlotType EquipSlot)
	{
		if (UEquippableItemData* Eq = Inv->GetEquippedItem(EquipSlot))
		{
			for (UInventoryItemData* It : Inv->GetEquipmentStorageItems(Eq))
			{
				ConsiderMag(Cast<UWpnModMagBaseItemData>(It));
			}
		}
	};
	ScanEquipStorage(Vest);
	ScanEquipStorage(Armor);
	ScanEquipStorage(Belt);
	if (UEquippableItemData* ArmorItem = Inv->GetEquippedItem(Armor))
	{
		for (const FInstalledArmorMod& InstalledMod : ArmorItem->InstalledMods)
		{
			if (UEquipModBaseItemData* ModStorage = Cast<UEquipModBaseItemData>(InstalledMod.ModItemData))
			{
				for (UInventoryItemData* It : ModStorage->PersistentStorage)
				{
					ConsiderMag(Cast<UWpnModMagBaseItemData>(It));
				}
			}
		}
	}
	for (UInventoryItemData* It : Inv->BeltStorageItems)
	{
		ConsiderMag(Cast<UWpnModMagBaseItemData>(It));
	}
	// Also scan pockets + grid items (bots often keep spare mags there).
	// IMPORTANT: during combat reload, do NOT take mags from backpack (too slow / unrealistic).
	for (UInventoryItemData* It : Inv->Pocket1Items) { ConsiderMag(Cast<UWpnModMagBaseItemData>(It)); }
	for (UInventoryItemData* It : Inv->Pocket2Items) { ConsiderMag(Cast<UWpnModMagBaseItemData>(It)); }
	for (UInventoryItemData* It : Inv->Pocket3Items) { ConsiderMag(Cast<UWpnModMagBaseItemData>(It)); }
	for (UInventoryItemData* It : Inv->Pocket4Items) { ConsiderMag(Cast<UWpnModMagBaseItemData>(It)); }
	for (const TPair<TObjectPtr<UInventoryItemData>, int32>& Pair : Inv->ItemPositions)
	{
		ConsiderMag(Cast<UWpnModMagBaseItemData>(Pair.Key.Get()));
	}
	if (InstalledMagBefore)
	{
		ConsiderMag(InstalledMagBefore);
	}

	// Find installed mag index.
	int32 InstalledMagIndex = INDEX_NONE;
	for (int32 i = 0; i < Firearm->InstalledWeaponMods.Num(); ++i)
	{
		const FInstalledWeaponMod& Iw = Firearm->InstalledWeaponMods[i];
		if (Iw.ModItemData && Iw.ModItemData->IsA(UWpnModMagBaseItemData::StaticClass()))
		{
			InstalledMagIndex = i;
			break;
		}
	}

	const bool bHasRoundInChamber = (Firearm->CurrentChamberCapacity > 0);
	const bool bChamberNeedsRound = !bHasRoundInChamber;
	UWpnModMagBaseItemData* InstalledMagNow = FindInstalledMagazine(Firearm);

	if (!Best.Mag || Best.Socket.IsNone())
	{
		if (bChamberNeedsRound && InstalledMagNow && InstalledMagNow->CurrentCapacity > 0)
		{
			Best.Mag = InstalledMagNow;
			for (const FName& N : InstalledMagNow->AvailableSocketNames)
			{
				if (!N.IsNone() && Firearm->CanInstallWeaponMod(N, InstalledMagNow))
				{
					Best.Socket = N;
					break;
				}
			}
			if (Best.Socket.IsNone())
			{
				static const FName FallbackSockets[] = {
					FName(TEXT("mag")), FName(TEXT("Mag")),
					FName(TEXT("magazine")), FName(TEXT("Magazine"))
				};
				for (FName N : FallbackSockets)
				{
					if (Firearm->CanInstallWeaponMod(N, InstalledMagNow))
					{
						Best.Socket = N;
						break;
					}
				}
			}
			Best.Cur = InstalledMagNow->CurrentCapacity;
			Best.Cap = InstalledMagNow->AmmoCapacity;
			Best.bFull = (Best.Cur >= Best.Cap);
		}
		if (!Best.Mag || Best.Socket.IsNone())
		{
			UE_LOG(LogTemp, Warning, TEXT("BTZBotReload: no mag bot=%s chamber=%d"),
				Char ? *Char->GetName() : TEXT("<null>"),
				Firearm ? Firearm->CurrentChamberCapacity : -1);
			return false;
		}
	}

	const bool bInPlaceReload = (InstalledMagNow && Best.Mag == InstalledMagNow && bChamberNeedsRound);

	EFirearmAnimEvent AnimEvent = EFirearmAnimEvent::ReloadFull;
	if (InstalledMagIndex == INDEX_NONE)
	{
		AnimEvent = bHasRoundInChamber ? EFirearmAnimEvent::InsertMagPartly : EFirearmAnimEvent::InsertMagFull;
	}
	else
	{
		AnimEvent = bHasRoundInChamber ? EFirearmAnimEvent::ReloadPartly : EFirearmAnimEvent::ReloadFull;
	}

	UE_LOG(LogTemp, Warning, TEXT("BTZBotReload: start bot=%s firearm=%s slot=%d event=%d inPlace=%d mag=%s %d/%d sock=%s chamber=%d"),
		Char ? *Char->GetName() : TEXT("<null>"),
		Firearm ? *Firearm->DisplayName.ToString() : TEXT("<null>"),
		(int32)Slot,
		(int32)AnimEvent,
		bInPlaceReload ? 1 : 0,
		Best.Mag ? *Best.Mag->DisplayName.ToString() : TEXT("<null>"),
		Best.Cur,
		Best.Cap,
		*Best.Socket.ToString(),
		Firearm ? Firearm->CurrentChamberCapacity : -1);

	if (!bInPlaceReload)
	{
		if (InstalledMagIndex != INDEX_NONE)
		{
			if (UInventoryItemData* Removed = Firearm->UninstallWeaponMod(InstalledMagIndex))
			{
				if (!Inv->AuthorityPlaceItem_ReloadPriority(Removed))
				{
					Inv->AuthorityDropItemToWorld(Removed);
					Inv->PushInventoryReplicationNow();
				}
			}
		}

		Inv->RemoveFromAnyStorage(Best.Mag);
		if (!Firearm->InstallWeaponMod(Best.Mag, Best.Socket))
		{
			if (!Inv->AuthorityPlaceItem_ReloadPriority(Best.Mag))
			{
				Inv->AuthorityDropItemToWorld(Best.Mag);
			}
			Inv->PushInventoryReplicationNow();
			return false;
		}

		Inv->PushInventoryReplicationNow();
		if (UWeaponBaseItemData* EqEquipped = Cast<UWeaponBaseItemData>(Inv->GetEquippedItem(Firearm->EquipmentSlot)))
		{
			if (EqEquipped == Firearm)
			{
				if (UEquipmentComponent* Eq = Char->FindComponentByClass<UEquipmentComponent>())
				{
					Eq->RefreshEquippedItemMods(Firearm->EquipmentSlot);
				}
			}
		}
	}

	Char->Multicast_PlayFirearmAnim(Slot, AnimEvent);

	const int32 Chambers = FMath::Max(0, Firearm->Chambers);
	const int32 ChamberCap = FMath::Max(1, Firearm->ChamberCapacity);
	const int32 TotalCap = Chambers * ChamberCap;
	PendingReloadFirearm = Firearm;
	PendingReloadInstalledMag = Best.Mag;
	PendingReloadTotalChamberCap = TotalCap;
	bPendingReloadChamberWasEmpty = !bHasRoundInChamber;

	float AnimDur = 0.65f;
	if (Firearm->PickupActorClass)
	{
		if (UClass* WCls = Firearm->PickupActorClass.Get())
		{
			if (WCls->IsChildOf(AFirearmBase::StaticClass()))
			{
				if (const AFirearmBase* CDO = Cast<AFirearmBase>(WCls->GetDefaultObject()))
				{
					const UAnimSequence* Seq = nullptr;
					switch (AnimEvent)
					{
					case EFirearmAnimEvent::InsertMagFull: Seq = CDO->AnimInsertMagFull; break;
					case EFirearmAnimEvent::InsertMagPartly: Seq = CDO->AnimInsertMagPartly; break;
					case EFirearmAnimEvent::ReloadFull: Seq = CDO->AnimReloadFull; break;
					case EFirearmAnimEvent::ReloadPartly: Seq = CDO->AnimReloadPartly; break;
					default: break;
					}
					if (!Seq)
					{
						switch (AnimEvent)
						{
						case EFirearmAnimEvent::InsertMagFull: Seq = CDO->AnimReloadFull; break;
						case EFirearmAnimEvent::InsertMagPartly: Seq = CDO->AnimReloadPartly; break;
						default: break;
						}
					}
					if (Seq)
					{
						AnimDur = FMath::Max(0.05f, Seq->GetPlayLength());
					}
				}
			}
		}
	}
	AnimDur = FMath::Max(AnimDur, MinReloadDurationSeconds);

	bReloadInProgress = true;
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(ReloadFinalizeTimerHandle);
		W->GetTimerManager().SetTimer(ReloadFinalizeTimerHandle, this, &UBTZBotCombatComponent::AuthorityFinalizeReloadAfterAnim, AnimDur, false);
	}
	return true;
}

void UBTZBotCombatComponent::AuthorityFinalizeReloadAfterAnim()
{
	APlayerCharacter* Char = GetBotChar();
	if (!Char || !Char->InventoryComponent)
	{
		bReloadInProgress = false;
		return;
	}
	UInventoryComponent* Inv = Char->InventoryComponent;

	UFirearmBaseItemData* Firearm = PendingReloadFirearm.Get();
	UWpnModMagBaseItemData* Mag = PendingReloadInstalledMag.Get();
	const int32 TotalCap = FMath::Max(0, PendingReloadTotalChamberCap);
	const bool bWasEmpty = bPendingReloadChamberWasEmpty;

	PendingReloadFirearm.Reset();
	PendingReloadInstalledMag.Reset();
	PendingReloadTotalChamberCap = 0;
	bPendingReloadChamberWasEmpty = false;
	bReloadInProgress = false;

	if (!Firearm || !Mag)
	{
		Inv->PushInventoryReplicationNow();
		return;
	}

	if (bWasEmpty && TotalCap > 0)
	{
		Firearm->CurrentChamberCapacity = FMath::Clamp(Firearm->CurrentChamberCapacity, 0, TotalCap);
		if (Firearm->CurrentChamberCapacity <= 0 && Mag->CurrentCapacity > 0)
		{
			Mag->CurrentCapacity -= 1;
			Firearm->CurrentChamberCapacity = FMath::Clamp(Firearm->CurrentChamberCapacity + 1, 0, TotalCap);
			ApplyAmmoSnapshotFromMagazineToFirearm(Firearm, Mag);
		}
	}

	UE_LOG(LogTemp, Warning, TEXT("BTZBotReload: finish bot=%s firearm=%s chamber=%d/%d mag=%s %d/%d ammoClass=%s muzzle=%.2f dmg=%.2f"),
		Char ? *Char->GetName() : TEXT("<null>"),
		Firearm ? *Firearm->DisplayName.ToString() : TEXT("<null>"),
		Firearm ? Firearm->CurrentChamberCapacity : -1,
		TotalCap,
		Mag ? *Mag->DisplayName.ToString() : TEXT("<null>"),
		Mag ? Mag->CurrentCapacity : -1,
		Mag ? Mag->AmmoCapacity : -1,
		Firearm ? *Firearm->LoadedAmmoItemDataClassPath.ToString() : TEXT("<null>"),
		Firearm ? Firearm->LoadedAmmo_MuzzleVelocity : 0.f,
		Firearm ? Firearm->LoadedAmmo_DamageHuman : 0.f);

	Inv->PushInventoryReplicationNow();
}

bool UBTZBotCombatComponent::HasAnyNonEmptyMagazineLikePlayer(APlayerCharacter* Char) const
{
	if (!Char || !Char->InventoryComponent)
	{
		return false;
	}
	UInventoryComponent* Inv = Char->InventoryComponent;
	EEquipmentSlotType ActiveSlot = EEquipmentSlotType::None;
	const UFirearmBaseItemData* ActiveFirearm = GetActiveFirearm(Char, ActiveSlot);
	const EFirearmCaliber RequiredCaliber = ActiveFirearm ? ActiveFirearm->Caliber : EFirearmCaliber::None;
	auto HasNonEmpty = [&](UWpnModMagBaseItemData* Mag) -> bool
	{
		if (!Mag || Mag->AmmoCapacity <= 0 || Mag->CurrentCapacity <= 0)
		{
			return false;
		}
		return RequiredCaliber == EFirearmCaliber::None
			|| Mag->Caliber == EFirearmCaliber::None
			|| Mag->Caliber == RequiredCaliber;
	};

	// Check installed mag first.
	{
		if (UFirearmBaseItemData* Firearm = const_cast<UFirearmBaseItemData*>(ActiveFirearm))
		{
			if (HasNonEmpty(FindInstalledMagazine(Firearm)))
			{
				return true;
			}
		}
	}

	auto ScanEquipStorage = [&](EEquipmentSlotType EquipSlot)
	{
		if (UEquippableItemData* Eq = Inv->GetEquippedItem(EquipSlot))
		{
			for (UInventoryItemData* It : Inv->GetEquipmentStorageItems(Eq))
			{
				if (HasNonEmpty(Cast<UWpnModMagBaseItemData>(It)))
				{
					return true;
				}
			}
		}
		return false;
	};
	if (ScanEquipStorage(Vest)) return true;
	if (ScanEquipStorage(Armor)) return true;
	if (ScanEquipStorage(Belt)) return true;
	if (UEquippableItemData* ArmorItem = Inv->GetEquippedItem(Armor))
	{
		for (const FInstalledArmorMod& InstalledMod : ArmorItem->InstalledMods)
		{
			if (UEquipModBaseItemData* ModStorage = Cast<UEquipModBaseItemData>(InstalledMod.ModItemData))
			{
				for (UInventoryItemData* It : ModStorage->PersistentStorage)
				{
					if (HasNonEmpty(Cast<UWpnModMagBaseItemData>(It)))
					{
						return true;
					}
				}
			}
		}
	}
	for (UInventoryItemData* It : Inv->BeltStorageItems)
	{
		if (HasNonEmpty(Cast<UWpnModMagBaseItemData>(It)))
		{
			return true;
		}
	}

	// IMPORTANT: ignore backpack mags for combat readiness (we don't reload from backpack during combat).
	for (UInventoryItemData* It : Inv->Pocket1Items) { if (HasNonEmpty(Cast<UWpnModMagBaseItemData>(It))) return true; }
	for (UInventoryItemData* It : Inv->Pocket2Items) { if (HasNonEmpty(Cast<UWpnModMagBaseItemData>(It))) return true; }
	for (UInventoryItemData* It : Inv->Pocket3Items) { if (HasNonEmpty(Cast<UWpnModMagBaseItemData>(It))) return true; }
	for (UInventoryItemData* It : Inv->Pocket4Items) { if (HasNonEmpty(Cast<UWpnModMagBaseItemData>(It))) return true; }
	for (const TPair<TObjectPtr<UInventoryItemData>, int32>& Pair : Inv->ItemPositions)
	{
		if (HasNonEmpty(Cast<UWpnModMagBaseItemData>(Pair.Key.Get())))
		{
			return true;
		}
	}
	return false;
}

bool UBTZBotCombatComponent::TryStartMagazineLoadCycle(APlayerCharacter* Char)
{
	if (!Char || !Char->InventoryComponent)
	{
		return false;
	}
	UInventoryComponent* Inv = Char->InventoryComponent;
	EEquipmentSlotType ActiveSlot = EEquipmentSlotType::None;
	const UFirearmBaseItemData* ActiveFirearm = GetActiveFirearm(Char, ActiveSlot);
	const EFirearmCaliber RequiredCaliber = ActiveFirearm ? ActiveFirearm->Caliber : EFirearmCaliber::None;

	auto TryLoadBestMagazine = [&](const auto& Arr, const bool bAllowEmptyMags) -> bool
	{
		UWpnModMagBaseItemData* BestPartialMag = nullptr;
		int32 BestPartialFill = 0;
		UWpnModMagBaseItemData* BestEmptyMag = nullptr;
		for (UInventoryItemData* It : Arr)
		{
			UWpnModMagBaseItemData* Mag = Cast<UWpnModMagBaseItemData>(It);
			if (!Mag || Mag->AmmoCapacity <= 0 || Mag->bCycleActive)
			{
				continue;
			}
			if (Mag->CurrentCapacity >= Mag->AmmoCapacity)
			{
				continue;
			}
			if (Mag->Caliber == EFirearmCaliber::None && RequiredCaliber != EFirearmCaliber::None)
			{
				Mag->Caliber = RequiredCaliber;
			}
			if (RequiredCaliber != EFirearmCaliber::None
				&& Mag->Caliber != EFirearmCaliber::None
				&& Mag->Caliber != RequiredCaliber)
			{
				continue;
			}
			if (Mag->CurrentCapacity > 0)
			{
				if (!BestPartialMag || Mag->CurrentCapacity > BestPartialFill)
				{
					BestPartialMag = Mag;
					BestPartialFill = Mag->CurrentCapacity;
				}
			}
			else if (bAllowEmptyMags && !BestEmptyMag)
			{
				BestEmptyMag = Mag;
			}
		}
		UWpnModMagBaseItemData* const MagToLoad = BestPartialMag ? BestPartialMag : BestEmptyMag;
		if (!MagToLoad)
		{
			return false;
		}
		if (Inv->AuthorityStartLoadMagazine(
			MagToLoad, FInventoryNetDropLocation(), nullptr, FInventoryNetDropLocation()))
		{
			UE_LOG(LogTemp, Warning, TEXT("BTZBotMagLoad: started cycle bot=%s mag=%s %d/%d"),
				*Char->GetName(),
				*MagToLoad->DisplayName.ToString(),
				MagToLoad->CurrentCapacity,
				MagToLoad->AmmoCapacity);
			return true;
		}
		return false;
	};

	auto TryLoadInStorage = [&](const auto& Arr) -> bool
	{
		if (TryLoadBestMagazine(Arr, false))
		{
			return true;
		}
		return TryLoadBestMagazine(Arr, true);
	};

	if (ActiveFirearm)
	{
		if (UWpnModMagBaseItemData* InstalledMag = FindInstalledMagazine(const_cast<UFirearmBaseItemData*>(ActiveFirearm)))
		{
			if (TryLoadInStorage(TArray<UInventoryItemData*>{ InstalledMag }))
			{
				return true;
			}
		}
	}
	if (UEquippableItemData* Eq = Inv->GetEquippedItem(Vest))
	{
		if (TryLoadInStorage(Inv->GetEquipmentStorageItems(Eq))) return true;
	}
	if (UEquippableItemData* Eq = Inv->GetEquippedItem(Armor))
	{
		if (TryLoadInStorage(Inv->GetEquipmentStorageItems(Eq))) return true;
		for (const FInstalledArmorMod& InstalledMod : Eq->InstalledMods)
		{
			if (UEquipModBaseItemData* ModStorage = Cast<UEquipModBaseItemData>(InstalledMod.ModItemData))
			{
				if (TryLoadInStorage(ModStorage->PersistentStorage)) return true;
			}
		}
	}
	if (UEquippableItemData* Eq = Inv->GetEquippedItem(Belt))
	{
		if (TryLoadInStorage(Inv->GetEquipmentStorageItems(Eq))) return true;
	}
	if (TryLoadInStorage(Inv->BeltStorageItems)) return true;
	if (TryLoadInStorage(Inv->Pocket1Items)) return true;
	if (TryLoadInStorage(Inv->Pocket2Items)) return true;
	if (TryLoadInStorage(Inv->Pocket3Items)) return true;
	if (TryLoadInStorage(Inv->Pocket4Items)) return true;
	{
		TArray<TObjectPtr<UInventoryItemData>> GridItems;
		GridItems.Reserve(Inv->ItemPositions.Num());
		for (const TPair<TObjectPtr<UInventoryItemData>, int32>& Pair : Inv->ItemPositions)
		{
			GridItems.Add(Pair.Key);
		}
		if (TryLoadInStorage(GridItems)) return true;
	}
	return false;
}

void UBTZBotCombatComponent::RetreatAndLoadMagazinesIfEmpty(APlayerCharacter* Char)
{
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	UInventoryComponent* Inv = Char->InventoryComponent;
	EEquipmentSlotType ActiveSlot = EEquipmentSlotType::None;
	const UFirearmBaseItemData* ActiveFirearm = GetActiveFirearm(Char, ActiveSlot);
	const EFirearmCaliber RequiredCaliber = ActiveFirearm ? ActiveFirearm->Caliber : EFirearmCaliber::None;

	ABTZAIController* AIC = Cast<ABTZAIController>(Char->GetController());
	if (AIC)
	{
		UE_LOG(LogTemp, Warning, TEXT("BTZBotNoAmmo: retreat+load bot=%s"), Char ? *Char->GetName() : TEXT("<null>"));
		// Strong retreat: pick a farther reachable point away from focus actor and try to break LOS.
		AActor* Focus = AIC->GetFocusActor();
		const FVector From = Char->GetActorLocation();
		const FVector AwayDir = Focus ? (From - Focus->GetActorLocation()).GetSafeNormal() : Char->GetActorForwardVector();
		const float Far = FMath::Max(DesiredRetreatDistanceCm, 2800.f);
		const FVector Desired = From + AwayDir * Far;
		UWorld* W = GetWorld();
		if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W))
		{
			FNavLocation Reachable;
			bool bHasAnyReachable = false;
			bool bFoundNoLOS = false;

			auto ThreatSeesPoint = [&](const FVector& Loc) -> bool
			{
				if (!Focus)
				{
					return true;
				}
				return UBTZBotCombatVisibility::ThreatHasLineOfSightToLocation(Focus, Loc, Char);
			};

			for (int32 Attempt = 0; Attempt < 12; ++Attempt)
			{
				const float R = 450.f + Attempt * 220.f;
				if (Nav->GetRandomReachablePointInRadius(Desired, R, Reachable))
				{
					bHasAnyReachable = true;
					if (!ThreatSeesPoint(Reachable.Location))
					{
						bFoundNoLOS = true;
						break;
					}
				}
			}
			if (!bFoundNoLOS)
			{
				bHasAnyReachable = Nav->GetRandomReachablePointInRadius(Desired, 700.f, Reachable) || bHasAnyReachable;
			}
			if (bHasAnyReachable)
			{
				AIC->StopMovement();
				AIC->MoveToLocation(Reachable.Location, 150.f, true, true, true, false);
				AIC->AuthorityStartTacticalMoveTo(Reachable.Location, 3.5f);
			}
		}
	}

	// Start loading magazines: pick any magazine (even empty) from storages and start load with SourceAmmoMaybeNull=null
	// InventoryComponent will resolve a suitable ammo stack by caliber when SourceAmmoMaybeNull is null.
	auto HasAnyAmmoStackAnywhere = [&]() -> bool
	{
		auto HasAmmoInArr = [&](const auto& Arr) -> bool
		{
			for (UInventoryItemData* It : Arr)
			{
				if (UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(It))
				{
					if (Ammo->CurrentStack > 0
						&& (RequiredCaliber == EFirearmCaliber::None || Ammo->Caliber == RequiredCaliber))
					{
						return true;
					}
				}
			}
			return false;
		};

		// Consider ALL storages for the "completely out of ammo" condition (including backpack).
		if (HasAmmoInArr(Inv->BackpackItems)) return true;
		if (HasAmmoInArr(Inv->BeltStorageItems)) return true;
		if (HasAmmoInArr(Inv->Pocket1Items)) return true;
		if (HasAmmoInArr(Inv->Pocket2Items)) return true;
		if (HasAmmoInArr(Inv->Pocket3Items)) return true;
		if (HasAmmoInArr(Inv->Pocket4Items)) return true;
		{
			for (const TPair<TObjectPtr<UInventoryItemData>, int32>& Pair : Inv->ItemPositions)
			{
				if (UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(Pair.Key.Get()))
				{
					if (Ammo->CurrentStack > 0
						&& (RequiredCaliber == EFirearmCaliber::None || Ammo->Caliber == RequiredCaliber)) return true;
				}
			}
		}
		// Additional equipment storages.
		for (EEquipmentSlotType S : { Vest, Armor, Belt })
		{
			if (UEquippableItemData* Eq = Inv->GetEquippedItem(S))
			{
				if (HasAmmoInArr(Inv->GetEquipmentStorageItems(Eq))) return true;
			}
		}
		return false;
	};

	if (TryStartMagazineLoadCycle(Char))
	{
		UE_LOG(LogTemp, Warning, TEXT("BTZBotNoAmmo: started magazine load cycle bot=%s"), Char ? *Char->GetName() : TEXT("<null>"));
		return;
	}

	// If we couldn't even start loading any magazine and there are no ammo stacks anywhere,
	// we are completely out of ammo: flee farther and try to stay out of sight.
	if (!HasAnyAmmoStackAnywhere())
	{
		UE_LOG(LogTemp, Warning, TEXT("BTZBotNoAmmo: COMPLETELY OUT -> flee+hide bot=%s"), Char ? *Char->GetName() : TEXT("<null>"));
		if (AIC)
		{
			if (AActor* Focus = AIC->GetFocusActor())
			{
				const FVector From = Char->GetActorLocation();
				const FVector AwayDir = (From - Focus->GetActorLocation()).GetSafeNormal();
				const FVector Desired = From + AwayDir * 6500.f;
				UWorld* W = GetWorld();
				if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W))
				{
					FNavLocation Reachable;
					bool bHasAnyReachable = false;
					bool bFoundNoLOS = false;

					auto ThreatSeesPoint = [&](const FVector& Loc) -> bool
					{
						return UBTZBotCombatVisibility::ThreatHasLineOfSightToLocation(Focus, Loc, Char);
					};

					for (int32 Attempt = 0; Attempt < 16; ++Attempt)
					{
						const float R = 600.f + Attempt * 260.f;
						if (Nav->GetRandomReachablePointInRadius(Desired, R, Reachable))
						{
							bHasAnyReachable = true;
							if (!ThreatSeesPoint(Reachable.Location))
							{
								bFoundNoLOS = true;
								break;
							}
						}
					}
					if (!bFoundNoLOS)
					{
						bHasAnyReachable = Nav->GetRandomReachablePointInRadius(Desired, 1200.f, Reachable) || bHasAnyReachable;
					}
					if (bHasAnyReachable)
					{
						AIC->StopMovement();
						AIC->MoveToLocation(Reachable.Location, 150.f, true, true, true, false);
						AIC->AuthorityStartTacticalMoveTo(Reachable.Location, 8.0f);
					}
				}
			}
		}
	}
}

void UBTZBotCombatComponent::TryTopUpAnyMagazine(APlayerCharacter* Char)
{
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	UInventoryComponent* Inv = Char->InventoryComponent;

	EEquipmentSlotType ActiveSlot = EEquipmentSlotType::None;
	UFirearmBaseItemData* ActiveFirearm = GetActiveFirearm(Char, ActiveSlot);
	const EFirearmCaliber RequiredCaliber = ActiveFirearm ? ActiveFirearm->Caliber : EFirearmCaliber::None;
	if (ActiveFirearm)
	{
		if (UWpnModMagBaseItemData* InstalledMag = FindInstalledMagazine(ActiveFirearm))
		{
			if (InstalledMag->CurrentCapacity < InstalledMag->AmmoCapacity && !InstalledMag->bCycleActive)
			{
				Inv->AuthorityStartLoadMagazine(
					InstalledMag, FInventoryNetDropLocation(), nullptr, FInventoryNetDropLocation());
			}
		}
	}

	auto ConsiderArr = [&](const auto& Arr) -> bool
	{
		for (UInventoryItemData* It : Arr)
		{
			UWpnModMagBaseItemData* Mag = Cast<UWpnModMagBaseItemData>(It);
			if (!Mag) continue;
			if (Mag->AmmoCapacity <= 0) continue;
			if (Mag->Caliber == EFirearmCaliber::None && RequiredCaliber != EFirearmCaliber::None)
			{
				Mag->Caliber = RequiredCaliber;
			}
			if (RequiredCaliber != EFirearmCaliber::None
				&& Mag->Caliber != EFirearmCaliber::None
				&& Mag->Caliber != RequiredCaliber)
			{
				continue;
			}
			if (Mag->CurrentCapacity >= Mag->AmmoCapacity) continue; // already full

			if (!Mag->bCycleActive)
			{
				const bool bCycleStarted = Inv->AuthorityStartLoadMagazine(
					Mag, FInventoryNetDropLocation(), nullptr, FInventoryNetDropLocation());
				if (!bCycleStarted)
				{
					continue;
				}
			}
			UE_LOG(LogTemp, Warning, TEXT("BTZBotMagTopUp: bot=%s mag=%s %d/%d"),
				Char ? *Char->GetName() : TEXT("<null>"),
				*Mag->DisplayName.ToString(),
				Mag->CurrentCapacity,
				Mag->AmmoCapacity);
			return true;
		}
		return false;
	};

	auto ScanEquipStorage = [&](EEquipmentSlotType EquipSlot) -> bool
	{
		if (UEquippableItemData* Eq = Inv->GetEquippedItem(EquipSlot))
		{
			return ConsiderArr(Inv->GetEquipmentStorageItems(Eq));
		}
		return false;
	};

	// Downtime maintenance may use any bot inventory storage.
	if (ScanEquipStorage(Vest)) return;
	if (ScanEquipStorage(Armor)) return;
	if (UEquippableItemData* ArmorItem = Inv->GetEquippedItem(Armor))
	{
		for (const FInstalledArmorMod& InstalledMod : ArmorItem->InstalledMods)
		{
			if (UEquipModBaseItemData* ModStorage = Cast<UEquipModBaseItemData>(InstalledMod.ModItemData))
			{
				if (ConsiderArr(ModStorage->PersistentStorage)) return;
			}
		}
	}
	if (ScanEquipStorage(Belt)) return;
	if (ScanEquipStorage(Backpack)) return;
	if (ConsiderArr(Inv->BeltStorageItems)) return;
	if (ConsiderArr(Inv->BackpackItems)) return;
	if (ConsiderArr(Inv->Pocket1Items)) return;
	if (ConsiderArr(Inv->Pocket2Items)) return;
	if (ConsiderArr(Inv->Pocket3Items)) return;
	if (ConsiderArr(Inv->Pocket4Items)) return;
	{
		TArray<TObjectPtr<UInventoryItemData>> GridItems;
		GridItems.Reserve(Inv->ItemPositions.Num());
		for (const TPair<TObjectPtr<UInventoryItemData>, int32>& Pair : Inv->ItemPositions)
		{
			GridItems.Add(Pair.Key);
		}
		ConsiderArr(GridItems);
	}
}

