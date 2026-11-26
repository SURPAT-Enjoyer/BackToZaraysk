#include "BackToZaraysk/Inventory/LootSearch/BTZLootSearchSettings.h"

UBTZLootSearchSettings::UBTZLootSearchSettings()
{
	CategoryName = TEXT("Game");
}

const UBTZLootSearchSettings* UBTZLootSearchSettings::Get()
{
	return GetDefault<UBTZLootSearchSettings>();
}
