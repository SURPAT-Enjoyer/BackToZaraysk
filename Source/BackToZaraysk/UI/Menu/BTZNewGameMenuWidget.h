#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BTZNewGameMenuWidget.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FBTZNewGameMenuBackRequested);

UCLASS()
class BACKTOZARAYSK_API UBTZNewGameMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UBTZNewGameMenuWidget(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(BlueprintAssignable, Category = "Menu")
	FBTZNewGameMenuBackRequested OnBackRequested;

protected:
	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void EnsureBuilt();

	UFUNCTION()
	void HandleTestLevelClicked();

	UFUNCTION()
	void HandleDemoLevelClicked();

	UFUNCTION()
	void HandleBackClicked();

	bool bBuilt = false;

	UPROPERTY()
	TObjectPtr<class UButton> TestLevelButton = nullptr;

	UPROPERTY()
	TObjectPtr<class UButton> DemoLevelButton = nullptr;

	UPROPERTY()
	TObjectPtr<class UButton> BackButton = nullptr;
};
