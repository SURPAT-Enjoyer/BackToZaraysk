#include "BackToZaraysk/Trade/BTZShopSubsystem.h"

#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Characters/Controllers/BTZPlayerController.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "BackToZaraysk/Narrative/BTZNarrativeConditions.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSubsystem.h"
#include "BackToZaraysk/Narrative/Components/BTZNarrativeParticipantComponent.h"
#include "BackToZaraysk/Trade/BTZCurrencyLibrary.h"
#include "BackToZaraysk/Narrative/BTZNarrativeEffects.h"
#include "BackToZaraysk/Trade/BTZShopDefinition.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/InventoryStackSplit.h"
#include "GameFramework/PlayerState.h"
#include "TimerManager.h"

namespace BTZShopItemFactory
{
	static UInventoryItemData* CreateItemFromPickupClass(
		UObject* Outer,
		const TSubclassOf<APickupBase> PickupBlueprintClass)
	{
		if (!Outer || !PickupBlueprintClass)
		{
			return nullptr;
		}

		APickupBase* PickupCDO = PickupBlueprintClass->GetDefaultObject<APickupBase>();
		if (!PickupCDO || !PickupCDO->ItemClass)
		{
			return nullptr;
		}

		UInventoryItemData* Item = NewObject<UInventoryItemData>(Outer, PickupCDO->ItemClass);
		if (!Item)
		{
			return nullptr;
		}

		PickupCDO->SyncActorDefaultsToItemInstance(Item);
		Item->AuthoritativePickupActorClass = PickupBlueprintClass;

		if (UMoneyItemData* Money = Cast<UMoneyItemData>(Item))
		{
			Money->CurrentStack = FMath::Max(1, Money->CurrentStack);
		}

		return Item;
	}

	static FText ResolveDisplayName(const TSubclassOf<APickupBase> PickupBlueprintClass, const FName FallbackRowId)
	{
		if (UInventoryItemData* Temp = CreateItemFromPickupClass(GetTransientPackage(), PickupBlueprintClass))
		{
			return Temp->DisplayName;
		}
		return FText::FromName(FallbackRowId);
	}

	static bool IsStackableProduct(const UInventoryItemData* Template)
	{
		if (const UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(Template))
		{
			return Ammo->MaxStack > 1;
		}
		if (const UMoneyItemData* Money = Cast<UMoneyItemData>(Template))
		{
			return Money->MaxStack > 1;
		}
		return false;
	}

	static int32 GetUnitsPerStackPurchase(const UInventoryItemData* Template)
	{
		if (const UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(Template))
		{
			return FMath::Clamp(Ammo->CurrentStack, 1, FMath::Max(1, Ammo->MaxStack));
		}
		if (const UMoneyItemData* Money = Cast<UMoneyItemData>(Template))
		{
			return FMath::Clamp(Money->CurrentStack, 1, FMath::Max(1, Money->MaxStack));
		}
		return 1;
	}

	static int32 ComputeSellTotalForUnits(
		const UInventoryItemData* Item,
		const FBTZShopPurchaseEntry& Entry,
		const float SellReputationMultiplier,
		const int32 UnitCount)
	{
		if (!Item || UnitCount <= 0)
		{
			return 0;
		}

		const int32 BaseUnit = FMath::Max(0, Entry.BaseBuyPrice);
		const int32 SellUnit = FMath::Max(0, FMath::RoundToInt(
			static_cast<float>(BaseUnit) * Entry.BuyCoefficient * SellReputationMultiplier));

		if (IsStackableProduct(Item))
		{
			const int32 UnitsPerStack = FMath::Max(1, GetUnitsPerStackPurchase(
				CreateItemFromPickupClass(GetTransientPackage(), Entry.PickupBlueprintClass)));
			const float PerPiece = static_cast<float>(SellUnit) / static_cast<float>(UnitsPerStack);
			return FMath::Max(0, FMath::RoundToInt(PerPiece * static_cast<float>(UnitCount)));
		}

		return SellUnit;
	}

	static int32 ComputeSellTotalForItem(
		const UInventoryItemData* Item,
		const FBTZShopPurchaseEntry& Entry,
		const float SellReputationMultiplier)
	{
		if (!Item)
		{
			return 0;
		}

		if (IsStackableProduct(Item))
		{
			int32 StackCount = 0;
			int32 MaxStack = 1;
			BTZInventoryStackSplit::GetStackCounts(Item, StackCount, MaxStack);
			return ComputeSellTotalForUnits(Item, Entry, SellReputationMultiplier, FMath::Max(0, StackCount));
		}

		return ComputeSellTotalForUnits(Item, Entry, SellReputationMultiplier, 1);
	}

	static UMoneyItemData* FindMoneyStackWithRoom(
		UInventoryComponent* Inventory,
		const UMoneyItemData* Template,
		const TSubclassOf<APickupBase> PickupClass)
	{
		if (!Inventory || !Template)
		{
			return nullptr;
		}

		const int32 PreferredMaxStack = FMath::Max(1, Template->MaxStack);
		auto IsSameMoney = [&](const UMoneyItemData* Money) -> bool
		{
			if (!Money || Money->GetClass() != Template->GetClass())
			{
				return false;
			}
			if (PickupClass)
			{
				return Money->AuthoritativePickupActorClass == PickupClass;
			}
			return true;
		};
		auto Consider = [&](const TArray<TObjectPtr<UInventoryItemData>>& Arr) -> UMoneyItemData*
		{
			for (UInventoryItemData* Item : Arr)
			{
				UMoneyItemData* Money = Cast<UMoneyItemData>(Item);
				if (!IsSameMoney(Money))
				{
					continue;
				}
				const int32 MaxStack = FMath::Max(1, FMath::Max(Money->MaxStack, PreferredMaxStack));
				if (Inventory->GetOwner() && Inventory->GetOwner()->HasAuthority() && Money->MaxStack < PreferredMaxStack)
				{
					Money->MaxStack = PreferredMaxStack;
				}
				if (Money->CurrentStack < MaxStack)
				{
					return Money;
				}
			}
			return nullptr;
		};

		if (UMoneyItemData* Found = Consider(Inventory->BackpackItems)) return Found;
		if (UMoneyItemData* Found = Consider(Inventory->BeltStorageItems)) return Found;
		if (UMoneyItemData* Found = Consider(Inventory->Pocket1Items)) return Found;
		if (UMoneyItemData* Found = Consider(Inventory->Pocket2Items)) return Found;
		if (UMoneyItemData* Found = Consider(Inventory->Pocket3Items)) return Found;
		if (UMoneyItemData* Found = Consider(Inventory->Pocket4Items)) return Found;

		for (const TPair<TObjectPtr<UInventoryItemData>, int32>& Pair : Inventory->ItemPositions)
		{
			UMoneyItemData* Money = Cast<UMoneyItemData>(Pair.Key.Get());
			if (!IsSameMoney(Money))
			{
				continue;
			}
			const int32 MaxStack = FMath::Max(1, FMath::Max(Money->MaxStack, PreferredMaxStack));
			if (Money->CurrentStack < MaxStack)
			{
				return Money;
			}
		}

		return nullptr;
	}

	static bool GrantStackableAmmo(
		UInventoryComponent* Inventory,
		const FBTZShopSaleEntry& Entry,
		const UAmmoBaseItemData* Template,
		const int32 StackCount)
	{
		if (!Inventory || !Template || StackCount <= 0)
		{
			return false;
		}

		const int32 UnitsPerStack = GetUnitsPerStackPurchase(Template);
		int32 remainingUnits = StackCount * UnitsPerStack;

		while (remainingUnits > 0)
		{
			if (UAmmoBaseItemData* Target = Inventory->FindAmmoStackWithRoomForClass(
				Template->GetClass(),
				Entry.PickupBlueprintClass,
				Template->Caliber,
				Template->MaxStack))
			{
				const int32 MaxStack = FMath::Max(1, Target->MaxStack);
				const int32 Room = MaxStack - Target->CurrentStack;
				const int32 Add = FMath::Min(remainingUnits, Room);
				if (Add > 0)
				{
					Target->CurrentStack += Add;
					remainingUnits -= Add;
					continue;
				}
			}

			UInventoryItemData* NewItem = CreateItemFromPickupClass(Inventory->GetOwner(), Entry.PickupBlueprintClass);
			UAmmoBaseItemData* NewAmmo = Cast<UAmmoBaseItemData>(NewItem);
			if (!NewAmmo)
			{
				return false;
			}

			const int32 MaxStack = FMath::Max(1, NewAmmo->MaxStack);
			const int32 Amount = FMath::Min(remainingUnits, MaxStack);
			NewAmmo->CurrentStack = Amount;
			if (!Inventory->TryPickupItem(NewItem))
			{
				return false;
			}
			remainingUnits -= Amount;
		}

		return true;
	}

