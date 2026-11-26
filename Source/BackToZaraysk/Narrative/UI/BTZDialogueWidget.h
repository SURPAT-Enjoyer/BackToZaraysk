#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BTZDialogueWidget.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FBTZDialogueAdvanceRequested);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBTZDialogueChoiceRequested, int32, ChoiceIndex);

UCLASS()
class BACKTOZARAYSK_API UBTZDialogueWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;

	void ApplyView(const FBTZDialogueClientView& View);
	void SetDialogueVisible(bool bVisible);
	void NotifyChoiceClicked(int32 ChoiceIndex);

	UPROPERTY(BlueprintAssignable, Category = "Narrative")
	FBTZDialogueAdvanceRequested OnAdvanceRequested;

	UPROPERTY(BlueprintAssignable, Category = "Narrative")
	FBTZDialogueChoiceRequested OnChoiceRequested;

private:
	void EnsureBuilt();

	bool bBuilt = false;

	void RebuildChoiceButtons();

	UFUNCTION()
	void HandleAdvanceClicked();

	UPROPERTY()
	TArray<TObjectPtr<class UBTZDialogueChoiceClickHandler>> ChoiceClickHandlers;

	UPROPERTY()
	TObjectPtr<class UBorder> RootBorder = nullptr;

	UPROPERTY()
	TObjectPtr<class UTextBlock> SpeakerText = nullptr;

	UPROPERTY()
	TObjectPtr<class UTextBlock> LineText = nullptr;

	UPROPERTY()
	TObjectPtr<class UVerticalBox> ChoiceBox = nullptr;

	UPROPERTY()
	TObjectPtr<class UButton> AdvanceButton = nullptr;

	UPROPERTY()
	TArray<TObjectPtr<class UButton>> ChoiceButtons;

	FBTZDialogueClientView CachedView;
};
