#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BTZTalkPromptWidget.generated.h"

UCLASS()
class BACKTOZARAYSK_API UBTZTalkPromptWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;

	void SetTalkPromptVisible(bool bVisible);
	void UpdateTalkPrompt(bool bHasTarget, bool bTargetInRange, const FText& TargetName);

private:
	void EnsureBuilt();

	bool bBuilt = false;

	UPROPERTY()
	TObjectPtr<class UBorder> RootBorder = nullptr;

	UPROPERTY()
	TObjectPtr<class UTextBlock> ActionText = nullptr;

	UPROPERTY()
	TObjectPtr<class UTextBlock> TargetText = nullptr;
};
