#include "BackToZaraysk/Inventory/LootSearch/BTZLootSearchSubsystem.h"

#include "BackToZaraysk/Actors/ContainerBase.h"
#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Characters/Controllers/BTZPlayerController.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"
#include "BackToZaraysk/Inventory/LootSearch/BTZLootSearchQueueBuilder.h"
#include "BackToZaraysk/Inventory/LootSearch/BTZLootSearchSettings.h"
#include "BackToZaraysk/Inventory/PickupReplicationUtils.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumSaveGame.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"

namespace
{
	static UWorld* BTZ_GetAnyGameWorld()
	{
		if (!GEngine)
		{
			return nullptr;
		}
		for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
		{
			if (Ctx.World() && (Ctx.WorldType == EWorldType::Game || Ctx.WorldType == EWorldType::PIE))
			{
				return Ctx.World();
			}
		}
		return nullptr;
	}
}

UBTZLootSearchSubsystem* UBTZLootSearchSubsystem::Get(const UWorld* World)
{
	return World ? World->GetSubsystem<UBTZLootSearchSubsystem>() : nullptr;
}

bool UBTZLootSearchSubsystem::ShouldUseLootSearchForStorage(
	AActor* ContextActor,
	UInventoryItemData* StorageRoot,
	const EBTZLootSearchScope Scope) const
{
	const UBTZLootSearchSettings* Settings = UBTZLootSearchSettings::Get();
	if (!Settings || !Settings->bEnableLootSearch)
	{
		return false;
	}

	if (Scope == EBTZLootSearchScope::CorpseSurface)
	{
		return Settings->bSearchCorpseLoot;
	}

	if (Scope == EBTZLootSearchScope::CorpseNestedStorage)
	{
		return Settings->bSearchCorpseLoot && Settings->bSearchCorpseNestedStorage;
	}

	if (!StorageRoot)
	{
		return false;
	}

	if (Scope == EBTZLootSearchScope::ContainerStorage)
	{
		if (Cast<AContainerBase>(ContextActor))
		{
			return Settings->bSearchContainerStorage;
		}
		if (Cast<APickupBase>(ContextActor))
		{
			return Settings->bSearchWorldPickupStorage;
		}
		return Settings->bSearchContainerStorage || Settings->bSearchWorldPickupStorage;
	}

	return Settings->bEnableLootSearch;
}

FBTZLootSearchRecord* UBTZLootSearchSubsystem::FindOrAddRecord(
	APlayerController* PlayerController,
	const FBTZLootSearchTargetKey& Key)
{
	if (!PlayerController || !Key.IsValid())
	{
		return nullptr;
	}
	return &PlayerRecords.FindOrAdd(PlayerController).FindOrAdd(Key);
}

const FBTZLootSearchRecord* UBTZLootSearchSubsystem::FindRecord(
	APlayerController* PlayerController,
	const FBTZLootSearchTargetKey& Key) const
{
	if (!PlayerController || !Key.IsValid())
	{
		return nullptr;
	}
	const TMap<FBTZLootSearchTargetKey, FBTZLootSearchRecord>* KeyMap = PlayerRecords.Find(PlayerController);
	if (!KeyMap)
	{
		return nullptr;
	}
	return KeyMap->Find(Key);
}

void UBTZLootSearchSubsystem::AuthorityPushClientState(
	APlayerController* PlayerController,
	const FBTZLootSearchClientState& State)
{
	if (!PlayerController || !PlayerController->HasAuthority())
	{
		return;
	}

	ABTZPlayerController* BTZPC = Cast<ABTZPlayerController>(PlayerController);
	if (!BTZPC)
	{
		return;
	}

	BTZPC->AuthorityApplyLootSearchClientState(State);
}

void UBTZLootSearchSubsystem::AuthorityCompleteSearch(
	APlayerController* PlayerController,
	const FBTZLootSearchTargetKey& Key)
{
	if (!PlayerController)
	{
		return;
	}

	if (FBTZLootSearchRecord* Record = FindOrAddRecord(PlayerController, Key))
	{
		Record->bFullySearched = true;
	}

	if (FBTZLootSearchSession* Session = ActiveSessions.Find(PlayerController))
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(Session->RevealTimer);
		}
		Session->bActive = false;
	}

	FBTZLootSearchClientState State;
	State.ActiveKey = Key;
	State.bSearchActive = false;
	State.bFullySearched = true;
	State.TotalItems = 0;
	AuthorityPushClientState(PlayerController, State);
}

