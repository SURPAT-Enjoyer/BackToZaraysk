#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "BackToZaraysk/Inventory/LootSearch/BTZLootSearchTypes.h"
#include "BTZLootSearchSubsystem.generated.h"

class APlayerController;
class AActor;
class ABTZBaseCharacter;
class UInventoryItemData;
struct FBTZLootSearchRecordSaveData;

USTRUCT()
struct FBTZLootSearchRecord
{
	GENERATED_BODY()

	bool bFullySearched = false;
	TSet<uint32> RevealedItemIds;
};

USTRUCT()
struct FBTZLootSearchSession
{
	GENERATED_BODY()

	FBTZLootSearchTargetKey Key;
	TWeakObjectPtr<APlayerController> PlayerController;
	TArray<uint32> RevealQueue;
	int32 RevealIndex = 0;
	float RevealIntervalSec = 0.35f;
	FTimerHandle RevealTimer;
	bool bActive = false;
};

UCLASS()
class BACKTOZARAYSK_API UBTZLootSearchSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UBTZLootSearchSubsystem* Get(const UWorld* World);

	void AuthorityBeginSearchForOpenStorage(
		APlayerController* PlayerController,
		AActor* ContextActor,
		UInventoryItemData* StorageRoot,
		EBTZLootSearchScope Scope = EBTZLootSearchScope::ContainerStorage);

	void AuthorityBeginSearchForCorpseSurface(
		APlayerController* PlayerController,
		ABTZBaseCharacter* Corpse);

	void AuthorityNotifyStorageUIClosed(APlayerController* PlayerController, const FBTZLootSearchTargetKey& Key);

	bool AuthorityIsItemRevealedForPlayer(
		APlayerController* PlayerController,
		const FBTZLootSearchTargetKey& Key,
		uint32 ItemId) const;

	bool AuthorityCanTakeLootItem(
		APlayerController* PlayerController,
		UInventoryItemData* Item,
		AActor* LootContextActor,
		UInventoryItemData* StorageRoot = nullptr) const;

	bool ShouldUseLootSearchForStorage(AActor* ContextActor, UInventoryItemData* StorageRoot, EBTZLootSearchScope Scope) const;

	void AuthorityExportToSaveData(TArray<FBTZLootSearchRecordSaveData>& OutRecords, int32 PlayerIndex = 0) const;
	void AuthorityImportFromSaveData(const TArray<FBTZLootSearchRecordSaveData>& InRecords, int32 PlayerIndex = 0);

	/** Debug/QA helpers (server-only). */
	void AuthorityDebugDump(APlayerController* PlayerController) const;
	void AuthorityDebugReset(APlayerController* PlayerController);
	void AuthorityDebugForceCompleteActive(APlayerController* PlayerController);

private:
	TMap<TWeakObjectPtr<APlayerController>, TMap<FBTZLootSearchTargetKey, FBTZLootSearchRecord>> PlayerRecords;
	TMap<TWeakObjectPtr<APlayerController>, FBTZLootSearchSession> ActiveSessions;

	void AuthorityPushClientState(APlayerController* PlayerController, const FBTZLootSearchClientState& State);
	void AuthorityStartRevealTimer(APlayerController* PlayerController);
	void AuthorityRevealNext(APlayerController* PlayerController);
	void AuthorityCompleteSearch(APlayerController* PlayerController, const FBTZLootSearchTargetKey& Key);

	FBTZLootSearchRecord* FindOrAddRecord(APlayerController* PlayerController, const FBTZLootSearchTargetKey& Key);
	const FBTZLootSearchRecord* FindRecord(APlayerController* PlayerController, const FBTZLootSearchTargetKey& Key) const;
};
