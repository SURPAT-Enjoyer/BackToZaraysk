#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BTZJoinGameMenuWidget.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FBTZJoinGameMenuBackRequested);

UCLASS()
class BACKTOZARAYSK_API UBTZJoinGameMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UBTZJoinGameMenuWidget(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(BlueprintAssignable, Category = "Menu")
	FBTZJoinGameMenuBackRequested OnBackRequested;

protected:
	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void EnsureBuilt();

	UFUNCTION()
	void HandleConnectClicked();

	UFUNCTION()
	void HandleBackClicked();

	bool bBuilt = false;

	UPROPERTY()
	TObjectPtr<class UEditableTextBox> AddressTextBox = nullptr;

	UPROPERTY()
	TObjectPtr<class UTextBlock> StatusText = nullptr;

	UPROPERTY()
	TObjectPtr<class UButton> ConnectButton = nullptr;

	UPROPERTY()
	TObjectPtr<class UButton> BackButton = nullptr;
};
