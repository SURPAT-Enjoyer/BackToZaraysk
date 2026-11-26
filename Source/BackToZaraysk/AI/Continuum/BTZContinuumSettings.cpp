#include "BTZContinuumSettings.h"

UBTZContinuumSettings::UBTZContinuumSettings()
{
	CategoryName = TEXT("Game");
	SectionName = TEXT("BTZ Continuum");
}

const UBTZContinuumSettings* UBTZContinuumSettings::Get()
{
	return GetDefault<UBTZContinuumSettings>();
}
