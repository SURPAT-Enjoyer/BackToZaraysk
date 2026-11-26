#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InteractionPromptWidget.generated.h"

UCLASS()
class BACKTOZARAYSK_API UInteractionPromptWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    virtual void NativeConstruct() override;

    void SetPromptVisible(bool bVisible);
    /** SelectedChoice: 0=Pickup, 1=Open, 2=Details, 3=Heal */
    void UpdatePrompt(bool bCanPickup, bool bCanOpen, bool bCanDetails, bool bShowHeal, bool bCanHeal, int32 SelectedChoice);

private:
    void EnsureBuilt();

    bool bBuilt = false;

    UPROPERTY()
    TObjectPtr<class UBorder> RootBorder = nullptr;

    UPROPERTY()
    TObjectPtr<class UBorder> PickupRowBorder = nullptr;

    UPROPERTY()
    TObjectPtr<class UBorder> OpenRowBorder = nullptr;

    UPROPERTY()
    TObjectPtr<class UBorder> DetailsRowBorder = nullptr;

    UPROPERTY()
    TObjectPtr<class UBorder> HealRowBorder = nullptr;

    UPROPERTY()
    TObjectPtr<class UTextBlock> PickupText = nullptr;

    UPROPERTY()
    TObjectPtr<class UTextBlock> OpenText = nullptr;

    UPROPERTY()
    TObjectPtr<class UTextBlock> DetailsText = nullptr;

    UPROPERTY()
    TObjectPtr<class UTextBlock> HealText = nullptr;
};
