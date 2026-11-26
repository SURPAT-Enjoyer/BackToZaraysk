#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "BTZShopBarterClickProxy.generated.h"

class UBTZShopWidget;

UCLASS()
class BACKTOZARAYSK_API UBTZShopBarterClickProxy : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TWeakObjectPtr<UBTZShopWidget> OwnerWidget;

	UPROPERTY()
	FName RowId;

	UFUNCTION()
	void OnBarterClicked();
};
