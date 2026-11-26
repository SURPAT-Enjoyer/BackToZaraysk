#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Inventory/EquipmentSlotType.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BTZInventorySaveTypes.generated.h"

USTRUCT()
struct FBTZSavedAdditionalStorageRow
{
	GENERATED_BODY()

	UPROPERTY()
	int32 ItemIndex = INDEX_NONE;

	UPROPERTY()
	int32 GridIdx = 0;

	UPROPERTY()
	int32 CellX = 0;

	UPROPERTY()
	int32 CellY = 0;

	UPROPERTY()
	bool bRot = false;
};

USTRUCT()
struct FBTZSavedEquipmentMirrorSlot
{
	GENERATED_BODY()

	UPROPERTY()
	TEnumAsByte<EEquipmentSlotType> Slot = EEquipmentSlotType::None;

	UPROPERTY()
	int32 EquippedItemIndex = INDEX_NONE;

	UPROPERTY()
	FRepEquipmentMirrorSlot Mirror;

	UPROPERTY()
	TArray<FBTZSavedAdditionalStorageRow> StorageRows;
};

USTRUCT()
struct FBTZSavedInventoryItem
{
	GENERATED_BODY()

	UPROPERTY()
	FSoftClassPath ItemDataClassPath;

	UPROPERTY()
	FSoftClassPath PickupActorClassPath;

	UPROPERTY()
	int32 CurrentStack = 1;

	UPROPERTY()
	int32 ConditionPercent = 100;

	UPROPERTY()
	float CurrentHeat = 0.f;

	UPROPERTY()
	int32 MagazineCurrentCapacity = 0;

	UPROPERTY()
	FSoftClassPath LoadedAmmoClassPath;

	UPROPERTY()
	int32 FirearmChamberCapacity = 0;
};

USTRUCT()
struct FBTZSavedBackpackRow
{
	GENERATED_BODY()

	UPROPERTY()
	int32 ItemIndex = INDEX_NONE;

	UPROPERTY()
	int32 Position = 0;
};

USTRUCT()
struct FBTZSavedPocketRow
{
	GENERATED_BODY()

	UPROPERTY()
	int32 ItemIndex = INDEX_NONE;

	UPROPERTY()
	int32 PocketIndex = 1;

	UPROPERTY()
	int32 CellX = 0;

	UPROPERTY()
	int32 CellY = 0;

	UPROPERTY()
	bool bRot = false;
};

USTRUCT()
struct FBTZInventorySaveData
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FBTZSavedInventoryItem> Items;

	UPROPERTY()
	TArray<FBTZSavedEquipmentMirrorSlot> Equipment;

	UPROPERTY()
	TArray<FBTZSavedBackpackRow> Backpack;

	UPROPERTY()
	TArray<int32> BeltItemIndices;

	UPROPERTY()
	TArray<FBTZSavedPocketRow> Pockets;
};
