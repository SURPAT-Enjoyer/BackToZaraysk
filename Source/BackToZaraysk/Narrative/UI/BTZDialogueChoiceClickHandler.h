#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "BTZDialogueChoiceClickHandler.generated.h"

class UBTZDialogueWidget;

UCLASS()
class BACKTOZARAYSK_API UBTZDialogueChoiceClickHandler : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TObjectPtr<UBTZDialogueWidget> Widget = nullptr;

	int32 ChoiceIndex = 0;

	UFUNCTION()
	void OnClicked();
};
