#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BTZOutdoorAtmosphere.generated.h"

class UPostProcessComponent;
class ADirectionalLight;
class ASkyLight;
class ASkyAtmosphere;
class AExponentialHeightFog;

/** Applies outdoor BTZ fog, lighting, post-process and day/night cycle. */
UCLASS(Blueprintable)
class BACKTOZARAYSK_API ABTZOutdoorAtmosphere : public AActor
{
	GENERATED_BODY()

public:
	ABTZOutdoorAtmosphere();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BTZ Outdoor")
	TObjectPtr<UPostProcessComponent> PostProcessComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTZ Outdoor")
	bool bPreferExistingLevelLights = false;

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "BTZ Outdoor")
	void ApplyBTZOutdoorVisuals();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "BTZ Outdoor")
	void ResetToUnrealEngineDefaults();

	/** Применить визуал по текущему часу GameState (или DefaultStartHour). */
	UFUNCTION(BlueprintCallable, Category = "BTZ Outdoor|DayNight")
	void ApplyTimeOfDayFromWorldClock(bool bForceSkyRecapture = false);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

#if WITH_EDITOR
	virtual void OnConstruction(const FTransform& Transform) override;
#endif

private:
	void ConfigurePostProcess();
	void ConfigurePostProcessToUnrealDefaults();
	void ConfigureFog();
	void ConfigureFogToUnrealDefaults();
	void ConfigureSkyAtmosphere();
	void ConfigureSkyAtmosphereToUnrealDefaults();
	void ConfigureSunLight();
	void ConfigureSunLightToUnrealDefaults();
	void ConfigureSkyLight();
	void ConfigureSkyLightToUnrealDefaults();

	AActor* FindOrSpawnTaggedActor(const TSubclassOf<AActor> ActorClass, const FName& Tag, const FTransform& SpawnTransform);
	void ResolveCachedActors();
	void StartDayNightTimer();
	void StopDayNightTimer();
	void OnDayNightTimer();
	bool ShouldSkipVisualUpdates() const;

	UPROPERTY()
	TObjectPtr<ADirectionalLight> CachedSun = nullptr;

	UPROPERTY()
	TObjectPtr<ASkyLight> CachedSkyLight = nullptr;

	UPROPERTY()
	TObjectPtr<ASkyAtmosphere> CachedSkyAtmosphere = nullptr;

	UPROPERTY()
	TObjectPtr<AExponentialHeightFog> CachedFog = nullptr;

	FTimerHandle DayNightTimerHandle;
	float SkyRecaptureAccumulator = 0.f;
};
