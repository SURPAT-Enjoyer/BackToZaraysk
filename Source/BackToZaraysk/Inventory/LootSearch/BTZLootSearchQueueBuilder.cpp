#include "BackToZaraysk/Inventory/LootSearch/BTZLootSearchQueueBuilder.h"

#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/EquipmentSlotType.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "BackToZaraysk/Inventory/PickupReplicationUtils.h"
#include "Misc/Crc.h"

namespace BTZLootSearchQueueBuilderPrivate
{
	struct FSortableStorageItem
	{
		uint32 ItemId = 0;
		TWeakObjectPtr<UInventoryItemData> Item;
		int32 GridIdx = 0;
		int32 CellX = 0;
		int32 CellY = 0;
		int32 FallbackOrder = 0;
	};

	static void CollectFromModOwner(UEquipModBaseItemData* ModOwner, TArray<FSortableStorageItem>& OutSortable)
	{
		if (!ModOwner)
		{
			return;
		}

		if (ModOwner->RepPersistentStorageRows.Num() > 0)
		{
			for (int32 RowIndex = 0; RowIndex < ModOwner->RepPersistentStorageRows.Num(); ++RowIndex)
			{
				const FRepPersistentStorageRow& Row = ModOwner->RepPersistentStorageRows[RowIndex];
				if (!Row.Item)
				{
					continue;
				}
				FSortableStorageItem Entry;
				Entry.Item = Row.Item;
				Entry.ItemId = PickupReplicationUtils::ComputeServerItemInstanceId(Row.Item);
				Entry.GridIdx = Row.GridIdx;
				Entry.CellX = Row.CellX;
				Entry.CellY = Row.CellY;
				Entry.FallbackOrder = RowIndex;
				OutSortable.Add(Entry);
			}
		}

		for (int32 i = 0; i < ModOwner->PersistentStorage.Num(); ++i)
		{
			UInventoryItemData* It = ModOwner->PersistentStorage[i];
			if (!It)
			{
				continue;
			}
			const uint32 ItemId = PickupReplicationUtils::ComputeServerItemInstanceId(It);
			const bool bAlreadyListed = OutSortable.ContainsByPredicate(
				[ItemId](const FSortableStorageItem& Existing)
				{
					return Existing.ItemId == ItemId;
				});
			if (bAlreadyListed)
			{
				continue;
			}
			FSortableStorageItem Entry;
			Entry.Item = It;
			Entry.ItemId = ItemId;
			Entry.FallbackOrder = 100000 + i;
			OutSortable.Add(Entry);
		}
	}

	static FString StripPiePrefix(FString InPath)
	{
		// Remove PIE prefix segments like "UEDPIE_0_" from object paths.
		while (true)
		{
			const int32 Start = InPath.Find(TEXT("UEDPIE_"), ESearchCase::CaseSensitive);
			if (Start == INDEX_NONE)
			{
				break;
			}
			int32 End = Start + 7; // after "UEDPIE_"
			while (End < InPath.Len() && FChar::IsDigit(InPath[End]))
			{
				++End;
			}
			if (End < InPath.Len() && InPath[End] == TCHAR('_'))
			{
				++End;
			}
			InPath.RemoveAt(Start, End - Start, EAllowShrinking::No);
		}
		return InPath;
	}

	static uint32 ComputeStableContextUid(AActor* ContextActor, const uint32 StorageRootId)
	{
		if (!ContextActor)
		{
			return 0;
		}

		// For bot corpses: use stable continuum agent id when available.
		if (const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(ContextActor))
		{
			const FBTZContinuumAgentId Id = Bot->GetContinuumAgentId();
			if (Id.IsValid())
			{
				return HashCombine(UINT32_C(0xB07C0001), GetTypeHash(Id.Value));
			}
		}

		// For world pickup storage: root item instance id is the most stable identifier.
		if (Cast<APickupBase>(ContextActor))
		{
			return HashCombine(UINT32_C(0x91C0D001), StorageRootId);
		}

		// For placed containers/actors: hash the object path (strip PIE prefix).
		FString Path = StripPiePrefix(ContextActor->GetPathName());
		return FCrc::StrCrc32(*Path);
	}
}

FBTZLootSearchTargetKey BTZLootSearchQueueBuilder::MakeKey(
	AActor* ContextActor,
	UInventoryItemData* StorageRoot,
	const EBTZLootSearchScope Scope)
{
	FBTZLootSearchTargetKey Key;
	Key.StorageRootId = PickupReplicationUtils::ComputeServerItemInstanceId(StorageRoot);
	Key.SourceActorUid = BTZLootSearchQueueBuilderPrivate::ComputeStableContextUid(ContextActor, Key.StorageRootId);
	Key.Scope = static_cast<uint8>(Scope);
	return Key;
}

