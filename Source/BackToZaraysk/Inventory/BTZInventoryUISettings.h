#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "BTZInventoryUISettings.generated.h"

class UTexture2D;

/** Project Settings → BackToZaraysk → Inventory UI */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "BTZ Inventory UI"))
class BACKTOZARAYSK_API UBTZInventoryUISettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UBTZInventoryUISettings();

	static const UBTZInventoryUISettings* Get();

	/** Показывать текстуру-макет под слотами левой панели инвентаря. */
	UPROPERTY(EditAnywhere, Config, Category = "Layout Placeholder")
	bool bEnableLayoutPlaceholder = true;

	/** Текстура-макет (по умолчанию /Game/UI/T_InventoryLayoutPlaceholder). */
	UPROPERTY(EditAnywhere, Config, Category = "Layout Placeholder", meta = (AllowedClasses = "/Script/Engine.Texture2D"))
	TSoftObjectPtr<UTexture2D> LayoutPlaceholderTexture;

	/** Размер макета в дизайн-пикселях (должен совпадать с размером текстуры). */
	UPROPERTY(EditAnywhere, Config, Category = "Layout Placeholder", meta = (ClampMin = "1"))
	FVector2D LayoutPlaceholderDesignSize = FVector2D(859.f, 1024.f);

	/** Смещение макета внутри левой панели (дизайн-пиксели). */
	UPROPERTY(EditAnywhere, Config, Category = "Layout Placeholder")
	FVector2D LayoutPlaceholderDesignOffset = FVector2D::ZeroVector;

	/** Прозрачность макета (0 — невидим, 1 — полностью непрозрачен). */
	UPROPERTY(EditAnywhere, Config, Category = "Layout Placeholder", meta = (ClampMin = "0", ClampMax = "1", UIMin = "0", UIMax = "1"))
	float LayoutPlaceholderOpacity = 1.f;

	/** Референсное разрешение для масштабирования UI (обычно 1920×1080). */
	UPROPERTY(EditAnywhere, Config, Category = "Adaptive Layout")
	FVector2D ReferenceViewportSize = FVector2D(1920.f, 1080.f);

	/** Отступ от краёв viewport (доля ширины/высоты, 0.03 = 3%). */
	UPROPERTY(EditAnywhere, Config, Category = "Adaptive Layout", meta = (ClampMin = "0", ClampMax = "0.2"))
	float ViewportSafeMargin = 0.03f;

	/** Минимальный масштаб layout при уменьшении окна. */
	UPROPERTY(EditAnywhere, Config, Category = "Adaptive Layout", meta = (ClampMin = "0.1", ClampMax = "2"))
	float MinLayoutScale = 0.45f;

	/** Максимальный масштаб layout при увеличении окна. */
	UPROPERTY(EditAnywhere, Config, Category = "Adaptive Layout", meta = (ClampMin = "0.5", ClampMax = "4"))
	float MaxLayoutScale = 2.f;

	/** Скрывать отдельный силуэт, если включён макет (на макете силуэт уже нарисован). */
	UPROPERTY(EditAnywhere, Config, Category = "Layout Placeholder")
	bool bHideSilhouetteWhenPlaceholderShown = true;

	// --- Journal tab ---

	/**
	 * Подложка вкладки «Журнал».
	 * Назначьте вручную: Project Settings → BackToZaraysk → Inventory UI → Journal Background Texture.
	 */
	UPROPERTY(EditAnywhere, Config, Category = "Journal", meta = (AllowedClasses = "/Script/Engine.Texture2D"))
	TSoftObjectPtr<UTexture2D> JournalBackgroundTexture;

	/** Размер подложки журнала в дизайн-пикселях (если Zero — растянуть на доступную область). */
	UPROPERTY(EditAnywhere, Config, Category = "Journal", meta = (ClampMin = "0"))
	FVector2D JournalBackgroundDesignSize = FVector2D(1200.f, 900.f);

	/** Прозрачность подложки журнала. */
	UPROPERTY(EditAnywhere, Config, Category = "Journal", meta = (ClampMin = "0", ClampMax = "1", UIMin = "0", UIMax = "1"))
	float JournalBackgroundOpacity = 1.f;

	// --- Auto icons from 3D mesh ---

	/** Если Icon пустой — снять иконку с WorldMesh / EquippedMesh (и модов оружия). */
	UPROPERTY(EditAnywhere, Config, Category = "Item Icons")
	bool bAutoCaptureMissingItemIcons = true;

	/** Игнорировать авторскую Icon и всегда печь из меша (для отладки / единый стиль). */
	UPROPERTY(EditAnywhere, Config, Category = "Item Icons")
	bool bForceCaptureItemIconsFromMesh = false;

	/** Размер RT иконки (квадрат). */
	UPROPERTY(EditAnywhere, Config, Category = "Item Icons", meta = (ClampMin = "32", ClampMax = "1024", UIMin = "32", UIMax = "1024"))
	int32 IconCaptureResolution = 256;

	/** Фон SceneCapture при выпекании иконки. */
	UPROPERTY(EditAnywhere, Config, Category = "Item Icons")
	FLinearColor IconCaptureBackground = FLinearColor(0.18f, 0.19f, 0.22f, 1.f);
};
