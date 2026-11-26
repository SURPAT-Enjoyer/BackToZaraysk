#include "BackToZaraysk/Inventory/BTZInventoryPersistence.h"
#include "GameFramework/Pawn.h"

#include "BackToZaraysk/Components/EquipmentComponent.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "GameFramework/Character.h"

DEFINE_LOG_CATEGORY_STATIC(LogBTZInvSave, Log, All);

namespace BTZInventoryPersistencePrivate
{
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

	static const EEquipmentSlotType GEquipOrder[] = {
		EEquipmentSlotType::Helmet,
		EEquipmentSlotType::Vest,
		EEquipmentSlotType::Belt,
		EEquipmentSlotType::Backpack,
		EEquipmentSlotType::Armor,
		EEquipmentSlotType::PrimaryWeapon,
		EEquipmentSlotType::SecondaryWeapon,
		EEquipmentSlotType::WeaponBack,
		EEquipmentSlotType::Holster,
		EEquipmentSlotType::Melee,
	};

	static int32 GetEquipSlotSortPriority(const EEquipmentSlotType Slot)
	{
		for (int32 i = 0; i < UE_ARRAY_COUNT(GEquipOrder); ++i)
		{
			if (GEquipOrder[i] == Slot)
			{
				return i;
			}
		}
		return 999;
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

	static void CollectInventoryItems(UInventoryComponent* Inv, TMap<UInventoryItemData*, int32>& IndexByItem, TArray<FBTZSavedInventoryItem>& OutItems)
	{
		if (!Inv)
		{
			return;
		}

		for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : Inv->EquipmentSlots)
		{
			if (UEquippableItemData* Equip = Pair.Value)
			{
				GetOrAddItemIndex(IndexByItem, OutItems, Equip);
				if (const TArray<TObjectPtr<UInventoryItemData>>* StorageItems = Inv->EquipmentStorage.Find(Equip))
				{
					for (const TObjectPtr<UInventoryItemData>& Stored : *StorageItems)
					{
						GetOrAddItemIndex(IndexByItem, OutItems, Stored);
					}
				}
			}
		}

		for (UInventoryItemData* Item : Inv->BackpackItems)
		{
			GetOrAddItemIndex(IndexByItem, OutItems, Item);
		}
		for (UInventoryItemData* Item : Inv->BeltStorageItems)
		{
			GetOrAddItemIndex(IndexByItem, OutItems, Item);
		}
		for (UInventoryItemData* Item : Inv->Pocket1Items)
		{
			GetOrAddItemIndex(IndexByItem, OutItems, Item);
		}
		for (UInventoryItemData* Item : Inv->Pocket2Items)
		{
			GetOrAddItemIndex(IndexByItem, OutItems, Item);
		}
		for (UInventoryItemData* Item : Inv->Pocket3Items)
		{
			GetOrAddItemIndex(IndexByItem, OutItems, Item);
		}
		for (UInventoryItemData* Item : Inv->Pocket4Items)
		{
			GetOrAddItemIndex(IndexByItem, OutItems, Item);
		}
	}

