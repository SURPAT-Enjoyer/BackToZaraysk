#include "BackToZaraysk/AI/Economy/BTZBotTradePlanner.h"

#include "BackToZaraysk/AI/Continuum/BTZContinuumAgentRecord.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumSettings.h"
#include "BackToZaraysk/GameData/Items/FirearmCaliber.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/EquipmentSlotType.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "BackToZaraysk/Inventory/InventoryStackSplit.h"
#include "BackToZaraysk/Trade/BTZCurrencyLibrary.h"
#include "BackToZaraysk/Trade/BTZShopDefinition.h"
#include "BackToZaraysk/Trade/BTZShopSubsystem.h"

namespace BTZBotTradePlannerInternal
{
	static const FName CategoryAmmo(TEXT("Ammo"));
	static const FName CategoryFood(TEXT("Food"));
	static const FName CategoryMedical(TEXT("Medical"));

	static void AddUniqueItem(TArray<UInventoryItemData*>& Items, UInventoryItemData* Item)
	{
		if (Item && !Items.Contains(Item))
		{
			Items.Add(Item);
		}
	}

	static void CollectNestedStorageItems(UInventoryItemData* Item, TArray<UInventoryItemData*>& OutItems)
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

	static void CollectSellCandidates(UInventoryComponent* Inv, TArray<UInventoryItemData*>& OutItems)
	{
		if (!Inv)
		{
			return;
		}

		auto CollectArray = [&](const TArray<TObjectPtr<UInventoryItemData>>& Arr)
		{
			for (UInventoryItemData* Item : Arr)
			{
				AddUniqueItem(OutItems, Item);
			}
		};

		CollectArray(Inv->Pocket1Items);
		CollectArray(Inv->Pocket2Items);
		CollectArray(Inv->Pocket3Items);
		CollectArray(Inv->Pocket4Items);
		CollectArray(Inv->BeltStorageItems);
		CollectArray(Inv->BackpackItems);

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
				for (UInventoryItemData* Item : *StorageItems)
				{
					AddUniqueItem(OutItems, Item);
				}
			}
		}
	}

	static void CollectNeededCalibers(UInventoryComponent* Inv, TSet<EFirearmCaliber>& OutCalibers)
	{
		if (!Inv)
		{
			return;
		}

		for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : Inv->EquipmentSlots)
		{
			const UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(Pair.Value);
			if (Firearm && Firearm->Caliber != EFirearmCaliber::None)
			{
				OutCalibers.Add(Firearm->Caliber);
			}
		}
	}

	static int32 CountAmmoUnitsForCaliber(UInventoryComponent* Inv, const EFirearmCaliber Caliber)
	{
		if (!Inv || Caliber == EFirearmCaliber::None)
		{
			return 0;
		}

		TArray<UInventoryItemData*> Items;
		CollectSellCandidates(Inv, Items);
		int32 Total = 0;
		for (UInventoryItemData* Item : Items)
		{
			const UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(Item);
			if (!Ammo || Ammo->Caliber != Caliber)
			{
				continue;
			}
			int32 StackCount = 0;
			int32 MaxStack = 1;
			BTZInventoryStackSplit::GetStackCounts(Ammo, StackCount, MaxStack);
			Total += FMath::Max(0, StackCount);
		}
		return Total;
	}

	static int32 CountCategoryStacks(
		UInventoryComponent* Inv,
		const FName Category,
		UBTZShopDefinition* ShopDefinition)
	{
		if (!Inv || !ShopDefinition || Category.IsNone())
		{
			return 0;
		}

		TArray<UInventoryItemData*> Items;
		CollectSellCandidates(Inv, Items);
		int32 Total = 0;
		for (UInventoryItemData* Item : Items)
		{
			for (const FBTZShopSaleEntry& SaleEntry : ShopDefinition->SaleStock)
			{
				if (SaleEntry.Category != Category)
				{
					continue;
				}
				if (Item->AuthoritativePickupActorClass == SaleEntry.PickupBlueprintClass)
				{
					++Total;
					break;
				}
			}
		}
		return Total;
	}

	static UAmmoBaseItemData* CreateAmmoTemplate(const TSubclassOf<APickupBase> PickupClass)
	{
		if (!PickupClass)
		{
			return nullptr;
		}
		APickupBase* PickupCDO = PickupClass->GetDefaultObject<APickupBase>();
		if (!PickupCDO || !PickupCDO->ItemClass)
		{
			return nullptr;
		}
		return Cast<UAmmoBaseItemData>(
			NewObject<UInventoryItemData>(GetTransientPackage(), PickupCDO->ItemClass));
	}
}

