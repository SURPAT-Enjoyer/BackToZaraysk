#include "BTZContinuumOfflineTrade.h"

#include "BTZContinuumAnchor.h"
#include "BTZContinuumAnchorMotivation.h"
#include "BTZContinuumSettings.h"
#include "BTZContinuumSubsystem.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/AI/Economy/BTZBotTradePlanner.h"
#include "BackToZaraysk/AI/Economy/BTZBotQuestSubsystem.h"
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
#include "BackToZaraysk/Trade/BTZShopTypes.h"

namespace BTZContinuumOfflineTradeInternal
{
	static const FName CategoryFood(TEXT("Food"));
	static const FName CategoryMedical(TEXT("Medical"));

	static void SetAbstractAmmo(FBTZContinuumAgentRecord& Record, const EFirearmCaliber Caliber, const int32 Count)
	{
		for (FBTZContinuumAmmoStockEntry& Entry : Record.AbstractAmmoStacks)
		{
			if (static_cast<EFirearmCaliber>(Entry.Caliber) == Caliber)
			{
				Entry.Count = Count;
				return;
			}
		}
		if (Count > 0)
		{
			FBTZContinuumAmmoStockEntry Entry;
			Entry.Caliber = static_cast<uint8>(Caliber);
			Entry.Count = Count;
			Record.AbstractAmmoStacks.Add(Entry);
		}
	}

	static int32 CountAmmoUnits(UInventoryComponent* Inv, const EFirearmCaliber Caliber)
	{
		if (!Inv || Caliber == EFirearmCaliber::None)
		{
			return 0;
		}

		int32 Total = 0;
		auto Scan = [&](const TArray<TObjectPtr<UInventoryItemData>>& Arr)
		{
			for (UInventoryItemData* Item : Arr)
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
		};

		Scan(Inv->Pocket1Items);
		Scan(Inv->Pocket2Items);
		Scan(Inv->Pocket3Items);
		Scan(Inv->Pocket4Items);
		Scan(Inv->BeltStorageItems);
		Scan(Inv->BackpackItems);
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

		int32 Total = 0;
		auto Scan = [&](const TArray<TObjectPtr<UInventoryItemData>>& Arr)
		{
			for (UInventoryItemData* Item : Arr)
			{
				for (const FBTZShopSaleEntry& SaleEntry : ShopDefinition->SaleStock)
				{
					if (SaleEntry.Category == Category
						&& Item->AuthoritativePickupActorClass == SaleEntry.PickupBlueprintClass)
					{
						++Total;
						break;
					}
				}
			}
		};

		Scan(Inv->Pocket1Items);
		Scan(Inv->Pocket2Items);
		Scan(Inv->Pocket3Items);
		Scan(Inv->Pocket4Items);
		Scan(Inv->BeltStorageItems);
		Scan(Inv->BackpackItems);
		return Total;
	}

	static int32 CountSellableJunk(UInventoryComponent* Inv, UBTZShopDefinition* ShopDefinition)
	{
		if (!Inv || !ShopDefinition)
		{
			return 0;
		}

		TSet<EFirearmCaliber> NeededCalibers;
		for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : Inv->EquipmentSlots)
		{
			if (const UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(Pair.Value))
			{
				if (Firearm->Caliber != EFirearmCaliber::None)
				{
					NeededCalibers.Add(Firearm->Caliber);
				}
			}
		}

		int32 Junk = 0;
		auto Scan = [&](const TArray<TObjectPtr<UInventoryItemData>>& Arr)
		{
			for (UInventoryItemData* Item : Arr)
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
				if (!ShopDefinition->FindPurchaseEntryForPickup(Item->AuthoritativePickupActorClass))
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
				++Junk;
			}
		};

		Scan(Inv->Pocket1Items);
		Scan(Inv->Pocket2Items);
		Scan(Inv->Pocket3Items);
		Scan(Inv->Pocket4Items);
		Scan(Inv->BeltStorageItems);
		Scan(Inv->BackpackItems);
		return Junk;
	}

	static void ApplyCategoryGrantToAbstract(
		FBTZContinuumAgentRecord& Record,
		UBTZShopDefinition* ShopDefinition,
		const FName RowId,
		const int32 Count)
	{
		const FBTZShopSaleEntry* SaleEntry = ShopDefinition ? ShopDefinition->FindSaleEntry(RowId) : nullptr;
		if (!SaleEntry)
		{
			return;
		}
		if (SaleEntry->Category == CategoryFood)
		{
			Record.AbstractFoodStacks += Count;
		}
		else if (SaleEntry->Category == CategoryMedical)
		{
			Record.AbstractMedicalStacks += Count;
		}
		else if (SaleEntry->PickupBlueprintClass)
		{
			APickupBase* PickupCDO = SaleEntry->PickupBlueprintClass->GetDefaultObject<APickupBase>();
			if (PickupCDO && PickupCDO->ItemClass)
			{
				if (const UAmmoBaseItemData* AmmoCDO = PickupCDO->ItemClass->GetDefaultObject<UAmmoBaseItemData>())
				{
					if (AmmoCDO->Caliber != EFirearmCaliber::None)
					{
						int32 Existing = 0;
						for (const FBTZContinuumAmmoStockEntry& Entry : Record.AbstractAmmoStacks)
						{
							if (static_cast<EFirearmCaliber>(Entry.Caliber) == AmmoCDO->Caliber)
							{
								Existing = Entry.Count;
								break;
							}
						}
						BTZContinuumOfflineTradeInternal::SetAbstractAmmo(
							Record,
							AmmoCDO->Caliber,
							Existing + Count);
					}
				}
			}
		}
	}
}

