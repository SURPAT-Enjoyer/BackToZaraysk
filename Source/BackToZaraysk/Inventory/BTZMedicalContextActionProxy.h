#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "BackToZaraysk/Health/BTZHealthComponent.h"
#include "BTZMedicalContextActionProxy.generated.h"

class UInventoryItemData;
class UInventoryItemWidget;

UCLASS()
class BACKTOZARAYSK_API UBTZMedicalContextActionProxy : public UObject
{
	GENERATED_BODY()

public:
	void Init(UInventoryItemWidget* InOwnerWidget, UInventoryItemData* InItem, EBTZBodyPart InPart);

	UFUNCTION()
	void HandleClicked();

private:
	UPROPERTY()
	TObjectPtr<UInventoryItemWidget> OwnerWidget = nullptr;

	UPROPERTY()
	TObjectPtr<UInventoryItemData> Item = nullptr;

	UPROPERTY()
	EBTZBodyPart Part = EBTZBodyPart::Stomach;
};