bool UBTZBotTradePlanner::EvaluateNeedsTradeVisit(
	UInventoryComponent* Inventory,
	UBTZShopDefinition* ShopDefinition,
	const UBTZContinuumSettings& Settings)
{
	if (!Inventory || !ShopDefinition || !Settings.bEnableBotTrade)
	{
		return false;
	}

	TSet<EFirearmCaliber> NeededCalibers;
	BTZBotTradePlannerInternal::CollectNeededCalibers(Inventory, NeededCalibers);
	for (const EFirearmCaliber Caliber : NeededCalibers)
	{
		if (BTZBotTradePlannerInternal::CountAmmoUnitsForCaliber(Inventory, Caliber)
			< Settings.BotTradeMinAmmoUnitsPerCaliber)
		{
			return true;
		}
	}

	if (BTZBotTradePlannerInternal::CountCategoryStacks(
		Inventory,
		BTZBotTradePlannerInternal::CategoryFood,
		ShopDefinition) < Settings.BotTradeMinFoodStacks)
	{
		return true;
	}

	if (BTZBotTradePlannerInternal::CountCategoryStacks(
		Inventory,
		BTZBotTradePlannerInternal::CategoryMedical,
		ShopDefinition) < Settings.BotTradeMinMedicalStacks)
	{
		return true;
	}

	TArray<UInventoryItemData*> Candidates;
	BTZBotTradePlannerInternal::CollectSellCandidates(Inventory, Candidates);
	int32 SellableJunk = 0;
	for (UInventoryItemData* Item : Candidates)
	{
		if (!Item || (ShopDefinition->CurrencyItemClass && Item->IsA(ShopDefinition->CurrencyItemClass)))
		{
			continue;
		}
		if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
		{
			if (Eq->bIsEquipped)
			{
				continue;
			}
		}

		const FBTZShopPurchaseEntry* PurchaseEntry = ShopDefinition->FindPurchaseEntryForPickup(
			Item->AuthoritativePickupActorClass);
		if (!PurchaseEntry)
		{
			continue;
		}

		if (const UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(Item))
		{
			if (NeededCalibers.Contains(Ammo->Caliber))
			{
				continue;
			}
		}

		++SellableJunk;
	}

	return SellableJunk >= Settings.BotTradeMinSellableItems;
}

