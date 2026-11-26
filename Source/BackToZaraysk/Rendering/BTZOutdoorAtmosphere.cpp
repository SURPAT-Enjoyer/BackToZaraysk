#include "BackToZaraysk/Rendering/BTZOutdoorAtmosphere.h"

#include "BackToZaraysk/Rendering/BTZOutdoorVisualLibrary.h"
#include "BackToZaraysk/Rendering/BTZOutdoorVisualSettings.h"
#include "BackToZaraysk/Time/BTZTimeLibrary.h"
#include "BackToZaraysk/Time/BTZTimeTypes.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace BTZOutdoorTags
{
	static const FName AtmosphereActor(TEXT("BTZ_Outdoor_Atmosphere"));
	static const FName Fog(TEXT("BTZ_Outdoor_Fog"));
	static const FName Sun(TEXT("BTZ_Outdoor_Sun"));
	static const FName SkyLight(TEXT("BTZ_Outdoor_SkyLight"));
	static const FName SkyAtmosphere(TEXT("BTZ_Outdoor_SkyAtmosphere"));
}

ABTZOutdoorAtmosphere::ABTZOutdoorAtmosphere()
{
	PrimaryActorTick.bCanEverTick = false;

	PostProcessComponent = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcessComponent->bUnbound = true;
	PostProcessComponent->BlendWeight = 1.f;

	RootComponent = PostProcessComponent;
	Tags.Add(BTZOutdoorTags::AtmosphereActor);
}

void ABTZOutdoorAtmosphere::BeginPlay()
{
	Super::BeginPlay();

	if (ShouldSkipVisualUpdates())
	{
		return;
	}

	ApplyBTZOutdoorVisuals();
	ApplyTimeOfDayFromWorldClock(true);
	StartDayNightTimer();
}

void ABTZOutdoorAtmosphere::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopDayNightTimer();
	Super::EndPlay(EndPlayReason);
}

#if WITH_EDITOR
void ABTZOutdoorAtmosphere::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ConfigurePostProcess();
}
#endif

bool ABTZOutdoorAtmosphere::ShouldSkipVisualUpdates() const
{
	const UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		return true;
	}
	return World->GetNetMode() == NM_DedicatedServer;
}

void ABTZOutdoorAtmosphere::ApplyBTZOutdoorVisuals()
{
	if (ShouldSkipVisualUpdates())
	{
		return;
	}

	UBTZOutdoorVisualLibrary::ApplyBTZRendererConsoleOverrides(this);
	ConfigurePostProcess();
	ConfigureSkyAtmosphere();
	ConfigureSunLight();
	ConfigureSkyLight();
	ConfigureFog();
	UBTZOutdoorVisualLibrary::MuteCompetingOutdoorLighting(this);
	ResolveCachedActors();
}

void ABTZOutdoorAtmosphere::ResetToUnrealEngineDefaults()
{
	if (UBTZOutdoorVisualSettings* Settings = UBTZOutdoorVisualSettings::GetMutable())
	{
		Settings->ResetToUnrealEngineDefaults();
	}

	UBTZOutdoorVisualLibrary::ApplyUnrealRendererConsoleOverrides(this);
	ConfigurePostProcessToUnrealDefaults();
	ConfigureSkyAtmosphereToUnrealDefaults();
	ConfigureSunLightToUnrealDefaults();
	ConfigureSkyLightToUnrealDefaults();
	ConfigureFogToUnrealDefaults();
}

