#include "FirearmBase.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#if WITH_EDITOR
#include "UObject/UnrealType.h"
#endif

AFirearmBase::AFirearmBase()
{
	ItemClass = UFirearmBaseItemData::StaticClass();
}

void AFirearmBase::BeginPlay()
{
	Super::BeginPlay();
	ApplyFirearmDefaultsToItemInstance();
}

void AFirearmBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyFirearmDefaultsToItemInstance();
}

void AFirearmBase::SyncActorDefaultsToItemInstance_Impl()
{
	Super::SyncActorDefaultsToItemInstance_Impl();
	ApplyFirearmDefaultsToItemInstance();
}

void AFirearmBase::ApplyFirearmDefaultsToItemInstance()
{
	// Clamp chamber fill to capacity (requested behavior).
	// Do this unconditionally so it works for placed actors in-editor too (even before ItemInstance exists).
	ChamberCapacity = FMath::Max(1, ChamberCapacity);
	CurrentChamberCapacity = FMath::Clamp(CurrentChamberCapacity, 0, ChamberCapacity);
	CurrentHeat = FMath::Clamp(CurrentHeat, 0.f, 100.f);
	HeatFactor = FMath::Clamp(HeatFactor, 0.f, 100.f);
	WearoutFactor = FMath::Max(0.f, WearoutFactor);
	WearoutChance = FMath::Clamp(WearoutChance, 0.f, 1.f);

	if (UFirearmBaseItemData* Fd = Cast<UFirearmBaseItemData>(ItemInstance))
	{
		Fd->Caliber = Caliber;
		Fd->VerticalRecoil = VerticalRecoil;
		Fd->HorizontalRecoil = HorizontalRecoil;
		Fd->AccuracyMoa = AccuracyMoa;
		Fd->Ergonomics = Ergonomics;
		Fd->Rapidity = Rapidity;
		Fd->JamRate = FMath::Max(0.f, JamRate);
		Fd->WearoutFactor = WearoutFactor;
		Fd->WearoutChance = WearoutChance;
		Fd->Chambers = FMath::Max(0, Chambers);
		Fd->ChamberCapacity = ChamberCapacity;
		// Sync current chamber fill for inventory/replication.
		const int32 TotalCap = FMath::Max(0, Fd->Chambers) * FMath::Max(1, Fd->ChamberCapacity);
		Fd->CurrentChamberCapacity = FMath::Clamp(CurrentChamberCapacity, 0, TotalCap);
		Fd->SightingRangeM = SightingRangeM;
		Fd->EffectiveRangeM = EffectiveRangeM;
		Fd->MaxRangeM = FMath::Max(0, MaxRangeM);
		Fd->MuzzleVelocityMps = MuzzleVelocityMps;
		Fd->TwistRateMmPerTurn = FMath::Max(0.f, TwistRateMmPerTurn);
		Fd->ConditionPercent = ConditionPercent;
		Fd->bBoltAction = bBoltAction;
		Fd->bSemiAuto = bSemiAuto;
		Fd->bFullAuto = bFullAuto;
		Fd->bBurstFire = bBurstFire;
		Fd->BurstShotsPerPull = BurstShotsPerPull;
		Fd->CurrentHeat = CurrentHeat;
		Fd->HeatFactor = HeatFactor;

		// If current fire mode is invalid for this firearm, normalize it.
		if (Fd->bBoltAction)
		{
			Fd->CurrentFireMode = EFirearmFireMode::BoltAction;
		}
		else
		{
			const bool bAny = (Fd->bSemiAuto || Fd->bFullAuto || Fd->bBurstFire);
			if (!bAny)
			{
				Fd->CurrentFireMode = EFirearmFireMode::SemiAuto;
			}
			else
			{
				if (Fd->CurrentFireMode == EFirearmFireMode::BoltAction)
				{
					Fd->CurrentFireMode = Fd->bSemiAuto ? EFirearmFireMode::SemiAuto
						: (Fd->bBurstFire ? EFirearmFireMode::Burst : EFirearmFireMode::FullAuto);
				}
				if (Fd->CurrentFireMode == EFirearmFireMode::SemiAuto && !Fd->bSemiAuto)
				{
					Fd->CurrentFireMode = Fd->bBurstFire ? EFirearmFireMode::Burst : EFirearmFireMode::FullAuto;
				}
				if (Fd->CurrentFireMode == EFirearmFireMode::Burst && !Fd->bBurstFire)
				{
					Fd->CurrentFireMode = Fd->bFullAuto ? EFirearmFireMode::FullAuto : EFirearmFireMode::SemiAuto;
				}
				if (Fd->CurrentFireMode == EFirearmFireMode::FullAuto && !Fd->bFullAuto)
				{
					Fd->CurrentFireMode = Fd->bBurstFire ? EFirearmFireMode::Burst : EFirearmFireMode::SemiAuto;
				}
			}
		}
	}
}

#if WITH_EDITOR
void AFirearmBase::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	const FName Prop = PropertyChangedEvent.Property ? PropertyChangedEvent.Property->GetFName() : NAME_None;

	// Keep chamber values valid while editing in Details.
	if (Prop == GET_MEMBER_NAME_CHECKED(AFirearmBase, ChamberCapacity) ||
		Prop == GET_MEMBER_NAME_CHECKED(AFirearmBase, CurrentChamberCapacity))
	{
		ChamberCapacity = FMath::Max(1, ChamberCapacity);
		CurrentChamberCapacity = FMath::Clamp(CurrentChamberCapacity, 0, ChamberCapacity);
	}
	if (Prop == GET_MEMBER_NAME_CHECKED(AFirearmBase, HeatFactor))
	{
		HeatFactor = FMath::Clamp(HeatFactor, 0.f, 100.f);
	}

	if (Prop == GET_MEMBER_NAME_CHECKED(AFirearmBase, bBoltAction))
	{
		if (bBoltAction)
		{
			bSemiAuto = false;
			bFullAuto = false;
			bBurstFire = false;
		}
	}
	else if (Prop == GET_MEMBER_NAME_CHECKED(AFirearmBase, bSemiAuto) ||
		Prop == GET_MEMBER_NAME_CHECKED(AFirearmBase, bFullAuto) ||
		Prop == GET_MEMBER_NAME_CHECKED(AFirearmBase, bBurstFire))
	{
		if (bSemiAuto || bFullAuto || bBurstFire)
		{
			bBoltAction = false;
		}
	}

	// Push editor changes into ItemInstance so previews/UI stay consistent.
	ApplyFirearmDefaultsToItemInstance();
}
#endif
