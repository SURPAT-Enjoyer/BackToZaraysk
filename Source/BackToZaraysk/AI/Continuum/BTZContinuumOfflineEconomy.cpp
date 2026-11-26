#include "BTZContinuumOfflineEconomy.h"

#include "BTZContinuumOfflineCombat.h"
#include "BTZContinuumSettings.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Inventory/EquipmentSlotType.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"

namespace
{
	void AddUniqueItem(TArray<UInventoryItemData*>& Items, UInventoryItemData* Item)
	{
		if (!Item || Items.Contains(Item))
		{
			return;
		}
		Items.Add(Item);
	}

	void CollectNestedStorageItems(UInventoryItemData* Item, TArray<UInventoryItemData*>& OutItems)
	{
		if (!Item)
		{
			return;
		}
		if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
		{
			for (UInventoryItemData* Inner : Eq->PersistentStorage)
			{
				AddUniqueItem(OutItems, Inner);
				CollectNestedStorageItems(Inner, OutItems);
			}
		}
	}

	void CollectLootItems(UInventoryComponent* Inv, TArray<UInventoryItemData*>& OutItems)
	{
		if (!Inv)
		{
			return;
		}

		for (UInventoryItemData* It : Inv->Pocket1Items) { AddUniqueItem(OutItems, It); }
		for (UInventoryItemData* It : Inv->Pocket2Items) { AddUniqueItem(OutItems, It); }
		for (UInventoryItemData* It : Inv->Pocket3Items) { AddUniqueItem(OutItems, It); }
		for (UInventoryItemData* It : Inv->Pocket4Items) { AddUniqueItem(OutItems, It); }
		for (UInventoryItemData* It : Inv->BeltStorageItems) { AddUniqueItem(OutItems, It); }
		for (UInventoryItemData* It : Inv->BackpackItems) { AddUniqueItem(OutItems, It); }

		for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : Inv->EquipmentSlots)
		{
			UEquippableItemData* Eq = Pair.Value;
			if (!Eq)
			{
				continue;
			}
			CollectNestedStorageItems(Eq, OutItems);
			if (const TArray<TObjectPtr<UInventoryItemData>>* StorageItems = Inv->EquipmentStorage.Find(Eq))
			{
				for (UInventoryItemData* It : *StorageItems)
				{
					AddUniqueItem(OutItems, It);
				}
			}
		}
		for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : Inv->EquipmentSlots)
		{
			AddUniqueItem(OutItems, Pair.Value);
		}

		if (const ABTZBaseCharacter* Owner = Cast<ABTZBaseCharacter>(Inv->GetOwner()))
		{
			if (const UEquipModBaseItemData* CorpseStorage = Owner->GetCorpseLootStorage())
			{
				for (UInventoryItemData* It : CorpseStorage->PersistentStorage)
				{
					AddUniqueItem(OutItems, It);
					CollectNestedStorageItems(It, OutItems);
				}
			}
		}
	}

	bool IsEquippedItem(const UInventoryComponent* Inv, const UInventoryItemData* Item)
	{
		if (!Inv || !Item)
		{
			return false;
		}
		for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : Inv->EquipmentSlots)
		{
			if (Pair.Value == Item)
			{
				return true;
			}
		}
		return false;
	}

	void AuthorityDestroyInventoryItem(UInventoryComponent* Inv, UInventoryItemData* Item)
	{
		if (!Inv || !Item)
		{
			return;
		}
		Inv->RemoveFromAnyStorage(Item);
		Item->MarkAsGarbage();
	}

	void AuthorityStripToTargetCount(UInventoryComponent* Inv, const int32 TargetCount, const int32 Seed)
	{
		if (!Inv || TargetCount < 0)
		{
			return;
		}

		TArray<UInventoryItemData*> Items;
		CollectLootItems(Inv, Items);
		if (Items.Num() <= TargetCount)
		{
			return;
		}

		TArray<UInventoryItemData*> StripCandidates;
		TArray<UInventoryItemData*> Equipped;
		for (UInventoryItemData* Item : Items)
		{
			if (IsEquippedItem(Inv, Item))
			{
				Equipped.Add(Item);
			}
			else
			{
				StripCandidates.Add(Item);
			}
		}

		FRandomStream Rng(Seed != 0 ? Seed : 1);
		while (Items.Num() > TargetCount && StripCandidates.Num() > 0)
		{
			const int32 Idx = Rng.RandRange(0, StripCandidates.Num() - 1);
			UInventoryItemData* Item = StripCandidates[Idx];
			StripCandidates.RemoveAtSwap(Idx);
			Items.Remove(Item);
			AuthorityDestroyInventoryItem(Inv, Item);
		}

		while (Items.Num() > TargetCount && Equipped.Num() > 0)
		{
			const int32 Idx = Rng.RandRange(0, Equipped.Num() - 1);
			UInventoryItemData* Item = Equipped[Idx];
			Equipped.RemoveAtSwap(Idx);
			Items.Remove(Item);
			AuthorityDestroyInventoryItem(Inv, Item);
		}

		Inv->PushInventoryReplicationNow();
	}

	void AuthorityStripAllLoot(UInventoryComponent* Inv)
	{
		if (!Inv)
		{
			return;
		}

		TArray<UInventoryItemData*> Items;
		CollectLootItems(Inv, Items);
		for (UInventoryItemData* Item : Items)
		{
			AuthorityDestroyInventoryItem(Inv, Item);
		}
		Inv->PushInventoryReplicationNow();
	}

	void ReduceLootRatio(FBTZContinuumAgentRecord& Record, const float StripAmount)
	{
		if (StripAmount <= 0.f)
		{
			return;
		}

		Record.LootRemainingRatio = FMath::Clamp(Record.LootRemainingRatio - StripAmount, 0.f, 1.f);
		if (Record.LootRemainingRatio <= KINDA_SMALL_NUMBER)
		{
			Record.LootRemainingRatio = 0.f;
			if (Record.Presence == EBTZContinuumPresence::Dead)
			{
				Record.bCorpseFullyLooted = true;
			}
		}
	}
}