void BTZLootSearchQueueBuilder::BuildFromStorageRoot(
	UInventoryItemData* StorageRoot,
	TArray<FBTZLootSearchQueueEntry>& OutQueue)
{
	OutQueue.Reset();
	if (!StorageRoot)
	{
		return;
	}

	TArray<BTZLootSearchQueueBuilderPrivate::FSortableStorageItem> Sortable;
	if (UEquipModBaseItemData* ModOwner = Cast<UEquipModBaseItemData>(StorageRoot))
	{
		BTZLootSearchQueueBuilderPrivate::CollectFromModOwner(ModOwner, Sortable);
	}
	else if (UEquippableItemData* EqOwner = Cast<UEquippableItemData>(StorageRoot))
	{
		if (EqOwner->RepPersistentStorageRows.Num() > 0)
		{
			for (int32 RowIndex = 0; RowIndex < EqOwner->RepPersistentStorageRows.Num(); ++RowIndex)
			{
				const FRepPersistentStorageRow& Row = EqOwner->RepPersistentStorageRows[RowIndex];
				if (!Row.Item)
				{
					continue;
				}
				BTZLootSearchQueueBuilderPrivate::FSortableStorageItem Entry;
				Entry.Item = Row.Item;
				Entry.ItemId = PickupReplicationUtils::ComputeServerItemInstanceId(Row.Item);
				Entry.GridIdx = Row.GridIdx;
				Entry.CellX = Row.CellX;
				Entry.CellY = Row.CellY;
				Entry.FallbackOrder = RowIndex;
				Sortable.Add(Entry);
			}
		}
		for (int32 i = 0; i < EqOwner->PersistentStorage.Num(); ++i)
		{
			UInventoryItemData* It = EqOwner->PersistentStorage[i];
			if (!It)
			{
				continue;
			}
			const uint32 ItemId = PickupReplicationUtils::ComputeServerItemInstanceId(It);
			if (Sortable.ContainsByPredicate([ItemId](const BTZLootSearchQueueBuilderPrivate::FSortableStorageItem& Existing)
				{
					return Existing.ItemId == ItemId;
				}))
			{
				continue;
			}
			BTZLootSearchQueueBuilderPrivate::FSortableStorageItem Entry;
			Entry.Item = It;
			Entry.ItemId = ItemId;
			Entry.FallbackOrder = 100000 + i;
			Sortable.Add(Entry);
		}
	}

	Sortable.Sort([](const BTZLootSearchQueueBuilderPrivate::FSortableStorageItem& A, const BTZLootSearchQueueBuilderPrivate::FSortableStorageItem& B)
	{
		if (A.GridIdx != B.GridIdx)
		{
			return A.GridIdx < B.GridIdx;
		}
		if (A.CellY != B.CellY)
		{
			return A.CellY < B.CellY;
		}
		if (A.CellX != B.CellX)
		{
			return A.CellX < B.CellX;
		}
		return A.FallbackOrder < B.FallbackOrder;
	});

	for (const BTZLootSearchQueueBuilderPrivate::FSortableStorageItem& Entry : Sortable)
	{
		if (!Entry.Item.IsValid() || Entry.ItemId == 0)
		{
			continue;
		}
		FBTZLootSearchQueueEntry QueueEntry;
		QueueEntry.ItemId = Entry.ItemId;
		QueueEntry.Item = Entry.Item;
		OutQueue.Add(QueueEntry);
	}
}

FBTZLootSearchTargetKey BTZLootSearchQueueBuilder::MakeCorpseSurfaceKey(ABTZBaseCharacter* Corpse)
{
	FBTZLootSearchTargetKey Key;
	if (!Corpse)
	{
		return Key;
	}
	const uint32 StableUid = BTZLootSearchQueueBuilderPrivate::ComputeStableContextUid(Corpse, 0);
	Key.SourceActorUid = StableUid != 0 ? StableUid : Corpse->GetUniqueID();
	Key.StorageRootId = HashCombine(GetTypeHash(Key.SourceActorUid), UINT32_C(0xC0FFE001));
	Key.Scope = static_cast<uint8>(EBTZLootSearchScope::CorpseSurface);
	return Key;
}

