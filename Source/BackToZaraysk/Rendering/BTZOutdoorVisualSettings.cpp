#include "BackToZaraysk/Rendering/BTZOutdoorVisualSettings.h"

#include "Misc/ConfigCacheIni.h"

namespace
{
	FBTZTodSample LerpTodSample(const FBTZTodSample& A, const FBTZTodSample& B, float Alpha)
	{
		const float T = FMath::Clamp(Alpha, 0.f, 1.f);
		FBTZTodSample R;
		R.Hour = FMath::Lerp(A.Hour, B.Hour, T);
		R.SunIntensity = FMath::Lerp(A.SunIntensity, B.SunIntensity, T);
		R.SunLightColor = FMath::Lerp(A.SunLightColor, B.SunLightColor, T);
		R.SunPitchDegrees = FMath::Lerp(A.SunPitchDegrees, B.SunPitchDegrees, T);
		R.SkyLightIntensity = FMath::Lerp(A.SkyLightIntensity, B.SkyLightIntensity, T);
		R.SkyLightColor = FMath::Lerp(A.SkyLightColor, B.SkyLightColor, T);
		R.LowerHemisphereColor = FMath::Lerp(A.LowerHemisphereColor, B.LowerHemisphereColor, T);
		R.SkyLuminanceFactor = FMath::Lerp(A.SkyLuminanceFactor, B.SkyLuminanceFactor, T);
		R.FogDensity = FMath::Lerp(A.FogDensity, B.FogDensity, T);
		R.FogInscatteringColor = FMath::Lerp(A.FogInscatteringColor, B.FogInscatteringColor, T);
		R.FogHeightFalloff = FMath::Lerp(A.FogHeightFalloff, B.FogHeightFalloff, T);
		R.FogCutoffDistance = FMath::Lerp(A.FogCutoffDistance, B.FogCutoffDistance, T);
		R.ExposureBias = FMath::Lerp(A.ExposureBias, B.ExposureBias, T);
		R.GlobalSaturation = FMath::Lerp(A.GlobalSaturation, B.GlobalSaturation, T);
		R.GlobalContrast = FMath::Lerp(A.GlobalContrast, B.GlobalContrast, T);
		R.SceneColorTint = FMath::Lerp(A.SceneColorTint, B.SceneColorTint, T);
		return R;
	}
}

