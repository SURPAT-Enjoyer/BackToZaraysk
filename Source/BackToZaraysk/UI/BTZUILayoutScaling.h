#pragma once

#include "CoreMinimal.h"

/** Общая математика адаптивного UI под разрешение viewport (1920×1080 — референс). */
namespace BTZUILayoutScaling
{
	struct FAdaptiveLayoutParams
	{
		FVector2D ReferenceViewport = FVector2D(1920.f, 1080.f);
		FVector2D DesignSize = FVector2D(1280.f, 720.f);
		FVector2D DesignOffset = FVector2D::ZeroVector;
		float SafeMarginFraction = 0.03f;
		float MinUiScale = 0.45f;
		float MaxUiScale = 2.f;
		float MinFitScale = 0.45f;
		float MaxFitScale = 2.f;
	};

	struct FAdaptiveLayoutResult
	{
		float UiScale = 1.f;
		float LayoutCoordScale = 1.f;
		FVector2D LayoutOrigin = FVector2D::ZeroVector;
		FVector2D ScaledDesignSize = FVector2D::ZeroVector;
	};

	float ComputeUiScale(
		const FVector2D& ViewportSize,
		const FVector2D& ReferenceViewport,
		float MinScale,
		float MaxScale);

	/** Центрированный макет во viewport (окно торговли и т.п.). */
	FAdaptiveLayoutResult ComputeViewportFitLayout(
		const FVector2D& ViewportSize,
		const FAdaptiveLayoutParams& Params);

	/** Вписать design-макет в панель (левая половина инвентаря). */
	FAdaptiveLayoutResult ComputePanelFitLayout(
		const FVector2D& PanelSizePx,
		float UiScale,
		const FAdaptiveLayoutParams& Params);
}