	static bool GrantStackableMoney(
		UInventoryComponent* Inventory,
		const FBTZShopSaleEntry& Entry,
		const UMoneyItemData* Template,
		const int32 StackCount)
	{
		if (!Inventory || !Template || StackCount <= 0)
		{
			return false;
		}

		const int32 UnitsPerStack = GetUnitsPerStackPurchase(Template);
		int32 RemainingUnits = StackCount * UnitsPerStack;

		while (RemainingUnits > 0)
		{
			if (UMoneyItemData* Target = FindMoneyStackWithRoom(Inventory, Template, Entry.PickupBlueprintClass))
			{
				const int32 MaxStack = FMath::Max(1, Target->MaxStack);
				const int32 Room = MaxStack - Target->CurrentStack;
				const int32 Add = FMath::Min(RemainingUnits, Room);
				if (Add > 0)
				{
					Target->CurrentStack += Add;
					RemainingUnits -= Add;
					continue;
				}
			}

			UInventoryItemData* NewItem = CreateItemFromPickupClass(Inventory->GetOwner(), Entry.PickupBlueprintClass);
			UMoneyItemData* NewMoney = Cast<UMoneyItemData>(NewItem);
			if (!NewMoney)
			{
				return false;
			}

			const int32 MaxStack = FMath::Max(1, NewMoney->MaxStack);
			const int32 Amount = FMath::Min(RemainingUnits, MaxStack);
			NewMoney->CurrentStack = Amount;
			if (!Inventory->TryPickupItem(NewItem))
			{
				return false;
			}
			RemainingUnits -= Amount;
		}

		return true;
	}

	static void CollectMatchingOwnedItems(
		UInventoryComponent* Inventory,
		const TSubclassOf<APickupBase> PickupClass,
		TArray<UInventoryItemData*>& OutItems)
	{
		if (!Inventory || !PickupClass)
		{
			return;
		}

		auto Consider = [&](const TArray<TObjectPtr<UInventoryItemData>>& Arr)
		{
			for (UInventoryItemData* Item : Arr)
			{
				if (!Item || Item->AuthoritativePickupActorClass != PickupClass)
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
				OutItems.AddUnique(Item);
			}
		};

		Consider(Inventory->BackpackItems);
		Consider(Inventory->BeltStorageItems);
		Consider(Inventory->Pocket1Items);
		Consider(Inventory->Pocket2Items);
		Consider(Inventory->Pocket3Items);
		Consider(Inventory->Pocket4Items);

		for (const TPair<TObjectPtr<UInventoryItemData>, int32>& Pair : Inventory->ItemPositions)
		{
			if (UInventoryItemData* Item = Pair.Key.Get())
			{
				if (Item->AuthoritativePickupActorClass != PickupClass)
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
				OutItems.AddUnique(Item);
			}
		}
	}

	static int32 CountAvailableShopUnits(
		UInventoryComponent* Inventory,
		const TSubclassOf<APickupBase> PickupClass)
	{
		if (!Inventory || !PickupClass)
		{
			return 0;
		}

		TArray<UInventoryItemData*> Items;
		CollectMatchingOwnedItems(Inventory, PickupClass, Items);
		if (Items.Num() <= 0)
		{
			return 0;
		}

		UInventoryItemData* Template = CreateItemFromPickupClass(GetTransientPackage(), PickupClass);
		if (!Template)
		{
			return 0;
		}

		if (IsStackableProduct(Template))
		{
			const int32 UnitsPerStack = FMath::Max(1, GetUnitsPerStackPurchase(Template));
			int32 TotalUnits = 0;
			for (UInventoryItemData* Item : Items)
			{
				int32 StackCount = 0;
				int32 MaxStack = 1;
				BTZInventoryStackSplit::GetStackCounts(Item, StackCount, MaxStack);
				TotalUnits += FMath::Max(0, StackCount);
			}
			return TotalUnits / UnitsPerStack;
		}

		return Items.Num();
	}

	static bool AuthorityConsumeShopUnits(
		UInventoryComponent* Inventory,
		const TSubclassOf<APickupBase> PickupClass,
		const int32 Count)
	{
		if (!Inventory || !PickupClass || Count <= 0)
		{
			return false;
		}

		UInventoryItemData* Template = CreateItemFromPickupClass(GetTransientPackage(), PickupClass);
		if (!Template)
		{
			return false;
		}

		TArray<UInventoryItemData*> Items;
		CollectMatchingOwnedItems(Inventory, PickupClass, Items);
		if (Items.Num() <= 0)
		{
			return false;
		}

		if (IsStackableProduct(Template))
		{
			const int32 UnitsPerStack = FMath::Max(1, GetUnitsPerStackPurchase(Template));
			int32 RemainingUnits = Count * UnitsPerStack;

			while (RemainingUnits > 0 && Items.Num() > 0)
			{
				UInventoryItemData* Item = Items[0];
				Items.RemoveAt(0);

				int32 StackCount = 0;
				int32 MaxStack = 1;
				BTZInventoryStackSplit::GetStackCounts(Item, StackCount, MaxStack);
				const int32 Take = FMath::Min(RemainingUnits, FMath::Max(0, StackCount));
				if (Take <= 0)
				{
					continue;
				}

				if (Take >= StackCount)
				{
					if (!Inventory->AuthorityRemoveOwnedItemPermanently(Item))
					{
						return false;
					}
				}
				else if (UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(Item))
				{
					Ammo->CurrentStack -= Take;
				}
				else if (UMoneyItemData* Money = Cast<UMoneyItemData>(Item))
				{
					Money->CurrentStack -= Take;
				}
				else
				{
					return false;
				}

				RemainingUnits -= Take;
			}

			return RemainingUnits <= 0;
		}

		if (Items.Num() < Count)
		{
			return false;
		}

		for (int32 Index = 0; Index < Count; ++Index)
		{
			if (!Inventory->AuthorityRemoveOwnedItemPermanently(Items[Index]))
			{
				return false;
			}
		}

		return true;
	}
}

UBTZShopSubsystem* UBTZShopSubsystem::Get(const UWorld* World)
{
	return World ? World->GetSubsystem<UBTZShopSubsystem>() : nullptr;
}

bool UBTZShopSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UBTZShopSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			AssortmentRefreshTimerHandle,
			this,
			&UBTZShopSubsystem::TickAssortmentRefresh,
			1.f,
			true);
	}
}

void UBTZShopSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AssortmentRefreshTimerHandle);
	}

	VendorAssortments.Empty();
	ActiveSessions.Empty();
	PersistedVendorStocks.Empty();
	LifetimePurchaseCountByKey.Empty();
	Super::Deinitialize();
}

FName UBTZShopSubsystem::MakeVendorStockSaveKey(const FName VendorKey, const FName ShopId)
{
	if (VendorKey.IsNone() || ShopId.IsNone())
	{
		return NAME_None;
	}
	return FName(*FString::Printf(TEXT("%s_%s"), *VendorKey.ToString(), *ShopId.ToString()));
}

FName UBTZShopSubsystem::ResolveVendorPersistenceKey(AActor* Vendor)
{
	if (!Vendor)
	{
		return NAME_None;
	}

	if (const UBTZNarrativeParticipantComponent* Participant =
		Vendor->FindComponentByClass<UBTZNarrativeParticipantComponent>())
	{
		if (!Participant->NarrativeIdentityId.IsNone())
		{
			return Participant->NarrativeIdentityId;
		}
	}

	return Vendor->GetFName();
}

