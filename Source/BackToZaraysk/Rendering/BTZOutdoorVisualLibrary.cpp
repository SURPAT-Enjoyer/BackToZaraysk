#include "BackToZaraysk/Rendering/BTZOutdoorVisualLibrary.h"

#include "BackToZaraysk/Rendering/BTZOutdoorVisualSettings.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/Scene.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

namespace BTZOutdoorMuteTags
{
	static const FName Sun(TEXT("BTZ_Outdoor_Sun"));
	static const FName SkyLight(TEXT("BTZ_Outdoor_SkyLight"));
	static const FName Fog(TEXT("BTZ_Outdoor_Fog"));
	static const FName SkyAtmosphere(TEXT("BTZ_Outdoor_SkyAtmosphere"));
}

namespace
{
	void ExecConsole(UObject* WorldContextObject, const TCHAR* Command)
	{
		if (!WorldContextObject)
		{
			return;
		}
		UKismetSystemLibrary::ExecuteConsoleCommand(WorldContextObject, Command);
	}
}

void UBTZOutdoorVisualLibrary::ApplyPostProcessSettings(
	FPostProcessSettings& OutSettings,
	const UBTZOutdoorVisualSettings* Settings)
{
	if (!Settings)
	{
		return;
	}
	ApplyPostProcessSettingsFromSample(OutSettings, Settings, Settings->MakeDayBaselineSample());
}

void UBTZOutdoorVisualLibrary::ApplyPostProcessSettingsFromSample(
	FPostProcessSettings& OutSettings,
	const UBTZOutdoorVisualSettings* Settings,
	const FBTZTodSample& Sample)
{
	OutSettings.bOverride_AutoExposureMethod = true;
	OutSettings.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;

	OutSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	OutSettings.AutoExposureApplyPhysicalCameraExposure = false;

	OutSettings.bOverride_AutoExposureBias = true;
	OutSettings.AutoExposureBias = Sample.ExposureBias;

	// Manual mode: leave luminance clamps near defaults so day stays bright.
	OutSettings.bOverride_AutoExposureMinBrightness = true;
	OutSettings.AutoExposureMinBrightness = Settings ? Settings->ExposureMinBrightness : 0.03f;

	OutSettings.bOverride_AutoExposureMaxBrightness = true;
	OutSettings.AutoExposureMaxBrightness = Settings ? Settings->ExposureMaxBrightness : 8.f;

	OutSettings.bOverride_ColorSaturation = true;
	const float Sat = Sample.GlobalSaturation;
	OutSettings.ColorSaturation = FVector4(Sat, Sat, Sat, 1.f);

	OutSettings.bOverride_ColorContrast = true;
	const float Contrast = Sample.GlobalContrast;
	OutSettings.ColorContrast = FVector4(Contrast, Contrast, Contrast, 1.f);

	OutSettings.bOverride_SceneColorTint = true;
	OutSettings.SceneColorTint = Sample.SceneColorTint;

	OutSettings.bOverride_FilmGrainIntensity = true;
	OutSettings.FilmGrainIntensity = Settings ? Settings->FilmGrainIntensity : 0.34f;

	OutSettings.bOverride_BloomIntensity = true;
	OutSettings.BloomIntensity = Settings ? Settings->BloomIntensity : 0.12f;

	OutSettings.bOverride_VignetteIntensity = true;
	OutSettings.VignetteIntensity = Settings ? Settings->VignetteIntensity : 0.3f;

	OutSettings.bOverride_AmbientOcclusionIntensity = true;
	OutSettings.AmbientOcclusionIntensity = Settings ? Settings->AmbientOcclusionIntensity : 1.35f;

	OutSettings.bOverride_LensFlareIntensity = true;
	OutSettings.LensFlareIntensity = 0.f;

	OutSettings.bOverride_MotionBlurAmount = true;
	OutSettings.MotionBlurAmount = 0.f;
}

