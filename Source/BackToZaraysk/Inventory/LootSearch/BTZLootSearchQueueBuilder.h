#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Inventory/LootSearch/BTZLootSearchTypes.h"

class AActor;
class ABTZBaseCharacter;
class UInventoryItemData;

struct FBTZLootSearchQueueEntry
{
	uint32 ItemId = 0;
	TWeakObjectPtr<UInventoryItemData> Item;
};

class BACKTOZARAYSK_API BTZLootSearchQueueBuilder
{
public:
	static FBTZLootSearchTargetKey MakeKey(
		AActor* ContextActor,
		UInventoryItemData* StorageRoot,
		EBTZLootSearchScope Scope);

	static void BuildFromStorageRoot(
		UInventoryItemData* StorageRoot,
		TArray<FBTZLootSearchQueueEntry>& OutQueue);

	static FBTZLootSearchTargetKey MakeCorpseSurfaceKey(ABTZBaseCharacter* Corpse);

	static void BuildFromCorpseSurface(
		ABTZBaseCharacter* Corpse,
		TArray<FBTZLootSearchQueueEntry>& OutQueue);

	static EBTZLootSearchScope ResolveStorageOpenScope(AActor* ContextActor);

	static UInventoryItemData* FindStorageRootContainingItemOnCorpse(
		ABTZBaseCharacter* Corpse,
		UInventoryItemData* Item);
};