	static void ApplyMirrorModsToEquippable(AActor* Owner, UEquippableItemData* Equip, const FRepEquipmentMirrorSlot& Row)
	{
		if (!Owner || !Equip)
		{
			return;
		}

		Equip->InstalledMods.Empty();
		for (const FRepMirrorInstalledMod& M : Row.InstalledModsMirror)
		{
			FInstalledArmorMod Inst;
			Inst.SideIndex = M.SideIndex;
			Inst.CellX = M.CellX;
			Inst.CellY = M.CellY;
			UClass* ModCls = ResolveSoftClassPathToClass(M.ModItemClassPath, UInventoryItemData::StaticClass());
			if (!ModCls)
			{
				ModCls = UEquipModBaseItemData::StaticClass();
			}
			UInventoryItemData* ModData = NewObject<UInventoryItemData>(Owner, ModCls);
			if (UEquipModBaseItemData* ModEq = Cast<UEquipModBaseItemData>(ModData))
			{
				ModEq->ModSlotSize = FIntPoint(FMath::Max(1, M.FootprintX), FMath::Max(1, M.FootprintY));
				ModEq->AttachmentGridOrigin = M.AttachmentGridOrigin;
				ModEq->bHasAdditionalStorage = M.bHasAdditionalStorage;
				ModEq->AdditionalGridSize = M.AdditionalGridSize;
				ModEq->AdditionalGrids = M.AdditionalGrids;
				ModEq->AdditionalGridOffsets = M.AdditionalGridOffsets;
			}
			if (M.ModWorldMeshPath.IsValid())
			{
				ModData->WorldMesh = M.ModWorldMeshPath.ResolveObject();
				if (!ModData->WorldMesh)
				{
					ModData->WorldMesh = M.ModWorldMeshPath.TryLoad();
				}
			}
			Inst.ModItemData = ModData;
			Equip->InstalledMods.Add(Inst);
		}

		if (UWeaponBaseItemData* Weapon = Cast<UWeaponBaseItemData>(Equip))
		{
			Weapon->InstalledWeaponMods.Empty();
			for (const FRepMirrorInstalledWeaponMod& Rw : Row.InstalledWeaponModsMirror)
			{
				FInstalledWeaponMod Iw;
				Iw.SocketName = Rw.SocketName;
				UClass* WModCls = ResolveSoftClassPathToClass(Rw.ModItemClassPath, UInventoryItemData::StaticClass());
				if (!WModCls)
				{
					WModCls = UWpnModBaseItemData::StaticClass();
				}
				UInventoryItemData* ModData = NewObject<UInventoryItemData>(Owner, WModCls);
				if (UWpnModBaseItemData* WM = Cast<UWpnModBaseItemData>(ModData))
				{
					WM->ModSocketVisualOffset = Rw.ModSocketVisualOffset;
					WM->AdditionalGridsLeft = Rw.AdditionalGridsLeft;
					WM->AdditionalGridsRight = Rw.AdditionalGridsRight;
					WM->AdditionalGridsTop = Rw.AdditionalGridsTop;
					WM->AdditionalGridsBottom = Rw.AdditionalGridsBottom;
					WM->AvailableSocketNames = Rw.AvailableSocketNames;
					WM->AddMaxRange = Rw.AddMaxRange;
					WM->AddSightingRange = Rw.AddSightingRange;
					WM->AddEffectiveRange = Rw.AddEffectiveRange;
					WM->AddHeat = Rw.AddHeat;
					WM->AddJamChance = Rw.AddJamChance;
					WM->AddWearoutFactor = Rw.AddWearoutFactor;
					WM->AddWearoutChance = Rw.AddWearoutChance;
					if (UWpnModMuzzleDeviceBaseItemData* Mz = Cast<UWpnModMuzzleDeviceBaseItemData>(WM))
					{
						Mz->AddAccuracyMoa = Rw.Muzzle_AddAccuracyMoa;
						Mz->AddErgonomics = Rw.Muzzle_AddErgonomics;
						Mz->AddRecoilVertical = Rw.Muzzle_AddRecoilVertical;
						Mz->AddRecoilHorizontal = Rw.Muzzle_AddRecoilHorizontal;
						Mz->AddRapidity = Rw.Muzzle_AddRapidity;
						Mz->AddMuzzleVelocity = Rw.Muzzle_AddMuzzleVelocity;
						Mz->Suppression = Rw.Muzzle_Suppression;
					}
					if (UWpnModMagBaseItemData* Mg = Cast<UWpnModMagBaseItemData>(WM))
					{
						Mg->AddErgonomics = Rw.Mag_AddErgonomics;
					}
				}
				if (Rw.ModWorldMeshPath.IsValid())
				{
					ModData->WorldMesh = Rw.ModWorldMeshPath.ResolveObject();
					if (!ModData->WorldMesh)
					{
						ModData->WorldMesh = Rw.ModWorldMeshPath.TryLoad();
					}
				}
				Iw.ModItemData = ModData;
				Weapon->InstalledWeaponMods.Add(Iw);
			}
			Weapon->RecomputeInventoryCellsWithWeaponMods();
		}

		if (UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(Equip))
		{
			Firearm->CurrentChamberCapacity = Row.FirearmCurrentChamberCapacity;
			Firearm->LoadedAmmoItemDataClassPath = Row.FirearmLoadedAmmoItemDataClassPath;
		}
	}