void UBTZOutdoorVisualLibrary::ApplyUnrealDefaultPostProcessSettings(FPostProcessSettings& OutSettings)
{
	OutSettings = FPostProcessSettings();
}

void UBTZOutdoorVisualLibrary::ApplyPostProcessToComponent(UPostProcessComponent* PostProcessComponent)
{
	if (!PostProcessComponent)
	{
		return;
	}

	const UBTZOutdoorVisualSettings* Settings = UBTZOutdoorVisualSettings::Get();
	ApplyPostProcessSettings(PostProcessComponent->Settings, Settings);
	PostProcessComponent->bUnbound = true;
	PostProcessComponent->BlendWeight = 1.f;
}

void UBTZOutdoorVisualLibrary::ResetPostProcessToUnrealDefaults(UPostProcessComponent* PostProcessComponent)
{
	if (!PostProcessComponent)
	{
		return;
	}

	ApplyUnrealDefaultPostProcessSettings(PostProcessComponent->Settings);
	PostProcessComponent->bUnbound = true;
	PostProcessComponent->BlendWeight = 0.f;
}

void UBTZOutdoorVisualLibrary::ConfigureHeightFog(UExponentialHeightFogComponent* FogComponent)
{
	const UBTZOutdoorVisualSettings* Settings = UBTZOutdoorVisualSettings::Get();
	if (!FogComponent || !Settings)
	{
		return;
	}

	FogComponent->SetFogDensity(Settings->FogDensity);
	FogComponent->SetFogInscatteringColor(Settings->FogInscatteringColor);
	FogComponent->SetFogHeightFalloff(Settings->FogHeightFalloff);
	FogComponent->SetStartDistance(Settings->FogStartDistance);
	FogComponent->SetFogCutoffDistance(Settings->FogCutoffDistance);
	FogComponent->SetVolumetricFog(false);
}

void UBTZOutdoorVisualLibrary::ConfigureHeightFogToUnrealDefaults(UExponentialHeightFogComponent* FogComponent)
{
	if (!FogComponent)
	{
		return;
	}

	FogComponent->SetFogDensity(0.02f);
	FogComponent->SetFogInscatteringColor(FLinearColor(0.447f, 0.638f, 1.f, 1.f));
	FogComponent->SetFogHeightFalloff(0.2f);
	FogComponent->SetStartDistance(0.f);
	FogComponent->SetFogCutoffDistance(0.f);
	FogComponent->SetVolumetricFog(false);
}

void UBTZOutdoorVisualLibrary::ConfigureDirectionalLight(UDirectionalLightComponent* LightComponent)
{
	const UBTZOutdoorVisualSettings* Settings = UBTZOutdoorVisualSettings::Get();
	if (!LightComponent || !Settings)
	{
		return;
	}

	LightComponent->SetMobility(EComponentMobility::Movable);
	LightComponent->SetIntensity(Settings->SunIntensity);
	LightComponent->SetLightColor(Settings->SunLightColor);
	LightComponent->SetUseTemperature(false);
	LightComponent->SetCastShadows(true);
	LightComponent->SetAtmosphereSunLight(true);
	LightComponent->SetAtmosphereSunLightIndex(0);
	LightComponent->MarkRenderStateDirty();
}

void UBTZOutdoorVisualLibrary::ConfigureDirectionalLightToUnrealDefaults(UDirectionalLightComponent* LightComponent)
{
	if (!LightComponent)
	{
		return;
	}

	LightComponent->SetIntensity(10.f);
	LightComponent->SetLightColor(FLinearColor::White);
	LightComponent->SetUseTemperature(true);
	LightComponent->SetTemperature(6500.f);
	LightComponent->SetCastShadows(true);
	LightComponent->SetAtmosphereSunLight(true);
	LightComponent->SetAtmosphereSunLightIndex(0);
}

