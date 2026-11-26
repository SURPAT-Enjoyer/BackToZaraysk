#include "BTZBotLoadoutBuilder.h"

#include "BTZBotLoadoutProfile.h"
#include "BTZBotLoadoutItemFactory.h"
#include "BackToZaraysk/Inventory/BTZStoragePlacement.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "BackToZaraysk/GameData/Items/AmmoBase.h"
#include "BackToZaraysk/Components/EquipmentComponent.h"
#include "GameFramework/Character.h"

namespace BTZLoadoutBuilderPrivate
{
	static const UAmmoBaseItemData* ResolveAmmoPropsForFill(
		const TSoftClassPtr<AAmmoBase>& AmmoPickupBlueprint,
		const TSoftClassPtr<UAmmoBaseItemData>& AmmoClass,
		TObjectPtr<UAmmoBaseItemData>& OutTempInstance)
	{
		OutTempInstance = nullptr;
		const TSubclassOf<UAmmoBaseItemData> Cls =
			FBTZBotLoadoutItemFactory::ResolveAmmoDataClass(AmmoPickupBlueprint, AmmoClass);
		if (!Cls)
		{
			return nullptr;
		}
		if (AAmmoBase* PickupCDO = FBTZBotLoadoutItemFactory::ResolveAmmoPickupCDO(AmmoPickupBlueprint))
		{
			OutTempInstance = NewObject<UAmmoBaseItemData>(GetTransientPackage(), Cls);
			PickupCDO->SyncActorDefaultsToItemInstance(OutTempInstance);
			return OutTempInstance;
		}
		return Cls->GetDefaultObject<UAmmoBaseItemData>();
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
}

bool UBTZBotLoadoutBuilder::ApplyProfile(UInventoryComponent* Inventory, const UBTZBotLoadoutProfile* Profile, const int32 RandomSeed)
{
	if (!Inventory || !Profile)
	{
		return false;
	}
	AActor* Owner = Inventory->GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return false;
	}

	FRandomStream Rng(RandomSeed != 0 ? RandomSeed : FMath::Rand());
	TMap<EEquipmentSlotType, UEquippableItemData*> EquippedBySlot;

	if (!EquipInSlotOrder(Inventory, Profile->Equipment, Rng, EquippedBySlot))
	{
		UE_LOG(LogTemp, Warning, TEXT("BTZBotLoadout: partial equip failure for profile %s"), *Profile->GetName());
	}

	for (const FBTZLoadoutArmorModEntry& ModEntry : Profile->ArmorMods)
	{
		UEquippableItemData* Armor = GetEquipped(Inventory, static_cast<EEquipmentSlotType>(ModEntry.ArmorSlot.GetValue()));
		if (!Armor || !Armor->bIsModdable)
		{
			continue;
		}
		if (!FBTZBotLoadoutItemFactory::HasItemSource(ModEntry.ModPickupBlueprint, ModEntry.ModClass))
		{
			continue;
		}
		UInventoryItemData* ModItem = CreateLoadoutItem(
			Owner, ModEntry.ModPickupBlueprint, ModEntry.ModClass, ModEntry.ModState, Rng, Inventory);
		if (!ModItem)
		{
			continue;
		}
		const FIntPoint Foot = UEquippableItemData::GetModFootprint(ModItem);
		if (!Armor->CanInstallModAt(ModEntry.SideIndex, ModEntry.CellX, ModEntry.CellY, Foot))
		{
			continue;
		}
		if (!Armor->InstallMod(ModItem, ModEntry.SideIndex, ModEntry.CellX, ModEntry.CellY))
		{
			continue;
		}
		if (UEquipModBaseItemData* ModStorage = Cast<UEquipModBaseItemData>(ModItem))
		{
			for (const FBTZLoadoutStorageLootEntry& Loot : ModEntry.ModStorageLoot)
			{
				if (!FBTZBotLoadoutItemFactory::HasItemSource(Loot.PickupBlueprint, Loot.ItemClass))
				{
					continue;
				}
				if (UInventoryItemData* LootItem = CreateLoadoutItem(
					Owner, Loot.PickupBlueprint, Loot.ItemClass, Loot.State, Rng, Inventory))
				{
					FBTZStoragePlacement::TryPlaceInModStorage(ModStorage, LootItem, Inventory);
				}
			}
		}
	}

