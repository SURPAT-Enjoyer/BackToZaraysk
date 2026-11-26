#include "BackToZaraysk/Time/BTZTimeSubsystem.h"

#include "BackToZaraysk/Characters/BTZGameState.h"
#include "BackToZaraysk/Core/BTZGameInstance.h"
#include "BackToZaraysk/Time/BTZTimeLibrary.h"
#include "BackToZaraysk/Time/BTZTimeSettings.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

DEFINE_LOG_CATEGORY_STATIC(LogBTZTime, Log, All);

void UBTZTimeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UBTZTimeSubsystem::Deinitialize()
{
	PersistClockToGameInstance();
	bInitialized = false;
	Super::Deinitialize();
}

TStatId UBTZTimeSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBTZTimeSubsystem, STATGROUP_Tickables);
}

bool UBTZTimeSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

UBTZTimeSubsystem* UBTZTimeSubsystem::Get(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	const UWorld* World = WorldContext->GetWorld();
	return World ? World->GetSubsystem<UBTZTimeSubsystem>() : nullptr;
}

bool UBTZTimeSubsystem::ShouldAdvanceClock() const
{
	const UBTZTimeSettings* Settings = UBTZTimeSettings::Get();
	if (!Settings || !Settings->bEnableWorldClock)
	{
		return false;
	}

	const UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		return false;
	}

	if (World->GetNetMode() == NM_Client)
	{
		return false;
	}

	if (Settings->bPauseWhenGamePaused && UGameplayStatics::IsGamePaused(World))
	{
		return false;
	}

	FString MapName = World->GetMapName();
	MapName.RemoveFromStart(World->StreamingLevelsPrefix);
	for (const FString& Excluded : Settings->ExcludedMapNameSubstrings)
	{
		if (!Excluded.IsEmpty() && MapName.Contains(Excluded, ESearchCase::IgnoreCase))
		{
			return false;
		}
	}

	return true;
}

float UBTZTimeSubsystem::GetDayLengthSec() const
{
	const UBTZTimeSettings* Settings = UBTZTimeSettings::Get();
	return Settings ? FMath::Max(1.f, Settings->DayLengthSec) : 7200.f;
}

float UBTZTimeSubsystem::GetHourOfDay() const
{
	const float DayLen = GetDayLengthSec();
	float Hour = FMath::Fmod((WorldTimeSeconds / DayLen) * 24.f, 24.f);
	if (Hour < 0.f)
	{
		Hour += 24.f;
	}
	return Hour;
}

float UBTZTimeSubsystem::GetDayFraction() const
{
	return GetHourOfDay() / 24.f;
}

int32 UBTZTimeSubsystem::GetDayIndex() const
{
	return FMath::FloorToInt(WorldTimeSeconds / GetDayLengthSec());
}

EBTZDayPhase UBTZTimeSubsystem::GetDayPhase() const
{
	return UBTZTimeLibrary::ResolveDayPhase(GetHourOfDay());
}

void UBTZTimeSubsystem::EnsureInitialized()
{
	InitializeClockIfNeeded();
}

void UBTZTimeSubsystem::InitializeClockIfNeeded()
{
	if (bInitialized)
	{
		return;
	}

	const UBTZTimeSettings* Settings = UBTZTimeSettings::Get();
	TimeScale = Settings ? FMath::Max(0.f, Settings->DefaultTimeScale) : 1.f;

	bool bRestored = false;
	if (UWorld* World = GetWorld())
	{
		if (UBTZGameInstance* GI = World->GetGameInstance<UBTZGameInstance>())
		{
			float RestoredTime = 0.f;
			float RestoredScale = 1.f;
			if (GI->TryConsumePersistedWorldClock(RestoredTime, RestoredScale))
			{
				WorldTimeSeconds = FMath::Max(0.f, RestoredTime);
				TimeScale = FMath::Max(0.f, RestoredScale);
				bRestored = true;
			}
		}
	}

	if (!bRestored)
	{
		const float StartHour = Settings ? FMath::Clamp(Settings->DefaultStartHour, 0.f, 24.f) : 8.f;
		WorldTimeSeconds = (StartHour / 24.f) * GetDayLengthSec();
	}

	bInitialized = true;

	UE_LOG(LogBTZTime, Display,
		TEXT("[BTZ Time] Clock init | Hour=%.2f DayLen=%.1fs Scale=%.2f Restored=%d Map=%s"),
		GetHourOfDay(),
		GetDayLengthSec(),
		TimeScale,
		bRestored ? 1 : 0,
		GetWorld() ? *GetWorld()->GetMapName() : TEXT("?"));

	SyncToGameStateIfPresent();
}

void UBTZTimeSubsystem::PersistClockToGameInstance() const
{
	if (!bInitialized || !ShouldAdvanceClock())
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		return;
	}

	if (UBTZGameInstance* GI = World->GetGameInstance<UBTZGameInstance>())
	{
		GI->PersistWorldClock(WorldTimeSeconds, TimeScale);
	}
}

void UBTZTimeSubsystem::SyncToGameStateIfPresent()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (ABTZGameState* GS = World->GetGameState<ABTZGameState>())
	{
		GS->AuthoritySetWorldTimeSeconds(WorldTimeSeconds);
		GS->AuthoritySetTimeScale(TimeScale);
	}
}

void UBTZTimeSubsystem::SetTimeScale(float NewScale)
{
	TimeScale = FMath::Max(0.f, NewScale);
	if (ABTZGameState* GS = GetWorld() ? GetWorld()->GetGameState<ABTZGameState>() : nullptr)
	{
		GS->AuthoritySetTimeScale(TimeScale);
	}
}

void UBTZTimeSubsystem::SetHourOfDay(float Hour)
{
	InitializeClockIfNeeded();
	const float DayLen = GetDayLengthSec();
	const float ClampedHour = FMath::Fmod(FMath::Max(0.f, Hour), 24.f);
	const int32 Day = GetDayIndex();
	WorldTimeSeconds = (static_cast<float>(Day) * DayLen) + (ClampedHour / 24.f) * DayLen;
	SyncToGameStateIfPresent();
}

void UBTZTimeSubsystem::SetWorldTimeSeconds(float NewWorldTimeSeconds)
{
	WorldTimeSeconds = FMath::Max(0.f, NewWorldTimeSeconds);
	bInitialized = true;
	SyncToGameStateIfPresent();
}

void UBTZTimeSubsystem::AdvanceByGameMinutes(float GameMinutes)
{
	if (GameMinutes <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	InitializeClockIfNeeded();
	const float DayLen = GetDayLengthSec();
	WorldTimeSeconds += (GameMinutes / (24.f * 60.f)) * DayLen;
	SyncToGameStateIfPresent();
	PersistClockToGameInstance();

	UE_LOG(LogBTZTime, Display,
		TEXT("[BTZ Time] Advanced +%.1f game minutes → Hour=%.2f Day=%d"),
		GameMinutes,
		GetHourOfDay(),
		GetDayIndex());
}

void UBTZTimeSubsystem::Tick(float DeltaTime)
{
	if (!ShouldAdvanceClock())
	{
		return;
	}

	InitializeClockIfNeeded();

	if (TimeScale > 0.f)
	{
		WorldTimeSeconds += DeltaTime * TimeScale;
	}

	if (ABTZGameState* GS = GetWorld() ? GetWorld()->GetGameState<ABTZGameState>() : nullptr)
	{
		GS->AuthorityMirrorClockFromSubsystem(WorldTimeSeconds, TimeScale, DeltaTime);
	}
}