void UBTZOutdoorVisualLibrary::ConfigureSkyLight(USkyLightComponent* SkyLightComponent)
{
	const UBTZOutdoorVisualSettings* Settings = UBTZOutdoorVisualSettings::Get();
	if (!SkyLightComponent || !Settings)
	{
		return;
	}

	SkyLightComponent->SetIntensity(Settings->SkyLightIntensity);
	SkyLightComponent->SetLightColor(Settings->SkyLightColor);
	SkyLightComponent->SetLowerHemisphereColor(Settings->LowerHemisphereColor);
	SkyLightComponent->SetMobility(EComponentMobility::Movable);
	SkyLightComponent->RecaptureSky();
}

void UBTZOutdoorVisualLibrary::ConfigureSkyLightToUnrealDefaults(USkyLightComponent* SkyLightComponent)
{
	if (!SkyLightComponent)
	{
		return;
	}

	SkyLightComponent->SetIntensity(1.f);
	SkyLightComponent->SetLightColor(FLinearColor::White);
	SkyLightComponent->SetLowerHemisphereColor(FLinearColor(0.01f, 0.01f, 0.01f, 1.f));
	SkyLightComponent->SetMobility(EComponentMobility::Movable);
	SkyLightComponent->RecaptureSky();
}

void UBTZOutdoorVisualLibrary::ConfigureSkyAtmosphere(USkyAtmosphereComponent* SkyAtmosphereComponent)
{
	if (!SkyAtmosphereComponent)
	{
		return;
	}

	// Stay close to UE defaults. Previous Mie 1.35 / Rayleigh 0.22 made PIE sky muddy brown
	// and absorbed almost all sun light while the editor (no ToD apply) stayed bright.
	SkyAtmosphereComponent->SetRayleighScatteringScale(0.0331f);
	SkyAtmosphereComponent->SetMieScatteringScale(0.005f);
	SkyAtmosphereComponent->SetMieAbsorptionScale(0.0004f);
	SkyAtmosphereComponent->SetMieAnisotropy(0.8f);
	SkyAtmosphereComponent->SetSkyLuminanceFactor(FLinearColor(1.f, 1.f, 1.f, 1.f));
}

void UBTZOutdoorVisualLibrary::ConfigureSkyAtmosphereToUnrealDefaults(USkyAtmosphereComponent* SkyAtmosphereComponent)
{
	if (!SkyAtmosphereComponent)
	{
		return;
	}

	SkyAtmosphereComponent->SetRayleighScatteringScale(0.0331f);
	SkyAtmosphereComponent->SetMieScatteringScale(0.003996f);
	SkyAtmosphereComponent->SetMieAbsorptionScale(0.000001881f);
	SkyAtmosphereComponent->SetMieAnisotropy(0.8f);
	SkyAtmosphereComponent->SetSkyLuminanceFactor(FLinearColor::White);
}

