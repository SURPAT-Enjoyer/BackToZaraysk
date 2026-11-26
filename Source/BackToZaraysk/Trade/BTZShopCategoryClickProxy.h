#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "BTZShopCategoryClickProxy.generated.h"

class UBTZShopWidget;

UCLASS()
class BACKTOZARAYSK_API UBTZShopCategoryClickProxy : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TWeakObjectPtr<UBTZShopWidget> OwnerWidget;

	UPROPERTY()
	FName Category;

	UFUNCTION()
	void OnCategoryClicked();
};