void UBTZShopSubsystem::SyncVendorAssortmentToSave(const FBTZShopVendorAssortment& Assortment)
{
	if (!Assortment.Vendor || !Assortment.ShopDefinition)
	{
		return;
	}

	FBTZShopVendorStockSaveEntry Entry;
	Entry.VendorKey = ResolveVendorPersistenceKey(Assortment.Vendor.Get());
	Entry.ShopId = Assortment.ShopDefinition->ShopId;
	Entry.RemainingSaleStockByRow = Assortment.RemainingSaleStockByRow;
	Entry.LastRefreshTimeSeconds = Assortment.LastRefreshTimeSeconds;
	Entry.NeverRestockExhaustedRows = Assortment.NeverRestockExhaustedRows;

	const FName SaveKey = MakeVendorStockSaveKey(Entry.VendorKey, Entry.ShopId);
	if (!SaveKey.IsNone())
	{
		PersistedVendorStocks.Add(SaveKey, Entry);
	}
}

bool UBTZShopSubsystem::TryRestoreVendorAssortmentFromSave(
	FBTZShopVendorAssortment& Assortment,
	AActor* Vendor,
	UBTZShopDefinition* ShopDefinition)
{
	if (!Vendor || !ShopDefinition)
	{
		return false;
	}

	const FName SaveKey = MakeVendorStockSaveKey(ResolveVendorPersistenceKey(Vendor), ShopDefinition->ShopId);
	const FBTZShopVendorStockSaveEntry* Saved = PersistedVendorStocks.Find(SaveKey);
	if (!Saved)
	{
		return false;
	}

	Assortment.RemainingSaleStockByRow = Saved->RemainingSaleStockByRow;
	Assortment.LastRefreshTimeSeconds = Saved->LastRefreshTimeSeconds;
	Assortment.NeverRestockExhaustedRows = Saved->NeverRestockExhaustedRows;
	return true;
}

float UBTZShopSubsystem::ComputeBuyReputationMultiplier(
	const UBTZShopDefinition* ShopDefinition,
	const int32 Reputation) const
{
	if (!ShopDefinition || ShopDefinition->ReputationFaction == EBTZFactionId::None)
	{
		return 1.f;
	}

	const float Steps = static_cast<float>(Reputation) / 100.f;
	const float Multiplier = 1.f - Steps * ShopDefinition->BuyDiscountPer100Reputation;
	return FMath::Clamp(
		Multiplier,
		ShopDefinition->ReputationPriceMultiplierMin,
		ShopDefinition->ReputationPriceMultiplierMax);
}

float UBTZShopSubsystem::ComputeSellReputationMultiplier(
	const UBTZShopDefinition* ShopDefinition,
	const int32 Reputation) const
{
	if (!ShopDefinition || ShopDefinition->ReputationFaction == EBTZFactionId::None)
	{
		return 1.f;
	}

	const float Steps = static_cast<float>(Reputation) / 100.f;
	const float Multiplier = 1.f + Steps * ShopDefinition->SellBonusPer100Reputation;
	return FMath::Clamp(
		Multiplier,
		ShopDefinition->ReputationPriceMultiplierMin,
		ShopDefinition->ReputationPriceMultiplierMax);
}

void UBTZShopSubsystem::AuthorityExportVendorStocks(TArray<FBTZShopVendorStockSaveEntry>& OutEntries) const
{
	OutEntries.Reset();
	OutEntries.Reserve(PersistedVendorStocks.Num());
	for (const TPair<FName, FBTZShopVendorStockSaveEntry>& Pair : PersistedVendorStocks)
	{
		OutEntries.Add(Pair.Value);
	}
}

void UBTZShopSubsystem::AuthorityImportVendorStocks(const TArray<FBTZShopVendorStockSaveEntry>& InEntries)
{
	PersistedVendorStocks.Empty();
	for (const FBTZShopVendorStockSaveEntry& Entry : InEntries)
	{
		if (Entry.VendorKey.IsNone() || Entry.ShopId.IsNone())
		{
			continue;
		}
		const FName SaveKey = MakeVendorStockSaveKey(Entry.VendorKey, Entry.ShopId);
		if (!SaveKey.IsNone())
		{
			PersistedVendorStocks.Add(SaveKey, Entry);
		}
	}
	VendorAssortments.Empty();
}

FString UBTZShopSubsystem::ResolvePlayerSaveNetId(ABTZPlayerController* Controller)
{
	if (!Controller)
	{
		return FString();
	}

	if (APlayerState* PlayerState = Controller->PlayerState)
	{
		return FString::Printf(TEXT("Player_%d"), PlayerState->GetPlayerId());
	}

	return FString::Printf(TEXT("Ctrl_%u"), Controller->GetUniqueID());
}

FName UBTZShopSubsystem::MakeLifetimePurchaseKey(
	const FString& PlayerNetId,
	const FName ShopId,
	const FName RowId)
{
	if (PlayerNetId.IsEmpty() || ShopId.IsNone() || RowId.IsNone())
	{
		return NAME_None;
	}
	return FName(*FString::Printf(TEXT("%s|%s|%s"), *PlayerNetId, *ShopId.ToString(), *RowId.ToString()));
}

int32 UBTZShopSubsystem::GetLifetimePurchaseCount(
	const FString& PlayerNetId,
	const FName ShopId,
	const FName RowId) const
{
	const FName Key = MakeLifetimePurchaseKey(PlayerNetId, ShopId, RowId);
	if (const int32* Value = LifetimePurchaseCountByKey.Find(Key))
	{
		return *Value;
	}
	return 0;
}

void UBTZShopSubsystem::AddLifetimePurchaseCount(
	const FString& PlayerNetId,
	const FName ShopId,
	const FName RowId,
	const int32 Delta)
{
	const FName Key = MakeLifetimePurchaseKey(PlayerNetId, ShopId, RowId);
	if (Key.IsNone() || Delta <= 0)
	{
		return;
	}
	int32& Value = LifetimePurchaseCountByKey.FindOrAdd(Key);
	Value += Delta;
}

void UBTZShopSubsystem::AuthorityExportLifetimePurchases(
	TArray<FBTZShopLifetimePurchaseSaveEntry>& OutEntries) const
{
	OutEntries.Reset();
	for (const TPair<FName, int32>& Pair : LifetimePurchaseCountByKey)
	{
		const FString KeyString = Pair.Key.ToString();
		TArray<FString> Parts;
		KeyString.ParseIntoArray(Parts, TEXT("|"), true);
		if (Parts.Num() != 3)
		{
			continue;
		}

		FBTZShopLifetimePurchaseSaveEntry Entry;
		Entry.PlayerNetId = Parts[0];
		Entry.ShopId = FName(*Parts[1]);
		Entry.RowId = FName(*Parts[2]);
		Entry.Count = Pair.Value;
		OutEntries.Add(Entry);
	}
}

void UBTZShopSubsystem::AuthorityImportLifetimePurchases(
	const TArray<FBTZShopLifetimePurchaseSaveEntry>& InEntries)
{
	LifetimePurchaseCountByKey.Empty();
	for (const FBTZShopLifetimePurchaseSaveEntry& Entry : InEntries)
	{
		if (Entry.PlayerNetId.IsEmpty() || Entry.ShopId.IsNone() || Entry.RowId.IsNone() || Entry.Count <= 0)
		{
			continue;
		}
		const FName Key = MakeLifetimePurchaseKey(Entry.PlayerNetId, Entry.ShopId, Entry.RowId);
		if (!Key.IsNone())
		{
			LifetimePurchaseCountByKey.Add(Key, Entry.Count);
		}
	}
}

bool UBTZShopSubsystem::IsNeverRestockExhausted(
	const FBTZShopVendorAssortment& Assortment,
	const FName RowId) const
{
	return Assortment.NeverRestockExhaustedRows.Contains(RowId);
}

void UBTZShopSubsystem::MarkNeverRestockExhausted(
	FBTZShopVendorAssortment& Assortment,
	const FName RowId)
{
	if (RowId.IsNone())
	{
		return;
	}
	Assortment.NeverRestockExhaustedRows.AddUnique(RowId);
	SyncVendorAssortmentToSave(Assortment);
}

