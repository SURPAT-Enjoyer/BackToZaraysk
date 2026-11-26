#include "BallisticsDragModels.h"

#include "BackToZaraysk/Inventory/InventoryItemData.h" // EBallisticModel

namespace
{
	static float SmoothStep01(float x)
	{
		x = FMath::Clamp(x, 0.f, 1.f);
		return x * x * (3.f - 2.f * x);
	}

	static float Lerp(float a, float b, float t)
	{
		return a + (b - a) * t;
	}

	// NOTE: These parameter sets are intentionally compact.
	// They represent *shape families* corresponding to the named standards
	// (spitzer/boat-tail vs blunt vs sphere vs flat, etc).
	//
	// If later you want true G-model tables (Siacci/Ingalls), keep the public API
	// and replace ComputeCd() implementation with table-based drag functions.
	static const Ballistics::FDragModelParams& Params_G1()
	{
		// G1: blunt-ish reference projectile (higher transonic drag).
		static const Ballistics::FDragModelParams P{ .CdSub = 0.33f, .CdTrans = 0.65f, .CdSuper = 0.28f, .M0 = 0.75f, .M1 = 1.25f, .bSubsonicOnly = false };
		return P;
	}
	static const Ballistics::FDragModelParams& Params_G2()
	{
		static const Ballistics::FDragModelParams P{ .CdSub = 0.32f, .CdTrans = 0.62f, .CdSuper = 0.27f, .M0 = 0.75f, .M1 = 1.25f, .bSubsonicOnly = false };
		return P;
	}
	static const Ballistics::FDragModelParams& Params_G5()
	{
		static const Ballistics::FDragModelParams P{ .CdSub = 0.30f, .CdTrans = 0.58f, .CdSuper = 0.26f, .M0 = 0.78f, .M1 = 1.22f, .bSubsonicOnly = false };
		return P;
	}
	static const Ballistics::FDragModelParams& Params_G6()
	{
		// G6: more streamlined than G1.
		static const Ballistics::FDragModelParams P{ .CdSub = 0.28f, .CdTrans = 0.52f, .CdSuper = 0.24f, .M0 = 0.80f, .M1 = 1.20f, .bSubsonicOnly = false };
		return P;
	}
	static const Ballistics::FDragModelParams& Params_G7()
	{
		// G7: boat-tail spitzer reference (lower drag, narrower transonic bump).
		static const Ballistics::FDragModelParams P{ .CdSub = 0.26f, .CdTrans = 0.44f, .CdSuper = 0.22f, .M0 = 0.85f, .M1 = 1.15f, .bSubsonicOnly = false };
		return P;
	}
	static const Ballistics::FDragModelParams& Params_G8()
	{
		static const Ballistics::FDragModelParams P{ .CdSub = 0.27f, .CdTrans = 0.48f, .CdSuper = 0.23f, .M0 = 0.83f, .M1 = 1.17f, .bSubsonicOnly = false };
		return P;
	}
	static const Ballistics::FDragModelParams& Params_GI()
	{
		static const Ballistics::FDragModelParams P{ .CdSub = 0.31f, .CdTrans = 0.60f, .CdSuper = 0.27f, .M0 = 0.76f, .M1 = 1.24f, .bSubsonicOnly = false };
		return P;
	}

	// Non-bullet shapes / airgun families:
	static const Ballistics::FDragModelParams& Params_GC_FlatCylinder()
	{
		// Flat cylinder / wadcutter-like: high Cd.
		static const Ballistics::FDragModelParams P{ .CdSub = 0.75f, .CdTrans = 1.10f, .CdSuper = 0.85f, .M0 = 0.70f, .M1 = 1.30f, .bSubsonicOnly = false };
		return P;
	}
	static const Ballistics::FDragModelParams& Params_GL_RoundNose()
	{
		static const Ballistics::FDragModelParams P{ .CdSub = 0.42f, .CdTrans = 0.80f, .CdSuper = 0.35f, .M0 = 0.75f, .M1 = 1.25f, .bSubsonicOnly = false };
		return P;
	}
	static const Ballistics::FDragModelParams& Params_GS_Sphere()
	{
		// Sphere Cd ~0.47 subsonic; transonic bump bigger.
		static const Ballistics::FDragModelParams P{ .CdSub = 0.47f, .CdTrans = 0.95f, .CdSuper = 0.60f, .M0 = 0.80f, .M1 = 1.20f, .bSubsonicOnly = false };
		return P;
	}