void UBTZContinuumOfflineTrade::AuthorityImportTradeSnapshotFromPawn(
	FBTZContinuumAgentRecord& Record,
	const ABTZBotCharacter* Bot)
{
	if (!Bot)
	{
		return;
	}

	UInventoryComponent* Inv = Bot->FindComponentByClass<UInventoryComponent>();
	if (!Inv)
	{
		return;
	}

	Record.AbstractEquippedCalibers.Reset();
	for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : Inv->EquipmentSlots)
	{
		if (const UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(Pair.Value))
		{
			if (Firearm->Caliber != EFirearmCaliber::None)
			{
				Record.AbstractEquippedCalibers.AddUnique(static_cast<uint8>(Firearm->Caliber));
			}
		}
	}

	UBTZShopDefinition* ShopDefinition = nullptr;
	if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(Bot->GetWorld()))
	{
		if (ABTZContinuumAnchor* Anchor = Continuum->FindAnchorById(Record.AnchorId))
		{
			AActor* Vendor = nullptr;
			Anchor->ResolveTradeVendor(Vendor, ShopDefinition);
		}
	}

	Record.AbstractCurrency = 0;
	if (ShopDefinition && ShopDefinition->CurrencyItemClass)
	{
		Record.AbstractCurrency = UBTZCurrencyLibrary::GetTotalCurrencyAmount(
			Inv,
			ShopDefinition->CurrencyItemClass);
	}

	Record.AbstractAmmoStacks.Reset();
	for (const uint8 RawCaliber : Record.AbstractEquippedCalibers)
	{
		const EFirearmCaliber Caliber = static_cast<EFirearmCaliber>(RawCaliber);
		const int32 Count = BTZContinuumOfflineTradeInternal::CountAmmoUnits(Inv, Caliber);
		if (Count > 0)
		{
			FBTZContinuumAmmoStockEntry Entry;
			Entry.Caliber = RawCaliber;
			Entry.Count = Count;
			Record.AbstractAmmoStacks.Add(Entry);
		}
	}

	if (ShopDefinition)
	{
		Record.AbstractFoodStacks = BTZContinuumOfflineTradeInternal::CountCategoryStacks(
			Inv,
			BTZContinuumOfflineTradeInternal::CategoryFood,
			ShopDefinition);
		Record.AbstractMedicalStacks = BTZContinuumOfflineTradeInternal::CountCategoryStacks(
			Inv,
			BTZContinuumOfflineTradeInternal::CategoryMedical,
			ShopDefinition);
		Record.AbstractSellableJunkStacks = BTZContinuumOfflineTradeInternal::CountSellableJunk(
			Inv,
			ShopDefinition);
	}
	else
	{
		Record.AbstractFoodStacks = 0;
		Record.AbstractMedicalStacks = 0;
		Record.AbstractSellableJunkStacks = 0;
	}

	AuthorityClearPendingTradeGrants(Record);
}

void UBTZContinuumOfflineTrade::AuthorityClearPendingTradeGrants(FBTZContinuumAgentRecord& Record)
{
	Record.PendingTradeCurrencyGrant = 0;
	Record.PendingTradeItemGrants.Reset();
}

void UBTZContinuumOfflineTrade::AuthorityApplyPendingTradeToPawn(
	FBTZContinuumAgentRecord& Record,
	ABTZBotCharacter* Bot)
{
	if (!Bot)
	{
		return;
	}

	UInventoryComponent* Inv = Bot->FindComponentByClass<UInventoryComponent>();
	UBTZShopSubsystem* Shop = UBTZShopSubsystem::Get(Bot->GetWorld());
	if (!Inv || !Shop)
	{
		return;
	}

	UBTZShopDefinition* ShopDefinition = nullptr;
	AActor* Vendor = nullptr;
	if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(Bot->GetWorld()))
	{
		if (ABTZContinuumAnchor* Anchor = Continuum->FindAnchorById(Record.AnchorId))
		{
			Anchor->ResolveTradeVendor(Vendor, ShopDefinition);
		}
	}

	if (Record.PendingTradeCurrencyGrant > 0 && ShopDefinition && ShopDefinition->CurrencyItemClass)
	{
		UBTZCurrencyLibrary::AuthorityAddCurrency(
			Inv,
			ShopDefinition->CurrencyItemClass,
			Record.PendingTradeCurrencyGrant);
	}

	if (ShopDefinition)
	{
		for (const FBTZBotTradeBuyRequest& Grant : Record.PendingTradeItemGrants)
		{
			if (Grant.RowId.IsNone() || Grant.Count <= 0)
			{
				continue;
			}
			const FBTZShopSaleEntry* SaleEntry = ShopDefinition->FindSaleEntry(Grant.RowId);
			if (!SaleEntry || !SaleEntry->PickupBlueprintClass)
			{
				continue;
			}
			Shop->AuthorityGrantShopItemFromPickup(Inv, SaleEntry->PickupBlueprintClass, Grant.Count);
		}
	}

	Inv->PushInventoryReplicationNow();
	AuthorityClearPendingTradeGrants(Record);
	AuthorityImportTradeSnapshotFromPawn(Record, Bot);
}

