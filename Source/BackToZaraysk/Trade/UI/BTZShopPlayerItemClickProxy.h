#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "BTZShopPlayerItemClickProxy.generated.h"

class UBTZShopWidget;
class UInventoryItemData;

UCLASS()
class BACKTOZARAYSK_API UBTZShopPlayerItemClickProxy : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TWeakObjectPtr<UBTZShopWidget> OwnerWidget;

	UPROPERTY()
	TWeakObjectPtr<UInventoryItemData> Item;

	UFUNCTION()
	void OnClicked();
};