UBTZOutdoorVisualSettings::UBTZOutdoorVisualSettings()
{
	CategoryName = TEXT("BackToZaraysk");
	SectionName = TEXT("BTZ Outdoor Visual");
	ExcludedMapNameSubstrings = { TEXT("MainMenu"), TEXT("Menu") };

	// Default keyframes: current overcast day look + readable night (no Lumen).
	FBTZTodSample Midnight;
	Midnight.Hour = 0.f;
	Midnight.SunIntensity = 0.06f;
	Midnight.SunLightColor = FLinearColor(0.35f, 0.42f, 0.65f, 1.f);
	Midnight.SunPitchDegrees = 16.f;
	Midnight.SkyLightIntensity = 0.18f;
	Midnight.SkyLightColor = FLinearColor(0.14f, 0.18f, 0.3f, 1.f);
	Midnight.LowerHemisphereColor = FLinearColor(0.008f, 0.01f, 0.015f, 1.f);
	Midnight.SkyLuminanceFactor = FLinearColor(0.12f, 0.15f, 0.24f, 1.f);
	Midnight.FogDensity = 0.052f;
	Midnight.FogInscatteringColor = FLinearColor(0.1f, 0.12f, 0.2f, 1.f);
	Midnight.FogHeightFalloff = 0.16f;
	Midnight.FogCutoffDistance = 9000.f;
	// Slight positive bias keeps night playable; darkness comes from low light intensities.
	Midnight.ExposureBias = 0.2f;
	Midnight.GlobalSaturation = 0.28f;
	Midnight.GlobalContrast = 1.16f;
	Midnight.SceneColorTint = FLinearColor(0.62f, 0.72f, 0.95f, 1.f);

	FBTZTodSample Dawn;
	Dawn.Hour = 6.f;
	Dawn.SunIntensity = 1.1f;
	Dawn.SunLightColor = FLinearColor(1.f, 0.72f, 0.52f, 1.f);
	Dawn.SunPitchDegrees = -8.f;
	Dawn.SkyLightIntensity = 0.4f;
	Dawn.SkyLightColor = FLinearColor(0.55f, 0.5f, 0.58f, 1.f);
	Dawn.LowerHemisphereColor = FLinearColor(0.04f, 0.03f, 0.03f, 1.f);
	Dawn.SkyLuminanceFactor = FLinearColor(0.85f, 0.7f, 0.6f, 1.f);
	Dawn.FogDensity = 0.045f;
	Dawn.FogInscatteringColor = FLinearColor(0.55f, 0.48f, 0.42f, 1.f);
	Dawn.FogHeightFalloff = 0.17f;
	Dawn.FogCutoffDistance = 11000.f;
	Dawn.ExposureBias = -0.35f;
	Dawn.GlobalSaturation = 0.48f;
	Dawn.GlobalContrast = 1.1f;
	Dawn.SceneColorTint = FLinearColor(0.95f, 0.88f, 0.82f, 1.f);

	FBTZTodSample Noon = MakeDayBaselineSample();
	Noon.Hour = 12.f;
	Noon.SkyLuminanceFactor = FLinearColor(1.f, 1.f, 1.f, 1.f);
	Noon.ExposureBias = 0.f;

	FBTZTodSample Dusk;
	Dusk.Hour = 19.f;
	Dusk.SunIntensity = 1.4f;
	Dusk.SunLightColor = FLinearColor(1.f, 0.55f, 0.32f, 1.f);
	Dusk.SunPitchDegrees = -6.f;
	Dusk.SkyLightIntensity = 0.38f;
	Dusk.SkyLightColor = FLinearColor(0.55f, 0.4f, 0.42f, 1.f);
	Dusk.LowerHemisphereColor = FLinearColor(0.045f, 0.025f, 0.02f, 1.f);
	Dusk.SkyLuminanceFactor = FLinearColor(0.9f, 0.55f, 0.4f, 1.f);
	Dusk.FogDensity = 0.042f;
	Dusk.FogInscatteringColor = FLinearColor(0.55f, 0.35f, 0.28f, 1.f);
	Dusk.FogHeightFalloff = 0.17f;
	Dusk.FogCutoffDistance = 10500.f;
	Dusk.ExposureBias = -0.4f;
	Dusk.GlobalSaturation = 0.5f;
	Dusk.GlobalContrast = 1.12f;
	Dusk.SceneColorTint = FLinearColor(0.95f, 0.82f, 0.75f, 1.f);

	FBTZTodSample LateNight;
	LateNight.Hour = 22.f;
	LateNight.SunIntensity = 0.07f;
	LateNight.SunLightColor = FLinearColor(0.4f, 0.45f, 0.7f, 1.f);
	LateNight.SunPitchDegrees = 12.f;
	LateNight.SkyLightIntensity = 0.16f;
	LateNight.SkyLightColor = FLinearColor(0.14f, 0.18f, 0.3f, 1.f);
	LateNight.LowerHemisphereColor = FLinearColor(0.008f, 0.01f, 0.015f, 1.f);
	LateNight.SkyLuminanceFactor = FLinearColor(0.1f, 0.13f, 0.22f, 1.f);
	LateNight.FogDensity = 0.05f;
	LateNight.FogInscatteringColor = FLinearColor(0.09f, 0.11f, 0.18f, 1.f);
	LateNight.FogHeightFalloff = 0.16f;
	LateNight.FogCutoffDistance = 9500.f;
	LateNight.ExposureBias = 0.18f;
	LateNight.GlobalSaturation = 0.26f;
	LateNight.GlobalContrast = 1.18f;
	LateNight.SceneColorTint = FLinearColor(0.6f, 0.7f, 0.92f, 1.f);

	DayNightCycleSamples = { Midnight, Dawn, Noon, Dusk, LateNight };
}