bool UBTZShopSubsystem::AuthorityGrantShopItemFromPickup(
	UInventoryComponent* Inventory,
	const TSubclassOf<APickupBase> PickupClass,
	const int32 Count)
{
	if (!Inventory || !PickupClass || Count <= 0)
	{
		return false;
	}

	FBTZShopSaleEntry Entry;
	Entry.PickupBlueprintClass = PickupClass;
	return AuthorityGrantShopItem(Inventory, Entry, Count);
}

FString UBTZShopSubsystem::MakeBotTraderLifetimeKey(const int32 AgentId)
{
	return FString::Printf(TEXT("Bot_%d"), AgentId);
}

bool UBTZShopSubsystem::AuthorityPrepareVendor(AActor* Vendor, UBTZShopDefinition* ShopDefinition)
{
	return FindOrCreateVendorAssortment(Vendor, ShopDefinition) != nullptr;
}

int32 UBTZShopSubsystem::AuthorityGetRemainingSaleStock(
	AActor* Vendor,
	UBTZShopDefinition* ShopDefinition,
	const FName RowId) const
{
	const FBTZShopVendorAssortment* Assortment = FindVendorAssortment(Vendor);
	if (!Assortment || Assortment->ShopDefinition != ShopDefinition)
	{
		return 0;
	}
	return GetRemainingSaleStock(*Assortment, RowId);
}

FBTZNarrativeContext UBTZShopSubsystem::BuildTraderNarrativeContext(const FBTZShopTraderContext& Context) const
{
	FBTZNarrativeContext NarrativeContext;
	NarrativeContext.World = GetWorld();
	NarrativeContext.Narrative = UBTZNarrativeSubsystem::Get(GetWorld());
	NarrativeContext.InstigatorPlayer = Cast<ABTZBaseCharacter>(Context.Trader.Get());
	NarrativeContext.DialogueTarget = Context.Vendor.Get();
	return NarrativeContext;
}

bool UBTZShopSubsystem::ValidateTradeDistanceForActor(
	AActor* Trader,
	AActor* Vendor,
	const float MaxDistCm) const
{
	if (!Trader || !Vendor)
	{
		return false;
	}
	const float DistSq = FVector::DistSquared(Trader->GetActorLocation(), Vendor->GetActorLocation());
	return DistSq <= FMath::Square(MaxDistCm);
}

bool UBTZShopSubsystem::AuthorityTraderBuyItem(
	const FBTZShopTraderContext& Context,
	const FName RowId,
	const int32 Count)
{
	if (!Context.Inventory || !Context.Vendor || !Context.ShopDefinition || RowId.IsNone() || Count <= 0)
	{
		return false;
	}

	if (Context.bRequireDistanceCheck
		&& !ValidateTradeDistanceForActor(
			Context.Trader.Get(),
			Context.Vendor.Get(),
			Context.ShopDefinition->MaxTradeDistanceCm))
	{
		return false;
	}

	const FBTZShopSaleEntry* Entry = Context.ShopDefinition->FindSaleEntry(RowId);
	if (!Entry || !Entry->PickupBlueprintClass)
	{
		return false;
	}

	const FBTZNarrativeContext NarrativeContext = BuildTraderNarrativeContext(Context);
	if (!UBTZNarrativeConditionLibrary::EvaluateAll(NarrativeContext, Entry->AvailabilityConditions))
	{
		return false;
	}

	FBTZShopVendorAssortment* Assortment = FindOrCreateVendorAssortment(
		Context.Vendor.Get(),
		Context.ShopDefinition);
	if (!Assortment)
	{
		return false;
	}

	const int32 Remaining = GetRemainingSaleStock(*Assortment, RowId);
	if (Remaining <= 0)
	{
		return false;
	}

	const int32 PurchaseCount = FMath::Min(Count, Remaining);
	if (Entry->MaxLifetimePurchasesPerPlayer > 0 && !Context.LifetimeActorKey.IsEmpty())
	{
		const int32 LifetimeBought = GetLifetimePurchaseCount(
			Context.LifetimeActorKey,
			Context.ShopDefinition->ShopId,
			RowId);
		if (LifetimeBought + PurchaseCount > Entry->MaxLifetimePurchasesPerPlayer)
		{
			return false;
		}
	}

	int32 Reputation = 0;
	if (Context.ShopDefinition->ReputationFaction != EBTZFactionId::None && NarrativeContext.Narrative)
	{
		Reputation = NarrativeContext.Narrative->AuthorityGetReputation(Context.ShopDefinition->ReputationFaction);
	}
	const float BuyRepMult = ComputeBuyReputationMultiplier(Context.ShopDefinition, Reputation);
	const int32 UnitPrice = FMath::Max(0, FMath::RoundToInt(
		Entry->BaseBuyPrice * Context.ShopDefinition->BuyPriceMultiplier * BuyRepMult));
	const int32 TotalPrice = UnitPrice * PurchaseCount;

	if (!UBTZCurrencyLibrary::AuthorityTrySpendCurrency(
		Context.Inventory,
		Context.ShopDefinition->CurrencyItemClass,
		TotalPrice))
	{
		return false;
	}

	if (!AuthorityGrantShopItem(Context.Inventory, *Entry, PurchaseCount))
	{
		UBTZCurrencyLibrary::AuthorityAddCurrency(
			Context.Inventory,
			Context.ShopDefinition->CurrencyItemClass,
			TotalPrice);
		return false;
	}

	SetRemainingSaleStock(*Assortment, RowId, Remaining - PurchaseCount);
	if (Entry->bNeverRestock && (Remaining - PurchaseCount) <= 0)
	{
		MarkNeverRestockExhausted(*Assortment, RowId);
	}

	if (Entry->MaxLifetimePurchasesPerPlayer > 0 && !Context.LifetimeActorKey.IsEmpty())
	{
		AddLifetimePurchaseCount(
			Context.LifetimeActorKey,
			Context.ShopDefinition->ShopId,
			RowId,
			PurchaseCount);
	}

	if (Entry->OnPurchaseEffects.Num() > 0)
	{
		UBTZNarrativeEffectLibrary::AuthorityApplyAll(NarrativeContext, Entry->OnPurchaseEffects, nullptr);
	}

	Context.Inventory->PushInventoryReplicationNow();
	NotifyActiveSessionsForVendor(Context.Vendor.Get());
	return true;
}

bool UBTZShopSubsystem::AuthorityTraderSellItems(
	const FBTZShopTraderContext& Context,
	const TArray<UInventoryItemData*>& Items)
{
	TArray<FBTZShopSellItemRequest> SellRequests;
	SellRequests.Reserve(Items.Num());
	for (UInventoryItemData* Item : Items)
	{
		if (!Item || !Context.Inventory)
		{
			return false;
		}
		FBTZShopSellItemRequest Req;
		Req.SellUnitCount = 0;
		if (!Context.Inventory->TryBuildNetDropLocationFromItem(Item, Req.Location))
		{
			return false;
		}
		SellRequests.Add(Req);
	}
	return AuthorityTraderSellItems(Context, SellRequests);
}

