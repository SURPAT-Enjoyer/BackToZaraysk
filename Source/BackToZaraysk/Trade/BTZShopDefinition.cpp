#include "BackToZaraysk/Trade/BTZShopDefinition.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"

const FBTZShopSaleEntry* UBTZShopDefinition::FindSaleEntry(const FName RowId) const
{
	if (RowId.IsNone())
	{
		return nullptr;
	}

	for (const FBTZShopSaleEntry& Entry : SaleStock)
	{
		if (Entry.RowId == RowId)
		{
			return &Entry;
		}
	}
	return nullptr;
}

const FBTZShopPurchaseEntry* UBTZShopDefinition::FindPurchaseEntry(const FName RowId) const
{
	if (RowId.IsNone())
	{
		return nullptr;
	}

	for (const FBTZShopPurchaseEntry& Entry : PurchaseStock)
	{
		if (Entry.RowId == RowId)
		{
			return &Entry;
		}
	}
	return nullptr;
}

const FBTZShopPurchaseEntry* UBTZShopDefinition::FindPurchaseEntryForPickup(
	const TSubclassOf<AActor> PickupClass) const
{
	if (!PickupClass)
	{
		return nullptr;
	}

	for (const FBTZShopPurchaseEntry& Entry : PurchaseStock)
	{
		if (Entry.PickupBlueprintClass == PickupClass)
		{
			return &Entry;
		}
	}
	return nullptr;
}

const FBTZShopBarterEntry* UBTZShopDefinition::FindBarterEntry(const FName RowId) const
{
	if (RowId.IsNone())
	{
		return nullptr;
	}

	for (const FBTZShopBarterEntry& Entry : BarterOffers)
	{
		if (Entry.RowId == RowId)
		{
			return &Entry;
		}
	}
	return nullptr;
}
