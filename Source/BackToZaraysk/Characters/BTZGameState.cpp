#include "BackToZaraysk/Characters/BTZGameState.h"

#include "BackToZaraysk/Time/BTZTimeLibrary.h"
#include "BackToZaraysk/Time/BTZTimeSettings.h"
#include "BackToZaraysk/Time/BTZTimeSubsystem.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

ABTZGameState::ABTZGameState()
{
	bReplicates = true;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

void ABTZGameState::BeginPlay()
{
	Super::BeginPlay();
	SetActorTickEnabled(true);
	AuthorityInitializeWorldClockIfNeeded();
}

void ABTZGameState::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Prefer UBTZTimeSubsystem as the driver; keep tick as a fallback if subsystem is unavailable.
	if (!ShouldTickWorldClock() || !HasAuthority())
	{
		return;
	}

	if (const UWorld* World = GetWorld())
	{
		if (World->GetSubsystem<class UBTZTimeSubsystem>())
		{
			return;
		}
	}

	AuthorityAdvanceWorldClock(DeltaSeconds);
}

void ABTZGameState::AuthorityAdvanceWorldClock(float DeltaSeconds)
{
	if (!HasAuthority() || DeltaSeconds <= 0.f)
	{
		return;
	}

	if (!ShouldTickWorldClock())
	{
		return;
	}

	AuthorityInitializeWorldClockIfNeeded();

	if (TimeScale <= 0.f)
	{
		return;
	}

	WorldTimeSeconds += DeltaSeconds * TimeScale;

	const UBTZTimeSettings* Settings = UBTZTimeSettings::Get();
	const float RepInterval = Settings ? FMath::Max(0.05f, Settings->ReplicateIntervalSec) : 0.25f;
	AuthorityRepAccumulator += DeltaSeconds;
	if (AuthorityRepAccumulator >= RepInterval)
	{
		AuthorityRepAccumulator = 0.f;
		ForceNetUpdate();
	}
}

void ABTZGameState::AuthorityMirrorClockFromSubsystem(float InWorldTimeSeconds, float InTimeScale, float DeltaSeconds)
{
	if (!HasAuthority())
	{
		return;
	}

	WorldTimeSeconds = FMath::Max(0.f, InWorldTimeSeconds);
	TimeScale = FMath::Max(0.f, InTimeScale);
	bWorldClockInitialized = true;

	const UBTZTimeSettings* Settings = UBTZTimeSettings::Get();
	const float RepInterval = Settings ? FMath::Max(0.05f, Settings->ReplicateIntervalSec) : 0.25f;
	AuthorityRepAccumulator += FMath::Max(0.f, DeltaSeconds);
	if (AuthorityRepAccumulator >= RepInterval)
	{
		AuthorityRepAccumulator = 0.f;
		ForceNetUpdate();
	}
}

void ABTZGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ABTZGameState, DialogueVoteSnapshot);
	DOREPLIFETIME(ABTZGameState, NarrativeSnapshot);
	DOREPLIFETIME(ABTZGameState, WorldTimeSeconds);
	DOREPLIFETIME(ABTZGameState, TimeScale);
	DOREPLIFETIME(ABTZGameState, bWorldClockInitialized);
}

bool ABTZGameState::ShouldTickWorldClock() const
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

void ABTZGameState::AuthorityInitializeWorldClockIfNeeded()
{
	if (!HasAuthority() || bWorldClockInitialized)
	{
		return;
	}

	const UBTZTimeSettings* Settings = UBTZTimeSettings::Get();
	TimeScale = Settings ? FMath::Max(0.f, Settings->DefaultTimeScale) : 1.f;

	const float DayLen = GetDayLengthSec();
	const float StartHour = Settings ? FMath::Clamp(Settings->DefaultStartHour, 0.f, 24.f) : 8.f;
	WorldTimeSeconds = (StartHour / 24.f) * DayLen;
	bWorldClockInitialized = true;
	ForceNetUpdate();
}