bool UBTZShopSubsystem::AuthorityTraderSellItems(
	const FBTZShopTraderContext& Context,
	const TArray<FBTZShopSellItemRequest>& SellRequests)
{
	if (!Context.Inventory || !Context.Vendor || !Context.ShopDefinition || SellRequests.Num() <= 0)
	{
		return false;
	}

	if (Context.bRequireDistanceCheck
		&& !ValidateTradeDistanceForActor(
			Context.Trader.Get(),
			Context.Vendor.Get(),
			Context.ShopDefinition->MaxTradeDistanceCm))
	{
		return false;
	}

	struct FPendingSell
	{
		UInventoryItemData* Item = nullptr;
		int32 UnitsToSell = 0;
	};

	TArray<FPendingSell> PendingSells;
	PendingSells.Reserve(SellRequests.Num());
	TSet<UInventoryItemData*> SeenItems;

	int32 TotalPayout = 0;
	int32 Reputation = 0;
	float SellRepMult = 1.f;
	if (Context.ShopDefinition->ReputationFaction != EBTZFactionId::None)
	{
		if (UBTZNarrativeSubsystem* Narrative = UBTZNarrativeSubsystem::Get(GetWorld()))
		{
			Reputation = Narrative->AuthorityGetReputation(Context.ShopDefinition->ReputationFaction);
		}
		SellRepMult = ComputeSellReputationMultiplier(Context.ShopDefinition, Reputation);
	}

	const FBTZNarrativeContext NarrativeContext = BuildTraderNarrativeContext(Context);

	for (const FBTZShopSellItemRequest& Req : SellRequests)
	{
		UInventoryItemData* Item = Context.Inventory->ResolveItemFromNetDropLocation(Req.Location);
		if (!Item || SeenItems.Contains(Item))
		{
			return false;
		}
		SeenItems.Add(Item);

		if (Context.ShopDefinition->CurrencyItemClass && Item->IsA(Context.ShopDefinition->CurrencyItemClass))
		{
			return false;
		}

		if (UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
		{
			if (Eq->bIsEquipped)
			{
				return false;
			}
		}

		const FBTZShopPurchaseEntry* Entry = Context.ShopDefinition->FindPurchaseEntryForPickup(
			Item->AuthoritativePickupActorClass);
		if (!Entry)
		{
			return false;
		}

		if (!UBTZNarrativeConditionLibrary::EvaluateAll(NarrativeContext, Entry->AvailabilityConditions))
		{
			return false;
		}

		int32 StackCount = 1;
		int32 MaxStack = 1;
		const bool bStackable = BTZShopItemFactory::IsStackableProduct(Item);
		if (bStackable)
		{
			BTZInventoryStackSplit::GetStackCounts(Item, StackCount, MaxStack);
		}

		int32 UnitsToSell = Req.SellUnitCount;
		if (!bStackable)
		{
			UnitsToSell = 1;
		}
		else if (UnitsToSell <= 0 || UnitsToSell > StackCount)
		{
			UnitsToSell = StackCount;
		}

		const int32 ItemPayout = BTZShopItemFactory::ComputeSellTotalForUnits(
			Item, *Entry, SellRepMult, UnitsToSell);
		if (ItemPayout <= 0)
		{
			return false;
		}

		TotalPayout += ItemPayout;
		FPendingSell Pending;
		Pending.Item = Item;
		Pending.UnitsToSell = UnitsToSell;
		PendingSells.Add(Pending);
	}

	if (TotalPayout <= 0 || PendingSells.Num() == 0)
	{
		return false;
	}

	for (const FPendingSell& Pending : PendingSells)
	{
		UInventoryItemData* Item = Pending.Item;
		if (!Item)
		{
			return false;
		}

		int32 StackCount = 1;
		int32 MaxStack = 1;
		const bool bStackable = BTZShopItemFactory::IsStackableProduct(Item);
		if (bStackable && BTZInventoryStackSplit::GetStackCounts(Item, StackCount, MaxStack))
		{
			if (Pending.UnitsToSell > 0 && Pending.UnitsToSell < StackCount)
			{
				if (!BTZInventoryStackSplit::SetStackCount(Item, StackCount - Pending.UnitsToSell))
				{
					return false;
				}
				continue;
			}
		}

		if (!Context.Inventory->AuthorityRemoveOwnedItemPermanently(Item))
		{
			return false;
		}
	}

	if (!UBTZCurrencyLibrary::AuthorityAddCurrency(
		Context.Inventory,
		Context.ShopDefinition->CurrencyItemClass,
		TotalPayout))
	{
		return false;
	}

	Context.Inventory->PushInventoryReplicationNow();
	NotifyActiveSessionsForVendor(Context.Vendor.Get());
	return true;
}

int32 UBTZShopSubsystem::AuthorityComputeSaleUnitPrice(
	const FBTZShopTraderContext& Context,
	const FName RowId) const
{
	if (!Context.ShopDefinition)
	{
		return 0;
	}

	const FBTZShopSaleEntry* Entry = Context.ShopDefinition->FindSaleEntry(RowId);
	if (!Entry)
	{
		return 0;
	}

	int32 Reputation = 0;
	if (Context.ShopDefinition->ReputationFaction != EBTZFactionId::None)
	{
		if (UBTZNarrativeSubsystem* Narrative = UBTZNarrativeSubsystem::Get(GetWorld()))
		{
			Reputation = Narrative->AuthorityGetReputation(Context.ShopDefinition->ReputationFaction);
		}
	}
	const float BuyRepMult = ComputeBuyReputationMultiplier(Context.ShopDefinition, Reputation);
	return FMath::Max(0, FMath::RoundToInt(
		Entry->BaseBuyPrice * Context.ShopDefinition->BuyPriceMultiplier * BuyRepMult));
}

bool UBTZShopSubsystem::AuthorityTraderDeductSaleStock(
	AActor* Vendor,
	UBTZShopDefinition* ShopDefinition,
	const FName RowId,
	const int32 Count,
	const FString& LifetimeActorKey)
{
	if (!Vendor || !ShopDefinition || RowId.IsNone() || Count <= 0)
	{
		return false;
	}

	const FBTZShopSaleEntry* Entry = ShopDefinition->FindSaleEntry(RowId);
	if (!Entry)
	{
		return false;
	}

	FBTZShopVendorAssortment* Assortment = FindOrCreateVendorAssortment(Vendor, ShopDefinition);
	if (!Assortment)
	{
		return false;
	}

	const int32 Remaining = GetRemainingSaleStock(*Assortment, RowId);
	if (Remaining <= 0)
	{
		return false;
	}

	const int32 PurchaseCount = FMath::Min(Count, Remaining);
	if (Entry->MaxLifetimePurchasesPerPlayer > 0 && !LifetimeActorKey.IsEmpty())
	{
		const int32 LifetimeBought = GetLifetimePurchaseCount(
			LifetimeActorKey,
			ShopDefinition->ShopId,
			RowId);
		if (LifetimeBought + PurchaseCount > Entry->MaxLifetimePurchasesPerPlayer)
		{
			return false;
		}
	}

	SetRemainingSaleStock(*Assortment, RowId, Remaining - PurchaseCount);
	if (Entry->bNeverRestock && (Remaining - PurchaseCount) <= 0)
	{
		MarkNeverRestockExhausted(*Assortment, RowId);
	}

	if (Entry->MaxLifetimePurchasesPerPlayer > 0 && !LifetimeActorKey.IsEmpty())
	{
		AddLifetimePurchaseCount(LifetimeActorKey, ShopDefinition->ShopId, RowId, PurchaseCount);
	}

	NotifyActiveSessionsForVendor(Vendor);
	return true;
}

bool UBTZShopSubsystem::ValidateTradeDistance(
	ABTZPlayerController* Controller,
	const FBTZShopSession& Session) const
{
	if (!Controller || !Session.Vendor || !Session.ShopDefinition)
	{
		return false;
	}

	const APawn* Pawn = Controller->GetPawn();
	if (!Pawn)
	{
		return false;
	}

	const float MaxDist = Session.ShopDefinition->MaxTradeDistanceCm;
	const float DistSq = FVector::DistSquared(Pawn->GetActorLocation(), Session.Vendor->GetActorLocation());
	return DistSq <= FMath::Square(MaxDist);
}

FBTZShopVendorAssortment* UBTZShopSubsystem::FindOrCreateVendorAssortment(
	AActor* Vendor,
	UBTZShopDefinition* ShopDefinition)
{
	if (!Vendor || !ShopDefinition)
	{
		return nullptr;
	}

	if (FBTZShopVendorAssortment* Existing = VendorAssortments.Find(Vendor))
	{
		if (Existing->ShopDefinition != ShopDefinition)
		{
			Existing->ShopDefinition = ShopDefinition;
			RollSaleAssortment(*Existing);
		}
		else
		{
			EnsureVendorAssortmentFresh(*Existing);
		}
		return Existing;
	}

	FBTZShopVendorAssortment NewAssortment;
	NewAssortment.Vendor = Vendor;
	NewAssortment.ShopDefinition = ShopDefinition;
	if (!TryRestoreVendorAssortmentFromSave(NewAssortment, Vendor, ShopDefinition))
	{
		RollSaleAssortment(NewAssortment);
	}
	else
	{
		EnsureVendorAssortmentFresh(NewAssortment);
	}
	return &VendorAssortments.Add(Vendor, NewAssortment);
}

const FBTZShopVendorAssortment* UBTZShopSubsystem::FindVendorAssortment(AActor* Vendor) const
{
	return Vendor ? VendorAssortments.Find(Vendor) : nullptr;
}

void UBTZShopSubsystem::EnsureVendorAssortmentFresh(FBTZShopVendorAssortment& Assortment)
{
	if (!Assortment.ShopDefinition || !GetWorld())
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const double Interval = FMath::Max(1.f, Assortment.ShopDefinition->AssortmentRefreshIntervalSeconds);
	if (Assortment.LastRefreshTimeSeconds <= 0.0 || (Now - Assortment.LastRefreshTimeSeconds) >= Interval)
	{
		RollSaleAssortment(Assortment);
	}
}

void UBTZShopSubsystem::RollSaleAssortment(FBTZShopVendorAssortment& Assortment)
{
	Assortment.RemainingSaleStockByRow.Empty();
	if (!Assortment.ShopDefinition)
	{
		return;
	}

	FBTZNarrativeContext Context;
	Context.World = GetWorld();
	Context.Narrative = UBTZNarrativeSubsystem::Get(GetWorld());
	Context.DialogueTarget = Assortment.Vendor.Get();

	for (const FBTZShopSaleEntry& Entry : Assortment.ShopDefinition->SaleStock)
	{
		if (Entry.RowId.IsNone())
		{
			continue;
		}

		if (!UBTZNarrativeConditionLibrary::EvaluateAll(Context, Entry.AvailabilityConditions))
		{
			Assortment.RemainingSaleStockByRow.Add(Entry.RowId, 0);
			continue;
		}

		if (Entry.bNeverRestock && Assortment.NeverRestockExhaustedRows.Contains(Entry.RowId))
		{
			Assortment.RemainingSaleStockByRow.Add(Entry.RowId, 0);
			continue;
		}

		const float Chance = FMath::Clamp(Entry.SpawnChance, 0.f, 1.f);
		if (FMath::FRand() > Chance)
		{
			Assortment.RemainingSaleStockByRow.Add(Entry.RowId, 0);
			continue;
		}

		const int32 MinQ = FMath::Max(0, Entry.MinQuantity);
		const int32 MaxQ = FMath::Max(MinQ, Entry.MaxQuantity);
		const int32 Quantity = (MinQ == MaxQ) ? MinQ : FMath::RandRange(MinQ, MaxQ);
		Assortment.RemainingSaleStockByRow.Add(Entry.RowId, Quantity);
	}

	if (GetWorld())
	{
		Assortment.LastRefreshTimeSeconds = GetWorld()->GetTimeSeconds();
	}

	SyncVendorAssortmentToSave(Assortment);
}

void UBTZShopSubsystem::TickAssortmentRefresh()
{
	if (!GetWorld())
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	TArray<AActor*> RefreshedVendors;

	for (TPair<TObjectPtr<AActor>, FBTZShopVendorAssortment>& Pair : VendorAssortments)
	{
		FBTZShopVendorAssortment& Assortment = Pair.Value;
		if (!Assortment.ShopDefinition)
		{
			continue;
		}

		const double Interval = FMath::Max(1.f, Assortment.ShopDefinition->AssortmentRefreshIntervalSeconds);
		if (Assortment.LastRefreshTimeSeconds <= 0.0 || (Now - Assortment.LastRefreshTimeSeconds) >= Interval)
		{
			RollSaleAssortment(Assortment);
			if (AActor* Vendor = Pair.Key.Get())
			{
				RefreshedVendors.Add(Vendor);
			}
		}
	}

	for (AActor* Vendor : RefreshedVendors)
	{
		NotifyActiveSessionsForVendor(Vendor);
	}
}

void UBTZShopSubsystem::NotifyActiveSessionsForVendor(AActor* Vendor)
{
	if (!Vendor)
	{
		return;
	}

	for (TPair<TObjectPtr<ABTZPlayerController>, FBTZShopSession>& Pair : ActiveSessions)
	{
		ABTZPlayerController* Controller = Pair.Key.Get();
		FBTZShopSession& Session = Pair.Value;
		if (!Controller || Session.Vendor != Vendor || !Session.ShopDefinition)
		{
			continue;
		}

		if (!ValidateTradeDistance(Controller, Session))
		{
			AuthorityCloseShop(Controller);
			continue;
		}

		Controller->Client_UpdateShopView(BuildClientView(Controller, Session));
	}
}

int32 UBTZShopSubsystem::GetRemainingSaleStock(
	const FBTZShopVendorAssortment& Assortment,
	const FName RowId) const
{
	if (const int32* Value = Assortment.RemainingSaleStockByRow.Find(RowId))
	{
		return *Value;
	}
	return 0;
}

void UBTZShopSubsystem::SetRemainingSaleStock(
	FBTZShopVendorAssortment& Assortment,
	const FName RowId,
	const int32 Value)
{
	Assortment.RemainingSaleStockByRow.Add(RowId, FMath::Max(0, Value));
	SyncVendorAssortmentToSave(Assortment);
}

bool UBTZShopSubsystem::TryGetActiveSession(ABTZPlayerController* Controller, FBTZShopSession& OutSession) const
{
	if (!Controller)
	{
		return false;
	}

	if (const FBTZShopSession* Found = ActiveSessions.Find(Controller))
	{
		OutSession = *Found;
		return Found->ShopDefinition != nullptr;
	}
	return false;
}

FBTZShopClientView UBTZShopSubsystem::BuildClientView(
	ABTZPlayerController* Controller,
	const FBTZShopSession& Session) const
{
	FBTZShopClientView View;
	if (!Session.ShopDefinition || !Session.Vendor)
	{
		return View;
	}

	View.bSessionActive = true;
	View.ShopId = Session.ShopDefinition->ShopId;

	if (const UBTZNarrativeParticipantComponent* Participant =
		Session.Vendor->FindComponentByClass<UBTZNarrativeParticipantComponent>())
	{
		View.VendorDisplayName = Participant->GetSpeakerDisplayName();
	}
	else if (!Session.ShopDefinition->DisplayName.IsEmpty())
	{
		View.VendorDisplayName = Session.ShopDefinition->DisplayName;
	}
	View.VendorIcon = ABTZBaseCharacter::ResolveCharacterIconFromActor(Session.Vendor.Get());

	if (Session.ShopDefinition->CurrencyItemClass)
	{
		if (const UMoneyItemData* CDO = Session.ShopDefinition->CurrencyItemClass->GetDefaultObject<UMoneyItemData>())
		{
			View.CurrencyDisplayName = CDO->DisplayName;
		}
	}

	if (Controller)
	{
		if (const APawn* Pawn = Controller->GetPawn())
		{
			if (const UInventoryComponent* Inv = Pawn->FindComponentByClass<UInventoryComponent>())
			{
				View.CurrencyTotal = UBTZCurrencyLibrary::GetTotalCurrencyAmount(
					const_cast<UInventoryComponent*>(Inv),
					Session.ShopDefinition->CurrencyItemClass);
			}
		}
	}

	const FBTZShopVendorAssortment* Assortment = FindVendorAssortment(Session.Vendor.Get());

	FBTZNarrativeContext Context;
	Context.World = GetWorld();
	Context.Narrative = UBTZNarrativeSubsystem::Get(GetWorld());
	if (Controller)
	{
		Context.InstigatorPlayer = Cast<ABTZBaseCharacter>(Controller->GetPawn());
	}
	Context.DialogueTarget = Session.Vendor.Get();

	if (Session.ShopDefinition->ReputationFaction != EBTZFactionId::None)
	{
		if (const UEnum* FactionEnum = StaticEnum<EBTZFactionId>())
		{
			View.ReputationFactionName = FactionEnum->GetDisplayNameTextByValue(
				static_cast<int64>(Session.ShopDefinition->ReputationFaction));
		}
		if (Context.Narrative)
		{
			View.ReputationValue = Context.Narrative->AuthorityGetReputation(Session.ShopDefinition->ReputationFaction);
		}
		View.BuyReputationMultiplier = ComputeBuyReputationMultiplier(Session.ShopDefinition, View.ReputationValue);
		View.SellReputationMultiplier = ComputeSellReputationMultiplier(Session.ShopDefinition, View.ReputationValue);
	}

	TSet<FName> CategorySet;
	const FString PlayerNetId = Controller ? ResolvePlayerSaveNetId(Controller) : FString();
	UInventoryComponent* PlayerInventory = nullptr;
	if (Controller)
	{
		if (ABTZBaseCharacter* Character = Cast<ABTZBaseCharacter>(Controller->GetPawn()))
		{
			PlayerInventory = Character->FindComponentByClass<UInventoryComponent>();
		}
	}

	if (Assortment)
	{
		for (const FBTZShopSaleEntry& Entry : Session.ShopDefinition->SaleStock)
		{
			if (Entry.RowId.IsNone() || !Entry.PickupBlueprintClass)
			{
				continue;
			}
			if (!UBTZNarrativeConditionLibrary::EvaluateAll(Context, Entry.AvailabilityConditions))
			{
				continue;
			}

			const int32 Remaining = GetRemainingSaleStock(*Assortment, Entry.RowId);
			if (Remaining <= 0)
			{
				continue;
			}

			if (Entry.MaxLifetimePurchasesPerPlayer > 0 && !PlayerNetId.IsEmpty())
			{
				const int32 LifetimeBought = GetLifetimePurchaseCount(
					PlayerNetId,
					Session.ShopDefinition->ShopId,
					Entry.RowId);
				if (LifetimeBought >= Entry.MaxLifetimePurchasesPerPlayer)
				{
					continue;
				}
			}

			if (!Entry.Category.IsNone())
			{
				CategorySet.Add(Entry.Category);
			}

			const int32 UnitPrice = FMath::Max(0, FMath::RoundToInt(
				Entry.BaseBuyPrice * Session.ShopDefinition->BuyPriceMultiplier * View.BuyReputationMultiplier));

			FBTZShopStockClientRow Row;
			Row.RowId = Entry.RowId;
			Row.DisplayName = BTZShopItemFactory::ResolveDisplayName(Entry.PickupBlueprintClass, Entry.RowId);
			Row.PickupBlueprintClass = Entry.PickupBlueprintClass;
			Row.Category = Entry.Category;
			Row.BuyPrice = UnitPrice;
			Row.StockRemaining = Remaining;

			if (UInventoryItemData* TempItem = BTZShopItemFactory::CreateItemFromPickupClass(
				GetTransientPackage(), Entry.PickupBlueprintClass))
			{
				Row.Icon = TempItem->Icon;
				Row.bPurchaseByStack = BTZShopItemFactory::IsStackableProduct(TempItem);
				Row.UnitsPerStack = BTZShopItemFactory::GetUnitsPerStackPurchase(TempItem);
			}

			int32 MaxByStock = Remaining;
			if (Entry.MaxLifetimePurchasesPerPlayer > 0 && !PlayerNetId.IsEmpty())
			{
				const int32 LifetimeBought = GetLifetimePurchaseCount(
					PlayerNetId,
					Session.ShopDefinition->ShopId,
					Entry.RowId);
				MaxByStock = FMath::Min(MaxByStock, Entry.MaxLifetimePurchasesPerPlayer - LifetimeBought);
			}
			int32 MaxByMoney = 999;
			if (UnitPrice > 0)
			{
				MaxByMoney = View.CurrencyTotal / UnitPrice;
			}
			Row.MaxPurchaseCount = FMath::Clamp(FMath::Min(MaxByStock, MaxByMoney), 0, 999);
			if (UnitPrice <= 0)
			{
				Row.MaxPurchaseCount = FMath::Clamp(MaxByStock, 0, 999);
			}

			View.StockRows.Add(Row);
		}
	}

	View.SaleCategories = CategorySet.Array();
	View.SaleCategories.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });

	for (const FBTZShopPurchaseEntry& Entry : Session.ShopDefinition->PurchaseStock)
	{
		if (Entry.RowId.IsNone() || !Entry.PickupBlueprintClass)
		{
			continue;
		}
		if (!UBTZNarrativeConditionLibrary::EvaluateAll(Context, Entry.AvailabilityConditions))
		{
			continue;
		}

		const int32 SellUnitPrice = FMath::Max(0, FMath::RoundToInt(
			Entry.BaseBuyPrice * Entry.BuyCoefficient * View.SellReputationMultiplier));

		FBTZShopPurchaseClientRow Row;
		Row.RowId = Entry.RowId;
		Row.DisplayName = BTZShopItemFactory::ResolveDisplayName(Entry.PickupBlueprintClass, Entry.RowId);
		Row.PickupBlueprintClass = Entry.PickupBlueprintClass;
		Row.SellPrice = SellUnitPrice;

		if (UInventoryItemData* TempItem = BTZShopItemFactory::CreateItemFromPickupClass(
			GetTransientPackage(), Entry.PickupBlueprintClass))
		{
			Row.Icon = TempItem->Icon;
			Row.bSellByStack = BTZShopItemFactory::IsStackableProduct(TempItem);
			Row.UnitsPerStack = BTZShopItemFactory::GetUnitsPerStackPurchase(TempItem);
		}

		View.PurchaseRows.Add(Row);
	}

	for (const FBTZShopBarterEntry& Entry : Session.ShopDefinition->BarterOffers)
	{
		if (Entry.RowId.IsNone() || !Entry.RequiredPickupBlueprintClass || !Entry.RewardPickupBlueprintClass)
		{
			continue;
		}
		if (!UBTZNarrativeConditionLibrary::EvaluateAll(Context, Entry.AvailabilityConditions))
		{
			continue;
		}

		int32 RemainingExchanges = -1;
		if (Entry.MaxExchangesPerPlayer > 0 && !PlayerNetId.IsEmpty())
		{
			const int32 Done = GetLifetimePurchaseCount(PlayerNetId, Session.ShopDefinition->ShopId, Entry.RowId);
			RemainingExchanges = FMath::Max(0, Entry.MaxExchangesPerPlayer - Done);
			if (RemainingExchanges <= 0)
			{
				continue;
			}
		}

		FBTZShopBarterClientRow Row;
		Row.RowId = Entry.RowId;
		Row.RequiredDisplayName = BTZShopItemFactory::ResolveDisplayName(
			Entry.RequiredPickupBlueprintClass, Entry.RowId);
		Row.RewardDisplayName = BTZShopItemFactory::ResolveDisplayName(
			Entry.RewardPickupBlueprintClass, Entry.RowId);
		Row.RequiredCount = Entry.RequiredCount;
		Row.RewardCount = Entry.RewardCount;
		Row.RemainingExchanges = RemainingExchanges;

		if (UInventoryItemData* ReqItem = BTZShopItemFactory::CreateItemFromPickupClass(
			GetTransientPackage(), Entry.RequiredPickupBlueprintClass))
		{
			Row.RequiredIcon = ReqItem->Icon;
			Row.bRequiredByStack = BTZShopItemFactory::IsStackableProduct(ReqItem);
			Row.RequiredUnitsPerStack = BTZShopItemFactory::GetUnitsPerStackPurchase(ReqItem);
		}
		if (UInventoryItemData* RewardItem = BTZShopItemFactory::CreateItemFromPickupClass(
			GetTransientPackage(), Entry.RewardPickupBlueprintClass))
		{
			Row.RewardIcon = RewardItem->Icon;
			Row.bRewardByStack = BTZShopItemFactory::IsStackableProduct(RewardItem);
			Row.RewardUnitsPerStack = BTZShopItemFactory::GetUnitsPerStackPurchase(RewardItem);
		}

		if (PlayerInventory)
		{
			const int32 Available = BTZShopItemFactory::CountAvailableShopUnits(
				PlayerInventory, Entry.RequiredPickupBlueprintClass);
			Row.bCanExchange = Available >= Entry.RequiredCount;
		}

		View.BarterRows.Add(Row);
	}

	return View;
}