	static UInventoryItemData* CreateItemFromSaved(AActor* Owner, UInventoryComponent* Inv, const FBTZSavedInventoryItem& Saved)
	{
		if (!Owner || !Inv)
		{
			return nullptr;
		}

		UClass* ItemClass = ResolveSoftClassPathToClass(Saved.ItemDataClassPath, UInventoryItemData::StaticClass());
		if (!ItemClass)
		{
			UE_LOG(LogBTZInvSave, Warning, TEXT("[BTZInvSave] Failed to resolve item class: %s"), *Saved.ItemDataClassPath.ToString());
			return nullptr;
		}

		UInventoryItemData* Item = NewObject<UInventoryItemData>(Owner, ItemClass);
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
		Inv->AuthorityRegisterPickupItem(Item);
		return Item;
	}

	static void ApplyMirrorVisualFields(UEquippableItemData* Equip, const FRepEquipmentMirrorSlot& Row)
	{
		if (!Equip)
		{
			return;
		}

		Equip->DisplayName = Row.DisplayName;
		Equip->AttachSocketName = Row.AttachSocketName;
		if (UWeaponBaseItemData* Weapon = Cast<UWeaponBaseItemData>(Equip))
		{
			Weapon->AttachInHandSocketName = Row.AttachInHandSocketName;
			Weapon->WeaponInventoryBaseCellsX = FMath::Max(1, Row.WeaponInventoryBaseCellsX);
			Weapon->WeaponInventoryBaseCellsY = FMath::Max(1, Row.WeaponInventoryBaseCellsY);
		}
		Equip->RelativeTransform = Row.RelativeTransform;
		Equip->SizeInCellsX = Row.SizeInCellsX;
		Equip->SizeInCellsY = Row.SizeInCellsY;
		if (Row.EquippedMeshPath.IsValid())
		{
			Equip->EquippedMesh = Row.EquippedMeshPath.ResolveObject();
			if (!Equip->EquippedMesh)
			{
				Equip->EquippedMesh = Row.EquippedMeshPath.TryLoad();
			}
		}
		if (Row.IconPath.IsValid())
		{
			Equip->Icon = Cast<UTexture2D>(Row.IconPath.ResolveObject());
			if (!Equip->Icon)
			{
				Equip->Icon = Cast<UTexture2D>(Row.IconPath.TryLoad());
			}
		}
		Equip->bHasAdditionalStorage = Row.bHasAdditionalStorage;
		Equip->AdditionalGridSize = Row.AdditionalGridSize;
		Equip->AdditionalGrids = Row.AdditionalGrids;
		Equip->AdditionalGridOffsets = Row.AdditionalGridOffsets;
		Equip->WeightKg = Row.WeightKg;
		Equip->bRotatable = Row.bRotatable;
		if (Row.WorldMeshPath.IsValid())
		{
			Equip->WorldMesh = Row.WorldMeshPath.ResolveObject();
			if (!Equip->WorldMesh)
			{
				Equip->WorldMesh = Row.WorldMeshPath.TryLoad();
			}
		}
		Equip->bIsModdable = Row.bIsModdable;
		Equip->ModSideGrids = Row.ModSideGridsMirror;
	}

