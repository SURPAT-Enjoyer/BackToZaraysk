#include "BallisticsAtmosphere.h"

float FBallisticsAtmosphere::GetSpeedOfSoundMps() const
{
	// Ideal gas approximation for air: a ≈ 331.3 + 0.606 * T(°C)
	return 331.3f + 0.606f * AirTemperatureC;
}

float FBallisticsAtmosphere::GetAirDensityKgPerM3() const
{
	if (AirDensityKgPerM3 > 0.f)
	{
		return AirDensityKgPerM3;
	}
	return ComputeAirDensityKgPerM3(AirTemperatureC, RelativeHumidityPercent, AtmosphericPressureHPa);
}

float FBallisticsAtmosphere::ComputeAirDensityKgPerM3(float InTempC, float InRelHumPct, float InPressureHPa)
{
	// CIPM-ish approximation using partial pressures of dry air and water vapor.
	// Good enough for gameplay ballistics; avoids heavy dependencies.
	//
	// Inputs:
	// - Temperature in Celsius
	// - Relative humidity in %
	// - Pressure in hPa
	//
	// Constants:
	const float T = InTempC + 273.15f; // K
	const float P = FMath::Max(0.f, InPressureHPa) * 100.f; // Pa
	const float RH = FMath::Clamp(InRelHumPct, 0.f, 100.f) / 100.f;

	// Saturation vapor pressure over water (Tetens formula), Pa.
	// es(Tc) = 6.1078 * 10^(7.5 Tc / (Tc + 237.3)) hPa
	const float Tc = InTempC;
	const float Es_hPa = 6.1078f * FMath::Pow(10.f, (7.5f * Tc) / (Tc + 237.3f));
	const float e = RH * Es_hPa * 100.f; // Pa

	// Partial pressure of dry air:
	const float Pd = FMath::Max(0.f, P - e);

	// Specific gas constants:
	const float Rd = 287.05f;  // J/(kg·K) dry air
	const float Rv = 461.495f; // J/(kg·K) water vapor

	// Density:
	const float Rho = (Pd / (Rd * T)) + (e / (Rv * T));
	return FMath::Max(0.f, Rho);
}