	for (const FBTZLoadoutWeaponModEntry& WModEntry : Profile->WeaponMods)
	{
		UWeaponBaseItemData* Weapon = GetEquippedWeapon(Inventory, static_cast<EEquipmentSlotType>(WModEntry.WeaponSlot.GetValue()));
		if (!Weapon || !Weapon->bIsModdable)
		{
			continue;
		}
		if (!FBTZBotLoadoutItemFactory::HasItemSource(WModEntry.ModPickupBlueprint, WModEntry.ModClass))
		{
			continue;
		}
		UWpnModBaseItemData* ModData = Cast<UWpnModBaseItemData>(CreateLoadoutItem(
			Owner, WModEntry.ModPickupBlueprint, WModEntry.ModClass, WModEntry.ModState, Rng, Inventory));
		if (!ModData)
		{
			continue;
		}
		if (!Weapon->CanInstallWeaponMod(WModEntry.SocketName, ModData))
		{
			continue;
		}
		Weapon->InstallWeaponMod(ModData, WModEntry.SocketName);
	}

	for (const FBTZLoadoutMagazineFillEntry& MagFill : Profile->MagazineFills)
	{
		UWeaponBaseItemData* Weapon = GetEquippedWeapon(Inventory, static_cast<EEquipmentSlotType>(MagFill.WeaponSlot.GetValue()));
		if (!Weapon)
		{
			continue;
		}
		UWpnModMagBaseItemData* Mag = FindMagazineOnWeapon(Weapon, MagFill.MagazineSocketName);
		if (!Mag)
		{
			continue;
		}
		if (!FBTZBotLoadoutItemFactory::HasAmmoSource(MagFill.AmmoPickupBlueprint, MagFill.AmmoClass))
		{
			continue;
		}
		TObjectPtr<UAmmoBaseItemData> TempAmmo;
		const UAmmoBaseItemData* AmmoProps =
			BTZLoadoutBuilderPrivate::ResolveAmmoPropsForFill(MagFill.AmmoPickupBlueprint, MagFill.AmmoClass, TempAmmo);
		if (!AmmoProps)
		{
			continue;
		}
		int32 Rounds = MagFill.RoundCount.Sample(Rng);
		if (MagFill.RoundCount.Min == 0 && MagFill.RoundCount.Max == 0)
		{
			Rounds = FMath::Max(0, Mag->AmmoCapacity);
		}
		FillMagazineFromAmmoProps(Mag, AmmoProps, Rounds);
	}

	for (const FBTZLoadoutChamberFillEntry& ChFill : Profile->ChamberFills)
	{
		UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(
			GetEquippedWeapon(Inventory, static_cast<EEquipmentSlotType>(ChFill.WeaponSlot.GetValue())));
		if (!Firearm)
		{
			continue;
		}
		if (!FBTZBotLoadoutItemFactory::HasAmmoSource(ChFill.AmmoPickupBlueprint, ChFill.AmmoClass))
		{
			continue;
		}
		TObjectPtr<UAmmoBaseItemData> TempAmmo;
		const UAmmoBaseItemData* AmmoProps =
			BTZLoadoutBuilderPrivate::ResolveAmmoPropsForFill(ChFill.AmmoPickupBlueprint, ChFill.AmmoClass, TempAmmo);
		if (!AmmoProps)
		{
			continue;
		}
		int32 Rounds = ChFill.RoundCount.Sample(Rng);
		if (ChFill.RoundCount.Min == 0 && ChFill.RoundCount.Max == 0)
		{
			const int32 TotalCap = FMath::Max(0, Firearm->Chambers) * FMath::Max(1, Firearm->ChamberCapacity);
			Rounds = TotalCap;
		}
		FillFirearmChambersFromAmmoProps(Firearm, AmmoProps, Rounds);
	}

	for (const FBTZLoadoutGridLootRoll& GridRoll : Profile->GridLootRolls)
	{
		RollGridLoot(Inventory, GridRoll, Rng);
	}

	Inventory->PushInventoryReplicationNow();

	if (ACharacter* Ch = Cast<ACharacter>(Owner))
	{
		if (UEquipmentComponent* EqComp = Ch->FindComponentByClass<UEquipmentComponent>())
		{
			for (const TPair<EEquipmentSlotType, UEquippableItemData*>& Pair : EquippedBySlot)
			{
				EqComp->RefreshEquippedItemMods(Pair.Key);
			}
		}
	}