void UBTZLootSearchSubsystem::AuthorityRevealNext(APlayerController* PlayerController)
{
	FBTZLootSearchSession* Session = ActiveSessions.Find(PlayerController);
	if (!Session || !Session->bActive || !PlayerController)
	{
		return;
	}

	const UBTZLootSearchSettings* Settings = UBTZLootSearchSettings::Get();
	FBTZLootSearchRecord* Record = FindOrAddRecord(PlayerController, Session->Key);
	if (!Record)
	{
		return;
	}

	while (Session->RevealIndex < Session->RevealQueue.Num())
	{
		const uint32 ItemId = Session->RevealQueue[Session->RevealIndex++];
		if (ItemId == 0)
		{
			continue;
		}
		Record->RevealedItemIds.Add(ItemId);

		FBTZLootSearchClientState State;
		State.ActiveKey = Session->Key;
		State.bSearchActive = true;
		State.bFullySearched = false;
		State.RevealedItemIds = Record->RevealedItemIds.Array();
		State.TotalItems = Session->RevealQueue.Num();
		State.RevealIntervalSec = Session->RevealIntervalSec;
		AuthorityPushClientState(PlayerController, State);

		if (Session->RevealIndex < Session->RevealQueue.Num())
		{
			AuthorityStartRevealTimer(PlayerController);
		}
		else
		{
			AuthorityCompleteSearch(PlayerController, Session->Key);
		}
		return;
	}

	AuthorityCompleteSearch(PlayerController, Session->Key);
}

void UBTZLootSearchSubsystem::AuthorityStartRevealTimer(APlayerController* PlayerController)
{
	FBTZLootSearchSession* Session = ActiveSessions.Find(PlayerController);
	if (!Session || !Session->bActive)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	World->GetTimerManager().ClearTimer(Session->RevealTimer);
	World->GetTimerManager().SetTimer(
		Session->RevealTimer,
		FTimerDelegate::CreateUObject(this, &UBTZLootSearchSubsystem::AuthorityRevealNext, PlayerController),
		Session->RevealIntervalSec,
		false);
}

void UBTZLootSearchSubsystem::AuthorityBeginSearchForOpenStorage(
	APlayerController* PlayerController,
	AActor* ContextActor,
	UInventoryItemData* StorageRoot,
	const EBTZLootSearchScope Scope)
{
	if (!PlayerController || !PlayerController->HasAuthority() || !StorageRoot)
	{
		return;
	}

	if (!ShouldUseLootSearchForStorage(ContextActor, StorageRoot, Scope))
	{
		return;
	}

	const FBTZLootSearchTargetKey Key = BTZLootSearchQueueBuilder::MakeKey(ContextActor, StorageRoot, Scope);
	if (!Key.IsValid())
	{
		return;
	}

	if (const FBTZLootSearchSession* ExistingSession = ActiveSessions.Find(PlayerController))
	{
		if (ExistingSession->bActive && ExistingSession->Key == Key)
		{
			const FBTZLootSearchRecord* Record = FindRecord(PlayerController, Key);
			FBTZLootSearchClientState State;
			State.ActiveKey = Key;
			State.bSearchActive = true;
			State.bFullySearched = false;
			State.TotalItems = ExistingSession->RevealQueue.Num() + (Record ? Record->RevealedItemIds.Num() : 0);
			State.RevealIntervalSec = ExistingSession->RevealIntervalSec;
			if (Record)
			{
				State.RevealedItemIds = Record->RevealedItemIds.Array();
			}
			AuthorityPushClientState(PlayerController, State);
			return;
		}
	}

	const UBTZLootSearchSettings* Settings = UBTZLootSearchSettings::Get();
	FBTZLootSearchRecord* Record = FindOrAddRecord(PlayerController, Key);
	if (!Record)
	{
		return;
	}

	if (Settings->bInstantRevealOnSecondOpen && Record->bFullySearched)
	{
		AuthorityCompleteSearch(PlayerController, Key);
		return;
	}

	TArray<FBTZLootSearchQueueEntry> QueueEntries;
	BTZLootSearchQueueBuilder::BuildFromStorageRoot(StorageRoot, QueueEntries);
	if (QueueEntries.Num() == 0)
	{
		AuthorityCompleteSearch(PlayerController, Key);
		return;
	}

	FBTZLootSearchSession& Session = ActiveSessions.FindOrAdd(PlayerController);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(Session.RevealTimer);
	}

	Session.Key = Key;
	Session.PlayerController = PlayerController;
	Session.RevealQueue.Reset();
	for (const FBTZLootSearchQueueEntry& Entry : QueueEntries)
	{
		if (Record->bFullySearched || Record->RevealedItemIds.Contains(Entry.ItemId))
		{
			continue;
		}
		Session.RevealQueue.Add(Entry.ItemId);
	}
	Session.RevealIndex = 0;
	Session.RevealIntervalSec = Settings ? Settings->DefaultRevealIntervalSec : 0.35f;
	Session.bActive = true;

	if (Session.RevealQueue.Num() == 0)
	{
		AuthorityCompleteSearch(PlayerController, Key);
		return;
	}

	FBTZLootSearchClientState InitialState;
	InitialState.ActiveKey = Key;
	InitialState.bSearchActive = true;
	InitialState.bFullySearched = false;
	InitialState.RevealedItemIds = Record->RevealedItemIds.Array();
	InitialState.TotalItems = QueueEntries.Num();
	InitialState.RevealIntervalSec = Session.RevealIntervalSec;
	AuthorityPushClientState(PlayerController, InitialState);

	AuthorityRevealNext(PlayerController);
}

