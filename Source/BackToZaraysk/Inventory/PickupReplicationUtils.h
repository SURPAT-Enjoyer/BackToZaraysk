#pragma once

#include "CoreMinimal.h"
#include "InventoryComponent.h"

class UEquippableItemData;
class UInventoryItemData;

namespace PickupReplicationUtils
{
	BACKTOZARAYSK_API void BuildRepEquipmentMirrorSlotFromEquippable(UEquippableItemData* Src, FRepEquipmentMirrorSlot& Out);
	BACKTOZARAYSK_API uint32 ComputeStorageContentVersion(UInventoryItemData* RootItem);
	BACKTOZARAYSK_API uint32 ComputeServerItemInstanceId(UInventoryItemData* Item);
}
