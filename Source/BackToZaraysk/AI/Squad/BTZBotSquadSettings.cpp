#include "BTZBotSquadSettings.h"

UBTZBotSquadSettings::UBTZBotSquadSettings()
{
	CategoryName = TEXT("Game");
	SectionName = TEXT("BTZ Bot Squad");
}

const UBTZBotSquadSettings* UBTZBotSquadSettings::Get()
{
	return GetDefault<UBTZBotSquadSettings>();
}

float UBTZBotSquadSettings::GetAggressionMultiplierForAliveCount(const int32 AliveCount) const
{
	switch (FMath::Clamp(AliveCount, 1, 5))
	{
	case 1: return AggressionMulAt1;
	case 2: return AggressionMulAt2;
	case 3: return AggressionMulAt3;
	case 4: return AggressionMulAt4;
	default: return AggressionMulAt5;
	}
}

float UBTZBotSquadSettings::GetCautionDivisorForAliveCount(const int32 AliveCount) const
{
	switch (FMath::Clamp(AliveCount, 1, 5))
	{
	case 1: return CautionDivisorAt1;
	case 2: return CautionDivisorAt2;
	case 3: return CautionDivisorAt3;
	case 4: return CautionDivisorAt4;
	default: return CautionDivisorAt5;
	}
}
