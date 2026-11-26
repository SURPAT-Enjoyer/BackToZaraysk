#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "BTZItemIconCaptureSubsystem.generated.h"

class UInventoryItemData;
class UTexture;
class UTextureRenderTarget2D;
class ABTZItemIconCaptureStudio;

/**
 * Bakes inventory icons from item WorldMesh / EquippedMesh (+ weapon mods) via SceneCapture.
 * Authored UInventoryItemData::Icon remains preferred unless ForceCapture is enabled in settings.
 */
UCLASS()
class BACKTOZARAYSK_API UBTZItemIconCaptureSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UBTZItemIconCaptureSubsystem* Get(const UObject* WorldContext);

	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

	/** Returns authored Icon, cached capture, or newly captured RT. Never allocates if Item is null. */
	UTexture* ResolveItemIcon(UInventoryItemData* Item);

	void InvalidateItem(UInventoryItemData* Item);
	void ClearCache();

private:
	uint32 ComputeCacheKey(const UInventoryItemData* Item) const;
	UObject* ResolveMeshSource(const UInventoryItemData* Item) const;
	bool EnsureStudio();
	UTextureRenderTarget2D* CaptureItem(UInventoryItemData* Item, uint32 CacheKey);

	UPROPERTY()
	TObjectPtr<ABTZItemIconCaptureStudio> Studio = nullptr;

	UPROPERTY()
	TMap<uint32, TObjectPtr<UTextureRenderTarget2D>> Cache;
};