void UBTZLootSearchSubsystem::AuthorityBeginSearchForCorpseSurface(
	APlayerController* PlayerController,
	ABTZBaseCharacter* Corpse)
{
	if (!PlayerController || !PlayerController->HasAuthority() || !IsValid(Corpse) || !Corpse->IsDead())
	{
		return;
	}

	if (!ShouldUseLootSearchForStorage(Corpse, nullptr, EBTZLootSearchScope::CorpseSurface))
	{
		return;
	}

	const FBTZLootSearchTargetKey Key = BTZLootSearchQueueBuilder::MakeCorpseSurfaceKey(Corpse);
	if (!Key.IsValid())
	{
		return;
	}

	if (const FBTZLootSearchSession* ExistingSession = ActiveSessions.Find(PlayerController))
	{
		if (ExistingSession->bActive && ExistingSession->Key == Key)
		{
			const FBTZLootSearchRecord* Record = FindRecord(PlayerController, Key);
			FBTZLootSearchClientState State;
			State.ActiveKey = Key;
			State.bSearchActive = true;
			State.bFullySearched = false;
			State.TotalItems = ExistingSession->RevealQueue.Num() + (Record ? Record->RevealedItemIds.Num() : 0);
			State.RevealIntervalSec = ExistingSession->RevealIntervalSec;
			if (Record)
			{
				State.RevealedItemIds = Record->RevealedItemIds.Array();
			}
			AuthorityPushClientState(PlayerController, State);
			return;
		}
	}

	const UBTZLootSearchSettings* Settings = UBTZLootSearchSettings::Get();
	FBTZLootSearchRecord* Record = FindOrAddRecord(PlayerController, Key);
	if (!Record)
	{
		return;
	}

	if (Settings && Settings->bInstantRevealOnSecondOpen && Record->bFullySearched)
	{
		AuthorityCompleteSearch(PlayerController, Key);
		return;
	}

	TArray<FBTZLootSearchQueueEntry> QueueEntries;
	BTZLootSearchQueueBuilder::BuildFromCorpseSurface(Corpse, QueueEntries);
	if (QueueEntries.Num() == 0)
	{
		AuthorityCompleteSearch(PlayerController, Key);
		return;
	}

	FBTZLootSearchSession& Session = ActiveSessions.FindOrAdd(PlayerController);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(Session.RevealTimer);
	}

	Session.Key = Key;
	Session.PlayerController = PlayerController;
	Session.RevealQueue.Reset();
	for (const FBTZLootSearchQueueEntry& Entry : QueueEntries)
	{
		if (Record->bFullySearched || Record->RevealedItemIds.Contains(Entry.ItemId))
		{
			continue;
		}
		Session.RevealQueue.Add(Entry.ItemId);
	}
	Session.RevealIndex = 0;
	const float BaseInterval = Settings ? Settings->DefaultRevealIntervalSec : 0.35f;
	const float CorpseMultiplier = Settings ? FMath::Max(0.1f, Settings->CorpseRevealIntervalMultiplier) : 1.f;
	Session.RevealIntervalSec = BaseInterval * CorpseMultiplier;
	Session.bActive = true;

	if (Session.RevealQueue.Num() == 0)
	{
		AuthorityCompleteSearch(PlayerController, Key);
		return;
	}

	FBTZLootSearchClientState InitialState;
	InitialState.ActiveKey = Key;
	InitialState.bSearchActive = true;
	InitialState.bFullySearched = false;
	InitialState.RevealedItemIds = Record->RevealedItemIds.Array();
	InitialState.TotalItems = QueueEntries.Num();
	InitialState.RevealIntervalSec = Session.RevealIntervalSec;
	AuthorityPushClientState(PlayerController, InitialState);

	AuthorityRevealNext(PlayerController);
}

