#pragma once

#include "CoreMinimal.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/Widget.h"

namespace BTZContextMenuPositioning
{
	inline FVector2D MeasureWidgetSize(UWidget* Widget)
	{
		if (!Widget)
		{
			return FVector2D::ZeroVector;
		}

		Widget->ForceLayoutPrepass();

		FVector2D Size = Widget->GetCachedGeometry().GetLocalSize();
		if (Size.X <= 0.f || Size.Y <= 0.f)
		{
			Size = Widget->GetDesiredSize();
		}

		return Size;
	}

	inline bool ShouldAnchorBottomLeftOnCursor(const FVector2D& CursorScreenPos, const FVector2D& ViewportSize)
	{
		return ViewportSize.Y > 0.f && CursorScreenPos.Y >= ViewportSize.Y * 0.5f;
	}

	/** Viewport position: top-left on cursor in upper half, bottom-left on cursor in lower half. */
	inline FVector2D ComputeViewportPosition(
		const FVector2D& CursorScreenPos,
		const FVector2D& MenuSize,
		const UObject* WorldContextObject)
	{
		const FVector2D ViewportSize = UWidgetLayoutLibrary::GetViewportSize(WorldContextObject);
		FVector2D Pos = CursorScreenPos;

		if (ShouldAnchorBottomLeftOnCursor(CursorScreenPos, ViewportSize))
		{
			Pos.Y -= MenuSize.Y;
		}

		constexpr float Margin = 4.f;
		if (ViewportSize.X > 0.f && ViewportSize.Y > 0.f)
		{
			Pos.X = FMath::Clamp(Pos.X, Margin, FMath::Max(Margin, ViewportSize.X - MenuSize.X - Margin));
			Pos.Y = FMath::Clamp(Pos.Y, Margin, FMath::Max(Margin, ViewportSize.Y - MenuSize.Y - Margin));
		}

		return Pos;
	}

	/** Canvas local position with the same vertical anchor rule (half-screen uses screen Y). */
	inline FVector2D ComputeCanvasPosition(
		const FVector2D& CursorScreenPos,
		const FVector2D& ParentLocalCursorPos,
		const FVector2D& MenuSize,
		const UObject* WorldContextObject)
	{
		const FVector2D ViewportSize = UWidgetLayoutLibrary::GetViewportSize(WorldContextObject);
		FVector2D Pos = ParentLocalCursorPos;

		if (ShouldAnchorBottomLeftOnCursor(CursorScreenPos, ViewportSize))
		{
			Pos.Y -= MenuSize.Y;
		}

		return Pos;
	}
}
