#include "AmmoBase.h"

#include "BackToZaraysk/Inventory/InventoryItemData.h"

AAmmoBase::AAmmoBase()
{
	ItemClass = UAmmoBaseItemData::StaticClass();
}

void AAmmoBase::BeginPlay()
{
	Super::BeginPlay();
	ApplyAmmoPropertiesToItemInstance();
}

void AAmmoBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyAmmoPropertiesToItemInstance();
}

#if WITH_EDITOR
void AAmmoBase::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	ApplyAmmoPropertiesToItemInstance();
}
#endif

void AAmmoBase::SyncActorDefaultsToItemInstance_Impl()
{
	Super::SyncActorDefaultsToItemInstance_Impl();
	ApplyAmmoPropertiesToItemInstance();
}

void AAmmoBase::SanitizeAmmoProperties()
{
	MaxStack = FMath::Max(1, MaxStack);
	CurrentStack = FMath::Clamp(CurrentStack, 0, MaxStack);
	Pieces = FMath::Max(1, Pieces);
	MuzzleVelocity = FMath::Max(0.f, MuzzleVelocity);
	AddHeat = FMath::Clamp(AddHeat, 0.f, 100.f);
	BulletDiameterMm = FMath::Max(0.001f, BulletDiameterMm);
	BulletLengthMm = FMath::Max(0.001f, BulletLengthMm);
	MagnusCoef = FMath::Max(0.f, MagnusCoef);
	BallisticCoefficient = FMath::Max(0.f, BallisticCoefficient);
	RicochetEnergyLoss = FMath::Clamp(RicochetEnergyLoss, 0.f, 1.f);
	PenetrationMmRHA = FMath::Max(0.f, PenetrationMmRHA);
	PenetrationEnergyLossPerCm = FMath::Max(0.f, PenetrationEnergyLossPerCm);

	auto Clamp01 = [](float& V) { V = FMath::Clamp(V, 0.f, 1.f); };
	Clamp01(FragmentationChance);
	Clamp01(BleedingChance);
	Clamp01(FractureChance);
	Clamp01(ContusionChance);
	Clamp01(RicochetChance);
	Clamp01(JamChance);
	Clamp01(WearoutChance);
}

void AAmmoBase::ApplyAmmoPropertiesToItemInstance()
{
	SanitizeAmmoProperties();

	UAmmoBaseItemData* AmmoData = Cast<UAmmoBaseItemData>(ItemInstance);
	if (!AmmoData)
	{
		return;
	}

	AmmoData->Caliber = Caliber;
	AmmoData->bTracer = bTracer;
	AmmoData->BulletDiameterMm = BulletDiameterMm;
	AmmoData->BulletLengthMm = BulletLengthMm;
	AmmoData->MagnusCoef = MagnusCoef;
	AmmoData->BallisticModel = BallisticModel;
	AmmoData->BallisticCoefficient = BallisticCoefficient;
	AmmoData->RicochetMinAngleDeg = RicochetMinAngleDeg;
	AmmoData->RicochetMaxAngleDeg = RicochetMaxAngleDeg;
	AmmoData->RicochetEnergyLoss = RicochetEnergyLoss;
	AmmoData->PenetrationMmRHA = PenetrationMmRHA;
	AmmoData->PenetrationEnergyLossPerCm = PenetrationEnergyLossPerCm;
	AmmoData->MaxStack = MaxStack;
	AmmoData->CurrentStack = CurrentStack;
	AmmoData->DamageHuman = DamageHuman;
	AmmoData->DamageMonster = DamageMonster;
	AmmoData->DamageArmor = DamageArmor;
	AmmoData->Penetration = Penetration;
	AmmoData->FragmentationChance = FragmentationChance;
	AmmoData->FragmentationAmount = FragmentationAmount;
	AmmoData->Pieces = Pieces;
	AmmoData->BleedingChance = BleedingChance;
	AmmoData->FractureChance = FractureChance;
	AmmoData->ContusionChance = ContusionChance;
	AmmoData->RicochetChance = RicochetChance;
	AmmoData->JamChance = JamChance;
	AmmoData->WearoutChance = WearoutChance;
	AmmoData->WearoutFactor = WearoutFactor;
	AmmoData->AddRecoil = AddRecoil;
	AmmoData->AddAccuracy = AddAccuracy;
	AmmoData->AddRapidity = AddRapidity;
	AmmoData->MuzzleVelocity = MuzzleVelocity;
	AmmoData->AddHeat = AddHeat;
}