bool UBTZShopSubsystem::AuthorityOpenShop(
	ABTZPlayerController* Controller,
	AActor* Vendor,
	UBTZShopDefinition* ShopDefinition)
{
	if (!Controller || !Controller->HasAuthority() || !Vendor || !ShopDefinition || !ShopDefinition->CurrencyItemClass)
	{
		return false;
	}

	FBTZShopSession Session;
	Session.Vendor = Vendor;
	Session.ShopDefinition = ShopDefinition;

	if (!FindOrCreateVendorAssortment(Vendor, ShopDefinition))
	{
		return false;
	}

	if (!ValidateTradeDistance(Controller, Session))
	{
		return false;
	}

	ActiveSessions.Add(Controller, Session);

	const FBTZShopClientView View = BuildClientView(Controller, Session);
	Controller->Client_OpenShop(View);
	return true;
}

void UBTZShopSubsystem::AuthorityCloseShop(ABTZPlayerController* Controller)
{
	if (!Controller || !Controller->HasAuthority())
	{
		return;
	}

	ActiveSessions.Remove(Controller);
	Controller->Client_CloseShop();
}

bool UBTZShopSubsystem::AuthorityGrantShopItem(
	UInventoryComponent* Inventory,
	const FBTZShopSaleEntry& Entry,
	const int32 Count)
{
	if (!Inventory || !Entry.PickupBlueprintClass || Count <= 0)
	{
		return false;
	}

	UInventoryItemData* Template = BTZShopItemFactory::CreateItemFromPickupClass(GetTransientPackage(), Entry.PickupBlueprintClass);
	if (!Template)
	{
		return false;
	}

	if (const UAmmoBaseItemData* AmmoTemplate = Cast<UAmmoBaseItemData>(Template))
	{
		if (BTZShopItemFactory::IsStackableProduct(AmmoTemplate))
		{
			if (!BTZShopItemFactory::GrantStackableAmmo(Inventory, Entry, AmmoTemplate, Count))
			{
				return false;
			}
			Inventory->PushInventoryReplicationNow();
			return true;
		}
	}
	else if (const UMoneyItemData* MoneyTemplate = Cast<UMoneyItemData>(Template))
	{
		if (BTZShopItemFactory::IsStackableProduct(MoneyTemplate))
		{
			if (!BTZShopItemFactory::GrantStackableMoney(Inventory, Entry, MoneyTemplate, Count))
			{
				return false;
			}
			Inventory->PushInventoryReplicationNow();
			return true;
		}
	}

	for (int32 Index = 0; Index < Count; ++Index)
	{
		UInventoryItemData* NewItem = BTZShopItemFactory::CreateItemFromPickupClass(Inventory->GetOwner(), Entry.PickupBlueprintClass);
		if (!NewItem)
		{
			return false;
		}

		if (!Inventory->TryPickupItem(NewItem))
		{
			return false;
		}
	}

	Inventory->PushInventoryReplicationNow();
	return true;
}

