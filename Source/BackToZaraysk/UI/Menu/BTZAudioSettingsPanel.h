#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Audio/BTZAudioTypes.h"
#include "Blueprint/UserWidget.h"
#include "BTZAudioSettingsPanel.generated.h"

class UBTZSettingsSubsystem;

UCLASS()
class BACKTOZARAYSK_API UBTZAudioSettingsPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	void InitializePanel(UBTZSettingsSubsystem* InSettings);

protected:
	virtual void NativeOnInitialized() override;

private:
	struct FAudioSliderRow
	{
		EBTZAudioBus Bus = EBTZAudioBus::Master;
		TObjectPtr<class USlider> Slider = nullptr;
		TObjectPtr<class UTextBlock> ValueText = nullptr;
	};

	void EnsureBuilt();
	void RefreshFromSettings();
	void BindControls();
	void SetSliderValue(USlider* Slider, float Value01) const;
	void UpdateValueLabel(const FAudioSliderRow& Row, float Value01) const;

	UFUNCTION()
	void HandleMasterVolumeChanged(float Value);

	UFUNCTION()
	void HandleMusicVolumeChanged(float Value);

	UFUNCTION()
	void HandleSFXVolumeChanged(float Value);

	UFUNCTION()
	void HandleUIVolumeChanged(float Value);

	UFUNCTION()
	void HandleDialogueVolumeChanged(float Value);

	void HandleBusVolumeChanged(EBTZAudioBus Bus, float Value);

	bool bBuilt = false;
	bool bRefreshing = false;

	UPROPERTY()
	TObjectPtr<UBTZSettingsSubsystem> SettingsSubsystem = nullptr;

	UPROPERTY()
	TObjectPtr<class UScrollBox> ScrollBox = nullptr;

	TArray<FAudioSliderRow> SliderRows;
};
