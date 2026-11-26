#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "BTZOutdoorVisualSettings.generated.h"

/** Ключевой кадр суток для интерполяции outdoor-визуала. */
USTRUCT(BlueprintType)
struct BACKTOZARAYSK_API FBTZTodSample
{
	GENERATED_BODY()

	/** Час суток 0..24. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ToD", meta = (ClampMin = "0", ClampMax = "24"))
	float Hour = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ToD|Sun")
	float SunIntensity = 2.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ToD|Sun")
	FLinearColor SunLightColor = FLinearColor(0.82f, 0.85f, 0.9f, 1.f);

	/** Pitch Directional Light (отрицательный = солнце над горизонтом). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ToD|Sun")
	float SunPitchDegrees = -32.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ToD|Sky")
	float SkyLightIntensity = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ToD|Sky")
	FLinearColor SkyLightColor = FLinearColor(0.38f, 0.42f, 0.45f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ToD|Sky")
	FLinearColor LowerHemisphereColor = FLinearColor(0.03f, 0.035f, 0.03f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ToD|Sky")
	FLinearColor SkyLuminanceFactor = FLinearColor(0.72f, 0.76f, 0.8f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ToD|Fog")
	float FogDensity = 0.038f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ToD|Fog")
	FLinearColor FogInscatteringColor = FLinearColor(0.42f, 0.45f, 0.48f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ToD|Fog")
	float FogHeightFalloff = 0.18f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ToD|Fog")
	float FogCutoffDistance = 12000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ToD|PostProcess")
	float ExposureBias = -0.85f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ToD|PostProcess", meta = (ClampMin = "0", ClampMax = "2"))
	float GlobalSaturation = 0.42f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ToD|PostProcess", meta = (ClampMin = "0", ClampMax = "2"))
	float GlobalContrast = 1.08f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ToD|PostProcess")
	FLinearColor SceneColorTint = FLinearColor(0.86f, 0.89f, 0.84f, 1.f);
};

/** Project defaults for the outdoor BTZ look + day/night keyframes. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "BTZ Outdoor Visual"))
class BACKTOZARAYSK_API UBTZOutdoorVisualSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UBTZOutdoorVisualSettings();

	static const UBTZOutdoorVisualSettings* Get();
	static UBTZOutdoorVisualSettings* GetMutable();

	/** Restore config fields to typical Unreal Engine defaults. */
	UFUNCTION(CallInEditor, Category = "Reset")
	void ResetToUnrealEngineDefaults();

	UPROPERTY(Config, EditAnywhere, Category = "Spawn")
	bool bAutoSpawnAtmosphereActor = true;

	/** Подстроки имён карт без atmosphere (меню). Demo включён в цикл суток. */
	UPROPERTY(Config, EditAnywhere, Category = "Spawn")
	TArray<FString> ExcludedMapNameSubstrings = { TEXT("MainMenu"), TEXT("Menu") };

	// --- Legacy day baseline (используется если DayNightCycleSamples пуст; Day sample синхронизируется с этими полями) ---

	UPROPERTY(Config, EditAnywhere, Category = "PostProcess|Exposure")
	float ExposureBias = 0.f;

	UPROPERTY(Config, EditAnywhere, Category = "PostProcess|Exposure")
	float ExposureMinBrightness = 0.03f;

	UPROPERTY(Config, EditAnywhere, Category = "PostProcess|Exposure")
	float ExposureMaxBrightness = 8.f;

	UPROPERTY(Config, EditAnywhere, Category = "PostProcess|Color", meta = (ClampMin = "0", ClampMax = "2"))
	float GlobalSaturation = 0.42f;

	UPROPERTY(Config, EditAnywhere, Category = "PostProcess|Color", meta = (ClampMin = "0", ClampMax = "2"))
	float GlobalContrast = 1.08f;

	UPROPERTY(Config, EditAnywhere, Category = "PostProcess|Color")
	FLinearColor SceneColorTint = FLinearColor(0.86f, 0.89f, 0.84f, 1.f);

	UPROPERTY(Config, EditAnywhere, Category = "PostProcess|Effects", meta = (ClampMin = "0", ClampMax = "1"))
	float FilmGrainIntensity = 0.34f;

	UPROPERTY(Config, EditAnywhere, Category = "PostProcess|Effects", meta = (ClampMin = "0", ClampMax = "8"))
	float BloomIntensity = 0.12f;