void UBTZLootSearchSubsystem::AuthorityNotifyStorageUIClosed(
	APlayerController* PlayerController,
	const FBTZLootSearchTargetKey& Key)
{
	const UBTZLootSearchSettings* Settings = UBTZLootSearchSettings::Get();
	if (!PlayerController || !Key.IsValid() || !Settings || Settings->bContinueSearchWhenUIClosed)
	{
		return;
	}

	if (FBTZLootSearchSession* Session = ActiveSessions.Find(PlayerController))
	{
		if (Session->Key == Key && Session->bActive)
		{
			if (UWorld* World = GetWorld())
			{
				World->GetTimerManager().ClearTimer(Session->RevealTimer);
			}
			Session->bActive = false;
		}
	}
}

bool UBTZLootSearchSubsystem::AuthorityIsItemRevealedForPlayer(
	APlayerController* PlayerController,
	const FBTZLootSearchTargetKey& Key,
	const uint32 ItemId) const
{
	if (ItemId == 0)
	{
		return true;
	}

	const UBTZLootSearchSettings* Settings = UBTZLootSearchSettings::Get();
	if (!Settings || !Settings->bEnableLootSearch)
	{
		return true;
	}

	if (const FBTZLootSearchRecord* Record = FindRecord(PlayerController, Key))
	{
		if (Record->bFullySearched)
		{
			return true;
		}
		return Record->RevealedItemIds.Contains(ItemId);
	}

	return false;
}

bool UBTZLootSearchSubsystem::AuthorityCanTakeLootItem(
	APlayerController* PlayerController,
	UInventoryItemData* Item,
	AActor* LootContextActor,
	UInventoryItemData* StorageRoot) const
{
	if (!PlayerController || !Item)
	{
		return true;
	}

	const UBTZLootSearchSettings* Settings = UBTZLootSearchSettings::Get();
	if (!Settings || !Settings->bEnableLootSearch)
	{
		return true;
	}

	const uint32 ItemId = PickupReplicationUtils::ComputeServerItemInstanceId(Item);
	if (ItemId == 0)
	{
		return true;
	}

	ABTZBaseCharacter* Corpse = Cast<ABTZBaseCharacter>(LootContextActor);

	if (StorageRoot)
	{
		const EBTZLootSearchScope Scope = Corpse && Corpse->IsDead()
			? EBTZLootSearchScope::CorpseNestedStorage
			: EBTZLootSearchScope::ContainerStorage;
		if (!ShouldUseLootSearchForStorage(LootContextActor, StorageRoot, Scope))
		{
			return true;
		}

		const FBTZLootSearchTargetKey Key = BTZLootSearchQueueBuilder::MakeKey(LootContextActor, StorageRoot, Scope);
		if (!Key.IsValid())
		{
			return true;
		}
		return AuthorityIsItemRevealedForPlayer(PlayerController, Key, ItemId);
	}

	if (Corpse && Corpse->IsDead())
	{
		if (ShouldUseLootSearchForStorage(Corpse, nullptr, EBTZLootSearchScope::CorpseSurface))
		{
			TArray<FBTZLootSearchQueueEntry> SurfaceQueue;
			BTZLootSearchQueueBuilder::BuildFromCorpseSurface(Corpse, SurfaceQueue);
			if (SurfaceQueue.ContainsByPredicate([ItemId](const FBTZLootSearchQueueEntry& Entry)
				{
					return Entry.ItemId == ItemId;
				}))
			{
				const FBTZLootSearchTargetKey SurfaceKey = BTZLootSearchQueueBuilder::MakeCorpseSurfaceKey(Corpse);
				return AuthorityIsItemRevealedForPlayer(PlayerController, SurfaceKey, ItemId);
			}
		}

		if (ShouldUseLootSearchForStorage(Corpse, nullptr, EBTZLootSearchScope::CorpseNestedStorage))
		{
			if (UInventoryItemData* NestedRoot = BTZLootSearchQueueBuilder::FindStorageRootContainingItemOnCorpse(Corpse, Item))
			{
				const FBTZLootSearchTargetKey NestedKey = BTZLootSearchQueueBuilder::MakeKey(
					Corpse,
					NestedRoot,
					EBTZLootSearchScope::CorpseNestedStorage);
				return AuthorityIsItemRevealedForPlayer(PlayerController, NestedKey, ItemId);
			}
		}

		return true;
	}

	return true;
}

