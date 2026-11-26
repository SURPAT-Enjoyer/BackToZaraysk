#pragma once

#include "CoreMinimal.h"

// Forward declare enum (defined in InventoryItemData.h)
enum class EBallisticModel : uint8;

namespace Ballistics
{
	/**
	 * Compact per-model drag curve parameters.
	 *
	 * We intentionally keep this data small and branchless-ish:
	 * a smooth 3-regime Cd(Mach) approximation (subsonic / transonic / supersonic).
	 *
	 * This is not a full Siacci/Ingalls drag table implementation; it is a practical,
	 * fast, model-selectable approximation that can be refined later without changing callers.
	 */
	struct FDragModelParams
	{
		// Baseline drag coefficient in subsonic regime (Mach < M0).
		float CdSub = 0.3f;
		// Peak drag coefficient in transonic regime (around Mach ~1).
		float CdTrans = 0.5f;
		// High-speed drag coefficient in supersonic regime (Mach > M1).
		float CdSuper = 0.25f;

		// Transonic window [M0, M1], typically around 0.8..1.2
		float M0 = 0.8f;
		float M1 = 1.2f;

		// If true: clamp to subsonic curve (for low-speed airgun shapes).
		bool bSubsonicOnly = false;
	};

	/** Returns drag model parameters for the selected standard model. */
	BACKTOZARAYSK_API const FDragModelParams& GetDragModelParams(EBallisticModel Model);

	/**
	 * Compute an approximate Cd for the given standard model at the given speed.
	 *
	 * @param Model Standard drag model (G1/G7/...)
	 * @param SpeedMps Speed in m/s
	 * @param SpeedOfSoundMps Speed of sound in m/s (default ~343 at 20C)
	 */
	BACKTOZARAYSK_API float ComputeCd(EBallisticModel Model, float SpeedMps, float SpeedOfSoundMps = 343.0f);
}