void UBTZOutdoorVisualLibrary::MuteCompetingOutdoorLighting(UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return;
	}
	UWorld* World = WorldContextObject->GetWorld();
	if (!World)
	{
		return;
	}

	TArray<AActor*> Lights;
	UGameplayStatics::GetAllActorsOfClass(World, ADirectionalLight::StaticClass(), Lights);
	for (AActor* Actor : Lights)
	{
		ADirectionalLight* Light = Cast<ADirectionalLight>(Actor);
		if (!Light || Light->ActorHasTag(BTZOutdoorMuteTags::Sun))
		{
			continue;
		}
		if (UDirectionalLightComponent* Comp = Cast<UDirectionalLightComponent>(Light->GetLightComponent()))
		{
			Comp->SetAtmosphereSunLight(false);
			Comp->SetVisibility(false);
			Comp->SetIntensity(0.f);
			Comp->SetCastShadows(false);
			Comp->MarkRenderStateDirty();
		}
		Light->SetActorHiddenInGame(true);
	}

	TArray<AActor*> SkyLights;
	UGameplayStatics::GetAllActorsOfClass(World, ASkyLight::StaticClass(), SkyLights);
	for (AActor* Actor : SkyLights)
	{
		ASkyLight* Sky = Cast<ASkyLight>(Actor);
		if (!Sky || Sky->ActorHasTag(BTZOutdoorMuteTags::SkyLight))
		{
			continue;
		}
		if (USkyLightComponent* Comp = Sky->GetLightComponent())
		{
			Comp->SetVisibility(false);
			Comp->SetIntensity(0.f);
			Comp->MarkRenderStateDirty();
		}
		Sky->SetActorHiddenInGame(true);
	}

	TArray<AActor*> Fogs;
	UGameplayStatics::GetAllActorsOfClass(World, AExponentialHeightFog::StaticClass(), Fogs);
	for (AActor* Actor : Fogs)
	{
		AExponentialHeightFog* Fog = Cast<AExponentialHeightFog>(Actor);
		if (!Fog || Fog->ActorHasTag(BTZOutdoorMuteTags::Fog))
		{
			continue;
		}
		if (UExponentialHeightFogComponent* Comp = Fog->GetComponent())
		{
			Comp->SetVisibility(false);
			Comp->SetFogDensity(0.f);
			Comp->MarkRenderStateDirty();
		}
		Fog->SetActorHiddenInGame(true);
	}

	TArray<AActor*> Atmospheres;
	UGameplayStatics::GetAllActorsOfClass(World, ASkyAtmosphere::StaticClass(), Atmospheres);
	for (AActor* Actor : Atmospheres)
	{
		ASkyAtmosphere* Atm = Cast<ASkyAtmosphere>(Actor);
		if (!Atm || Atm->ActorHasTag(BTZOutdoorMuteTags::SkyAtmosphere))
		{
			continue;
		}
		Atm->SetActorHiddenInGame(true);
		if (USkyAtmosphereComponent* Comp = Atm->GetComponent())
		{
			Comp->SetVisibility(false);
		}
	}
}

FRotator UBTZOutdoorVisualLibrary::ComputeSunRotationForHour(float HourOfDay, float PitchDegrees)
{
	const UBTZOutdoorVisualSettings* Settings = UBTZOutdoorVisualSettings::Get();
	float Hour = FMath::Fmod(HourOfDay, 24.f);
	if (Hour < 0.f)
	{
		Hour += 24.f;
	}

	float Yaw = Settings ? Settings->SunYawAtMidnight : 215.f;
	if (!Settings || Settings->bDriveSunYawFromHour)
	{
		Yaw = (Settings ? Settings->SunYawAtMidnight : 215.f) + (Hour / 24.f) * 360.f;
	}
	else if (Settings)
	{
		Yaw = Settings->SunRotation.Yaw;
	}

	return FRotator(PitchDegrees, Yaw, 0.f);
}