	static bool ExportInventorySnapshot(UInventoryComponent* Inventory, FBTZInventorySaveData& OutData, const bool bFlushReplication)
	{
		if (!Inventory)
		{
			return false;
		}

		if (bFlushReplication)
		{
			Inventory->FlushInventoryReplication();
		}

		OutData = FBTZInventorySaveData();

		TMap<UInventoryItemData*, int32> IndexByItem;
		CollectInventoryItems(Inventory, IndexByItem, OutData.Items);

		for (const FRepEquipmentMirrorSlot& MirrorRow : Inventory->RepEquipmentMirror)
		{
			if (MirrorRow.Slot == EEquipmentSlotType::None)
			{
				continue;
			}

			UEquippableItemData* const* EquipPtr = Inventory->EquipmentSlots.Find(MirrorRow.Slot);
			if (!EquipPtr || !*EquipPtr)
			{
				continue;
			}

			FBTZSavedEquipmentMirrorSlot SavedSlot;
			SavedSlot.Slot = MirrorRow.Slot;
			SavedSlot.EquippedItemIndex = IndexByItem.FindRef(*EquipPtr);
			SavedSlot.Mirror = MirrorRow;
			SavedSlot.Mirror.AdditionalStorageItemsMirror.Reset();

			for (const FRepAdditionalStorageItemRow& StorageRow : MirrorRow.AdditionalStorageItemsMirror)
			{
				FBTZSavedAdditionalStorageRow SavedStorage;
				SavedStorage.ItemIndex = IndexByItem.FindRef(StorageRow.Item);
				SavedStorage.GridIdx = StorageRow.GridIdx;
				SavedStorage.CellX = StorageRow.CellX;
				SavedStorage.CellY = StorageRow.CellY;
				SavedStorage.bRot = StorageRow.bRot;
				if (SavedStorage.ItemIndex != INDEX_NONE)
				{
					SavedSlot.StorageRows.Add(SavedStorage);
				}
			}

			OutData.Equipment.Add(SavedSlot);
		}

		for (const TPair<TObjectPtr<UInventoryItemData>, int32>& Pair : Inventory->ItemPositions)
		{
			if (!Pair.Key)
			{
				continue;
			}
			FBTZSavedBackpackRow Row;
			Row.ItemIndex = IndexByItem.FindRef(Pair.Key);
			Row.Position = Pair.Value;
			if (Row.ItemIndex != INDEX_NONE)
			{
				OutData.Backpack.Add(Row);
			}
		}

		for (UInventoryItemData* BeltItem : Inventory->BeltStorageItems)
		{
			const int32 ItemIndex = IndexByItem.FindRef(BeltItem);
			if (ItemIndex != INDEX_NONE)
			{
				OutData.BeltItemIndices.Add(ItemIndex);
			}
		}

		for (const TPair<TObjectPtr<UInventoryItemData>, int32>& Pair : Inventory->PocketIndexByItem)
		{
			if (!Pair.Key)
			{
				continue;
			}
			FBTZSavedPocketRow Row;
			Row.ItemIndex = IndexByItem.FindRef(Pair.Key);
			Row.PocketIndex = Pair.Value;
			if (const FIntPoint* Cell = Inventory->PocketCellByItem.Find(Pair.Key))
			{
				Row.CellX = Cell->X;
				Row.CellY = Cell->Y;
			}
			if (const bool* Rot = Inventory->PocketRotByItem.Find(Pair.Key))
			{
				Row.bRot = *Rot;
			}
			if (Row.ItemIndex != INDEX_NONE)
			{
				OutData.Pockets.Add(Row);
			}
		}

		UE_LOG(LogBTZInvSave, Log, TEXT("[BTZInvSave] Exported items=%d equipment=%d backpack=%d belt=%d pockets=%d"),
			OutData.Items.Num(),
			OutData.Equipment.Num(),
			OutData.Backpack.Num(),
			OutData.BeltItemIndices.Num(),
			OutData.Pockets.Num());

		return OutData.Items.Num() > 0 || OutData.Equipment.Num() > 0;
	}
}

