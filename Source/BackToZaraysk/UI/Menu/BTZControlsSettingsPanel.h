#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BTZControlsSettingsPanel.generated.h"

class UBTZSettingsSubsystem;

UCLASS()
class BACKTOZARAYSK_API UBTZControlsSettingsPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	void InitializePanel(UBTZSettingsSubsystem* InSettings, class UBTZSettingsMenuWidget* InOwnerMenu = nullptr);
	void RefreshRows();
	void HandleBindingRowClicked(int32 RowIndex);
	void HandleResetRow(int32 RowIndex);
	bool IsListeningForBinding() const { return bListening; }
	void CancelBindingListen();
	void NotifyConflictsChanged();

protected:
	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	struct FBindingRowState
	{
		FName Name;
		bool bIsAxis = false;
		float AxisScale = 1.f;
	};

	void EnsureBuilt();
	void RebuildRows();
	void StartListeningForRow(int32 RowIndex);
	void CancelListening();
	bool TryCaptureKey(const FKeyEvent& InKeyEvent);

	bool bBuilt = false;
	bool bListening = false;
	int32 ListeningRowIndex = INDEX_NONE;

	UPROPERTY()
	TObjectPtr<UBTZSettingsSubsystem> SettingsSubsystem = nullptr;

	TWeakObjectPtr<class UBTZSettingsMenuWidget> OwnerSettingsMenu;

	UPROPERTY()
	TObjectPtr<class UScrollBox> ScrollBox = nullptr;

	TArray<FBindingRowState> RowStates;

	UPROPERTY()
	TArray<TObjectPtr<class UTextBlock>> RowLabelWidgets;

	UPROPERTY()
	TArray<TObjectPtr<class UButton>> RowBindingButtons;

	UPROPERTY()
	TArray<TObjectPtr<class UButton>> RowResetButtons;

	UPROPERTY()
	TArray<TObjectPtr<class UTextBlock>> RowConflictWidgets;
};
