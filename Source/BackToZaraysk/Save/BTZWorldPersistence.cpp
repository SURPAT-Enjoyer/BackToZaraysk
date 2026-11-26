#include "BackToZaraysk/Save/BTZWorldPersistence.h"

#include "BackToZaraysk/Actors/ContainerBase.h"
#include "BackToZaraysk/GameData/Items/EquipmentBase.h"
#include "BackToZaraysk/Components/EquipmentComponent.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "BackToZaraysk/Inventory/BTZInventoryPersistence.h"
#include "BackToZaraysk/Inventory/PickupReplicationUtils.h"
#include "BackToZaraysk/Save/BTZWorldStateSubsystem.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

DEFINE_LOG_CATEGORY_STATIC(LogBTZWorldSave, Log, All);

namespace BTZWorldPersistencePrivate
{
	static FString StripPiePrefix(FString InPath)
	{
		while (true)
		{
			const int32 Start = InPath.Find(TEXT("UEDPIE_"), ESearchCase::CaseSensitive);
			if (Start == INDEX_NONE)
			{
				break;
			}
			int32 End = Start + 7;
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

	static void ExportItemScalars(const UInventoryItemData* Item, FBTZSavedInventoryItem& Out)
	{
		if (!Item)
		{
			return;
		}

		Out.ItemDataClassPath = FSoftClassPath(Item->GetClass());
		if (const UEquippableItemData* Equip = Cast<UEquippableItemData>(Item))
		{
			if (Equip->PickupActorClass)
			{
				Out.PickupActorClassPath = FSoftClassPath(Equip->PickupActorClass);
			}
		}
		if (!Out.PickupActorClassPath.IsValid() && Item->AuthoritativePickupActorClass)
		{
			Out.PickupActorClassPath = FSoftClassPath(Item->AuthoritativePickupActorClass);
		}

		if (const UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(Item))
		{
			Out.CurrentStack = Ammo->CurrentStack;
		}
		if (const UMoneyItemData* Money = Cast<UMoneyItemData>(Item))
		{
			Out.CurrentStack = Money->CurrentStack;
		}
		if (const UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(Item))
		{
			Out.ConditionPercent = Firearm->ConditionPercent;
			Out.CurrentHeat = Firearm->CurrentHeat;
			Out.FirearmChamberCapacity = Firearm->CurrentChamberCapacity;
			Out.LoadedAmmoClassPath = Firearm->LoadedAmmoItemDataClassPath;
		}
		if (const UWpnModMagBaseItemData* Mag = Cast<UWpnModMagBaseItemData>(Item))
		{
			Out.MagazineCurrentCapacity = Mag->CurrentCapacity;
			Out.LoadedAmmoClassPath = Mag->LoadedAmmoItemDataClassPath;
		}
	}

	static int32 GetOrAddItemIndex(
		TMap<UInventoryItemData*, int32>& IndexByItem,
		TArray<FBTZSavedInventoryItem>& OutItems,
		UInventoryItemData* Item)
	{
		if (!Item)
		{
			return INDEX_NONE;
		}
		if (const int32* Existing = IndexByItem.Find(Item))
		{
			return *Existing;
		}
		const int32 NewIndex = OutItems.AddDefaulted();
		IndexByItem.Add(Item, NewIndex);
		ExportItemScalars(Item, OutItems[NewIndex]);
		return NewIndex;
	}

	static UClass* ResolveSoftClassPathToClass(const FSoftClassPath& Path, UClass* RequiredBase)
	{
		if (!Path.IsValid())
		{
			return nullptr;
		}
		if (UClass* C = Cast<UClass>(Path.ResolveObject()))
		{
			if (C && (!RequiredBase || C->IsChildOf(RequiredBase)))
			{
				return C;
			}
		}
		if (UObject* Loaded = Path.TryLoad())
		{
			if (UClass* C = Cast<UClass>(Loaded))
			{
				if (!RequiredBase || C->IsChildOf(RequiredBase))
				{
					return C;
				}
			}
		}
		return nullptr;
	}

	static void ApplySavedScalars(UInventoryItemData* Item, const FBTZSavedInventoryItem& Saved)
	{
		if (!Item)
		{
			return;
		}

		if (UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(Item))
		{
			Ammo->CurrentStack = FMath::Clamp(Saved.CurrentStack, 0, FMath::Max(1, Ammo->MaxStack));
		}
		if (UMoneyItemData* Money = Cast<UMoneyItemData>(Item))
		{
			Money->CurrentStack = FMath::Clamp(Saved.CurrentStack, 0, FMath::Max(1, Money->MaxStack));
		}
		if (UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(Item))
		{
			Firearm->ConditionPercent = FMath::Clamp(Saved.ConditionPercent, 0, 100);
			Firearm->CurrentHeat = FMath::Clamp(Saved.CurrentHeat, 0.f, 100.f);
			Firearm->CurrentChamberCapacity = FMath::Max(0, Saved.FirearmChamberCapacity);
			Firearm->LoadedAmmoItemDataClassPath = Saved.LoadedAmmoClassPath;
		}
		if (UWpnModMagBaseItemData* Mag = Cast<UWpnModMagBaseItemData>(Item))
		{
			Mag->CurrentCapacity = FMath::Max(0, Saved.MagazineCurrentCapacity);
			Mag->LoadedAmmoItemDataClassPath = Saved.LoadedAmmoClassPath;
		}
	}

	static UInventoryItemData* CreateItemFromSaved(AActor* Outer, const FBTZSavedInventoryItem& Saved)
	{
		if (!Outer)
		{
			return nullptr;
		}

		UClass* ItemClass = ResolveSoftClassPathToClass(Saved.ItemDataClassPath, UInventoryItemData::StaticClass());
		if (!ItemClass)
		{
			return nullptr;
		}

		UInventoryItemData* Item = NewObject<UInventoryItemData>(Outer, ItemClass);
		if (!Item)
		{
			return nullptr;
		}

		if (Saved.PickupActorClassPath.IsValid())
		{
			if (UClass* PickupCls = ResolveSoftClassPathToClass(Saved.PickupActorClassPath, AActor::StaticClass()))
			{
				Item->AuthoritativePickupActorClass = PickupCls;
				if (UEquippableItemData* Equip = Cast<UEquippableItemData>(Item))
				{
					Equip->PickupActorClass = PickupCls;
				}
			}
		}

		ApplySavedScalars(Item, Saved);
		return Item;
	}
}

FString BTZWorldPersistence::MakeStableActorPath(const AActor* Actor)
{
	if (!Actor)
	{
		return FString();
	}
	return BTZWorldPersistencePrivate::StripPiePrefix(Actor->GetPathName());
}

bool BTZStoragePersistence::AuthorityExport(const UEquipModBaseItemData* Storage, FBTZStorageSaveData& OutData)
{
	if (!Storage)
	{
		return false;
	}

	OutData = FBTZStorageSaveData();
	TMap<UInventoryItemData*, int32> IndexByItem;

	for (UInventoryItemData* Item : Storage->PersistentStorage)
	{
		BTZWorldPersistencePrivate::GetOrAddItemIndex(IndexByItem, OutData.Items, Item);
	}

	for (UInventoryItemData* Item : Storage->PersistentStorage)
	{
		if (!Item)
		{
			continue;
		}

		const int32 ItemIndex = IndexByItem.FindRef(Item);
		if (ItemIndex == INDEX_NONE)
		{
			continue;
		}

		FBTZSavedAdditionalStorageRow Row;
		Row.ItemIndex = ItemIndex;
		Row.GridIdx = Storage->PersistentGridByItem.Contains(Item)
			? Storage->PersistentGridByItem[Item]
			: (Storage->StoredGridByItem.Contains(Item) ? Storage->StoredGridByItem[Item] : 0);
		const FIntPoint Cell = Storage->PersistentCellByItem.Contains(Item)
			? Storage->PersistentCellByItem[Item]
			: (Storage->StoredCellByItem.Contains(Item) ? Storage->StoredCellByItem[Item] : FIntPoint(0, 0));
		Row.CellX = Cell.X;
		Row.CellY = Cell.Y;
		Row.bRot = Storage->PersistentRotByItem.Contains(Item)
			? Storage->PersistentRotByItem[Item]
			: (Storage->StoredRotByItem.Contains(Item) ? Storage->StoredRotByItem[Item] : false);
		OutData.Placements.Add(Row);
	}

	return OutData.Items.Num() > 0;
}

bool BTZStoragePersistence::AuthorityImport(
	AActor* Outer,
	UEquipModBaseItemData* Storage,
	const FBTZStorageSaveData& InData,
	TFunctionRef<void(UInventoryItemData*)> RegisterItem)
{
	if (!Outer || !Storage)
	{
		return false;
	}

	Storage->PersistentStorage.Empty();
	Storage->StoredGridByItem.Empty();
	Storage->PersistentGridByItem.Empty();
	Storage->StoredCellByItem.Empty();
	Storage->PersistentCellByItem.Empty();
	Storage->StoredRotByItem.Empty();
	Storage->PersistentRotByItem.Empty();
	Storage->RepPersistentStorageRows.Reset();

	TArray<UInventoryItemData*> RestoredItems;
	RestoredItems.SetNum(InData.Items.Num());
	for (int32 i = 0; i < InData.Items.Num(); ++i)
	{
		RestoredItems[i] = BTZWorldPersistencePrivate::CreateItemFromSaved(Outer, InData.Items[i]);
		if (RestoredItems[i])
		{
			RegisterItem(RestoredItems[i]);
		}
	}

	for (const FBTZSavedAdditionalStorageRow& Row : InData.Placements)
	{
		if (!RestoredItems.IsValidIndex(Row.ItemIndex))
		{
			continue;
		}
		UInventoryItemData* Item = RestoredItems[Row.ItemIndex];
		if (!Item)
		{
			continue;
		}

		Storage->PersistentStorage.AddUnique(Item);
		Storage->StoredGridByItem.Add(Item, Row.GridIdx);
		Storage->PersistentGridByItem.Add(Item, Row.GridIdx);
		Storage->StoredCellByItem.Add(Item, FIntPoint(Row.CellX, Row.CellY));
		Storage->PersistentCellByItem.Add(Item, FIntPoint(Row.CellX, Row.CellY));
		Storage->StoredRotByItem.Add(Item, Row.bRot);
		Storage->PersistentRotByItem.Add(Item, Row.bRot);

		FRepPersistentStorageRow RepRow;
		RepRow.Item = Item;
		RepRow.GridIdx = Row.GridIdx;
		RepRow.CellX = Row.CellX;
		RepRow.CellY = Row.CellY;
		RepRow.bRot = Row.bRot;
		Storage->RepPersistentStorageRows.Add(RepRow);
	}

	return Storage->PersistentStorage.Num() > 0;
}

bool BTZWorldPersistence::AuthorityExport(UWorld* World, FBTZWorldStateSaveData& OutData)
{
	if (!World || !World->GetAuthGameMode())
	{
		return false;
	}

	OutData = FBTZWorldStateSaveData();
	OutData.SavedMapShortName = UGameplayStatics::GetCurrentLevelName(World, /*bRemovePrefixString*/ true);

	if (UBTZWorldStateSubsystem* WorldState = World->GetSubsystem<UBTZWorldStateSubsystem>())
	{
		WorldState->AuthorityCollectRemovedPickupPaths(OutData.RemovedLevelPickupPaths);
		WorldState->AuthorityCollectRuntimeDrops(OutData.RuntimeDrops);
	}

	for (TActorIterator<AContainerBase> It(World); It; ++It)
	{
		AContainerBase* Container = *It;
		if (!Container || !Container->HasAuthority())
		{
			continue;
		}

		const UEquipModBaseItemData* Storage = Container->GetStorageData();
		const bool bHasStorage = Storage && Storage->PersistentStorage.Num() > 0;
		if (!Container->bLootGenerated && !bHasStorage)
		{
			continue;
		}

		FBTZContainerSaveRecord Record;
		Record.ActorPath = MakeStableActorPath(Container);
		Record.bLootGenerated = Container->bLootGenerated;
		if (Storage)
		{
			BTZStoragePersistence::AuthorityExport(Storage, Record.Storage);
		}
		OutData.Containers.Add(Record);
	}

	UE_LOG(LogBTZWorldSave, Log, TEXT("[BTZWorldSave] Exported map='%s' containers=%d removedPickups=%d runtimeDrops=%d"),
		*OutData.SavedMapShortName,
		OutData.Containers.Num(),
		OutData.RemovedLevelPickupPaths.Num(),
		OutData.RuntimeDrops.Num());

	return true;
}

void BTZWorldPersistence::AuthorityCollectRuntimeDrops(
	UWorld* World,
	const TSet<FGuid>& RemovedDropIds,
	TArray<FBTZRuntimeDropSaveRecord>& OutDrops)
{
	OutDrops.Reset();
	if (!World || !World->GetAuthGameMode())
	{
		return;
	}

	for (TActorIterator<APickupBase> It(World); It; ++It)
	{
		APickupBase* Pickup = *It;
		if (!Pickup || !Pickup->HasAuthority())
		{
			continue;
		}
		if (!Pickup->WasItemInstanceInjectedFromInventory() || !Pickup->HasRuntimeDropId())
		{
			continue;
		}

		const FGuid DropId = Pickup->GetRuntimeDropId();
		if (RemovedDropIds.Contains(DropId))
		{
			continue;
		}

		UInventoryItemData* Item = Pickup->ItemInstance;
		if (!Item)
		{
			continue;
		}

		FBTZRuntimeDropSaveRecord Record;
		Record.DropId = DropId;
		Record.WorldTransform = Pickup->GetActorTransform();
		Record.PickupActorClassPath = FSoftClassPath(Pickup->GetClass());
		BTZWorldPersistencePrivate::ExportItemScalars(Item, Record.Item);

		if (UEquippableItemData* Equip = Cast<UEquippableItemData>(Item))
		{
			Record.bHasEquippableMirror = true;
			PickupReplicationUtils::BuildRepEquipmentMirrorSlotFromEquippable(Equip, Record.EquippableMirror);
		}

		OutDrops.Add(Record);
	}
}

void BTZWorldPersistence::AuthoritySpawnRuntimeDrops(UWorld* World, const TArray<FBTZRuntimeDropSaveRecord>& Drops)
{
	if (!World || !World->GetAuthGameMode())
	{
		return;
	}

	for (const FBTZRuntimeDropSaveRecord& Record : Drops)
	{
		if (!Record.DropId.IsValid())
		{
			continue;
		}

		UClass* PickupClass = BTZWorldPersistencePrivate::ResolveSoftClassPathToClass(
			Record.PickupActorClassPath,
			AActor::StaticClass());
		if (!PickupClass)
		{
			PickupClass = BTZWorldPersistencePrivate::ResolveSoftClassPathToClass(
				Record.Item.PickupActorClassPath,
				AActor::StaticClass());
		}
		if (!PickupClass)
		{
			UE_LOG(LogBTZWorldSave, Warning, TEXT("[BTZWorldSave] Skip runtime drop %s: no pickup class"),
				*Record.DropId.ToString());
			continue;
		}

		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* SpawnedActor = World->SpawnActor<AActor>(PickupClass, Record.WorldTransform, SpawnParams);
		APickupBase* Pickup = Cast<APickupBase>(SpawnedActor);
		if (!Pickup)
		{
			if (SpawnedActor)
			{
				SpawnedActor->Destroy();
			}
			continue;
		}

		UInventoryItemData* Item = BTZWorldPersistencePrivate::CreateItemFromSaved(Pickup, Record.Item);
		if (!Item)
		{
			Pickup->Destroy();
			continue;
		}

		if (Record.bHasEquippableMirror)
		{
			if (UEquippableItemData* Equip = Cast<UEquippableItemData>(Item))
			{
				BTZInventoryPersistence::ApplyEquipmentMirrorToEquippable(Pickup, Equip, Record.EquippableMirror);
			}
		}

		Pickup->AuthorityRestoreRuntimeDropFromSave(Record.DropId, Item);
	}
}
