#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BTZSettingsMenuWidget.generated.h"

class UBTZSettingsSubsystem;
class UBTZGraphicsSettingsPanel;
class UBTZControlsSettingsPanel;
class UBTZAudioSettingsPanel;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FBTZSettingsMenuBackRequested);

UCLASS()
class BACKTOZARAYSK_API UBTZSettingsMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UBTZSettingsMenuWidget(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(BlueprintAssignable, Category = "Menu")
	FBTZSettingsMenuBackRequested OnBackRequested;

protected:
	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	enum class ESettingsTab : uint8
	{
		Graphics,
		Controls,
		Audio,
	};

	void EnsureBuilt();
	void ShowTab(ESettingsTab Tab);
	void RefreshActivePanel();

public:
	void RefreshConflictWarning();

private:
	UFUNCTION()
	void HandleGraphicsTabClicked();

	UFUNCTION()
	void HandleControlsTabClicked();

	UFUNCTION()
	void HandleAudioTabClicked();

	UFUNCTION()
	void HandleApplyClicked();

	UFUNCTION()
	void HandleResetClicked();

	UFUNCTION()
	void HandleBackClicked();

	bool bBuilt = false;
	ESettingsTab ActiveTab = ESettingsTab::Graphics;

	UPROPERTY()
	TObjectPtr<UBTZSettingsSubsystem> SettingsSubsystem = nullptr;

	UPROPERTY()
	TObjectPtr<class UBorder> ContentHost = nullptr;

	UPROPERTY()
	TObjectPtr<UBTZGraphicsSettingsPanel> GraphicsPanel = nullptr;

	UPROPERTY()
	TObjectPtr<UBTZControlsSettingsPanel> ControlsPanel = nullptr;

	UPROPERTY()
	TObjectPtr<UBTZAudioSettingsPanel> AudioPanel = nullptr;

	UPROPERTY()
	TObjectPtr<class UButton> GraphicsTabButton = nullptr;

	UPROPERTY()
	TObjectPtr<class UButton> ControlsTabButton = nullptr;

	UPROPERTY()
	TObjectPtr<class UButton> AudioTabButton = nullptr;

	UPROPERTY()
	TObjectPtr<class UTextBlock> ConflictWarningText = nullptr;

	UPROPERTY()
	TObjectPtr<class UButton> ApplyButton = nullptr;
};
