#include "BackToZaraysk/Ballistics/BallisticsSurfaceSettings.h"

const FBallisticsSurfaceRicochetParams& UBallisticsSurfaceSettings::GetRicochetParams(EPhysicalSurface Surface) const
{
	if (const FBallisticsSurfaceRicochetParams* Found = RicochetBySurface.Find(Surface))
	{
		return *Found;
	}
	return DefaultRicochet;
}

const FBallisticsSurfacePenetrationParams& UBallisticsSurfaceSettings::GetPenetrationParams(EPhysicalSurface Surface) const
{
	if (const FBallisticsSurfacePenetrationParams* Found = PenetrationBySurface.Find(Surface))
	{
		return *Found;
	}
	return DefaultPenetration;
}

const FBallisticsSurfaceImpulseParams& UBallisticsSurfaceSettings::GetImpulseParams(EPhysicalSurface Surface) const
{
	if (const FBallisticsSurfaceImpulseParams* Found = ImpulseBySurface.Find(Surface))
	{
		return *Found;
	}
	return DefaultImpulse;
}

