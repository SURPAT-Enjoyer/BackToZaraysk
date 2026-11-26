#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "InventoryJournalQuestPinHandler.generated.h"

class UInventoryWidget;

/** Связывает UCheckBox строки журнала с конкретным QuestId. */
UCLASS()
class BACKTOZARAYSK_API UInventoryJournalQuestPinHandler : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TObjectPtr<UInventoryWidget> Owner = nullptr;

	FName QuestId = NAME_None;

	UFUNCTION()
	void OnCheckChanged(bool bIsChecked);
};
