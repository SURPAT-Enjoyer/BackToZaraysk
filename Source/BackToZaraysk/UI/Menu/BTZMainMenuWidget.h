#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BTZMainMenuWidget.generated.h"

UCLASS()
class BACKTOZARAYSK_API UBTZMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UBTZMainMenuWidget(const FObjectInitializer& ObjectInitializer);

	virtual void NativeOnInitialized() override;

	virtual void NativeConstruct() override;

	void RefreshContinueButton();

private:
	void EnsureBuilt();

	UFUNCTION()
	void HandleNewGameClicked();

	UFUNCTION()
	void HandleContinueClicked();

	UFUNCTION()
	void HandleNewGameMenuClosed();

	UFUNCTION()
	void HandleMultiplayerClicked();

	UFUNCTION()
	void HandleJoinGameMenuClosed();

	UFUNCTION()
	void HandleQuitClicked();

	UFUNCTION()
	void HandleSettingsClicked();

	UFUNCTION()
	void HandleSettingsClosed();

	bool bBuilt = false;

	UPROPERTY()
	TObjectPtr<class UButton> NewGameButton = nullptr;

	UPROPERTY()
	TObjectPtr<class UButton> ContinueButton = nullptr;

	UPROPERTY()
	TObjectPtr<class UButton> MultiplayerButton = nullptr;

	UPROPERTY()
	TObjectPtr<class UButton> SettingsButton = nullptr;

	UPROPERTY()
	TObjectPtr<class UButton> QuitButton = nullptr;

	UPROPERTY()
	TObjectPtr<class UBorder> MainPanel = nullptr;

	UPROPERTY()
	TObjectPtr<class UBTZSettingsMenuWidget> SettingsWidget = nullptr;

	UPROPERTY()
	TObjectPtr<class UBTZNewGameMenuWidget> NewGameMenuWidget = nullptr;

	UPROPERTY()
	TObjectPtr<class UBTZJoinGameMenuWidget> JoinGameMenuWidget = nullptr;
};