void UBTZLootSearchSubsystem::AuthorityExportToSaveData(
	TArray<FBTZLootSearchRecordSaveData>& OutRecords,
	const int32 PlayerIndex) const
{
	OutRecords.Reset();
	OutRecords.Reserve(256);

	for (const TPair<TWeakObjectPtr<APlayerController>, TMap<FBTZLootSearchTargetKey, FBTZLootSearchRecord>>& PerPc : PlayerRecords)
	{
		for (const TPair<FBTZLootSearchTargetKey, FBTZLootSearchRecord>& Pair : PerPc.Value)
		{
			FBTZLootSearchRecordSaveData Save;
			Save.PlayerIndex = PlayerIndex;
			Save.Key = Pair.Key;
			Save.bFullySearched = Pair.Value.bFullySearched;
			Save.RevealedItemIds = Pair.Value.RevealedItemIds.Array();
			OutRecords.Add(MoveTemp(Save));
		}
	}
}

void UBTZLootSearchSubsystem::AuthorityImportFromSaveData(
	const TArray<FBTZLootSearchRecordSaveData>& InRecords,
	const int32 PlayerIndex)
{
	if (!GetWorld() || GetWorld()->GetNetMode() == NM_Client)
	{
		return;
	}

	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC)
	{
		return;
	}

	TMap<FBTZLootSearchTargetKey, FBTZLootSearchRecord>& TargetMap = PlayerRecords.FindOrAdd(PC);
	TargetMap.Reset();

	for (const FBTZLootSearchRecordSaveData& Save : InRecords)
	{
		if (Save.PlayerIndex != PlayerIndex)
		{
			continue;
		}
		if (!Save.Key.IsValid())
		{
			continue;
		}
		FBTZLootSearchRecord& R = TargetMap.FindOrAdd(Save.Key);
		R.bFullySearched = Save.bFullySearched;
		R.RevealedItemIds.Reset();
		for (const uint32 Id : Save.RevealedItemIds)
		{
			if (Id != 0)
			{
				R.RevealedItemIds.Add(Id);
			}
		}
	}
}