	return true;
}

UInventoryItemData* UBTZBotLoadoutBuilder::CreateLoadoutItem(
	AActor* Owner,
	const TSoftClassPtr<AActor>& PickupBlueprint,
	const TSoftClassPtr<UInventoryItemData>& ItemClassFallback,
	const FBTZLoadoutItemState& State,
	FRandomStream& Rng,
	UInventoryComponent* Inv)
{
	if (!Owner || !Inv || !FBTZBotLoadoutItemFactory::HasItemSource(PickupBlueprint, ItemClassFallback))
	{
		return nullptr;
	}
	UInventoryItemData* Item = FBTZBotLoadoutItemFactory::CreateItem(
		Owner, PickupBlueprint, ItemClassFallback, State, Rng, Inv);
	if (Item)
	{
		Inv->RegisterInventoryItemForReplication(Item);
	}
	return Item;
}

int32 UBTZBotLoadoutBuilder::GetEquipSlotSortPriority(const EEquipmentSlotType Slot)
{
	for (int32 i = 0; i < UE_ARRAY_COUNT(BTZLoadoutBuilderPrivate::GEquipOrder); ++i)
	{
		if (BTZLoadoutBuilderPrivate::GEquipOrder[i] == Slot)
		{
			return i;
		}
	}
	return 999;
}

bool UBTZBotLoadoutBuilder::EquipInSlotOrder(
	UInventoryComponent* Inv,
	const TArray<FBTZLoadoutEquipEntry>& Entries,
	FRandomStream& Rng,
	TMap<EEquipmentSlotType, UEquippableItemData*>& OutEquipped)
{
	if (!Inv)
	{
		return false;
	}
	AActor* Owner = Inv->GetOwner();
	if (!Owner)
	{
		return false;
	}

	TArray<FBTZLoadoutEquipEntry> Sorted = Entries;
	Sorted.Sort([](const FBTZLoadoutEquipEntry& A, const FBTZLoadoutEquipEntry& B)
	{
		return GetEquipSlotSortPriority(static_cast<EEquipmentSlotType>(A.Slot.GetValue()))
			< GetEquipSlotSortPriority(static_cast<EEquipmentSlotType>(B.Slot.GetValue()));
	});

	bool bAny = false;
	for (const FBTZLoadoutEquipEntry& Entry : Sorted)
	{
		const EEquipmentSlotType Slot = static_cast<EEquipmentSlotType>(Entry.Slot.GetValue());
		const bool bIsWeaponSlot =
			(Slot == EEquipmentSlotType::PrimaryWeapon)
			|| (Slot == EEquipmentSlotType::SecondaryWeapon)
			|| (Slot == EEquipmentSlotType::WeaponBack)
			|| (Slot == EEquipmentSlotType::Holster)
			|| (Slot == EEquipmentSlotType::Melee);
		if (Slot == EEquipmentSlotType::None || Inv->GetEquippedItem(Slot))
		{
			continue;
		}
		if (!FBTZBotLoadoutItemFactory::HasItemSource(Entry.PickupBlueprint, Entry.ItemClass))
		{
			continue;
		}
		const TSubclassOf<UInventoryItemData> Cls =
			FBTZBotLoadoutItemFactory::ResolveItemDataClass(Entry.PickupBlueprint, Entry.ItemClass);
		if (!Cls || !Cls->IsChildOf(UEquippableItemData::StaticClass()))
		{
			continue;
		}
		UEquippableItemData* Item = Cast<UEquippableItemData>(
			CreateLoadoutItem(Owner, Entry.PickupBlueprint, Entry.ItemClass, Entry.State, Rng, Inv));
		if (!Item)
		{
			continue;
		}
		UE_LOG(LogTemp, Warning,
			TEXT("BTZBotLoadout: equip slot=%d -> class=%s name=%s icon=%s pickup=%s itemClass=%s"),
			static_cast<int32>(Slot),
			*Item->GetClass()->GetName(),
			*Item->DisplayName.ToString(),
			Item->Icon ? *Item->Icon->GetName() : TEXT("null"),
			Entry.PickupBlueprint.IsNull() ? TEXT("null") : *Entry.PickupBlueprint.ToString(),
			Entry.ItemClass.IsNull() ? TEXT("null") : *Entry.ItemClass.ToString());
		if (bIsWeaponSlot && !Item->IsA(UWeaponBaseItemData::StaticClass()))
		{
			UE_LOG(LogTemp, Warning,
				TEXT("BTZBotLoadout: slot %d expected weapon, got %s from pickup=%s itemClass=%s"),
				static_cast<int32>(Slot),
				*Item->GetClass()->GetName(),
				Entry.PickupBlueprint.IsNull() ? TEXT("null") : *Entry.PickupBlueprint.ToString(),
				Entry.ItemClass.IsNull() ? TEXT("null") : *Entry.ItemClass.ToString());
			continue;
		}
		if (static_cast<EEquipmentSlotType>(Item->EquipmentSlot.GetValue()) != Slot)
		{
			Item->EquipmentSlot = Slot;
		}
		if (!Inv->AddToBackpack(Item))
		{
			continue;
		}
		if (Inv->EquipItemFromInventory(Item))
		{
			OutEquipped.Add(Slot, Item);
			bAny = true;
		}
	}
	return bAny;
}