	UPROPERTY(Config, EditAnywhere, Category = "PostProcess|Effects", meta = (ClampMin = "0", ClampMax = "1"))
	float VignetteIntensity = 0.3f;

	UPROPERTY(Config, EditAnywhere, Category = "PostProcess|Effects", meta = (ClampMin = "0", ClampMax = "4"))
	float AmbientOcclusionIntensity = 1.35f;

	UPROPERTY(Config, EditAnywhere, Category = "Fog")
	float FogDensity = 0.038f;

	UPROPERTY(Config, EditAnywhere, Category = "Fog")
	FLinearColor FogInscatteringColor = FLinearColor(0.42f, 0.45f, 0.48f, 1.f);

	UPROPERTY(Config, EditAnywhere, Category = "Fog")
	float FogHeightFalloff = 0.18f;

	UPROPERTY(Config, EditAnywhere, Category = "Fog")
	float FogStartDistance = 0.f;

	UPROPERTY(Config, EditAnywhere, Category = "Fog")
	float FogCutoffDistance = 12000.f;

	UPROPERTY(Config, EditAnywhere, Category = "Lighting|Sun")
	float SunIntensity = 8.f;

	UPROPERTY(Config, EditAnywhere, Category = "Lighting|Sun")
	FLinearColor SunLightColor = FLinearColor(0.82f, 0.85f, 0.9f, 1.f);

	UPROPERTY(Config, EditAnywhere, Category = "Lighting|Sun")
	FRotator SunRotation = FRotator(-32.f, 215.f, 0.f);

	UPROPERTY(Config, EditAnywhere, Category = "Lighting|Sky")
	float SkyLightIntensity = 1.f;

	UPROPERTY(Config, EditAnywhere, Category = "Lighting|Sky")
	FLinearColor SkyLightColor = FLinearColor(0.38f, 0.42f, 0.45f, 1.f);

	UPROPERTY(Config, EditAnywhere, Category = "Lighting|Sky")
	FLinearColor LowerHemisphereColor = FLinearColor(0.03f, 0.035f, 0.03f, 1.f);

	// --- Day / Night ---

	UPROPERTY(Config, EditAnywhere, Category = "DayNight")
	bool bEnableDayNightCycle = true;

	/** На экране: час / фаза (PIE). */
	UPROPERTY(Config, EditAnywhere, Category = "DayNight|Debug")
	bool bDrawDayNightDebug = false;

	/** Как часто atmosphere обновляет визуал по часу (сек). */
	UPROPERTY(Config, EditAnywhere, Category = "DayNight", meta = (ClampMin = "0.05", EditCondition = "bEnableDayNightCycle"))
	float DayNightUpdateIntervalSec = 0.1f;

	/** Как часто RecaptureSky у SkyLight (сек). */
	UPROPERTY(Config, EditAnywhere, Category = "DayNight", meta = (ClampMin = "0.25", EditCondition = "bEnableDayNightCycle"))
	float SkyLightRecaptureIntervalSec = 2.f;

	/** Крутить yaw солнца по часу (полный оборот за сутки). */
	UPROPERTY(Config, EditAnywhere, Category = "DayNight", meta = (EditCondition = "bEnableDayNightCycle"))
	bool bDriveSunYawFromHour = true;

	/** Yaw солнца в 00:00, если bDriveSunYawFromHour. */
	UPROPERTY(Config, EditAnywhere, Category = "DayNight", meta = (EditCondition = "bEnableDayNightCycle && bDriveSunYawFromHour"))
	float SunYawAtMidnight = 215.f;

	/**
	 * Ключевые кадры суток (сортируются по Hour при выборке).
	 * Если пусто — строится из legacy day-полей + ночной синтетики.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "DayNight", meta = (EditCondition = "bEnableDayNightCycle", TitleProperty = "Hour"))
	TArray<FBTZTodSample> DayNightCycleSamples;

	virtual FName GetContainerName() const override { return TEXT("Project"); }
	virtual FName GetCategoryName() const override { return TEXT("BackToZaraysk"); }
	virtual FName GetSectionName() const override { return TEXT("BTZ Outdoor Visual"); }

	void ApplyBTZOutdoorDefaultsToConfig();

	/** Интерполяция сэмплов по часу 0..24. */
	FBTZTodSample EvaluateTodSample(float HourOfDay) const;

	FBTZTodSample MakeDayBaselineSample() const;
};
