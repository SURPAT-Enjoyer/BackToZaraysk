#pragma once

#include "CoreMinimal.h"
#include "BallisticsAtmosphere.generated.h"

/**
 * Atmosphere parameters used by ballistic simulation.
 *
 * Notes:
 * - Density can be provided directly (precomputed) or derived from T/RH/P.
 * - Wind is expressed as scalar speed (m/s). Direction can be handled elsewhere
 *   (e.g. world wind vector); for now we store only what was requested.
 */
USTRUCT(BlueprintType)
struct BACKTOZARAYSK_API FBallisticsAtmosphere
{
	GENERATED_BODY()

	/** Air temperature, °C. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ballistics|Atmosphere", meta=(Units="C", ForceUnits="C", Delta="0.1"))
	float AirTemperatureC = 20.f;

	/** Relative humidity, %. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ballistics|Atmosphere", meta=(ClampMin="0.0", ClampMax="100.0", UIMin="0.0", UIMax="100.0", Units="%", ForceUnits="%", Delta="1.0"))
	float RelativeHumidityPercent = 50.f;

	/** Atmospheric pressure, hPa. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ballistics|Atmosphere", meta=(ClampMin="0.0", UIMin="0.0", Delta="1.0"))
	float AtmosphericPressureHPa = 1013.25f;

	/** Air density, kg/m^3. If <= 0, can be derived from T/RH/P. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ballistics|Atmosphere", meta=(ClampMin="0.0", UIMin="0.0", Delta="0.001"))
	float AirDensityKgPerM3 = 1.2041f;

	/** Wind speed magnitude, m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ballistics|Atmosphere", meta=(ClampMin="0.0", UIMin="0.0", Units="m/s", ForceUnits="m/s", Delta="0.1"))
	float WindSpeedMps = 0.f;

	/** Returns speed of sound (m/s) from temperature (ideal gas approx). */
	float GetSpeedOfSoundMps() const;

	/** Returns air density (kg/m^3). Uses AirDensityKgPerM3 if > 0, otherwise derives from T/RH/P. */
	float GetAirDensityKgPerM3() const;

	/** Derive density from temperature (C), RH (%) and pressure (hPa). */
	static float ComputeAirDensityKgPerM3(float InTempC, float InRelHumPct, float InPressureHPa);
};

