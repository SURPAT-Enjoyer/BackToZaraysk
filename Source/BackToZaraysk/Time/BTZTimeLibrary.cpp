#include "BackToZaraysk/Time/BTZTimeLibrary.h"

#include "BackToZaraysk/Characters/BTZGameState.h"
#include "BackToZaraysk/Time/BTZTimeSettings.h"
#include "BackToZaraysk/Time/BTZTimeSubsystem.h"
#include "Engine/World.h"

ABTZGameState* UBTZTimeLibrary::GetBTZGameState(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}
	const UWorld* World = WorldContextObject->GetWorld();
	return World ? World->GetGameState<ABTZGameState>() : nullptr;
}

static UBTZTimeSubsystem* GetTimeSubsystem(const UObject* WorldContextObject)
{
	return UBTZTimeSubsystem::Get(WorldContextObject);
}

float UBTZTimeLibrary::GetDayLengthSec(const UObject* WorldContextObject)
{
	if (const UBTZTimeSubsystem* Time = GetTimeSubsystem(WorldContextObject))
	{
		return Time->GetDayLengthSec();
	}
	if (const ABTZGameState* GS = GetBTZGameState(WorldContextObject))
	{
		return GS->GetDayLengthSec();
	}
	const UBTZTimeSettings* Settings = UBTZTimeSettings::Get();
	return Settings ? FMath::Max(1.f, Settings->DayLengthSec) : 7200.f;
}

float UBTZTimeLibrary::GetHourOfDay(const UObject* WorldContextObject)
{
	// Prefer world TimeSubsystem — works even when BP GameMode uses default AGameState.
	if (UBTZTimeSubsystem* Time = GetTimeSubsystem(WorldContextObject))
	{
		Time->EnsureInitialized();
		return Time->GetHourOfDay();
	}
	if (const ABTZGameState* GS = GetBTZGameState(WorldContextObject))
	{
		return GS->GetHourOfDay();
	}
	const UBTZTimeSettings* Settings = UBTZTimeSettings::Get();
	return Settings ? Settings->DefaultStartHour : 8.f;
}

float UBTZTimeLibrary::GetDayFraction(const UObject* WorldContextObject)
{
	if (UBTZTimeSubsystem* Time = GetTimeSubsystem(WorldContextObject))
	{
		Time->EnsureInitialized();
		return Time->GetDayFraction();
	}
	if (const ABTZGameState* GS = GetBTZGameState(WorldContextObject))
	{
		return GS->GetDayFraction();
	}
	return GetHourOfDay(WorldContextObject) / 24.f;
}

int32 UBTZTimeLibrary::GetDayIndex(const UObject* WorldContextObject)
{
	if (UBTZTimeSubsystem* Time = GetTimeSubsystem(WorldContextObject))
	{
		Time->EnsureInitialized();
		return Time->GetDayIndex();
	}
	if (const ABTZGameState* GS = GetBTZGameState(WorldContextObject))
	{
		return GS->GetDayIndex();
	}
	return 0;
}

EBTZDayPhase UBTZTimeLibrary::GetDayPhase(const UObject* WorldContextObject)
{
	return ResolveDayPhase(GetHourOfDay(WorldContextObject));
}

bool UBTZTimeLibrary::IsNight(const UObject* WorldContextObject)
{
	return GetDayPhase(WorldContextObject) == EBTZDayPhase::Night;
}

EBTZDayPhase UBTZTimeLibrary::ResolveDayPhase(float HourOfDay)
{
	const float Hour = FMath::Fmod(FMath::Max(0.f, HourOfDay), 24.f);
	const UBTZTimeSettings* Settings = UBTZTimeSettings::Get();
	const float Dawn = Settings ? Settings->DawnStartHour : 5.5f;
	const float Day = Settings ? Settings->DayStartHour : 7.5f;
	const float Dusk = Settings ? Settings->DuskStartHour : 18.5f;
	const float Night = Settings ? Settings->NightStartHour : 21.f;

	if (Hour >= Dawn && Hour < Day)
	{
		return EBTZDayPhase::Dawn;
	}
	if (Hour >= Day && Hour < Dusk)
	{
		return EBTZDayPhase::Day;
	}
	if (Hour >= Dusk && Hour < Night)
	{
		return EBTZDayPhase::Dusk;
	}
	return EBTZDayPhase::Night;
}

void UBTZTimeLibrary::AuthoritySetTimeScale(const UObject* WorldContextObject, float NewScale)
{
	if (UBTZTimeSubsystem* Time = GetTimeSubsystem(WorldContextObject))
	{
		Time->SetTimeScale(NewScale);
		return;
	}
	if (ABTZGameState* GS = GetBTZGameState(WorldContextObject))
	{
		GS->AuthoritySetTimeScale(NewScale);
	}
}

void UBTZTimeLibrary::AuthoritySetHourOfDay(const UObject* WorldContextObject, float Hour)
{
	if (UBTZTimeSubsystem* Time = GetTimeSubsystem(WorldContextObject))
	{
		Time->SetHourOfDay(Hour);
		return;
	}
	if (ABTZGameState* GS = GetBTZGameState(WorldContextObject))
	{
		GS->AuthoritySetHourOfDay(Hour);
	}
}

void UBTZTimeLibrary::AuthoritySkipToHour(const UObject* WorldContextObject, float Hour)
{
	AuthoritySetHourOfDay(WorldContextObject, Hour);
}

void UBTZTimeLibrary::AuthorityAdvanceByGameMinutes(const UObject* WorldContextObject, float GameMinutes)
{
	if (UBTZTimeSubsystem* Time = GetTimeSubsystem(WorldContextObject))
	{
		Time->AdvanceByGameMinutes(GameMinutes);
	}
}
