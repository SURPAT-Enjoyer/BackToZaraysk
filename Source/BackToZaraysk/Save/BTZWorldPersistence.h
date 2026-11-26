#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Save/BTZWorldStateTypes.h"
class APickupBase;
class UEquipModBaseItemData;
class UInventoryItemData;
class UWorld;
struct FBTZStorageSaveData;
struct FBTZWorldStateSaveData;

namespace BTZWorldPersistence
{
	FString MakeStableActorPath(const AActor* Actor);
	bool AuthorityExport(UWorld* World, FBTZWorldStateSaveData& OutData);
	void AuthorityCollectRuntimeDrops(UWorld* World, const TSet<FGuid>& RemovedDropIds, TArray<FBTZRuntimeDropSaveRecord>& OutDrops);
	void AuthoritySpawnRuntimeDrops(UWorld* World, const TArray<FBTZRuntimeDropSaveRecord>& Drops);
}

namespace BTZStoragePersistence
{
	bool AuthorityExport(const UEquipModBaseItemData* Storage, FBTZStorageSaveData& OutData);
	bool AuthorityImport(
		AActor* Outer,
		UEquipModBaseItemData* Storage,
		const FBTZStorageSaveData& InData,
		TFunctionRef<void(UInventoryItemData*)> RegisterItem);
}