void ABTZOutdoorAtmosphere::ResolveCachedActors()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	auto FindTagged = [World](UClass* Class, const FName& Tag) -> AActor*
	{
		TArray<AActor*> Tagged;
		UGameplayStatics::GetAllActorsWithTag(World, Tag, Tagged);
		for (AActor* Actor : Tagged)
		{
			if (Actor && Actor->IsA(Class))
			{
				return Actor;
			}
		}
		return nullptr;
	};

	// Always prefer our Movable tagged ToD actors — never latch onto Static level sun.
	if (ADirectionalLight* TaggedSun = Cast<ADirectionalLight>(FindTagged(ADirectionalLight::StaticClass(), BTZOutdoorTags::Sun)))
	{
		CachedSun = TaggedSun;
	}
	if (ASkyLight* TaggedSky = Cast<ASkyLight>(FindTagged(ASkyLight::StaticClass(), BTZOutdoorTags::SkyLight)))
	{
		CachedSkyLight = TaggedSky;
	}
	if (ASkyAtmosphere* TaggedAtm = Cast<ASkyAtmosphere>(FindTagged(ASkyAtmosphere::StaticClass(), BTZOutdoorTags::SkyAtmosphere)))
	{
		CachedSkyAtmosphere = TaggedAtm;
	}
	if (AExponentialHeightFog* TaggedFog = Cast<AExponentialHeightFog>(FindTagged(AExponentialHeightFog::StaticClass(), BTZOutdoorTags::Fog)))
	{
		CachedFog = TaggedFog;
	}
}

void ABTZOutdoorAtmosphere::StartDayNightTimer()
{
	StopDayNightTimer();

	const UBTZOutdoorVisualSettings* Settings = UBTZOutdoorVisualSettings::Get();
	if (!Settings || !Settings->bEnableDayNightCycle || ShouldSkipVisualUpdates())
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const float Interval = FMath::Max(0.05f, Settings->DayNightUpdateIntervalSec);
	World->GetTimerManager().SetTimer(
		DayNightTimerHandle,
		this,
		&ABTZOutdoorAtmosphere::OnDayNightTimer,
		Interval,
		true);
}

void ABTZOutdoorAtmosphere::StopDayNightTimer()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DayNightTimerHandle);
	}
}

void ABTZOutdoorAtmosphere::OnDayNightTimer()
{
	ApplyTimeOfDayFromWorldClock(false);
}

void ABTZOutdoorAtmosphere::ApplyTimeOfDayFromWorldClock(bool bForceSkyRecapture)
{
	if (ShouldSkipVisualUpdates())
	{
		return;
	}

	const UBTZOutdoorVisualSettings* Settings = UBTZOutdoorVisualSettings::Get();
	if (!Settings || !Settings->bEnableDayNightCycle)
	{
		return;
	}

	ResolveCachedActors();

	const float Hour = UBTZTimeLibrary::GetHourOfDay(this);
	const FBTZTodSample Sample = Settings->EvaluateTodSample(Hour);

	UDirectionalLightComponent* SunComp = CachedSun
		? Cast<UDirectionalLightComponent>(CachedSun->GetLightComponent())
		: nullptr;
	USkyLightComponent* SkyComp = CachedSkyLight ? CachedSkyLight->GetLightComponent() : nullptr;
	USkyAtmosphereComponent* AtmComp = CachedSkyAtmosphere ? CachedSkyAtmosphere->GetComponent() : nullptr;
	UExponentialHeightFogComponent* FogComp = CachedFog ? CachedFog->GetComponent() : nullptr;

	const float RecaptureInterval = FMath::Max(0.25f, Settings->SkyLightRecaptureIntervalSec);
	SkyRecaptureAccumulator += Settings->DayNightUpdateIntervalSec;
	const bool bRecapture = bForceSkyRecapture || SkyRecaptureAccumulator >= RecaptureInterval;
	if (bRecapture)
	{
		SkyRecaptureAccumulator = 0.f;
	}

	UBTZOutdoorVisualLibrary::ApplyTimeOfDaySample(
		PostProcessComponent,
		SunComp,
		CachedSun.Get(),
		SkyComp,
		AtmComp,
		FogComp,
		Hour,
		Sample,
		bRecapture);

#if !UE_BUILD_SHIPPING
	if (Settings->bDrawDayNightDebug && GEngine)
	{
		const EBTZDayPhase Phase = UBTZTimeLibrary::GetDayPhase(this);
		const TCHAR* PhaseName = TEXT("?");
		switch (Phase)
		{
		case EBTZDayPhase::Night: PhaseName = TEXT("Night"); break;
		case EBTZDayPhase::Dawn: PhaseName = TEXT("Dawn"); break;
		case EBTZDayPhase::Day: PhaseName = TEXT("Day"); break;
		case EBTZDayPhase::Dusk: PhaseName = TEXT("Dusk"); break;
		}
		GEngine->AddOnScreenDebugMessage(
			97101,
			0.f,
			FColor::Cyan,
			FString::Printf(
				TEXT("[BTZ ToD] Hour=%.2f  Phase=%s  Sun=%.2f  Fog=%.3f  Sky=%.2f  Actors(Sun/Sky/Fog)=%d/%d/%d"),
				Hour,
				PhaseName,
				Sample.SunIntensity,
				Sample.FogDensity,
				Sample.SkyLightIntensity,
				CachedSun ? 1 : 0,
				CachedSkyLight ? 1 : 0,
				CachedFog ? 1 : 0));
	}
#endif
}

