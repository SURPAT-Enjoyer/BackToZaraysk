#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "BallisticsSurfaceSettings.generated.h"

/**
 * Per-surface tuning for ricochets.
 *
 * We treat ammo's ricochet parameters as "base", then apply surface multipliers/overrides.
 */
USTRUCT(BlueprintType)
struct BACKTOZARAYSK_API FBallisticsSurfaceRicochetParams
{
	GENERATED_BODY()

	/** Multiply ammo RicochetChance by this. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Ricochet", meta=(ClampMin="0.0", UIMin="0.0", Delta="0.01"))
	float ChanceMultiplier = 1.0f;

	/**
	 * Multiply ammo RicochetEnergyLoss by this (clamped to 0..0.95).
	 * Higher => more speed lost on ricochet for this surface.
	 */
	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Ricochet", meta=(ClampMin="0.0", UIMin="0.0", Delta="0.01"))
	float EnergyLossMultiplier = 1.0f;

	/** Minimum bullet speed for ricochet attempts on this surface. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Ricochet", meta=(ClampMin="0.0", UIMin="0.0", Units="m/s", ForceUnits="m/s", Delta="1.0"))
	float MinSpeedMps = 0.0f;

	/**
	 * Randomize reflected direction within a cone (degrees).
	 * 0 => perfect mirror reflection. 5..15 => rough surfaces.
	 */
	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Ricochet", meta=(ClampMin="0.0", ClampMax="45.0", UIMin="0.0", UIMax="45.0", Units="deg", ForceUnits="deg", Delta="0.1"))
	float RoughnessConeHalfAngleDeg = 0.0f;

	/** If true, use this surface angle window instead of ammo's window. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Ricochet")
	bool bOverrideAngleWindow = false;

	/** Grazing angle window (deg) relative to surface plane, used when bOverrideAngleWindow = true. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Ricochet", meta=(ClampMin="0.0", ClampMax="90.0", UIMin="0.0", UIMax="90.0", Units="deg", ForceUnits="deg", Delta="0.1", EditCondition="bOverrideAngleWindow"))
	float MinGrazingAngleDeg = 0.0f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Ricochet", meta=(ClampMin="0.0", ClampMax="90.0", UIMin="0.0", UIMax="90.0", Units="deg", ForceUnits="deg", Delta="0.1", EditCondition="bOverrideAngleWindow"))
	float MaxGrazingAngleDeg = 90.0f;
};

USTRUCT(BlueprintType)
struct BACKTOZARAYSK_API FBallisticsSurfacePenetrationParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Penetration")
	bool bCanPenetrate = true;

	/** Simplified material thickness in cm (variant A). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Penetration", meta=(ClampMin="0.0", UIMin="0.0", Units="cm", ForceUnits="cm", Delta="0.1"))
	float ThicknessCm = 10.0f;

	/** Material resistance expressed as mm RHA per 1 cm of this material. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Penetration", meta=(ClampMin="0.0", UIMin="0.0", Units="mm", ForceUnits="mm", Delta="0.1"))
	float ResistanceMmRhaPerCm = 0.0f;

	/**
	 * Additional energy loss factor per cm (multiplies ammo PenetrationEnergyLossPerCm).
	 * Interpreted as "fraction of current energy lost per cm" after multiplying by ammo.
	 */
	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Penetration", meta=(ClampMin="0.0", UIMin="0.0", Delta="0.01"))
	float EnergyLossMultiplier = 1.0f;

	/** Random deflection within cone after penetration (degrees). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Penetration", meta=(ClampMin="0.0", ClampMax="45.0", UIMin="0.0", UIMax="45.0", Units="deg", ForceUnits="deg", Delta="0.1"))
	float DeflectionConeHalfAngleDeg = 0.0f;

	/** Minimum remaining speed after penetration; if lower, bullet stops. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Penetration", meta=(ClampMin="0.0", UIMin="0.0", Units="m/s", ForceUnits="m/s", Delta="1.0"))
	float MinExitSpeedMps = 0.0f;
};

USTRUCT(BlueprintType)
struct BACKTOZARAYSK_API FBallisticsSurfaceImpulseParams
{
	GENERATED_BODY()

	/** If true, apply impulse to simulating physics components on hit. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Impulse")
	bool bApplyImpulse = true;

	/** Portion of bullet momentum transferred to the object (0..1). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Impulse", meta=(ClampMin="0.0", ClampMax="1.0", UIMin="0.0", UIMax="1.0", Delta="0.01"))
	float MomentumTransfer = 0.15f;

	/** Extra scaling of impulse. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Impulse", meta=(ClampMin="0.0", UIMin="0.0", Delta="0.1"))
	float ImpulseScale = 1.0f;
};

USTRUCT(BlueprintType)
struct BACKTOZARAYSK_API FBallisticsSurfaceParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Surface")
	FBallisticsSurfaceRicochetParams Ricochet;

	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Surface")
	FBallisticsSurfacePenetrationParams Penetration;

	UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Surface")
	FBallisticsSurfaceImpulseParams Impulse;
};

/**
 * Project Settings -> Game -> Ballistics Surface Settings
 */
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Ballistics Surface Settings"))
class BACKTOZARAYSK_API UBallisticsSurfaceSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Default params if surface isn't found. */
	UPROPERTY(EditAnywhere, Config, Category="Ricochet")
	FBallisticsSurfaceRicochetParams DefaultRicochet;

	/** Per physical surface overrides (SurfaceType1..). */
	UPROPERTY(EditAnywhere, Config, Category="Ricochet")
	TMap<TEnumAsByte<EPhysicalSurface>, FBallisticsSurfaceRicochetParams> RicochetBySurface;

	UPROPERTY(EditAnywhere, Config, Category="Penetration")
	FBallisticsSurfacePenetrationParams DefaultPenetration;

	UPROPERTY(EditAnywhere, Config, Category="Penetration")
	TMap<TEnumAsByte<EPhysicalSurface>, FBallisticsSurfacePenetrationParams> PenetrationBySurface;

	UPROPERTY(EditAnywhere, Config, Category="Impulse")
	FBallisticsSurfaceImpulseParams DefaultImpulse;

	UPROPERTY(EditAnywhere, Config, Category="Impulse")
	TMap<TEnumAsByte<EPhysicalSurface>, FBallisticsSurfaceImpulseParams> ImpulseBySurface;

	/** Get params for a surface, falling back to DefaultRicochet. */
	const FBallisticsSurfaceRicochetParams& GetRicochetParams(EPhysicalSurface Surface) const;

	const FBallisticsSurfacePenetrationParams& GetPenetrationParams(EPhysicalSurface Surface) const;

	const FBallisticsSurfaceImpulseParams& GetImpulseParams(EPhysicalSurface Surface) const;

	virtual FName GetCategoryName() const override { return FName(TEXT("Game")); }
};

