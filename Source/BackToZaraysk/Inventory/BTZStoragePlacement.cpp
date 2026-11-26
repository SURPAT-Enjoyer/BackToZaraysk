#include "BTZStoragePlacement.h"

#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"

bool FBTZStoragePlacement::TryPlaceInModStorage(
	UEquipModBaseItemData* Mod,
	UInventoryItemData* Item,
	UInventoryComponent* Inv)
{
	if (!Mod || !Item || !Mod->bHasAdditionalStorage)
	{
		return false;
	}

	auto GetGridSizes = [](const UEquipModBaseItemData* M) -> TArray<FIntPoint>
	{
		if (M->AdditionalGrids.Num() > 0)
		{
			return M->AdditionalGrids;
		}
		return {FIntPoint(FMath::Max(1, M->AdditionalGridSize.X), FMath::Max(1, M->AdditionalGridSize.Y))};
	};
	auto GetGridIdx = [](const UEquipModBaseItemData* M, const UInventoryItemData* It) -> int32
	{
		if (const int32* G = M->PersistentGridByItem.Find(It))
		{
			return *G;
		}
		if (const int32* G2 = M->StoredGridByItem.Find(It))
		{
			return *G2;
		}
		return 0;
	};
	auto IsFree = [&](int32 GridIdx, int32 X, int32 Y, int32 SX, int32 SY) -> bool
	{
		const TArray<FIntPoint> Grids = GetGridSizes(Mod);
		if (!Grids.IsValidIndex(GridIdx))
		{
			return false;
		}
		const FIntPoint GS(FMath::Max(1, Grids[GridIdx].X), FMath::Max(1, Grids[GridIdx].Y));
		if (X + SX > GS.X || Y + SY > GS.Y)
		{
			return false;
		}
		for (const TPair<TObjectPtr<UInventoryItemData>, FIntPoint>& Pair : Mod->StoredCellByItem)
		{
			UInventoryItemData* Other = Pair.Key;
			if (!Other || Other == Item)
			{
				continue;
			}
			if (GetGridIdx(Mod, Other) != GridIdx)
			{
				continue;
			}
			const bool bRot = Mod->PersistentRotByItem.Contains(Other) ? Mod->PersistentRotByItem[Other]
				: (Mod->StoredRotByItem.Contains(Other) ? Mod->StoredRotByItem[Other] : false);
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

	auto CommitPlacement = [&](int32 GridIdx, int32 X, int32 Y, bool bRot) -> bool
	{
		if (!Mod->PersistentStorage.Contains(Item))
		{
			Mod->PersistentStorage.Add(Item);
		}
		Mod->StoredCellByItem.Add(Item, FIntPoint(X, Y));
		Mod->PersistentCellByItem.Add(Item, FIntPoint(X, Y));
		Mod->StoredGridByItem.Add(Item, GridIdx);
		Mod->PersistentGridByItem.Add(Item, GridIdx);
		Mod->StoredRotByItem.Add(Item, bRot);
		Mod->PersistentRotByItem.Add(Item, bRot);
		bool bUpdatedRepRow = false;
		for (FRepPersistentStorageRow& Row : Mod->RepPersistentStorageRows)
		{
			if (Row.Item != Item)
			{
				continue;
			}
			Row.GridIdx = GridIdx;
			Row.CellX = X;
			Row.CellY = Y;
			Row.bRot = bRot;
			bUpdatedRepRow = true;
			break;
		}
		if (!bUpdatedRepRow)
		{
			FRepPersistentStorageRow NewRow;
			NewRow.Item = Item;
			NewRow.GridIdx = GridIdx;
			NewRow.CellX = X;
			NewRow.CellY = Y;
			NewRow.bRot = bRot;
			Mod->RepPersistentStorageRows.Add(NewRow);
		}
		if (Inv)
		{
			Inv->RegisterInventoryItemForReplication(Item);
		}
		return true;
	};

	const TArray<FIntPoint> Grids = GetGridSizes(Mod);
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
				if (IsFree(g, x, y, SX, SY))
				{
					return CommitPlacement(g, x, y, false);
				}
				if (Item->bRotatable)
				{
					SX = FMath::Max(1, Item->SizeInCellsY);
					SY = FMath::Max(1, Item->SizeInCellsX);
					if (IsFree(g, x, y, SX, SY))
					{
						return CommitPlacement(g, x, y, true);
					}
				}
			}
		}
	}
	return false;
}