void UBTZOutdoorVisualLibrary::ApplyTimeOfDaySample(
	UPostProcessComponent* PostProcessComponent,
	UDirectionalLightComponent* SunLightComponent,
	ADirectionalLight* SunActor,
	USkyLightComponent* SkyLightComponent,
	USkyAtmosphereComponent* SkyAtmosphereComponent,
	UExponentialHeightFogComponent* FogComponent,
	float HourOfDay,
	const FBTZTodSample& Sample,
	bool bRecaptureSky)
{
	const UBTZOutdoorVisualSettings* Settings = UBTZOutdoorVisualSettings::Get();

	if (PostProcessComponent)
	{
		ApplyPostProcessSettingsFromSample(PostProcessComponent->Settings, Settings, Sample);
		PostProcessComponent->bUnbound = true;
		PostProcessComponent->BlendWeight = 1.f;
	}

	if (SunActor)
	{
		SunActor->SetActorHiddenInGame(false);
		SunActor->SetActorRotation(ComputeSunRotationForHour(HourOfDay, Sample.SunPitchDegrees));
	}

	if (SunLightComponent)
	{
		// Static/Stationary sun ignores runtime rotation/intensity — force Movable for ToD.
		SunLightComponent->SetMobility(EComponentMobility::Movable);
		SunLightComponent->SetVisibility(true);
		SunLightComponent->SetIntensity(Sample.SunIntensity);
		SunLightComponent->SetLightColor(Sample.SunLightColor);
		SunLightComponent->SetUseTemperature(false);
		SunLightComponent->SetCastShadows(true);
		SunLightComponent->SetAtmosphereSunLight(true);
		SunLightComponent->SetAtmosphereSunLightIndex(0);
		SunLightComponent->MarkRenderStateDirty();
	}

	if (FogComponent)
	{
		FogComponent->SetVisibility(true);
		FogComponent->SetFogDensity(Sample.FogDensity);
		FogComponent->SetFogInscatteringColor(Sample.FogInscatteringColor);
		FogComponent->SetFogHeightFalloff(Sample.FogHeightFalloff);
		FogComponent->SetStartDistance(Settings ? Settings->FogStartDistance : 0.f);
		FogComponent->SetFogCutoffDistance(Sample.FogCutoffDistance);
		FogComponent->SetVolumetricFog(false);
	}

	if (SkyAtmosphereComponent)
	{
		SkyAtmosphereComponent->SetVisibility(true);
		SkyAtmosphereComponent->SetRayleighScatteringScale(0.0331f);
		SkyAtmosphereComponent->SetMieScatteringScale(0.005f);
		SkyAtmosphereComponent->SetMieAbsorptionScale(0.0004f);
		SkyAtmosphereComponent->SetMieAnisotropy(0.8f);
		SkyAtmosphereComponent->SetSkyLuminanceFactor(Sample.SkyLuminanceFactor);
	}

	if (SkyLightComponent)
	{
		SkyLightComponent->SetVisibility(true);
		SkyLightComponent->SetIntensity(Sample.SkyLightIntensity);
		SkyLightComponent->SetLightColor(Sample.SkyLightColor);
		SkyLightComponent->SetLowerHemisphereColor(Sample.LowerHemisphereColor);
		SkyLightComponent->SetMobility(EComponentMobility::Movable);
		if (bRecaptureSky)
		{
			SkyLightComponent->RecaptureSky();
		}
	}

	// Re-mute level lights in case streaming / editor tools re-enabled them.
	if (UObject* Ctx = SunActor
		? static_cast<UObject*>(SunActor)
		: (SkyLightComponent ? static_cast<UObject*>(SkyLightComponent) : static_cast<UObject*>(FogComponent)))
	{
		MuteCompetingOutdoorLighting(Ctx);
	}
}

void UBTZOutdoorVisualLibrary::ApplyBTZRendererConsoleOverrides(UObject* WorldContextObject)
{
	ExecConsole(WorldContextObject, TEXT("r.DynamicGlobalIlluminationMethod 0"));
	ExecConsole(WorldContextObject, TEXT("r.ReflectionMethod 0"));
	ExecConsole(WorldContextObject, TEXT("r.Shadow.Virtual.Enable 0"));
	// Keep eye adaptation enabled — disabling it made Manual exposure leave PIE nearly black
	// while the editor viewport (no these overrides) stayed bright.
	ExecConsole(WorldContextObject, TEXT("r.EyeAdaptationQuality 2"));
}

void UBTZOutdoorVisualLibrary::ApplyUnrealRendererConsoleOverrides(UObject* WorldContextObject)
{
	ExecConsole(WorldContextObject, TEXT("r.DynamicGlobalIlluminationMethod 2"));
	ExecConsole(WorldContextObject, TEXT("r.ReflectionMethod 2"));
	ExecConsole(WorldContextObject, TEXT("r.Shadow.Virtual.Enable 1"));
	ExecConsole(WorldContextObject, TEXT("r.AutoExposure.MinBrightness 0.03"));
	ExecConsole(WorldContextObject, TEXT("r.AutoExposure.MaxBrightness 2"));
	ExecConsole(WorldContextObject, TEXT("r.EyeAdaptationQuality 2"));
}
