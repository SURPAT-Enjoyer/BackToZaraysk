#pragma once

#include "CoreMinimal.h"

class UEquipModBaseItemData;
class UInventoryComponent;
class UInventoryItemData;

/** Размещение предметов в mod-storage (контейнер, жилет, рюкзак). */
class BACKTOZARAYSK_API FBTZStoragePlacement
{
public:
	/** Inv опционален: если задан — регистрирует предмет для репликации инвентаря. */
	static bool TryPlaceInModStorage(
		UEquipModBaseItemData* Mod,
		UInventoryItemData* Item,
		UInventoryComponent* Inv = nullptr);
};
