#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "BTZShopBuyClickProxy.generated.h"

class UBTZShopWidget;

UCLASS()
class BACKTOZARAYSK_API UBTZShopBuyClickProxy : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TWeakObjectPtr<UBTZShopWidget> OwnerWidget;

	UPROPERTY()
	FName RowId;

	UFUNCTION()
	void OnBuyClicked();
};
