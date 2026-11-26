#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BTZCurrencyLibrary.generated.h"

class UInventoryComponent;
class UMoneyItemData;

UCLASS()
class BACKTOZARAYSK_API UBTZCurrencyLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	static int32 GetTotalCurrencyAmount(UInventoryComponent* Inventory, TSubclassOf<UMoneyItemData> CurrencyClass);

	static bool AuthorityTrySpendCurrency(
		UInventoryComponent* Inventory,
		TSubclassOf<UMoneyItemData> CurrencyClass,
		int32 Amount);

	static bool AuthorityAddCurrency(
		UInventoryComponent* Inventory,
		TSubclassOf<UMoneyItemData> CurrencyClass,
		int32 Amount);
};