bool UBTZShopSubsystem::AuthorityBuyItem(
	ABTZPlayerController* Controller,
	const FName RowId,
	const int32 Count)
{
	if (!Controller || !Controller->HasAuthority() || RowId.IsNone() || Count <= 0)
	{
		return false;
	}

	FBTZShopSession* Session = ActiveSessions.Find(Controller);
	if (!Session || !Session->ShopDefinition || !Session->Vendor)
	{
		return false;
	}

	if (!ValidateTradeDistance(Controller, *Session))
	{
		AuthorityCloseShop(Controller);
		return false;
	}

	ABTZBaseCharacter* Character = Cast<ABTZBaseCharacter>(Controller->GetPawn());
	UInventoryComponent* Inventory = Character ? Character->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (!Inventory)
	{
		return false;
	}

	FBTZShopTraderContext TraderContext;
	TraderContext.Inventory = Inventory;
	TraderContext.Trader = Character;
	TraderContext.Vendor = Session->Vendor;
	TraderContext.ShopDefinition = Session->ShopDefinition;
	TraderContext.LifetimeActorKey = ResolvePlayerSaveNetId(Controller);
	TraderContext.bRequireDistanceCheck = false;

	if (!AuthorityTraderBuyItem(TraderContext, RowId, Count))
	{
		return false;
	}

	Controller->Client_UpdateShopView(BuildClientView(Controller, *Session));
	return true;
}

