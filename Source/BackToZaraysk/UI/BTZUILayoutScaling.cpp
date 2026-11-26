#include "BackToZaraysk/UI/BTZUILayoutScaling.h"

namespace BTZUILayoutScaling
{
	float ComputeUiScale(
		const FVector2D& ViewportSize,
		const FVector2D& ReferenceViewport,
		const float MinScale,
		const float MaxScale)
	{
		if (ViewportSize.X <= 0.f || ViewportSize.Y <= 0.f)
		{
			return 1.f;
		}

		const float RefW = FMath::Max(1.f, ReferenceViewport.X);
		const float RefH = FMath::Max(1.f, ReferenceViewport.Y);
		const float SX = ViewportSize.X / RefW;
		const float SY = ViewportSize.Y / RefH;
		return FMath::Clamp(FMath::Min(SX, SY), MinScale, MaxScale);
	}

	FAdaptiveLayoutResult ComputeViewportFitLayout(
		const FVector2D& ViewportSize,
		const FAdaptiveLayoutParams& Params)
	{
		FAdaptiveLayoutResult Out;
		Out.UiScale = ComputeUiScale(
			ViewportSize,
			Params.ReferenceViewport,
			Params.MinUiScale,
			Params.MaxUiScale);

		const float Margin = FMath::Clamp(Params.SafeMarginFraction, 0.f, 0.2f);
		const FVector2D Available(
			FMath::Max(1.f, ViewportSize.X * (1.f - 2.f * Margin)),
			FMath::Max(1.f, ViewportSize.Y * (1.f - 2.f * Margin)));

		const float FitRaw = FMath::Min(
			Available.X / FMath::Max(1.f, Params.DesignSize.X),
			Available.Y / FMath::Max(1.f, Params.DesignSize.Y));

		Out.LayoutCoordScale = FMath::Clamp(FitRaw, Params.MinFitScale, Params.MaxFitScale);
		Out.ScaledDesignSize = Params.DesignSize * Out.LayoutCoordScale;
		Out.LayoutOrigin = FVector2D(
			Params.DesignOffset.X * Out.LayoutCoordScale,
			Params.DesignOffset.Y * Out.LayoutCoordScale);
		return Out;
	}

	FAdaptiveLayoutResult ComputePanelFitLayout(
		const FVector2D& PanelSizePx,
		const float UiScale,
		const FAdaptiveLayoutParams& Params)
	{
		FAdaptiveLayoutResult Out;
		Out.UiScale = UiScale;

		FVector2D PanelDesign = PanelSizePx;
		if (UiScale > KINDA_SMALL_NUMBER)
		{
			PanelDesign = PanelSizePx / UiScale;
		}

		const float FitRaw = FMath::Min(
			PanelDesign.X / FMath::Max(1.f, Params.DesignSize.X),
			PanelDesign.Y / FMath::Max(1.f, Params.DesignSize.Y));
		const float FitScale = FMath::Clamp(FitRaw, Params.MinFitScale, Params.MaxFitScale);

		Out.LayoutCoordScale = UiScale * FitScale;
		const float CenterX = FMath::Max(0.f, (PanelDesign.X - Params.DesignSize.X) * 0.5f);
		const float CenterY = FMath::Max(0.f, (PanelDesign.Y - Params.DesignSize.Y) * 0.5f);
		Out.LayoutOrigin = FVector2D(
			(Params.DesignOffset.X + CenterX) * Out.LayoutCoordScale,
			(Params.DesignOffset.Y + CenterY) * Out.LayoutCoordScale);
		Out.ScaledDesignSize = Params.DesignSize * Out.LayoutCoordScale;
		return Out;
	}
}
