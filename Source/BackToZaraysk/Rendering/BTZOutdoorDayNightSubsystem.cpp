#include "BackToZaraysk/Rendering/BTZOutdoorDayNightSubsystem.h"

#include "BackToZaraysk/Rendering/BTZOutdoorAtmosphere.h"
#include "BackToZaraysk/Rendering/BTZOutdoorVisualSettings.h"
#include "BackToZaraysk/Time/BTZTimeLibrary.h"
#include "BackToZaraysk/Time/BTZTimeSubsystem.h"
#include "BackToZaraysk/Time/BTZTimeTypes.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

DEFINE_LOG_CATEGORY_STATIC(LogBTZDayNight, Log, All);

void UBTZOutdoorDayNightSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UBTZOutdoorDayNightSubsystem::Deinitialize()
{
	CachedAtmosphere = nullptr;
	bAtmosphereInitialized = false;
	Super::Deinitialize();
}

TStatId UBTZOutdoorDayNightSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBTZOutdoorDayNightSubsystem, STATGROUP_Tickables);
}

bool UBTZOutdoorDayNightSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UBTZOutdoorDayNightSubsystem::IsMapExcluded() const
{
	const UWorld* World = GetWorld();
	const UBTZOutdoorVisualSettings* Settings = UBTZOutdoorVisualSettings::Get();
	if (!World || !Settings)
	{
		return true;
	}

	FString MapName = World->GetMapName();
	MapName.RemoveFromStart(World->StreamingLevelsPrefix);
	for (const FString& Excluded : Settings->ExcludedMapNameSubstrings)
	{
		if (!Excluded.IsEmpty() && MapName.Contains(Excluded, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

bool UBTZOutdoorDayNightSubsystem::ShouldRun() const
{
	const UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		return false;
	}
	if (World->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}

	const UBTZOutdoorVisualSettings* Settings = UBTZOutdoorVisualSettings::Get();
	if (!Settings || !Settings->bEnableDayNightCycle || !Settings->bAutoSpawnAtmosphereActor)
	{
		return false;
	}

	return !IsMapExcluded();
}

ABTZOutdoorAtmosphere* UBTZOutdoorDayNightSubsystem::EnsureAtmosphere()
{
	if (CachedAtmosphere && IsValid(CachedAtmosphere))
	{
		return CachedAtmosphere;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	TArray<AActor*> Existing;
	UGameplayStatics::GetAllActorsOfClass(World, ABTZOutdoorAtmosphere::StaticClass(), Existing);
	for (AActor* Actor : Existing)
	{
		if (ABTZOutdoorAtmosphere* Atmos = Cast<ABTZOutdoorAtmosphere>(Actor))
		{
			CachedAtmosphere = Atmos;
			return Atmos;
		}
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient;
	CachedAtmosphere = World->SpawnActor<ABTZOutdoorAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (CachedAtmosphere)
	{
		UE_LOG(LogBTZDayNight, Display, TEXT("[BTZ ToD] Spawned ABTZOutdoorAtmosphere on map '%s'"), *World->GetMapName());
	}
	else
	{
		UE_LOG(LogBTZDayNight, Warning, TEXT("[BTZ ToD] Failed to spawn ABTZOutdoorAtmosphere"));
	}
	return CachedAtmosphere;
}

void UBTZOutdoorDayNightSubsystem::DrawDebug(float Hour) const
{
	const UBTZOutdoorVisualSettings* Settings = UBTZOutdoorVisualSettings::Get();
	if (!Settings || !Settings->bDrawDayNightDebug)
	{
		return;
	}

	const EBTZDayPhase Phase = UBTZTimeLibrary::ResolveDayPhase(Hour);
	const TCHAR* PhaseName = TEXT("?");
	switch (Phase)
	{
	case EBTZDayPhase::Night: PhaseName = TEXT("Night"); break;
	case EBTZDayPhase::Dawn: PhaseName = TEXT("Dawn"); break;
	case EBTZDayPhase::Day: PhaseName = TEXT("Day"); break;
	case EBTZDayPhase::Dusk: PhaseName = TEXT("Dusk"); break;
	}

	const bool bHasAtmos = CachedAtmosphere && IsValid(CachedAtmosphere);
	const UBTZTimeSubsystem* TimeSys = UBTZTimeSubsystem::Get(this);
	const float Scale = TimeSys ? TimeSys->GetTimeScale() : 0.f;
	const FString Line = FString::Printf(
		TEXT("[BTZ ToD] Hour=%.2f  Phase=%s  Atmosphere=%s  Scale=%.1f  Map=%s"),
		Hour,
		PhaseName,
		bHasAtmos ? TEXT("OK") : TEXT("MISSING"),
		Scale,
		GetWorld() ? *GetWorld()->GetMapName() : TEXT("?"));

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(97101, 0.f, FColor::Cyan, Line);
	}
}

void UBTZOutdoorDayNightSubsystem::Tick(float DeltaTime)
{
	if (!ShouldRun())
	{
		return;
	}

	if (!bLoggedBoot)
	{
		bLoggedBoot = true;
		UE_LOG(LogBTZDayNight, Display,
			TEXT("[BTZ ToD] DayNight subsystem active | DayNight=%d Debug=%d Map=%s"),
			UBTZOutdoorVisualSettings::Get()->bEnableDayNightCycle ? 1 : 0,
			UBTZOutdoorVisualSettings::Get()->bDrawDayNightDebug ? 1 : 0,
			*GetWorld()->GetMapName());
	}

	const UBTZOutdoorVisualSettings* Settings = UBTZOutdoorVisualSettings::Get();
	const float Interval = Settings ? FMath::Max(0.05f, Settings->DayNightUpdateIntervalSec) : 0.1f;

	UpdateAccumulator += DeltaTime;
	DebugLogAccumulator += DeltaTime;

	const float Hour = UBTZTimeLibrary::GetHourOfDay(this);
	DrawDebug(Hour);

	if (DebugLogAccumulator >= 1.f)
	{
		DebugLogAccumulator = 0.f;
		UE_LOG(LogBTZDayNight, Display, TEXT("[BTZ ToD] Hour=%.2f Atmosphere=%s"),
			Hour,
			(CachedAtmosphere && IsValid(CachedAtmosphere)) ? TEXT("OK") : TEXT("MISSING"));
	}

	if (UpdateAccumulator < Interval)
	{
		return;
	}
	UpdateAccumulator = 0.f;

	if (ABTZOutdoorAtmosphere* Atmos = EnsureAtmosphere())
	{
		if (!bAtmosphereInitialized)
		{
			Atmos->ApplyBTZOutdoorVisuals();
			Atmos->ApplyTimeOfDayFromWorldClock(true);
			bAtmosphereInitialized = true;
		}
		else
		{
			Atmos->ApplyTimeOfDayFromWorldClock(false);
		}
	}
}