void ABTZOutdoorAtmosphere::ConfigurePostProcess()
{
	UBTZOutdoorVisualLibrary::ApplyPostProcessToComponent(PostProcessComponent);
}

void ABTZOutdoorAtmosphere::ConfigurePostProcessToUnrealDefaults()
{
	UBTZOutdoorVisualLibrary::ResetPostProcessToUnrealDefaults(PostProcessComponent);
}

void ABTZOutdoorAtmosphere::ConfigureFog()
{
	if (!GetWorld())
	{
		return;
	}

	AActor* FogActor = FindOrSpawnTaggedActor(
		AExponentialHeightFog::StaticClass(),
		BTZOutdoorTags::Fog,
		FTransform::Identity);

	AExponentialHeightFog* Fog = Cast<AExponentialHeightFog>(FogActor);
	if (!Fog)
	{
		return;
	}

	CachedFog = Fog;
	UBTZOutdoorVisualLibrary::ConfigureHeightFog(Fog->GetComponent());
}

void ABTZOutdoorAtmosphere::ConfigureFogToUnrealDefaults()
{
	if (!GetWorld())
	{
		return;
	}

	TArray<AActor*> FogActors;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AExponentialHeightFog::StaticClass(), FogActors);
	for (AActor* Actor : FogActors)
	{
		if (AExponentialHeightFog* Fog = Cast<AExponentialHeightFog>(Actor))
		{
			UBTZOutdoorVisualLibrary::ConfigureHeightFogToUnrealDefaults(Fog->GetComponent());
		}
	}
}

void ABTZOutdoorAtmosphere::ConfigureSkyAtmosphere()
{
	if (!GetWorld())
	{
		return;
	}

	AActor* SkyActor = FindOrSpawnTaggedActor(
		ASkyAtmosphere::StaticClass(),
		BTZOutdoorTags::SkyAtmosphere,
		FTransform::Identity);

	if (ASkyAtmosphere* Sky = Cast<ASkyAtmosphere>(SkyActor))
	{
		CachedSkyAtmosphere = Sky;
		UBTZOutdoorVisualLibrary::ConfigureSkyAtmosphere(Sky->GetComponent());
	}
}

void ABTZOutdoorAtmosphere::ConfigureSkyAtmosphereToUnrealDefaults()
{
	if (!GetWorld())
	{
		return;
	}

	TArray<AActor*> SkyActors;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ASkyAtmosphere::StaticClass(), SkyActors);
	for (AActor* Actor : SkyActors)
	{
		if (ASkyAtmosphere* Sky = Cast<ASkyAtmosphere>(Actor))
		{
			UBTZOutdoorVisualLibrary::ConfigureSkyAtmosphereToUnrealDefaults(Sky->GetComponent());
		}
	}
}

