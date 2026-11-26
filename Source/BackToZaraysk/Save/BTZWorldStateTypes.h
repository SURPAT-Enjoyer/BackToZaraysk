#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Inventory/BTZInventorySaveTypes.h"
#include "BTZWorldStateTypes.generated.h"

USTRUCT()
struct FBTZStorageSaveData
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FBTZSavedInventoryItem> Items;

	UPROPERTY()
	TArray<FBTZSavedAdditionalStorageRow> Placements;
};

USTRUCT()
struct FBTZContainerSaveRecord
{
	GENERATED_BODY()

	UPROPERTY()
	FString ActorPath;

	UPROPERTY()
	bool bLootGenerated = false;

	UPROPERTY()
	FBTZStorageSaveData Storage;
};

USTRUCT()
struct FBTZRuntimeDropSaveRecord
{
	GENERATED_BODY()

	UPROPERTY()
	FGuid DropId;

	UPROPERTY()
	FTransform WorldTransform;

	UPROPERTY()
	FSoftClassPath PickupActorClassPath;

	UPROPERTY()
	FBTZSavedInventoryItem Item;

	UPROPERTY()
	bool bHasEquippableMirror = false;

	UPROPERTY()
	FRepEquipmentMirrorSlot EquippableMirror;
};

USTRUCT()
struct FBTZWorldStateSaveData
{
	GENERATED_BODY()

	UPROPERTY()
	FString SavedMapShortName;

	UPROPERTY()
	TArray<FBTZContainerSaveRecord> Containers;

	UPROPERTY()
	TArray<FString> RemovedLevelPickupPaths;

	UPROPERTY()
	TArray<FBTZRuntimeDropSaveRecord> RuntimeDrops;
};