FBTZTodSample UBTZOutdoorVisualSettings::MakeDayBaselineSample() const
{
	FBTZTodSample Day;
	Day.Hour = 12.f;
	Day.SunIntensity = SunIntensity;
	Day.SunLightColor = SunLightColor;
	Day.SunPitchDegrees = SunRotation.Pitch;
	Day.SkyLightIntensity = SkyLightIntensity;
	Day.SkyLightColor = SkyLightColor;
	Day.LowerHemisphereColor = LowerHemisphereColor;
	Day.SkyLuminanceFactor = FLinearColor(1.f, 1.f, 1.f, 1.f);
	Day.FogDensity = FogDensity;
	Day.FogInscatteringColor = FogInscatteringColor;
	Day.FogHeightFalloff = FogHeightFalloff;
	Day.FogCutoffDistance = FogCutoffDistance;
	Day.ExposureBias = ExposureBias;
	Day.GlobalSaturation = GlobalSaturation;
	Day.GlobalContrast = GlobalContrast;
	Day.SceneColorTint = SceneColorTint;
	return Day;
}

FBTZTodSample UBTZOutdoorVisualSettings::EvaluateTodSample(float HourOfDay) const
{
	TArray<FBTZTodSample> Samples = DayNightCycleSamples;
	if (Samples.Num() == 0)
	{
		FBTZTodSample Night;
		Night.Hour = 0.f;
		Night.SunIntensity = 0.06f;
		Night.SunLightColor = FLinearColor(0.35f, 0.42f, 0.65f, 1.f);
		Night.SunPitchDegrees = 16.f;
		Night.SkyLightIntensity = 0.18f;
		Night.SkyLightColor = FLinearColor(0.14f, 0.18f, 0.3f, 1.f);
		Night.ExposureBias = 0.2f;
		Night.FogDensity = FogDensity * 1.25f;
		Night.FogInscatteringColor = FLinearColor(0.12f, 0.14f, 0.22f, 1.f);
		Night.GlobalSaturation = GlobalSaturation * 0.75f;
		Night.SceneColorTint = FLinearColor(0.7f, 0.78f, 0.95f, 1.f);
		Samples.Add(Night);
		Samples.Add(MakeDayBaselineSample());
	}

	Samples.Sort([](const FBTZTodSample& A, const FBTZTodSample& B)
	{
		return A.Hour < B.Hour;
	});

	float Hour = FMath::Fmod(HourOfDay, 24.f);
	if (Hour < 0.f)
	{
		Hour += 24.f;
	}

	if (Samples.Num() == 1)
	{
		return Samples[0];
	}

	const FBTZTodSample& First = Samples[0];
	const FBTZTodSample& Last = Samples.Last();

	if (Hour <= First.Hour)
	{
		const float WrapSpan = (24.f - Last.Hour) + First.Hour;
		if (WrapSpan <= KINDA_SMALL_NUMBER)
		{
			return First;
		}
		const float Alpha = (Hour + (24.f - Last.Hour)) / WrapSpan;
		return LerpTodSample(Last, First, Alpha);
	}

	if (Hour >= Last.Hour)
	{
		const float WrapSpan = (24.f - Last.Hour) + First.Hour;
		if (WrapSpan <= KINDA_SMALL_NUMBER)
		{
			return Last;
		}
		const float Alpha = (Hour - Last.Hour) / WrapSpan;
		return LerpTodSample(Last, First, Alpha);
	}

	for (int32 i = 0; i < Samples.Num() - 1; ++i)
	{
		const FBTZTodSample& A = Samples[i];
		const FBTZTodSample& B = Samples[i + 1];
		if (Hour >= A.Hour && Hour <= B.Hour)
		{
			const float Span = FMath::Max(KINDA_SMALL_NUMBER, B.Hour - A.Hour);
			return LerpTodSample(A, B, (Hour - A.Hour) / Span);
		}
	}

	return Last;
}

const UBTZOutdoorVisualSettings* UBTZOutdoorVisualSettings::Get()
{
	return GetDefault<UBTZOutdoorVisualSettings>();
}

