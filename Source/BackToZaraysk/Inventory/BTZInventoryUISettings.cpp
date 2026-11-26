#include "BackToZaraysk/Inventory/BTZInventoryUISettings.h"

UBTZInventoryUISettings::UBTZInventoryUISettings()
{
	CategoryName = TEXT("BackToZaraysk");
	SectionName = TEXT("Inventory UI");

	LayoutPlaceholderTexture = TSoftObjectPtr<UTexture2D>(
		FSoftObjectPath(TEXT("/Game/BackToZaraysk/Core/Data/Textures/UI/UI_Inventory.UI_Inventory")));
}

const UBTZInventoryUISettings* UBTZInventoryUISettings::Get()
{
	return GetDefault<UBTZInventoryUISettings>();
}