UEquippableItemData* UBTZBotLoadoutBuilder::GetEquipped(UInventoryComponent* Inv, const EEquipmentSlotType Slot)
{
	return Inv ? Inv->GetEquippedItem(Slot) : nullptr;
}

UWeaponBaseItemData* UBTZBotLoadoutBuilder::GetEquippedWeapon(UInventoryComponent* Inv, const EEquipmentSlotType Slot)
{
	return Cast<UWeaponBaseItemData>(GetEquipped(Inv, Slot));
}

UWpnModMagBaseItemData* UBTZBotLoadoutBuilder::FindMagazineOnWeapon(UWeaponBaseItemData* Weapon, const FName SocketName)
{
	if (!Weapon)
	{
		return nullptr;
	}
	for (const FInstalledWeaponMod& M : Weapon->InstalledWeaponMods)
	{
		if (M.SocketName == SocketName)
		{
			return Cast<UWpnModMagBaseItemData>(M.ModItemData);
		}
	}
	return nullptr;
}

void UBTZBotLoadoutBuilder::FillMagazineFromAmmoProps(
	UWpnModMagBaseItemData* Mag,
	const UAmmoBaseItemData* AmmoProps,
	const int32 Rounds)
{
	if (!Mag || !AmmoProps || Rounds <= 0)
	{
		return;
	}
	if (Mag->Caliber != EFirearmCaliber::None && AmmoProps->Caliber != Mag->Caliber)
	{
		return;
	}
	if (Mag->Caliber == EFirearmCaliber::None && AmmoProps->Caliber != EFirearmCaliber::None)
	{
		Mag->Caliber = AmmoProps->Caliber;
	}
	const int32 Cap = FMath::Max(0, Mag->AmmoCapacity);
	Mag->LoadedAmmoItemDataClassPath = FSoftClassPath(AmmoProps->GetClass());
	Mag->LoadedAmmoMaxStack = FMath::Max(1, AmmoProps->MaxStack);
	Mag->LoadedAmmoIcon = AmmoProps->Icon;
	Mag->LoadedAmmoWorldMesh = AmmoProps->WorldMesh;
	Mag->LoadedAmmoAuthoritativePickupActorClass = AmmoProps->AuthoritativePickupActorClass;
	Mag->LoadedAmmo_AddRecoil = AmmoProps->AddRecoil;
	Mag->LoadedAmmo_AddAccuracy = AmmoProps->AddAccuracy;
	Mag->LoadedAmmo_AddRapidity = AmmoProps->AddRapidity;
	Mag->LoadedAmmo_MuzzleVelocity = AmmoProps->MuzzleVelocity;
	Mag->LoadedAmmo_AddHeat = AmmoProps->AddHeat;
	Mag->LoadedAmmo_WearoutFactor = AmmoProps->WearoutFactor;
	Mag->LoadedAmmo_WearoutChance = AmmoProps->WearoutChance;
	Mag->LoadedAmmo_JamChance = AmmoProps->JamChance;
	Mag->LoadedAmmo_RicochetChance = AmmoProps->RicochetChance;
	Mag->LoadedAmmo_RicochetMinAngleDeg = AmmoProps->RicochetMinAngleDeg;
	Mag->LoadedAmmo_RicochetMaxAngleDeg = AmmoProps->RicochetMaxAngleDeg;
	Mag->LoadedAmmo_RicochetEnergyLoss = AmmoProps->RicochetEnergyLoss;
	Mag->LoadedAmmo_DamageHuman = AmmoProps->DamageHuman;
	Mag->LoadedAmmo_WeightKg = AmmoProps->WeightKg;
	Mag->LoadedAmmo_BulletDiameterMm = AmmoProps->BulletDiameterMm;
	Mag->LoadedAmmo_BulletLengthMm = AmmoProps->BulletLengthMm;
	Mag->LoadedAmmo_MagnusCoef = AmmoProps->MagnusCoef;
	Mag->LoadedAmmo_BallisticModel = AmmoProps->BallisticModel;
	Mag->LoadedAmmo_BallisticCoefficient = AmmoProps->BallisticCoefficient;
	Mag->LoadedAmmo_PenetrationMmRHA = AmmoProps->PenetrationMmRHA;
	Mag->LoadedAmmo_PenetrationEnergyLossPerCm = AmmoProps->PenetrationEnergyLossPerCm;
	Mag->CurrentCapacity = FMath::Clamp(Rounds, 0, Cap);

	UE_LOG(LogTemp, Warning,
		TEXT("BTZBotLoadout: FillMagazine ammoClass=%s cal=%d rounds=%d/%d muzzle=%d dmg=%.2f jam=%.3f wear=%.3f"),
		*AmmoProps->GetClass()->GetName(),
		static_cast<int32>(AmmoProps->Caliber),
		Mag->CurrentCapacity,
		Cap,
		Mag->LoadedAmmo_MuzzleVelocity,
		Mag->LoadedAmmo_DamageHuman,
		Mag->LoadedAmmo_JamChance,
		Mag->LoadedAmmo_WearoutChance);
}

