#include "BackToZaraysk/Trade/BTZCurrencyLibrary.h"

#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "BackToZaraysk/Inventory/EquipmentSlotType.h"

namespace BTZCurrencyPrivate
{
	static bool MatchesCurrency(const UMoneyItemData* Money, const TSubclassOf<UMoneyItemData> CurrencyClass)
	{
		return Money && CurrencyClass && Money->IsA(CurrencyClass);
	}

	static void CollectMoneyStacks(
		UInventoryComponent* Inventory,
		const TSubclassOf<UMoneyItemData> CurrencyClass,
		TArray<UMoneyItemData*>& OutStacks)
	{
		if (!Inventory || !CurrencyClass)
		{
			return;
		}

		auto Consider = [&](const TArray<TObjectPtr<UInventoryItemData>>& Arr)
		{
			for (UInventoryItemData* Item : Arr)
			{
				if (UMoneyItemData* Money = Cast<UMoneyItemData>(Item))
				{
					if (MatchesCurrency(Money, CurrencyClass) && Money->CurrentStack > 0)
					{
						OutStacks.Add(Money);
					}
				}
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
			if (UMoneyItemData* Money = Cast<UMoneyItemData>(Pair.Key.Get()))
			{
				if (MatchesCurrency(Money, CurrencyClass) && Money->CurrentStack > 0)
				{
					OutStacks.AddUnique(Money);
				}
			}
		}

		const TArray<EEquipmentSlotType> Slots = {
			EEquipmentSlotType::Vest,
			EEquipmentSlotType::Backpack,
			EEquipmentSlotType::Belt,
			EEquipmentSlotType::Armor,
			EEquipmentSlotType::Helmet
		};
		for (const EEquipmentSlotType Slot : Slots)
		{
			if (UEquippableItemData* Eq = Inventory->GetEquippedItem(Slot))
			{
				const TArray<UInventoryItemData*> Items = Inventory->GetEquipmentStorageItems(Eq);
				for (UInventoryItemData* Item : Items)
				{
					if (UMoneyItemData* Money = Cast<UMoneyItemData>(Item))
					{
						if (MatchesCurrency(Money, CurrencyClass) && Money->CurrentStack > 0)
						{
							OutStacks.AddUnique(Money);
						}
					}
				}
			}
		}
	}

	static UMoneyItemData* FindStackWithRoom(
		UInventoryComponent* Inventory,
		const TSubclassOf<UMoneyItemData> CurrencyClass,
		const int32 PreferredMaxStack)
	{
		TArray<UMoneyItemData*> Stacks;
		CollectMoneyStacks(Inventory, CurrencyClass, Stacks);
		for (UMoneyItemData* Money : Stacks)
		{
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
	}
}

int32 UBTZCurrencyLibrary::GetTotalCurrencyAmount(
	UInventoryComponent* Inventory,
	const TSubclassOf<UMoneyItemData> CurrencyClass)
{
	TArray<UMoneyItemData*> Stacks;
	BTZCurrencyPrivate::CollectMoneyStacks(Inventory, CurrencyClass, Stacks);

	int32 Total = 0;
	for (const UMoneyItemData* Money : Stacks)
	{
		Total += Money->CurrentStack;
	}
	return Total;
}

bool UBTZCurrencyLibrary::AuthorityTrySpendCurrency(
	UInventoryComponent* Inventory,
	const TSubclassOf<UMoneyItemData> CurrencyClass,
	const int32 Amount)
{
	if (!Inventory || !Inventory->GetOwner() || !Inventory->GetOwner()->HasAuthority() || !CurrencyClass || Amount <= 0)
	{
		return Amount <= 0;
	}

	if (GetTotalCurrencyAmount(Inventory, CurrencyClass) < Amount)
	{
		return false;
	}

	TArray<UMoneyItemData*> Stacks;
	BTZCurrencyPrivate::CollectMoneyStacks(Inventory, CurrencyClass, Stacks);

	int32 Remaining = Amount;
	for (UMoneyItemData* Money : Stacks)
	{
		if (Remaining <= 0)
		{
			break;
		}

		const int32 Take = FMath::Min(Remaining, Money->CurrentStack);
		Money->CurrentStack -= Take;
		Remaining -= Take;

		if (Money->CurrentStack <= 0)
		{
			Inventory->RemoveFromAnyStorage(Money);
		}
	}

	if (Remaining == 0)
	{
		Inventory->PushInventoryReplicationNow();
		return true;
	}
	return false;
}

bool UBTZCurrencyLibrary::AuthorityAddCurrency(
	UInventoryComponent* Inventory,
	const TSubclassOf<UMoneyItemData> CurrencyClass,
	int32 Amount)
{
	if (!Inventory || !Inventory->GetOwner() || !Inventory->GetOwner()->HasAuthority() || !CurrencyClass || Amount <= 0)
	{
		return Amount <= 0;
	}

	const UMoneyItemData* CDO = CurrencyClass->GetDefaultObject<UMoneyItemData>();
	const int32 PreferredMaxStack = CDO ? FMath::Max(1, CDO->MaxStack) : 5000;

	while (Amount > 0)
	{
		UMoneyItemData* Target = BTZCurrencyPrivate::FindStackWithRoom(Inventory, CurrencyClass, PreferredMaxStack);
		if (Target)
		{
			const int32 MaxStack = FMath::Max(1, Target->MaxStack);
			const int32 Room = MaxStack - Target->CurrentStack;
			const int32 Add = FMath::Min(Amount, Room);
			Target->CurrentStack += Add;
			Amount -= Add;
			continue;
		}

		UMoneyItemData* NewMoney = NewObject<UMoneyItemData>(Inventory->GetOwner(), CurrencyClass);
		if (!NewMoney)
		{
			return false;
		}

		if (CDO)
		{
			NewMoney->CurrencyId = CDO->CurrencyId;
			NewMoney->MaxStack = CDO->MaxStack;
			NewMoney->DisplayName = CDO->DisplayName;
			NewMoney->Icon = CDO->Icon;
			NewMoney->WorldMesh = CDO->WorldMesh;
			NewMoney->AuthoritativePickupActorClass = CDO->AuthoritativePickupActorClass;
			NewMoney->WeightKg = CDO->WeightKg;
		}

		const int32 MaxStack = FMath::Max(1, NewMoney->MaxStack);
		const int32 Add = FMath::Min(Amount, MaxStack);
		NewMoney->CurrentStack = Add;
		Amount -= Add;

		if (!Inventory->AuthorityPlaceItem_ReloadPriority(NewMoney))
		{
			return false;
		}
	}

	Inventory->PushInventoryReplicationNow();
	return Amount <= 0;
}