float ABTZGameState::GetDayLengthSec() const
{
	const UBTZTimeSettings* Settings = UBTZTimeSettings::Get();
	return Settings ? FMath::Max(1.f, Settings->DayLengthSec) : 7200.f;
}

float ABTZGameState::GetEffectiveWorldTimeSeconds() const
{
	if (HasAuthority() || !GetWorld())
	{
		return WorldTimeSeconds;
	}

	const float Elapsed = GetWorld()->GetTimeSeconds() - ClientRecvRealTimeSeconds;
	return ClientRecvWorldTimeSeconds + FMath::Max(0.f, Elapsed) * TimeScale;
}

float ABTZGameState::GetHourOfDay() const
{
	const float DayLen = GetDayLengthSec();
	const float T = GetEffectiveWorldTimeSeconds();
	float Hour = FMath::Fmod((T / DayLen) * 24.f, 24.f);
	if (Hour < 0.f)
	{
		Hour += 24.f;
	}
	return Hour;
}

float ABTZGameState::GetDayFraction() const
{
	return GetHourOfDay() / 24.f;
}

int32 ABTZGameState::GetDayIndex() const
{
	const float DayLen = GetDayLengthSec();
	return FMath::FloorToInt(GetEffectiveWorldTimeSeconds() / DayLen);
}

EBTZDayPhase ABTZGameState::GetDayPhase() const
{
	return UBTZTimeLibrary::ResolveDayPhase(GetHourOfDay());
}

void ABTZGameState::AuthoritySetTimeScale(float NewScale)
{
	if (!HasAuthority())
	{
		return;
	}
	TimeScale = FMath::Max(0.f, NewScale);
	ForceNetUpdate();
}

void ABTZGameState::AuthoritySetHourOfDay(float Hour)
{
	if (!HasAuthority())
	{
		return;
	}

	AuthorityInitializeWorldClockIfNeeded();

	const float DayLen = GetDayLengthSec();
	const float ClampedHour = FMath::Fmod(FMath::Max(0.f, Hour), 24.f);
	const int32 Day = GetDayIndex();
	WorldTimeSeconds = (static_cast<float>(Day) * DayLen) + (ClampedHour / 24.f) * DayLen;
	ClientRecvWorldTimeSeconds = WorldTimeSeconds;
	ClientRecvRealTimeSeconds = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	ForceNetUpdate();
}

void ABTZGameState::AuthoritySetWorldTimeSeconds(float NewWorldTimeSeconds)
{
	if (!HasAuthority())
	{
		return;
	}
	WorldTimeSeconds = FMath::Max(0.f, NewWorldTimeSeconds);
	bWorldClockInitialized = true;
	ForceNetUpdate();
}

void ABTZGameState::OnRep_DialogueVoteSnapshot()
{
}

void ABTZGameState::OnRep_NarrativeSnapshot()
{
}

void ABTZGameState::OnRep_WorldTimeSeconds()
{
	ClientRecvWorldTimeSeconds = WorldTimeSeconds;
	ClientRecvRealTimeSeconds = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
}

void ABTZGameState::AuthoritySetDialogueVoteSnapshot(const FBTZDialogueVoteSnapshot& Snapshot)
{
	if (!HasAuthority())
	{
		return;
	}
	DialogueVoteSnapshot = Snapshot;
	ForceNetUpdate();
}

void ABTZGameState::AuthorityClearDialogueVoteSnapshot()
{
	if (!HasAuthority())
	{
		return;
	}
	DialogueVoteSnapshot = FBTZDialogueVoteSnapshot();
	ForceNetUpdate();
}

void ABTZGameState::AuthoritySetNarrativeSnapshot(const FBTZNarrativeReplicatedSnapshot& Snapshot)
{
	if (!HasAuthority())
	{
		return;
	}
	NarrativeSnapshot = Snapshot;
	ForceNetUpdate();
}