UBTZOutdoorVisualSettings* UBTZOutdoorVisualSettings::GetMutable()
{
	return GetMutableDefault<UBTZOutdoorVisualSettings>();
}

void UBTZOutdoorVisualSettings::ApplyBTZOutdoorDefaultsToConfig()
{
	bAutoSpawnAtmosphereActor = true;
	ExcludedMapNameSubstrings = { TEXT("MainMenu"), TEXT("Menu") };
	bEnableDayNightCycle = true;
	ExposureBias = 0.f;
	ExposureMinBrightness = 0.03f;
	ExposureMaxBrightness = 8.f;
	GlobalSaturation = 0.42f;
	GlobalContrast = 1.08f;
	SceneColorTint = FLinearColor(0.86f, 0.89f, 0.84f, 1.f);
	FilmGrainIntensity = 0.34f;
	BloomIntensity = 0.12f;
	VignetteIntensity = 0.3f;
	AmbientOcclusionIntensity = 1.35f;
	FogDensity = 0.038f;
	FogInscatteringColor = FLinearColor(0.42f, 0.45f, 0.48f, 1.f);
	FogHeightFalloff = 0.18f;
	FogStartDistance = 0.f;
	FogCutoffDistance = 12000.f;
	SunIntensity = 8.f;
	SunLightColor = FLinearColor(0.82f, 0.85f, 0.9f, 1.f);
	SunRotation = FRotator(-32.f, 215.f, 0.f);
	SkyLightIntensity = 1.f;
	SkyLightColor = FLinearColor(0.38f, 0.42f, 0.45f, 1.f);
	LowerHemisphereColor = FLinearColor(0.03f, 0.035f, 0.03f, 1.f);
	SunYawAtMidnight = 215.f;
}

void UBTZOutdoorVisualSettings::ResetToUnrealEngineDefaults()
{
	UBTZOutdoorVisualSettings* Mutable = GetMutable();
	if (!Mutable)
	{
		return;
	}

	Mutable->bAutoSpawnAtmosphereActor = false;
	Mutable->ExcludedMapNameSubstrings = { TEXT("MainMenu"), TEXT("Menu") };
	Mutable->bEnableDayNightCycle = false;
	Mutable->ExposureBias = 0.f;
	Mutable->ExposureMinBrightness = 0.03f;
	Mutable->ExposureMaxBrightness = 2.f;
	Mutable->GlobalSaturation = 1.f;
	Mutable->GlobalContrast = 1.f;
	Mutable->SceneColorTint = FLinearColor::White;
	Mutable->FilmGrainIntensity = 0.f;
	Mutable->BloomIntensity = 0.675f;
	Mutable->VignetteIntensity = 0.f;
	Mutable->AmbientOcclusionIntensity = 0.5f;
	Mutable->FogDensity = 0.02f;
	Mutable->FogInscatteringColor = FLinearColor(0.447f, 0.638f, 1.f, 1.f);
	Mutable->FogHeightFalloff = 0.2f;
	Mutable->FogStartDistance = 0.f;
	Mutable->FogCutoffDistance = 0.f;
	Mutable->SunIntensity = 10.f;
	Mutable->SunLightColor = FLinearColor::White;
	Mutable->SunRotation = FRotator(-45.f, 0.f, 0.f);
	Mutable->SkyLightIntensity = 1.f;
	Mutable->SkyLightColor = FLinearColor::White;
	Mutable->LowerHemisphereColor = FLinearColor(0.01f, 0.01f, 0.01f, 1.f);
	Mutable->DayNightCycleSamples.Reset();

	Mutable->SaveConfig();

	if (GConfig)
	{
		GConfig->SetString(
			TEXT("/Script/TonemapOverride.TonemapOverrideSettings"),
			TEXT("CustomTonemapOperator"),
			TEXT("ACES"),
			GGameIni);
		GConfig->SetBool(
			TEXT("/Script/TonemapOverride.TonemapOverrideSettings"),
			TEXT("bUseCustomTonemapper"),
			false,
			GGameIni);
		GConfig->Flush(false, GGameIni);
	}
}