int32 UBTZContinuumOfflineEconomy::CountLootItemsOnPawn(const ABTZBotCharacter* Bot)
{
	if (!Bot)
	{
		return 0;
	}
	const UInventoryComponent* Inv = Bot->InventoryComponent;
	if (!Inv)
	{
		return 0;
	}

	TArray<UInventoryItemData*> Items;
	CollectLootItems(const_cast<UInventoryComponent*>(Inv), Items);
	return Items.Num();
}

void UBTZContinuumOfflineEconomy::AuthoritySyncRecordLootFromPawn(
	FBTZContinuumAgentRecord& Record,
	const ABTZBotCharacter* Bot)
{
	if (!Bot)
	{
		return;
	}

	const int32 CurrentCount = CountLootItemsOnPawn(Bot);
	if (Record.LootBaselineItemCount <= 0 && CurrentCount > 0)
	{
		Record.LootBaselineItemCount = CurrentCount;
	}

	if (Record.LootBaselineItemCount > 0)
	{
		Record.LootRemainingRatio = FMath::Clamp(
			static_cast<float>(CurrentCount) / static_cast<float>(Record.LootBaselineItemCount),
			0.f,
			1.f);
	}
	else if (CurrentCount == 0)
	{
		Record.LootRemainingRatio = 0.f;
	}

	if (Record.Presence == EBTZContinuumPresence::Dead && CurrentCount == 0)
	{
		Record.bCorpseFullyLooted = true;
	}
}

void UBTZContinuumOfflineEconomy::AuthorityApplyRecordLootToPawn(
	FBTZContinuumAgentRecord& Record,
	ABTZBotCharacter* Bot)
{
	if (!Bot || !Bot->InventoryComponent)
	{
		return;
	}

	UInventoryComponent* Inv = Bot->InventoryComponent;

	if (Record.bCorpseFullyLooted || Record.LootRemainingRatio <= KINDA_SMALL_NUMBER)
	{
		AuthorityStripAllLoot(Inv);
		if (Bot->IsDead())
		{
			Bot->SyncCorpseLootReplication();
		}
		return;
	}

	const int32 CurrentCount = CountLootItemsOnPawn(Bot);
	if (Record.LootBaselineItemCount <= 0)
	{
		if (CurrentCount > 0)
		{
			Record.LootBaselineItemCount = CurrentCount;
		}
		return;
	}

	const int32 TargetCount = FMath::Clamp(
		FMath::RoundToInt(static_cast<float>(Record.LootBaselineItemCount) * Record.LootRemainingRatio),
		0,
		Record.LootBaselineItemCount);

	if (CurrentCount > TargetCount)
	{
		AuthorityStripToTargetCount(Inv, TargetCount, Record.AgentId.Value);
		if (Bot->IsDead())
		{
			Bot->SyncCorpseLootReplication();
		}
	}
}

void UBTZContinuumOfflineEconomy::AuthorityApplyOfflineCombatLootTransfer(
	const FBTZOfflineCombatSide& WinnerSide,
	const FBTZOfflineCombatSide& LoserSide,
	const UBTZContinuumSettings& Settings,
	TMap<int32, FBTZContinuumAgentRecord>& Agents)
{
	if (!Settings.bEnableOfflineEconomy)
	{
		return;
	}

	const float DeadStrip = FMath::FRandRange(
		FMath::Min(Settings.OfflineCombatDeadLootStripMin, Settings.OfflineCombatDeadLootStripMax),
		FMath::Max(Settings.OfflineCombatDeadLootStripMin, Settings.OfflineCombatDeadLootStripMax));
	const float LivingStrip = FMath::FRandRange(
		FMath::Min(Settings.OfflineCombatLivingLoserLootStripMin, Settings.OfflineCombatLivingLoserLootStripMax),
		FMath::Max(Settings.OfflineCombatLivingLoserLootStripMin, Settings.OfflineCombatLivingLoserLootStripMax));

	for (const int32 AgentId : LoserSide.AgentIds)
	{
		FBTZContinuumAgentRecord* Record = Agents.Find(AgentId);
		if (!Record || Record->Presence == EBTZContinuumPresence::Online)
		{
			continue;
		}

		const bool bDied = Record->Presence == EBTZContinuumPresence::Dead;
		const float Strip = bDied ? DeadStrip : LivingStrip;
		ReduceLootRatio(*Record, Strip);

		if (bDied && Record->LootRemainingRatio <= KINDA_SMALL_NUMBER)
		{
			Record->bCorpseFullyLooted = true;
		}
	}

	if (Settings.bOfflineCombatMarkZoneLooted && LoserSide.AgentIds.Num() > 0)
	{
		if (const FBTZContinuumAgentRecord* FirstLoser = Agents.Find(LoserSide.AgentIds[0]))
		{
			if (FirstLoser->CurrentZoneId > 0)
			{
				for (TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
				{
					if (Pair.Value.CurrentZoneId == FirstLoser->CurrentZoneId)
					{
						Pair.Value.bZoneCombatLooted = true;
					}
				}
			}
		}
	}

	(void)WinnerSide;
}