bool UBTZBotTradePlanner::BuildTradePlan(
	UBTZShopSubsystem* Shop,
	UInventoryComponent* Inventory,
	AActor* Vendor,
	UBTZShopDefinition* ShopDefinition,
	const UBTZContinuumSettings& Settings,
	FBTZBotTradePlan& OutPlan)
{
	OutPlan.ItemsToSell.Reset();
	OutPlan.BuyRequests.Reset();

	if (!Shop || !Inventory || !Vendor || !ShopDefinition || !Settings.bEnableBotTrade)
	{
		return false;
	}

	if (!Shop->AuthorityPrepareVendor(Vendor, ShopDefinition))
	{
		return false;
	}

	TSet<EFirearmCaliber> NeededCalibers;
	BTZBotTradePlannerInternal::CollectNeededCalibers(Inventory, NeededCalibers);

	TArray<UInventoryItemData*> Candidates;
	BTZBotTradePlannerInternal::CollectSellCandidates(Inventory, Candidates);
	for (UInventoryItemData* Item : Candidates)
	{
		if (!Item || (ShopDefinition->CurrencyItemClass && Item->IsA(ShopDefinition->CurrencyItemClass)))
		{
			continue;
		}
		if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
		{
			if (Eq->bIsEquipped)
			{
				continue;
			}
		}

		const FBTZShopPurchaseEntry* PurchaseEntry = ShopDefinition->FindPurchaseEntryForPickup(
			Item->AuthoritativePickupActorClass);
		if (!PurchaseEntry)
		{
			continue;
		}

		if (const UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(Item))
		{
			if (NeededCalibers.Contains(Ammo->Caliber))
			{
				continue;
			}
		}

		OutPlan.ItemsToSell.Add(Item);
	}

	for (const EFirearmCaliber Caliber : NeededCalibers)
	{
		const int32 Have = BTZBotTradePlannerInternal::CountAmmoUnitsForCaliber(Inventory, Caliber);
		const int32 Need = FMath::Max(0, Settings.BotTradeTargetAmmoUnitsPerCaliber - Have);
		if (Need <= 0)
		{
			continue;
		}

		for (const FBTZShopSaleEntry& SaleEntry : ShopDefinition->SaleStock)
		{
			if (SaleEntry.RowId.IsNone() || !SaleEntry.PickupBlueprintClass)
			{
				continue;
			}
			const UAmmoBaseItemData* AmmoTemplate = BTZBotTradePlannerInternal::CreateAmmoTemplate(
				SaleEntry.PickupBlueprintClass);
			if (!AmmoTemplate || AmmoTemplate->Caliber != Caliber)
			{
				continue;
			}

			const int32 Stock = Shop->AuthorityGetRemainingSaleStock(
				Vendor,
				ShopDefinition,
				SaleEntry.RowId);
			if (Stock <= 0)
			{
				continue;
			}

			FBTZBotTradeBuyRequest Req;
			Req.RowId = SaleEntry.RowId;
			Req.Count = FMath::Clamp(Need, 1, Stock);
			OutPlan.BuyRequests.Add(Req);
			break;
		}
	}

	auto TryAddCategoryBuy = [&](const FName Category, const int32 MinStacks, const int32 TargetStacks)
	{
		const int32 Have = BTZBotTradePlannerInternal::CountCategoryStacks(Inventory, Category, ShopDefinition);
		if (Have >= MinStacks)
		{
			return;
		}
		const int32 Need = FMath::Max(1, TargetStacks - Have);
		for (const FBTZShopSaleEntry& SaleEntry : ShopDefinition->SaleStock)
		{
			if (SaleEntry.Category != Category || SaleEntry.RowId.IsNone())
			{
				continue;
			}
			const int32 Stock = Shop->AuthorityGetRemainingSaleStock(
				Vendor,
				ShopDefinition,
				SaleEntry.RowId);
			if (Stock <= 0)
			{
				continue;
			}
			FBTZBotTradeBuyRequest Req;
			Req.RowId = SaleEntry.RowId;
			Req.Count = FMath::Clamp(Need, 1, Stock);
			OutPlan.BuyRequests.Add(Req);
			break;
		}
	};

	TryAddCategoryBuy(
		BTZBotTradePlannerInternal::CategoryFood,
		Settings.BotTradeMinFoodStacks,
		Settings.BotTradeTargetFoodStacks);
	TryAddCategoryBuy(
		BTZBotTradePlannerInternal::CategoryMedical,
		Settings.BotTradeMinMedicalStacks,
		Settings.BotTradeTargetMedicalStacks);

	return OutPlan.ItemsToSell.Num() > 0 || OutPlan.BuyRequests.Num() > 0;
}

namespace BTZBotTradePlannerOffline
{
	static int32 GetAbstractAmmoCount(const FBTZContinuumAgentRecord& Record, const EFirearmCaliber Caliber)
	{
		for (const FBTZContinuumAmmoStockEntry& Entry : Record.AbstractAmmoStacks)
		{
			if (static_cast<EFirearmCaliber>(Entry.Caliber) == Caliber)
			{
				return Entry.Count;
			}
		}
		return 0;
	}

	static TSet<EFirearmCaliber> GetEquippedCalibers(const FBTZContinuumAgentRecord& Record)
	{
		TSet<EFirearmCaliber> Calibers;
		for (const uint8 Raw : Record.AbstractEquippedCalibers)
		{
			const EFirearmCaliber Caliber = static_cast<EFirearmCaliber>(Raw);
			if (Caliber != EFirearmCaliber::None)
			{
				Calibers.Add(Caliber);
			}
		}
		return Calibers;
	}
}

bool UBTZBotTradePlanner::EvaluateOfflineNeedsTradeVisit(
	const FBTZContinuumAgentRecord& Record,
	UBTZShopDefinition* ShopDefinition,
	const UBTZContinuumSettings& Settings)
{
	if (Record.bStoryCritical || !ShopDefinition || !Settings.bEnableBotTrade)
	{
		return false;
	}

	const TSet<EFirearmCaliber> NeededCalibers = BTZBotTradePlannerOffline::GetEquippedCalibers(Record);
	for (const EFirearmCaliber Caliber : NeededCalibers)
	{
		if (BTZBotTradePlannerOffline::GetAbstractAmmoCount(Record, Caliber)
			< Settings.BotTradeMinAmmoUnitsPerCaliber)
		{
			return true;
		}
	}

	if (Record.AbstractFoodStacks < Settings.BotTradeMinFoodStacks)
	{
		return true;
	}
	if (Record.AbstractMedicalStacks < Settings.BotTradeMinMedicalStacks)
	{
		return true;
	}
	if (Record.AbstractSellableJunkStacks >= Settings.BotTradeMinSellableItems)
	{
		return true;
	}

	return false;
}

