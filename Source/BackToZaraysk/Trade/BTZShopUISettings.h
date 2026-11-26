#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "BTZShopUISettings.generated.h"

class UTexture2D;

/** Project Settings → BackToZaraysk → Shop UI */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "BTZ Shop UI"))
class BACKTOZARAYSK_API UBTZShopUISettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UBTZShopUISettings();

	static const UBTZShopUISettings* Get();

	UPROPERTY(EditAnywhere, Config, Category = "Layout Placeholder")
	bool bEnableLayoutPlaceholder = true;

	UPROPERTY(EditAnywhere, Config, Category = "Layout Placeholder", meta = (AllowedClasses = "/Script/Engine.Texture2D"))
	TSoftObjectPtr<UTexture2D> LayoutPlaceholderTexture;

	UPROPERTY(EditAnywhere, Config, Category = "Layout Placeholder", meta = (ClampMin = "1"))
	FVector2D LayoutPlaceholderDesignSize = FVector2D(1280.f, 853.f);

	UPROPERTY(EditAnywhere, Config, Category = "Layout Placeholder")
	FVector2D LayoutPlaceholderDesignOffset = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, Config, Category = "Layout Placeholder", meta = (ClampMin = "0", ClampMax = "1"))
	float LayoutPlaceholderOpacity = 1.f;

	UPROPERTY(EditAnywhere, Config, Category = "Adaptive Layout")
	FVector2D ReferenceViewportSize = FVector2D(1920.f, 1080.f);

	UPROPERTY(EditAnywhere, Config, Category = "Adaptive Layout", meta = (ClampMin = "0", ClampMax = "0.2"))
	float ViewportSafeMargin = 0.03f;

	UPROPERTY(EditAnywhere, Config, Category = "Adaptive Layout", meta = (ClampMin = "0.1", ClampMax = "2"))
	float MinLayoutScale = 0.45f;

	UPROPERTY(EditAnywhere, Config, Category = "Adaptive Layout", meta = (ClampMin = "0.5", ClampMax = "4"))
	float MaxLayoutScale = 2.f;
};