	static const Ballistics::FDragModelParams& Params_GA_Airgun()
	{
		static const Ballistics::FDragModelParams P{ .CdSub = 0.55f, .CdTrans = 0.90f, .CdSuper = 0.65f, .M0 = 0.85f, .M1 = 1.15f, .bSubsonicOnly = true };
		return P;
	}
	static const Ballistics::FDragModelParams& Params_GM_Airgun()
	{
		static const Ballistics::FDragModelParams P{ .CdSub = 0.50f, .CdTrans = 0.85f, .CdSuper = 0.62f, .M0 = 0.85f, .M1 = 1.15f, .bSubsonicOnly = true };
		return P;
	}
	static const Ballistics::FDragModelParams& Params_GP_AirgunPellet()
	{
		static const Ballistics::FDragModelParams P{ .CdSub = 0.60f, .CdTrans = 0.95f, .CdSuper = 0.70f, .M0 = 0.85f, .M1 = 1.15f, .bSubsonicOnly = true };
		return P;
	}
	static const Ballistics::FDragModelParams& Params_GF_Airgun()
	{
		static const Ballistics::FDragModelParams P{ .CdSub = 0.52f, .CdTrans = 0.88f, .CdSuper = 0.63f, .M0 = 0.85f, .M1 = 1.15f, .bSubsonicOnly = true };
		return P;
	}
	static const Ballistics::FDragModelParams& Params_RA4()
	{
		// RA4: treat as streamlined modern rifle-like reference by default.
		static const Ballistics::FDragModelParams P{ .CdSub = 0.25f, .CdTrans = 0.42f, .CdSuper = 0.21f, .M0 = 0.86f, .M1 = 1.14f, .bSubsonicOnly = false };
		return P;
	}
	static const Ballistics::FDragModelParams& Params_RA4_Extended()
	{
		static const Ballistics::FDragModelParams P{ .CdSub = 0.24f, .CdTrans = 0.40f, .CdSuper = 0.20f, .M0 = 0.88f, .M1 = 1.12f, .bSubsonicOnly = false };
		return P;
	}
	static const Ballistics::FDragModelParams& Params_GFlat_Bauman()
	{
		// Flat airgun standard: very draggy, typically subsonic usage.
		static const Ballistics::FDragModelParams P{ .CdSub = 0.85f, .CdTrans = 1.20f, .CdSuper = 0.95f, .M0 = 0.80f, .M1 = 1.20f, .bSubsonicOnly = true };
		return P;
	}
}

namespace Ballistics
{
	const FDragModelParams& GetDragModelParams(EBallisticModel Model)
	{
		switch (Model)
		{
		case EBallisticModel::G1: return Params_G1();
		case EBallisticModel::G2: return Params_G2();
		case EBallisticModel::G5: return Params_G5();
		case EBallisticModel::G6: return Params_G6();
		case EBallisticModel::G7: return Params_G7();
		case EBallisticModel::G8: return Params_G8();
		case EBallisticModel::GI: return Params_GI();
		case EBallisticModel::GC: return Params_GC_FlatCylinder();
		case EBallisticModel::GL: return Params_GL_RoundNose();
		case EBallisticModel::GA: return Params_GA_Airgun();
		case EBallisticModel::GM: return Params_GM_Airgun();
		case EBallisticModel::GP: return Params_GP_AirgunPellet();
		case EBallisticModel::GS: return Params_GS_Sphere();
		case EBallisticModel::GF: return Params_GF_Airgun();
		case EBallisticModel::RA4: return Params_RA4();
		case EBallisticModel::RA4Extended: return Params_RA4_Extended();
		case EBallisticModel::GFlatAirgunMctuBauman: return Params_GFlat_Bauman();
		default: return Params_G7();
		}
	}

	float ComputeCd(EBallisticModel Model, float SpeedMps, float SpeedOfSoundMps)
	{
		const FDragModelParams& P = GetDragModelParams(Model);
		SpeedMps = FMath::Max(0.f, SpeedMps);
		SpeedOfSoundMps = FMath::Max(1.f, SpeedOfSoundMps);
		float M = SpeedMps / SpeedOfSoundMps;

		if (P.bSubsonicOnly)
		{
			// Clamp Mach to subsonic range so callers can't accidentally use these curves above ~1.
			M = FMath::Min(M, 0.999f);
		}

		// Regime blend:
		// subsonic: CdSub
		// transonic window: smooth up to CdTrans around Mach~1
		// supersonic: approach CdSuper
		if (M <= P.M0)
		{
			return P.CdSub;
		}
		if (M < 1.0f)
		{
			const float t = SmoothStep01((M - P.M0) / FMath::Max(0.001f, (1.0f - P.M0)));
			return Lerp(P.CdSub, P.CdTrans, t);
		}
		if (M < P.M1)
		{
			const float t = SmoothStep01((M - 1.0f) / FMath::Max(0.001f, (P.M1 - 1.0f)));
			return Lerp(P.CdTrans, P.CdSuper, t);
		}
		return P.CdSuper;
	}
}