void UBTZLootSearchSubsystem::AuthorityDebugDump(APlayerController* PlayerController) const
{
	if (!PlayerController || !PlayerController->HasAuthority())
	{
		return;
	}

	const FBTZLootSearchSession* Session = ActiveSessions.Find(PlayerController);
	const TMap<FBTZLootSearchTargetKey, FBTZLootSearchRecord>* Records = PlayerRecords.Find(PlayerController);

	const int32 Active = (Session && Session->bActive) ? 1 : 0;
	const int32 RevealIndex = Session ? Session->RevealIndex : -1;
	const int32 QueueNum = Session ? Session->RevealQueue.Num() : 0;
	const float Interval = Session ? Session->RevealIntervalSec : 0.f;

	const int32 RecordCount = Records ? Records->Num() : 0;
	UE_LOG(LogTemp, Log, TEXT("[LootSearch] Dump PC=%s active=%d reveal=%d/%d interval=%.2f records=%d"),
		*GetNameSafe(PlayerController),
		Active,
		RevealIndex,
		QueueNum,
		Interval,
		RecordCount);

	if (Session)
	{
		UE_LOG(LogTemp, Log, TEXT("[LootSearch] ActiveKey valid=%d srcUid=%u rootId=%u scope=%u"),
			(int32)Session->Key.IsValid(),
			Session->Key.SourceActorUid,
			Session->Key.StorageRootId,
			(uint32)Session->Key.Scope);
	}
}

void UBTZLootSearchSubsystem::AuthorityDebugReset(APlayerController* PlayerController)
{
	if (!PlayerController || !PlayerController->HasAuthority())
	{
		return;
	}

	if (FBTZLootSearchSession* Session = ActiveSessions.Find(PlayerController))
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(Session->RevealTimer);
		}
	}
	ActiveSessions.Remove(PlayerController);
	PlayerRecords.Remove(PlayerController);

	FBTZLootSearchClientState State;
	State.ActiveKey = FBTZLootSearchTargetKey();
	State.bSearchActive = false;
	State.bFullySearched = false;
	State.TotalItems = 0;
	State.RevealedItemIds.Reset();
	AuthorityPushClientState(PlayerController, State);

	UE_LOG(LogTemp, Log, TEXT("[LootSearch] Reset PC=%s"), *GetNameSafe(PlayerController));
}

void UBTZLootSearchSubsystem::AuthorityDebugForceCompleteActive(APlayerController* PlayerController)
{
	if (!PlayerController || !PlayerController->HasAuthority())
	{
		return;
	}

	FBTZLootSearchSession* Session = ActiveSessions.Find(PlayerController);
	if (!Session || !Session->Key.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("[LootSearch] ForceComplete: no active session for PC=%s"), *GetNameSafe(PlayerController));
		return;
	}

	AuthorityCompleteSearch(PlayerController, Session->Key);
	UE_LOG(LogTemp, Log, TEXT("[LootSearch] ForceComplete PC=%s"), *GetNameSafe(PlayerController));
}

// Console commands (QA)
static FAutoConsoleCommand BTZ_LootSearch_DumpCmd(
	TEXT("btz.LootSearch.Dump"),
	TEXT("Dump current loot search state for first player controller (server)."),
	FConsoleCommandDelegate::CreateStatic([]()
	{
		if (UWorld* World = BTZ_GetAnyGameWorld())
		{
			if (APlayerController* PC = World->GetFirstPlayerController())
			{
				if (UBTZLootSearchSubsystem* S = UBTZLootSearchSubsystem::Get(World))
				{
					S->AuthorityDebugDump(PC);
				}
			}
		}
	}));

static FAutoConsoleCommand BTZ_LootSearch_ResetCmd(
	TEXT("btz.LootSearch.Reset"),
	TEXT("Reset loot search records for first player controller (server)."),
	FConsoleCommandDelegate::CreateStatic([]()
	{
		if (UWorld* World = BTZ_GetAnyGameWorld())
		{
			if (APlayerController* PC = World->GetFirstPlayerController())
			{
				if (UBTZLootSearchSubsystem* S = UBTZLootSearchSubsystem::Get(World))
				{
					S->AuthorityDebugReset(PC);
				}
			}
		}
	}));

static FAutoConsoleCommand BTZ_LootSearch_ForceCompleteCmd(
	TEXT("btz.LootSearch.ForceComplete"),
	TEXT("Force-complete the current active loot search session for first player controller (server)."),
	FConsoleCommandDelegate::CreateStatic([]()
	{
		if (UWorld* World = BTZ_GetAnyGameWorld())
		{
			if (APlayerController* PC = World->GetFirstPlayerController())
			{
				if (UBTZLootSearchSubsystem* S = UBTZLootSearchSubsystem::Get(World))
				{
					S->AuthorityDebugForceCompleteActive(PC);
				}
			}
		}
	}));
