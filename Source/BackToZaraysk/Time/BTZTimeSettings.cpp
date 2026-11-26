#include "BackToZaraysk/Time/BTZTimeSettings.h"

UBTZTimeSettings::UBTZTimeSettings()
{
	CategoryName = TEXT("BackToZaraysk");
	SectionName = TEXT("Time");

	ExcludedMapNameSubstrings = {
		TEXT("MainMenu"),
		TEXT("Menu"),
	};
}

const UBTZTimeSettings* UBTZTimeSettings::Get()
{
	return GetDefault<UBTZTimeSettings>();
}
