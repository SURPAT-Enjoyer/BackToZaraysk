#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BackToZaraysk/Rendering/BTZOutdoorVisualSettings.h"
#include "BTZOutdoorVisualLibrary.generated.h"

class UPostProcessComponent;
class UExponentialHeightFogComponent;
class USkyLightComponent;
class UDirectionalLightComponent;
class USkyAtmosphereComponent;
class ADirectionalLight;
struct FPostProcessSettings;

UCLASS()
class BACKTOZARAYSK_API UBTZOutdoorVisualLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	static void ApplyPostProcessSettings(FPostProcessSettings& OutSettings, const UBTZOutdoorVisualSettings* Settings);
	static void ApplyPostProcessSettingsFromSample(
		FPostProcessSettings& OutSettings,
		const UBTZOutdoorVisualSettings* Settings,
		const FBTZTodSample& Sample);
	static void ApplyUnrealDefaultPostProcessSettings(FPostProcessSettings& OutSettings);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Visual|Outdoor")
	static void ApplyPostProcessToComponent(UPostProcessComponent* PostProcessComponent);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Visual|Outdoor")
	static void ResetPostProcessToUnrealDefaults(UPostProcessComponent* PostProcessComponent);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Visual|Outdoor")
	static void ConfigureHeightFog(UExponentialHeightFogComponent* FogComponent);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Visual|Outdoor")
	static void ConfigureHeightFogToUnrealDefaults(UExponentialHeightFogComponent* FogComponent);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Visual|Outdoor")
	static void ConfigureDirectionalLight(UDirectionalLightComponent* LightComponent);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Visual|Outdoor")
	static void ConfigureDirectionalLightToUnrealDefaults(UDirectionalLightComponent* LightComponent);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Visual|Outdoor")
	static void ConfigureSkyLight(USkyLightComponent* SkyLightComponent);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Visual|Outdoor")
	static void ConfigureSkyLightToUnrealDefaults(USkyLightComponent* SkyLightComponent);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Visual|Outdoor")
	static void ConfigureSkyAtmosphere(USkyAtmosphereComponent* SkyAtmosphereComponent);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Visual|Outdoor")
	static void ConfigureSkyAtmosphereToUnrealDefaults(USkyAtmosphereComponent* SkyAtmosphereComponent);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Visual|Outdoor|DayNight")
	static FRotator ComputeSunRotationForHour(float HourOfDay, float PitchDegrees);

	/**
	 * Глушит level DirectionalLight / SkyLight / Fog без тегов BTZ_Outdoor_*,
	 * иначе они перекрывают рантайм-цикл суток постоянным дневным светом.
	 */
	UFUNCTION(BlueprintCallable, Category = "BTZ|Visual|Outdoor|DayNight", meta = (WorldContext = "WorldContextObject"))
	static void MuteCompetingOutdoorLighting(UObject* WorldContextObject);

	/** Применить кадр суток. HourOfDay задаёт yaw солнца; Sample — цвет/интенсивности. */
	UFUNCTION(BlueprintCallable, Category = "BTZ|Visual|Outdoor|DayNight")
	static void ApplyTimeOfDaySample(
		UPostProcessComponent* PostProcessComponent,
		UDirectionalLightComponent* SunLightComponent,
		ADirectionalLight* SunActor,
		USkyLightComponent* SkyLightComponent,
		USkyAtmosphereComponent* SkyAtmosphereComponent,
		UExponentialHeightFogComponent* FogComponent,
		float HourOfDay,
		const FBTZTodSample& Sample,
		bool bRecaptureSky);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Visual|Outdoor", meta = (WorldContext = "WorldContextObject"))
	static void ApplyBTZRendererConsoleOverrides(UObject* WorldContextObject);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Visual|Outdoor", meta = (WorldContext = "WorldContextObject"))
	static void ApplyUnrealRendererConsoleOverrides(UObject* WorldContextObject);
};
