#pragma once

#include "CoreMinimal.h"
#include "BTZBotTradeTypes.generated.h"

class UInventoryItemData;

USTRUCT()
struct FBTZBotTradeBuyRequest
{
	GENERATED_BODY()

	UPROPERTY()
	FName RowId;

	UPROPERTY()
	int32 Count = 0;
};

USTRUCT()
struct FBTZBotTradePlan
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<TObjectPtr<UInventoryItemData>> ItemsToSell;

	UPROPERTY()
	TArray<FBTZBotTradeBuyRequest> BuyRequests;
};