void ABTZOutdoorAtmosphere::ConfigureSunLight()
{
	const UBTZOutdoorVisualSettings* Settings = UBTZOutdoorVisualSettings::Get();
	if (!Settings || !GetWorld())
	{
		return;
	}

	// Level Static/Stationary suns нельзя крутить — полностью глушим и ведём Movable BTZ_Outdoor_Sun.
	UBTZOutdoorVisualLibrary::MuteCompetingOutdoorLighting(this);

	AActor* SunActor = FindOrSpawnTaggedActor(
		ADirectionalLight::StaticClass(),
		BTZOutdoorTags::Sun,
		FTransform(Settings->SunRotation));
	ADirectionalLight* SunLight = Cast<ADirectionalLight>(SunActor);
	if (!SunLight)
	{
		return;
	}

	CachedSun = SunLight;
	SunLight->SetActorRotation(Settings->SunRotation);
	if (UDirectionalLightComponent* LightComponent = Cast<UDirectionalLightComponent>(SunLight->GetLightComponent()))
	{
		LightComponent->SetMobility(EComponentMobility::Movable);
		UBTZOutdoorVisualLibrary::ConfigureDirectionalLight(LightComponent);
	}
}

void ABTZOutdoorAtmosphere::ConfigureSunLightToUnrealDefaults()
{
	if (!GetWorld())
	{
		return;
	}

	TArray<AActor*> SunActors;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ADirectionalLight::StaticClass(), SunActors);
	for (AActor* Actor : SunActors)
	{
		if (ADirectionalLight* SunLight = Cast<ADirectionalLight>(Actor))
		{
			SunLight->SetActorRotation(FRotator(-45.f, 0.f, 0.f));
			if (UDirectionalLightComponent* LightComponent = Cast<UDirectionalLightComponent>(SunLight->GetLightComponent()))
			{
				UBTZOutdoorVisualLibrary::ConfigureDirectionalLightToUnrealDefaults(LightComponent);
			}
		}
	}
}

void ABTZOutdoorAtmosphere::ConfigureSkyLight()
{
	if (!GetWorld())
	{
		return;
	}

	// Свой Movable SkyLight; level-копии глушит MuteCompetingOutdoorLighting.
	AActor* Spawned = FindOrSpawnTaggedActor(
		ASkyLight::StaticClass(),
		BTZOutdoorTags::SkyLight,
		FTransform::Identity);
	ASkyLight* SkyLightActor = Cast<ASkyLight>(Spawned);
	if (!SkyLightActor)
	{
		return;
	}

	CachedSkyLight = SkyLightActor;
	if (USkyLightComponent* LightComponent = SkyLightActor->GetLightComponent())
	{
		LightComponent->SetMobility(EComponentMobility::Movable);
		UBTZOutdoorVisualLibrary::ConfigureSkyLight(LightComponent);
	}
}

void ABTZOutdoorAtmosphere::ConfigureSkyLightToUnrealDefaults()
{
	if (!GetWorld())
	{
		return;
	}

	TArray<AActor*> SkyLightActors;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ASkyLight::StaticClass(), SkyLightActors);
	for (AActor* Actor : SkyLightActors)
	{
		if (ASkyLight* SkyLightActor = Cast<ASkyLight>(Actor))
		{
			if (USkyLightComponent* LightComponent = SkyLightActor->GetLightComponent())
			{
				UBTZOutdoorVisualLibrary::ConfigureSkyLightToUnrealDefaults(LightComponent);
			}
		}
	}
}

AActor* ABTZOutdoorAtmosphere::FindOrSpawnTaggedActor(
	const TSubclassOf<AActor> ActorClass,
	const FName& Tag,
	const FTransform& SpawnTransform)
{
	if (!GetWorld() || !ActorClass)
	{
		return nullptr;
	}

	TArray<AActor*> Tagged;
	UGameplayStatics::GetAllActorsWithTag(GetWorld(), Tag, Tagged);
	for (AActor* Actor : Tagged)
	{
		if (Actor && Actor->IsA(ActorClass))
		{
			return Actor;
		}
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient;

	AActor* Spawned = GetWorld()->SpawnActor<AActor>(ActorClass, SpawnTransform, Params);
	if (Spawned)
	{
		Spawned->Tags.AddUnique(Tag);
	}
	return Spawned;
}