void UBTZBotLoadoutBuilder::FillFirearmChambersFromAmmoProps(
	UFirearmBaseItemData* Firearm,
	const UAmmoBaseItemData* AmmoProps,
	const int32 Rounds)
{
	if (!Firearm || !AmmoProps || Rounds <= 0)
	{
		return;
	}
	if (Firearm->Caliber != EFirearmCaliber::None && AmmoProps->Caliber != Firearm->Caliber)
	{
		return;
	}
	const int32 TotalCap = FMath::Max(0, Firearm->Chambers) * FMath::Max(1, Firearm->ChamberCapacity);
	if (TotalCap <= 0)
	{
		return;
	}
	Firearm->LoadedAmmoItemDataClassPath = FSoftClassPath(AmmoProps->GetClass());
	Firearm->LoadedAmmo_AddRecoil = AmmoProps->AddRecoil;
	Firearm->LoadedAmmo_AddAccuracy = AmmoProps->AddAccuracy;
	Firearm->LoadedAmmo_AddRapidity = AmmoProps->AddRapidity;
	Firearm->LoadedAmmo_MuzzleVelocity = AmmoProps->MuzzleVelocity;
	Firearm->LoadedAmmo_AddHeat = AmmoProps->AddHeat;
	Firearm->LoadedAmmo_WearoutFactor = AmmoProps->WearoutFactor;
	Firearm->LoadedAmmo_WearoutChance = AmmoProps->WearoutChance;
	Firearm->LoadedAmmo_JamChance = AmmoProps->JamChance;
	Firearm->LoadedAmmo_RicochetChance = AmmoProps->RicochetChance;
	Firearm->LoadedAmmo_RicochetMinAngleDeg = AmmoProps->RicochetMinAngleDeg;
	Firearm->LoadedAmmo_RicochetMaxAngleDeg = AmmoProps->RicochetMaxAngleDeg;
	Firearm->LoadedAmmo_RicochetEnergyLoss = AmmoProps->RicochetEnergyLoss;
	Firearm->LoadedAmmo_DamageHuman = AmmoProps->DamageHuman;
	Firearm->LoadedAmmo_WeightKg = AmmoProps->WeightKg;
	Firearm->LoadedAmmo_BulletDiameterMm = AmmoProps->BulletDiameterMm;
	Firearm->LoadedAmmo_BulletLengthMm = AmmoProps->BulletLengthMm;
	Firearm->LoadedAmmo_MagnusCoef = AmmoProps->MagnusCoef;
	Firearm->LoadedAmmo_BallisticModel = AmmoProps->BallisticModel;
	Firearm->LoadedAmmo_BallisticCoefficient = AmmoProps->BallisticCoefficient;
	Firearm->LoadedAmmo_PenetrationMmRHA = AmmoProps->PenetrationMmRHA;
	Firearm->LoadedAmmo_PenetrationEnergyLossPerCm = AmmoProps->PenetrationEnergyLossPerCm;
	Firearm->CurrentChamberCapacity = FMath::Clamp(Rounds, 0, TotalCap);
}