bool BTZInventoryPersistence::AuthorityExport(UInventoryComponent* Inventory, FBTZInventorySaveData& OutData)
{
	if (!Inventory || !Inventory->GetOwner() || !Inventory->GetOwner()->HasAuthority())
	{
		return false;
	}

	return BTZInventoryPersistencePrivate::ExportInventorySnapshot(Inventory, OutData, true);
}

bool BTZInventoryPersistence::ExportLocalControlledSnapshot(UInventoryComponent* Inventory, FBTZInventorySaveData& OutData)
{
	if (!Inventory)
	{
		return false;
	}

	const APawn* Pawn = Cast<APawn>(Inventory->GetOwner());
	if (!Pawn || !Pawn->IsLocallyControlled())
	{
		return false;
	}

	return BTZInventoryPersistencePrivate::ExportInventorySnapshot(Inventory, OutData, false);
}

void BTZInventoryPersistence::ApplyEquipmentMirrorToEquippable(AActor* Owner, UEquippableItemData* Equip, const FRepEquipmentMirrorSlot& Mirror)
{
	BTZInventoryPersistencePrivate::ApplyMirrorVisualFields(Equip, Mirror);
	BTZInventoryPersistencePrivate::ApplyMirrorModsToEquippable(Owner, Equip, Mirror);
}

