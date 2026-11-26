#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BTZPauseMenuWidget.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FBTZPauseMenuResumeRequested);

UCLASS()
class BACKTOZARAYSK_API UBTZPauseMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UBTZPauseMenuWidget(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(BlueprintAssignable, Category = "Menu")
	FBTZPauseMenuResumeRequested OnResumeRequested;

	bool IsSettingsOpen() const { return SettingsWidget != nullptr; }

	void CloseSettingsIfOpen();

	/** Обновить кнопки/адрес под текущий NetMode. */
	void RefreshNetworkSection();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void EnsureBuilt();

	UFUNCTION()
	void HandleResumeClicked();

	UFUNCTION()
	void HandleSaveClicked();

	UFUNCTION()
	void HandleOpenNetworkClicked();

	UFUNCTION()
	void HandleCopyAddressClicked();

	UFUNCTION()
	void HandleMainMenuClicked();

	UFUNCTION()
	void HandleSettingsClicked();

	UFUNCTION()
	void HandleSettingsClosed();

	UFUNCTION()
	void HandleQuitClicked();

	bool bBuilt = false;

	UPROPERTY()
	TObjectPtr<class UButton> ResumeButton = nullptr;

	UPROPERTY()
	TObjectPtr<class UButton> SaveButton = nullptr;

	UPROPERTY()
	TObjectPtr<class UButton> OpenNetworkButton = nullptr;

	UPROPERTY()
	TObjectPtr<class UButton> CopyAddressButton = nullptr;

	UPROPERTY()
	TObjectPtr<class UButton> MainMenuButton = nullptr;

	UPROPERTY()
	TObjectPtr<class UButton> SettingsButton = nullptr;

	UPROPERTY()
	TObjectPtr<class UButton> QuitButton = nullptr;

	UPROPERTY()
	TObjectPtr<class UTextBlock> NetworkStatusText = nullptr;

	UPROPERTY()
	TObjectPtr<class UBorder> MainPanel = nullptr;

	UPROPERTY()
	TObjectPtr<class UBTZSettingsMenuWidget> SettingsWidget = nullptr;
};