bool UBTZBotLoadoutBuilder::PlaceInEquipStorage(UEquippableItemData* Equip, UInventoryItemData* Item, UInventoryComponent* Inv)
{
	if (!Equip || !Item || !Inv || !Equip->bHasAdditionalStorage)
	{
		return false;
	}
	Inv->RemoveFromAnyStorage(Item);
	if (!Inv->AddToEquipmentStorage(Equip, Item))
	{
		return false;
	}
	auto GetGridSizes = [](const UEquippableItemData* E) -> TArray<FIntPoint>
	{
		if (E->AdditionalGrids.Num() > 0)
		{
			return E->AdditionalGrids;
		}
		return {FIntPoint(FMath::Max(1, E->AdditionalGridSize.X), FMath::Max(1, E->AdditionalGridSize.Y))};
	};
	auto GetGridIdx = [](const UEquippableItemData* E, const UInventoryItemData* It) -> int32
	{
		if (const int32* G = E->PersistentGridByItem.Find(It))
		{
			return *G;
		}
		if (const int32* G2 = E->StoredGridByItem.Find(It))
		{
			return *G2;
		}
		return 0;
	};
	auto IsFree = [&](int32 GridIdx, int32 X, int32 Y, int32 SX, int32 SY) -> bool
	{
		const TArray<FIntPoint> Grids = GetGridSizes(Equip);
		if (!Grids.IsValidIndex(GridIdx))
		{
			return false;
		}
		const FIntPoint GS(FMath::Max(1, Grids[GridIdx].X), FMath::Max(1, Grids[GridIdx].Y));
		if (X + SX > GS.X || Y + SY > GS.Y)
		{
			return false;
		}
		for (const TPair<TObjectPtr<UInventoryItemData>, FIntPoint>& Pair : Equip->StoredCellByItem)
		{
			UInventoryItemData* Other = Pair.Key;
			if (!Other || Other == Item)
			{
				continue;
			}
			if (GetGridIdx(Equip, Other) != GridIdx)
			{
				continue;
			}
			const bool bRot = Equip->PersistentRotByItem.Contains(Other) ? Equip->PersistentRotByItem[Other]
				: (Equip->StoredRotByItem.Contains(Other) ? Equip->StoredRotByItem[Other] : false);
			const int32 OSX = bRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
			const int32 OSY = bRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);
			const FIntPoint OC = Pair.Value;
			if (!(X + SX <= OC.X || OC.X + OSX <= X) && !(Y + SY <= OC.Y || OC.Y + OSY <= Y))
			{
				return false;
			}
		}
		return true;
	};

	const TArray<FIntPoint> Grids = GetGridSizes(Equip);
	for (int32 g = 0; g < Grids.Num(); ++g)
	{
		const int32 GX = FMath::Max(1, Grids[g].X);
		const int32 GY = FMath::Max(1, Grids[g].Y);
		for (int32 y = 0; y < GY; ++y)
		{
			for (int32 x = 0; x < GX; ++x)
			{
				int32 SX = FMath::Max(1, Item->SizeInCellsX);
				int32 SY = FMath::Max(1, Item->SizeInCellsY);
				bool bRot = false;
				auto TryPlace = [&](int32 InSX, int32 InSY, bool bInRot) -> bool
				{
					if (!IsFree(g, x, y, InSX, InSY))
					{
						return false;
					}
					Equip->StoredGridByItem.Add(Item, g);
					Equip->PersistentGridByItem.Add(Item, g);
					Equip->StoredCellByItem.Add(Item, FIntPoint(x, y));
					Equip->PersistentCellByItem.Add(Item, FIntPoint(x, y));
					Equip->StoredRotByItem.Add(Item, bInRot);
					Equip->PersistentRotByItem.Add(Item, bInRot);
					return true;
				};
				if (TryPlace(SX, SY, false))
				{
					return true;
				}
				if (Item->bRotatable && TryPlace(FMath::Max(1, Item->SizeInCellsY), FMath::Max(1, Item->SizeInCellsX), true))
				{
					return true;
				}
			}
		}
	}
	return false;
}

