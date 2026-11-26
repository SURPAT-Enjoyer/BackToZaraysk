#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Settings/BTZGraphicsQualityTypes.h"
#include "Blueprint/UserWidget.h"
#include "BTZGraphicsSettingsPanel.generated.h"

class UBTZSettingsSubsystem;

UCLASS()
class BACKTOZARAYSK_API UBTZGraphicsSettingsPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	void InitializePanel(UBTZSettingsSubsystem* InSettings);
	void HandleQualityGroupChanged(EBTZGraphicsQualityGroup Group, const FString& SelectedItem, ESelectInfo::Type SelectionType);

protected:
	virtual void NativeOnInitialized() override;

private:
	struct FQualityComboRow
	{
		EBTZGraphicsQualityGroup Group = EBTZGraphicsQualityGroup::ViewDistance;
		TObjectPtr<class UComboBoxString> Combo = nullptr;
	};

	void EnsureBuilt();
	void RefreshFromSettings();
	void BindControls();
	void SetComboSelection(UComboBoxString* Combo, int32 Level) const;

	UFUNCTION()
	void HandleResolutionChanged(FString SelectedItem, ESelectInfo::Type SelectionType);

	UFUNCTION()
	void HandleWindowModeChanged(FString SelectedItem, ESelectInfo::Type SelectionType);

	UFUNCTION()
	void HandleOverallQualityChanged(FString SelectedItem, ESelectInfo::Type SelectionType);

	UFUNCTION()
	void HandleFpsLimitChanged(FString SelectedItem, ESelectInfo::Type SelectionType);

	UFUNCTION()
	void HandleVSyncChanged(bool bIsChecked);

	bool bBuilt = false;

	UPROPERTY()
	TObjectPtr<UBTZSettingsSubsystem> SettingsSubsystem = nullptr;

	UPROPERTY()
	TObjectPtr<class UScrollBox> ScrollBox = nullptr;

	UPROPERTY()
	TObjectPtr<class UComboBoxString> ResolutionCombo = nullptr;

	UPROPERTY()
	TObjectPtr<class UComboBoxString> WindowModeCombo = nullptr;

	UPROPERTY()
	TObjectPtr<class UComboBoxString> OverallQualityCombo = nullptr;

	UPROPERTY()
	TObjectPtr<class UComboBoxString> FpsLimitCombo = nullptr;

	UPROPERTY()
	TObjectPtr<class UCheckBox> VSyncCheckBox = nullptr;

	TArray<FQualityComboRow> QualityComboRows;
};