bool BTZInventoryPersistence::AuthorityImport(UInventoryComponent* Inventory, const FBTZInventorySaveData& InData)
{
	if (!Inventory || !Inventory->GetOwner() || !Inventory->GetOwner()->HasAuthority())
	{
		return false;
	}

	if (InData.Items.Num() == 0 && InData.Equipment.Num() == 0)
	{
		return false;
	}

	AActor* Owner = Inventory->GetOwner();
	Inventory->AuthorityClearInventoryForSaveRestore();

	TArray<UInventoryItemData*> RestoredItems;
	RestoredItems.SetNum(InData.Items.Num());
	for (int32 i = 0; i < InData.Items.Num(); ++i)
	{
		RestoredItems[i] = BTZInventoryPersistencePrivate::CreateItemFromSaved(Owner, Inventory, InData.Items[i]);
	}

	TArray<FBTZSavedEquipmentMirrorSlot> SortedEquipment = InData.Equipment;
	SortedEquipment.Sort([](const FBTZSavedEquipmentMirrorSlot& A, const FBTZSavedEquipmentMirrorSlot& B)
	{
		return BTZInventoryPersistencePrivate::GetEquipSlotSortPriority(static_cast<EEquipmentSlotType>(A.Slot.GetValue()))
			< BTZInventoryPersistencePrivate::GetEquipSlotSortPriority(static_cast<EEquipmentSlotType>(B.Slot.GetValue()));
	});

	for (const FBTZSavedEquipmentMirrorSlot& SavedEquip : SortedEquipment)
	{
		if (!RestoredItems.IsValidIndex(SavedEquip.EquippedItemIndex))
		{
			continue;
		}

		UEquippableItemData* Equip = Cast<UEquippableItemData>(RestoredItems[SavedEquip.EquippedItemIndex]);
		if (!Equip)
		{
			continue;
		}

		const EEquipmentSlotType Slot = static_cast<EEquipmentSlotType>(SavedEquip.Slot.GetValue());
		if (Slot == EEquipmentSlotType::None || Inventory->GetEquippedItem(Slot))
		{
			continue;
		}

		BTZInventoryPersistencePrivate::ApplyMirrorVisualFields(Equip, SavedEquip.Mirror);
		BTZInventoryPersistencePrivate::ApplyMirrorModsToEquippable(Owner, Equip, SavedEquip.Mirror);
		Equip->EquipmentSlot = Slot;
		Equip->bIsEquipped = true;

		if (!Inventory->AddToBackpack(Equip))
		{
			continue;
		}
		if (!Inventory->EquipItemFromInventory(Equip))
		{
			continue;
		}

		UEquippableItemData* Equipped = Inventory->GetEquippedItem(Slot);
		if (!Equipped)
		{
			continue;
		}

		for (const FBTZSavedAdditionalStorageRow& StorageRow : SavedEquip.StorageRows)
		{
			if (!RestoredItems.IsValidIndex(StorageRow.ItemIndex))
			{
				continue;
			}
			UInventoryItemData* StoredItem = RestoredItems[StorageRow.ItemIndex];
			if (!StoredItem)
			{
				continue;
			}

			Inventory->RemoveFromAnyStorage(StoredItem);
			if (!Inventory->AddToEquipmentStorage(Equipped, StoredItem))
			{
				continue;
			}

			Equipped->StoredGridByItem.Add(StoredItem, StorageRow.GridIdx);
			Equipped->PersistentGridByItem.Add(StoredItem, StorageRow.GridIdx);
			Equipped->StoredCellByItem.Add(StoredItem, FIntPoint(StorageRow.CellX, StorageRow.CellY));
			Equipped->PersistentCellByItem.Add(StoredItem, FIntPoint(StorageRow.CellX, StorageRow.CellY));
			Equipped->StoredRotByItem.Add(StoredItem, StorageRow.bRot);
			Equipped->PersistentRotByItem.Add(StoredItem, StorageRow.bRot);
			Equipped->PersistentStorage.AddUnique(StoredItem);
		}
	}

	for (const FBTZSavedBackpackRow& BackpackRow : InData.Backpack)
	{
		if (!RestoredItems.IsValidIndex(BackpackRow.ItemIndex))
		{
			continue;
		}
		UInventoryItemData* Item = RestoredItems[BackpackRow.ItemIndex];
		if (!Item || Inventory->ContainsItem(Item))
		{
			continue;
		}
		if (Inventory->AddToBackpack(Item))
		{
			Inventory->ItemPositions.Add(Item, BackpackRow.Position);
		}
	}

	for (const int32 BeltIndex : InData.BeltItemIndices)
	{
		if (!RestoredItems.IsValidIndex(BeltIndex))
		{
			continue;
		}
		UInventoryItemData* Item = RestoredItems[BeltIndex];
		if (!Item || Inventory->ContainsItem(Item))
		{
			continue;
		}
		Inventory->RemoveFromAnyStorage(Item);
		Inventory->BeltStorageItems.Add(Item);
	}

	for (const FBTZSavedPocketRow& PocketRow : InData.Pockets)
	{
		if (!RestoredItems.IsValidIndex(PocketRow.ItemIndex))
		{
			continue;
		}
		UInventoryItemData* Item = RestoredItems[PocketRow.ItemIndex];
		if (!Item || Inventory->ContainsItem(Item))
		{
			continue;
		}
		Inventory->MoveItemToPocketAt(PocketRow.PocketIndex, PocketRow.CellX, PocketRow.CellY, PocketRow.bRot, Item);
	}

	Inventory->PushInventoryReplicationNow();
	if (ACharacter* Character = Cast<ACharacter>(Owner))
	{
		if (UEquipmentComponent* Eq = Character->FindComponentByClass<UEquipmentComponent>())
		{
			for (const FBTZSavedEquipmentMirrorSlot& SavedEquip : SortedEquipment)
			{
				const EEquipmentSlotType Slot = static_cast<EEquipmentSlotType>(SavedEquip.Slot.GetValue());
				if (Inventory->GetEquippedItem(Slot))
				{
					Eq->RefreshEquippedItemMods(Slot);
				}
			}
			Eq->SyncFromInventoryEquipmentSlots(Inventory);
		}
	}

	UE_LOG(LogBTZInvSave, Log, TEXT("[BTZInvSave] Imported items=%d equipment=%d"),
		InData.Items.Num(),
		InData.Equipment.Num());

	return true;
}
