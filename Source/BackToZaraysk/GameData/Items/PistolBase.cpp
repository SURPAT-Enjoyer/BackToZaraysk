#include "PistolBase.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "WeaponBase.h"

APistolBase::APistolBase()
{
	ItemClass = UPistolBaseItemData::StaticClass();
}

void APistolBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	EnsureHolsterOnItemInstance();
}

void APistolBase::BeginPlay()
{
	Super::BeginPlay();
	EnsureHolsterOnItemInstance();
}

void APistolBase::EnsureHolsterOnItemInstance()
{
	if (UPistolBaseItemData* Pd = Cast<UPistolBaseItemData>(ItemInstance))
	{
		Pd->EquipmentSlot = Holster;
		AWeaponBase::ApplyWeaponSlotToEquippableData(Pd, Holster, this);
	}
}
