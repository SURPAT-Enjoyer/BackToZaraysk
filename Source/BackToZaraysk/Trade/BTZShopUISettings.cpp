#include "BackToZaraysk/Trade/BTZShopUISettings.h"

UBTZShopUISettings::UBTZShopUISettings()
{
	CategoryName = TEXT("BackToZaraysk");
	SectionName = TEXT("Shop UI");

	LayoutPlaceholderTexture = TSoftObjectPtr<UTexture2D>(
		FSoftObjectPath(TEXT("/Game/BackToZaraysk/Core/Data/Textures/UI/UI_Trade_Window.UI_Trade_Window")));
}

const UBTZShopUISettings* UBTZShopUISettings::Get()
{
	return GetDefault<UBTZShopUISettings>();
}