bool UBTZContinuumOfflineTrade::AuthorityTryOfflineTrade(
	FBTZContinuumAgentRecord& Record,
	const ABTZContinuumAnchor* Anchor,
	UWorld* World,
	const UBTZContinuumSettings& Settings)
{
	if (!Anchor || !World || Record.bStoryCritical || !Settings.bEnableBotTrade)
	{
		return false;
	}

	if (Record.Presence != EBTZContinuumPresence::Offline || Record.HealthRatio <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	AActor* Vendor = nullptr;
	UBTZShopDefinition* ShopDefinition = nullptr;
	if (!Anchor->ResolveTradeVendor(Vendor, ShopDefinition) || !Vendor || !ShopDefinition)
	{
		return false;
	}

	const double Now = World->GetTimeSeconds();
	if (Record.LastTradeTimeSeconds > 0.0
		&& (Now - Record.LastTradeTimeSeconds) < Settings.BotTradeCooldownSec)
	{
		return false;
	}

	const EBTZContinuumAnchorJobHint JobHint =
		UBTZContinuumAnchorMotivation::GetEffectiveJobHint(*Anchor, World, Settings);
	const bool bScheduledTrade = JobHint == EBTZContinuumAnchorJobHint::Trade;
	if (!bScheduledTrade && !UBTZBotTradePlanner::EvaluateOfflineNeedsTradeVisit(Record, ShopDefinition, Settings))
	{
		return false;
	}

	const FVector TradeLoc = Vendor->GetActorLocation();
	if (FVector::Dist2D(Record.WorldLocation, TradeLoc) > Settings.BotTradeArrivalRadiusCm)
	{
		return false;
	}

	UBTZShopSubsystem* Shop = UBTZShopSubsystem::Get(World);
	if (!Shop)
	{
		return false;
	}

	FBTZBotTradePlan Plan;
	int32 JunkToSell = 0;
	if (!UBTZBotTradePlanner::BuildOfflineTradePlan(
		Shop,
		Record,
		Vendor,
		ShopDefinition,
		Settings,
		Plan,
		JunkToSell))
	{
		return false;
	}

	const FString LifetimeKey = UBTZShopSubsystem::MakeBotTraderLifetimeKey(Record.AgentId.Value);
	FBTZShopTraderContext TraderContext;
	TraderContext.Trader = Vendor;
	TraderContext.Vendor = Vendor;
	TraderContext.ShopDefinition = ShopDefinition;
	TraderContext.LifetimeActorKey = LifetimeKey;
	TraderContext.bRequireDistanceCheck = false;

	bool bDidAnything = false;

	if (JunkToSell > 0)
	{
		const int32 Revenue = JunkToSell * Settings.BotTradeOfflineJunkSellPerStack;
		if (Revenue > 0)
		{
			Record.AbstractCurrency += Revenue;
			Record.PendingTradeCurrencyGrant += Revenue;
			Record.AbstractSellableJunkStacks = FMath::Max(0, Record.AbstractSellableJunkStacks - JunkToSell);
			bDidAnything = true;
		}
	}

	for (const FBTZBotTradeBuyRequest& BuyReq : Plan.BuyRequests)
	{
		if (BuyReq.RowId.IsNone() || BuyReq.Count <= 0)
		{
			continue;
		}

		const int32 UnitPrice = Shop->AuthorityComputeSaleUnitPrice(TraderContext, BuyReq.RowId);
		const int32 TotalPrice = UnitPrice * BuyReq.Count;
		if (TotalPrice > 0 && Record.AbstractCurrency < TotalPrice)
		{
			continue;
		}

		if (!Shop->AuthorityTraderDeductSaleStock(
			Vendor,
			ShopDefinition,
			BuyReq.RowId,
			BuyReq.Count,
			LifetimeKey))
		{
			continue;
		}

		if (TotalPrice > 0)
		{
			Record.AbstractCurrency -= TotalPrice;
		}

		Record.PendingTradeItemGrants.Add(BuyReq);
		BTZContinuumOfflineTradeInternal::ApplyCategoryGrantToAbstract(Record, ShopDefinition, BuyReq.RowId, BuyReq.Count);
		bDidAnything = true;
	}

	if (bDidAnything)
	{
		Record.LastTradeTimeSeconds = Now;
		UBTZBotQuestSubsystem::AuthorityNotifyBotVisitedVendor(Record, Vendor, World);
		UBTZBotQuestSubsystem::AuthorityTryOfferQuestAtVendor(Record, Vendor, World);
	}

	return bDidAnything;
}
