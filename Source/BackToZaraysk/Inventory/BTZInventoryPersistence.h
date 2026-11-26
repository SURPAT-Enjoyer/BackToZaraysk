#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Inventory/BTZInventorySaveTypes.h"

class UInventoryComponent;

namespace BTZInventoryPersistence
{
	bool AuthorityExport(UInventoryComponent* Inventory, FBTZInventorySaveData& OutData);
	bool ExportLocalControlledSnapshot(UInventoryComponent* Inventory, FBTZInventorySaveData& OutData);
	bool AuthorityImport(UInventoryComponent* Inventory, const FBTZInventorySaveData& InData);
	void ApplyEquipmentMirrorToEquippable(AActor* Owner, UEquippableItemData* Equip, const FRepEquipmentMirrorSlot& Mirror);
}
