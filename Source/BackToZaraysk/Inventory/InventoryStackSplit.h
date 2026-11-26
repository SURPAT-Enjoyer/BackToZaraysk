#pragma once

#include "CoreMinimal.h"

class UInventoryItemData;

namespace BTZInventoryStackSplit
{
	bool CanSplitStackItem(const UInventoryItemData* Item);
	bool CanMergeStackItems(const UInventoryItemData* Target, const UInventoryItemData* Source);
	bool GetStackCounts(const UInventoryItemData* Item, int32& OutCurrent, int32& OutMax);
	bool SetStackCount(UInventoryItemData* Item, int32 NewCount);

	/** Копия стака (патроны/деньги) с заданным CurrentStack. */
	UInventoryItemData* DuplicateStackItem(UObject* Outer, const UInventoryItemData* Source, int32 StackAmount);
}