bool UBTZBotTradePlanner::BuildOfflineTradePlan(
	UBTZShopSubsystem* Shop,
	const FBTZContinuumAgentRecord& Record,
	AActor* Vendor,
	UBTZShopDefinition* ShopDefinition,
	const UBTZContinuumSettings& Settings,
	FBTZBotTradePlan& OutPlan,
	int32& OutJunkStacksToSell)
{
	OutPlan.ItemsToSell.Reset();
	OutPlan.BuyRequests.Reset();
	OutJunkStacksToSell = 0;

	if (!Shop || !Vendor || !ShopDefinition || !Settings.bEnableBotTrade)
	{
		return false;
	}

	if (!Shop->AuthorityPrepareVendor(Vendor, ShopDefinition))
	{
		return false;
	}

	const TSet<EFirearmCaliber> NeededCalibers = BTZBotTradePlannerOffline::GetEquippedCalibers(Record);
	if (Record.AbstractSellableJunkStacks > 0)
	{
		OutJunkStacksToSell = Record.AbstractSellableJunkStacks;
	}

	for (const EFirearmCaliber Caliber : NeededCalibers)
	{
		const int32 Have = BTZBotTradePlannerOffline::GetAbstractAmmoCount(Record, Caliber);
		const int32 Need = FMath::Max(0, Settings.BotTradeTargetAmmoUnitsPerCaliber - Have);
		if (Need <= 0)
		{
			continue;
		}

		for (const FBTZShopSaleEntry& SaleEntry : ShopDefinition->SaleStock)
		{
			if (SaleEntry.RowId.IsNone() || !SaleEntry.PickupBlueprintClass)
			{
				continue;
			}
			const UAmmoBaseItemData* AmmoTemplate = BTZBotTradePlannerInternal::CreateAmmoTemplate(
				SaleEntry.PickupBlueprintClass);
			if (!AmmoTemplate || AmmoTemplate->Caliber != Caliber)
			{
				continue;
			}

			const int32 Stock = Shop->AuthorityGetRemainingSaleStock(
				Vendor,
				ShopDefinition,
				SaleEntry.RowId);
			if (Stock <= 0)
			{
				continue;
			}

			FBTZBotTradeBuyRequest Req;
			Req.RowId = SaleEntry.RowId;
			Req.Count = FMath::Clamp(Need, 1, Stock);
			OutPlan.BuyRequests.Add(Req);
			break;
		}
	}

	auto TryAddCategoryBuy = [&](const FName Category, const int32 MinStacks, const int32 TargetStacks, const int32 HaveStacks)
	{
		if (HaveStacks >= MinStacks)
		{
			return;
		}
		const int32 Need = FMath::Max(1, TargetStacks - HaveStacks);
		for (const FBTZShopSaleEntry& SaleEntry : ShopDefinition->SaleStock)
		{
			if (SaleEntry.Category != Category || SaleEntry.RowId.IsNone())
			{
				continue;
			}
			const int32 Stock = Shop->AuthorityGetRemainingSaleStock(
				Vendor,
				ShopDefinition,
				SaleEntry.RowId);
			if (Stock <= 0)
			{
				continue;
			}
			FBTZBotTradeBuyRequest Req;
			Req.RowId = SaleEntry.RowId;
			Req.Count = FMath::Clamp(Need, 1, Stock);
			OutPlan.BuyRequests.Add(Req);
			break;
		}
	};

	TryAddCategoryBuy(
		BTZBotTradePlannerInternal::CategoryFood,
		Settings.BotTradeMinFoodStacks,
		Settings.BotTradeTargetFoodStacks,
		Record.AbstractFoodStacks);
	TryAddCategoryBuy(
		BTZBotTradePlannerInternal::CategoryMedical,
		Settings.BotTradeMinMedicalStacks,
		Settings.BotTradeTargetMedicalStacks,
		Record.AbstractMedicalStacks);

	return OutJunkStacksToSell > 0 || OutPlan.BuyRequests.Num() > 0;
}