bool UBTZBotLoadoutBuilder::PlaceInPocketAuto(UInventoryComponent* Inv, const int32 PocketIndex, UInventoryItemData* Item)
{
	if (!Inv || !Item)
	{
		return false;
	}
	for (int32 y = 0; y < 8; ++y)
	{
		for (int32 x = 0; x < 8; ++x)
		{
			if (Inv->MoveItemToPocketAt(PocketIndex, x, y, false, Item))
			{
				return true;
			}
			if (Item->bRotatable && Inv->MoveItemToPocketAt(PocketIndex, x, y, true, Item))
			{
				return true;
			}
		}
	}
	return false;
}

const FBTZLoadoutLootPoolEntry* UBTZBotLoadoutBuilder::PickWeighted(const TArray<FBTZLoadoutLootPoolEntry>& Pool, FRandomStream& Rng)
{
	float Total = 0.f;
	for (const FBTZLoadoutLootPoolEntry& E : Pool)
	{
		if (FBTZBotLoadoutItemFactory::HasItemSource(E.PickupBlueprint, E.ItemClass) && E.Weight > 0.f)
		{
			Total += E.Weight;
		}
	}
	if (Total <= 0.f)
	{
		return nullptr;
	}
	float Pick = Rng.FRandRange(0.f, Total);
	for (const FBTZLoadoutLootPoolEntry& E : Pool)
	{
		if (!FBTZBotLoadoutItemFactory::HasItemSource(E.PickupBlueprint, E.ItemClass) || E.Weight <= 0.f)
		{
			continue;
		}
		Pick -= E.Weight;
		if (Pick <= 0.f)
		{
			return &E;
		}
	}
	return Pool.Num() > 0 ? &Pool.Last() : nullptr;
}

bool UBTZBotLoadoutBuilder::RollGridLoot(UInventoryComponent* Inv, const FBTZLoadoutGridLootRoll& Roll, FRandomStream& Rng)
{
	if (!Inv || Roll.Pool.Num() == 0)
	{
		return false;
	}
	AActor* Owner = Inv->GetOwner();
	if (!Owner)
	{
		return false;
	}

	const int32 NumRolls = Roll.RollCount.Sample(Rng);
	bool bAny = false;
	for (int32 i = 0; i < NumRolls; ++i)
	{
		const FBTZLoadoutLootPoolEntry* Picked = PickWeighted(Roll.Pool, Rng);
		if (!Picked)
		{
			continue;
		}
		if (!FBTZBotLoadoutItemFactory::HasItemSource(Picked->PickupBlueprint, Picked->ItemClass))
		{
			continue;
		}
		UInventoryItemData* Item = CreateLoadoutItem(
			Owner, Picked->PickupBlueprint, Picked->ItemClass, Picked->State, Rng, Inv);
		if (!Item)
		{
			continue;
		}

		bool bPlaced = false;
		switch (Roll.Target)
		{
		case EBTZLoadoutGridTarget::Pocket1:
			bPlaced = PlaceInPocketAuto(Inv, 1, Item);
			break;
		case EBTZLoadoutGridTarget::Pocket2:
			bPlaced = PlaceInPocketAuto(Inv, 2, Item);
			break;
		case EBTZLoadoutGridTarget::Pocket3:
			bPlaced = PlaceInPocketAuto(Inv, 3, Item);
			break;
		case EBTZLoadoutGridTarget::Pocket4:
			bPlaced = PlaceInPocketAuto(Inv, 4, Item);
			break;
		case EBTZLoadoutGridTarget::VestStorage:
			bPlaced = PlaceInEquipStorage(GetEquipped(Inv, EEquipmentSlotType::Vest), Item, Inv);
			break;
		case EBTZLoadoutGridTarget::BackpackStorage:
			bPlaced = PlaceInEquipStorage(GetEquipped(Inv, EEquipmentSlotType::Backpack), Item, Inv);
			break;
		case EBTZLoadoutGridTarget::BeltStorage:
			bPlaced = PlaceInEquipStorage(GetEquipped(Inv, EEquipmentSlotType::Belt), Item, Inv);
			break;
		default:
			break;
		}
		if (!bPlaced)
		{
			bPlaced = Inv->AuthorityPlaceItem_ReloadPriority(Item);
		}
		bAny |= bPlaced;
	}
	return bAny;
}