bool UBTZShopSubsystem::AuthoritySellItems(
	ABTZPlayerController* Controller,
	const TArray<FBTZShopSellItemRequest>& SellRequests)
{
	if (!Controller || !Controller->HasAuthority() || SellRequests.Num() <= 0)
	{
		return false;
	}

	FBTZShopSession* Session = ActiveSessions.Find(Controller);
	if (!Session || !Session->ShopDefinition)
	{
		return false;
	}

	if (!ValidateTradeDistance(Controller, *Session))
	{
		AuthorityCloseShop(Controller);
		return false;
	}

	ABTZBaseCharacter* Character = Cast<ABTZBaseCharacter>(Controller->GetPawn());
	UInventoryComponent* Inventory = Character ? Character->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (!Inventory)
	{
		return false;
	}

	for (const FBTZShopSellItemRequest& Req : SellRequests)
	{
		if (!Inventory->ResolveItemFromNetDropLocation(Req.Location))
		{
			return false;
		}
	}

	FBTZShopTraderContext TraderContext;
	TraderContext.Inventory = Inventory;
	TraderContext.Trader = Character;
	TraderContext.Vendor = Session->Vendor;
	TraderContext.ShopDefinition = Session->ShopDefinition;
	TraderContext.bRequireDistanceCheck = false;

	if (!AuthorityTraderSellItems(TraderContext, SellRequests))
	{
		return false;
	}

	Controller->Client_UpdateShopView(BuildClientView(Controller, *Session));
	return true;
}

bool UBTZShopSubsystem::AuthorityBarterExchange(ABTZPlayerController* Controller, const FName RowId)
{
	if (!Controller || !Controller->HasAuthority() || RowId.IsNone())
	{
		return false;
	}

	FBTZShopSession* Session = ActiveSessions.Find(Controller);
	if (!Session || !Session->ShopDefinition || !Session->Vendor)
	{
		return false;
	}

	if (!ValidateTradeDistance(Controller, *Session))
	{
		AuthorityCloseShop(Controller);
		return false;
	}

	const FBTZShopBarterEntry* Entry = Session->ShopDefinition->FindBarterEntry(RowId);
	if (!Entry || !Entry->RequiredPickupBlueprintClass || !Entry->RewardPickupBlueprintClass)
	{
		return false;
	}

	FBTZNarrativeContext Context;
	Context.World = GetWorld();
	Context.Narrative = UBTZNarrativeSubsystem::Get(GetWorld());
	Context.InstigatorPlayer = Cast<ABTZBaseCharacter>(Controller->GetPawn());
	Context.DialogueTarget = Session->Vendor.Get();
	if (!UBTZNarrativeConditionLibrary::EvaluateAll(Context, Entry->AvailabilityConditions))
	{
		return false;
	}

	const FString PlayerNetId = ResolvePlayerSaveNetId(Controller);
	if (Entry->MaxExchangesPerPlayer > 0)
	{
		const int32 Done = GetLifetimePurchaseCount(PlayerNetId, Session->ShopDefinition->ShopId, RowId);
		if (Done >= Entry->MaxExchangesPerPlayer)
		{
			return false;
		}
	}

	ABTZBaseCharacter* Character = Cast<ABTZBaseCharacter>(Controller->GetPawn());
	UInventoryComponent* Inventory = Character ? Character->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (!Inventory)
	{
		return false;
	}

	if (BTZShopItemFactory::CountAvailableShopUnits(Inventory, Entry->RequiredPickupBlueprintClass) < Entry->RequiredCount)
	{
		return false;
	}

	if (!BTZShopItemFactory::AuthorityConsumeShopUnits(
		Inventory,
		Entry->RequiredPickupBlueprintClass,
		Entry->RequiredCount))
	{
		return false;
	}

	if (!AuthorityGrantShopItemFromPickup(Inventory, Entry->RewardPickupBlueprintClass, Entry->RewardCount))
	{
		return false;
	}

	if (Entry->MaxExchangesPerPlayer > 0)
	{
		AddLifetimePurchaseCount(PlayerNetId, Session->ShopDefinition->ShopId, RowId, 1);
	}

	if (Entry->OnExchangeEffects.Num() > 0)
	{
		UBTZNarrativeEffectLibrary::AuthorityApplyAll(Context, Entry->OnExchangeEffects, nullptr);
	}

	Inventory->PushInventoryReplicationNow();
	Controller->Client_UpdateShopView(BuildClientView(Controller, *Session));
	return true;
}