void BTZLootSearchQueueBuilder::BuildFromCorpseSurface(
	ABTZBaseCharacter* Corpse,
	TArray<FBTZLootSearchQueueEntry>& OutQueue)
{
	OutQueue.Reset();
	if (!Corpse || !Corpse->IsDead())
	{
		return;
	}

	UInventoryComponent* Inv = Corpse->FindComponentByClass<UInventoryComponent>();
	if (!Inv)
	{
		return;
	}

	auto AppendItem = [&OutQueue](UInventoryItemData* Item)
	{
		if (!Item)
		{
			return;
		}
		const uint32 ItemId = PickupReplicationUtils::ComputeServerItemInstanceId(Item);
		if (ItemId == 0)
		{
			return;
		}
		if (OutQueue.ContainsByPredicate([ItemId](const FBTZLootSearchQueueEntry& E) { return E.ItemId == ItemId; }))
		{
			return;
		}
		FBTZLootSearchQueueEntry Entry;
		Entry.ItemId = ItemId;
		Entry.Item = Item;
		OutQueue.Add(Entry);
	};

	static const EEquipmentSlotType SlotOrder[] = {
		EEquipmentSlotType::PrimaryWeapon,
		EEquipmentSlotType::Holster,
		EEquipmentSlotType::WeaponBack,
		EEquipmentSlotType::Belt,
		EEquipmentSlotType::Backpack,
		EEquipmentSlotType::Vest,
		EEquipmentSlotType::Armor,
		EEquipmentSlotType::Helmet,
	};
	for (const EEquipmentSlotType Slot : SlotOrder)
	{
		AppendItem(Inv->GetEquippedItem(Slot));
	}

	const TArray<TArray<TObjectPtr<UInventoryItemData>>*> PocketArrays = {
		&Inv->Pocket1Items, &Inv->Pocket2Items, &Inv->Pocket3Items, &Inv->Pocket4Items
	};

	struct FPocketSortable
	{
		UInventoryItemData* Item = nullptr;
		int32 PocketIndex = 0;
		int32 CellX = 0;
		int32 CellY = 0;
		int32 FallbackOrder = 0;
	};

	TArray<FPocketSortable> PocketSortable;
	for (int32 PocketIndex = 0; PocketIndex < 4; ++PocketIndex)
	{
		const TArray<TObjectPtr<UInventoryItemData>>* PocketItems = PocketArrays[PocketIndex];
		if (!PocketItems)
		{
			continue;
		}
		for (int32 ItemIndex = 0; ItemIndex < PocketItems->Num(); ++ItemIndex)
		{
			UInventoryItemData* Item = (*PocketItems)[ItemIndex];
			if (!Item)
			{
				continue;
			}
			FPocketSortable Entry;
			Entry.Item = Item;
			Entry.PocketIndex = PocketIndex;
			Entry.FallbackOrder = ItemIndex;
			if (const FIntPoint* Cell = Inv->PocketCellByItem.Find(Item))
			{
				Entry.CellX = Cell->X;
				Entry.CellY = Cell->Y;
			}
			PocketSortable.Add(Entry);
		}
	}

	PocketSortable.Sort([](const FPocketSortable& A, const FPocketSortable& B)
	{
		if (A.PocketIndex != B.PocketIndex)
		{
			return A.PocketIndex < B.PocketIndex;
		}
		if (A.CellY != B.CellY)
		{
			return A.CellY < B.CellY;
		}
		if (A.CellX != B.CellX)
		{
			return A.CellX < B.CellX;
		}
		return A.FallbackOrder < B.FallbackOrder;
	});

	for (const FPocketSortable& Entry : PocketSortable)
	{
		AppendItem(Entry.Item);
	}
}

EBTZLootSearchScope BTZLootSearchQueueBuilder::ResolveStorageOpenScope(AActor* ContextActor)
{
	if (const ABTZBaseCharacter* Corpse = Cast<ABTZBaseCharacter>(ContextActor))
	{
		if (Corpse->IsDead())
		{
			return EBTZLootSearchScope::CorpseNestedStorage;
		}
	}
	return EBTZLootSearchScope::ContainerStorage;
}

UInventoryItemData* BTZLootSearchQueueBuilder::FindStorageRootContainingItemOnCorpse(
	ABTZBaseCharacter* Corpse,
	UInventoryItemData* Item)
{
	if (!Corpse || !Item || !Corpse->IsDead())
	{
		return nullptr;
	}

	UInventoryComponent* Inv = Corpse->FindComponentByClass<UInventoryComponent>();
	if (!Inv)
	{
		return nullptr;
	}

	const uint32 ItemId = PickupReplicationUtils::ComputeServerItemInstanceId(Item);
	if (ItemId == 0)
	{
		return nullptr;
	}

	static const EEquipmentSlotType SlotOrder[] = {
		EEquipmentSlotType::PrimaryWeapon,
		EEquipmentSlotType::Holster,
		EEquipmentSlotType::WeaponBack,
		EEquipmentSlotType::Belt,
		EEquipmentSlotType::Backpack,
		EEquipmentSlotType::Vest,
		EEquipmentSlotType::Armor,
		EEquipmentSlotType::Helmet,
	};

	for (const EEquipmentSlotType Slot : SlotOrder)
	{
		UEquippableItemData* Eq = Inv->GetEquippedItem(Slot);
		if (!Eq)
		{
			continue;
		}

		TArray<FBTZLootSearchQueueEntry> NestedQueue;
		BuildFromStorageRoot(Eq, NestedQueue);
		if (NestedQueue.ContainsByPredicate([ItemId](const FBTZLootSearchQueueEntry& Entry)
			{
				return Entry.ItemId == ItemId;
			}))
		{
			return Eq;
		}
	}

	return nullptr;
}
