#include "BackToZaraysk/UI/Menu/BTZControlsSettingsPanel.h"

#include "BackToZaraysk/Settings/BTZInputBindingCatalog.h"
#include "BackToZaraysk/Settings/BTZSettingsSubsystem.h"
#include "BackToZaraysk/UI/Menu/BTZKeyBindingRowProxy.h"
#include "BackToZaraysk/UI/Menu/BTZSettingsMenuWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Input/Events.h"

void UBTZControlsSettingsPanel::NativeOnInitialized()
{
	EnsureBuilt();
	Super::NativeOnInitialized();
}

void UBTZControlsSettingsPanel::InitializePanel(UBTZSettingsSubsystem* InSettings, UBTZSettingsMenuWidget* InOwnerMenu)
{
	SettingsSubsystem = InSettings;
	OwnerSettingsMenu = InOwnerMenu;
	EnsureBuilt();
	RebuildRows();
}

void UBTZControlsSettingsPanel::EnsureBuilt()
{
	if (bBuilt)
	{
		return;
	}

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("ControlsWidgetTree"));
	}

	ScrollBox = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("ControlsScroll"));
	WidgetTree->RootWidget = ScrollBox;
	SetIsFocusable(true);
	bBuilt = true;
}

void UBTZControlsSettingsPanel::RebuildRows()
{
	if (!ScrollBox || !SettingsSubsystem)
	{
		return;
	}

	ScrollBox->ClearChildren();
	RowStates.Reset();
	RowLabelWidgets.Reset();
	RowBindingButtons.Reset();
	RowResetButtons.Reset();
	RowConflictWidgets.Reset();
	CancelListening();

	TArray<FBTZInputBindingDescriptor> Descriptors = FBTZInputBindingCatalog::GetDescriptors();
	Descriptors.Sort([](const FBTZInputBindingDescriptor& A, const FBTZInputBindingDescriptor& B)
	{
		return A.SortOrder < B.SortOrder;
	});

	int32 RowIndex = 0;
	for (const FBTZInputBindingDescriptor& Desc : Descriptors)
	{
		if (!Desc.bPlayerVisible)
		{
			continue;
		}

		FBindingRowState RowState;
		RowState.Name = Desc.Name;
		RowState.bIsAxis = Desc.bIsAxis;
		RowState.AxisScale = Desc.bIsAxis ? Desc.AxisScale : 1.f;
		RowStates.Add(RowState);

		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(
			UTextBlock::StaticClass(),
			*FString::Printf(TEXT("BindLabel_%d"), RowIndex));
		Label->SetText(Desc.DisplayName);
		Label->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.85f, 1.f)));
		ScrollBox->AddChild(Label);
		RowLabelWidgets.Add(Label);

		UButton* BindButton = WidgetTree->ConstructWidget<UButton>(
			UButton::StaticClass(),
			*FString::Printf(TEXT("BindButton_%d"), RowIndex));
		BindButton->SetClickMethod(EButtonClickMethod::MouseDown);

		UTextBlock* BindText = WidgetTree->ConstructWidget<UTextBlock>(
			UTextBlock::StaticClass(),
			*FString::Printf(TEXT("BindText_%d"), RowIndex));
		BindText->SetJustification(ETextJustify::Center);
		BindText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		BindButton->SetContent(BindText);

		UBTZKeyBindingRowProxy* BindProxy = NewObject<UBTZKeyBindingRowProxy>(this);
		BindProxy->OwnerPanel = this;
		BindProxy->RowIndex = RowIndex;
		BindProxy->bResetRow = false;
		BindButton->OnClicked.AddDynamic(BindProxy, &UBTZKeyBindingRowProxy::HandleClicked);

		ScrollBox->AddChild(BindButton);
		RowBindingButtons.Add(BindButton);

		UButton* ResetButton = WidgetTree->ConstructWidget<UButton>(
			UButton::StaticClass(),
			*FString::Printf(TEXT("ResetButton_%d"), RowIndex));
		ResetButton->SetClickMethod(EButtonClickMethod::MouseDown);
		UTextBlock* ResetText = WidgetTree->ConstructWidget<UTextBlock>(
			UTextBlock::StaticClass(),
			*FString::Printf(TEXT("ResetText_%d"), RowIndex));
		ResetText->SetText(FText::FromString(TEXT("Сброс")));
		ResetText->SetJustification(ETextJustify::Center);
		ResetText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		ResetButton->SetContent(ResetText);

		UBTZKeyBindingRowProxy* ResetProxy = NewObject<UBTZKeyBindingRowProxy>(this);
		ResetProxy->OwnerPanel = this;
		ResetProxy->RowIndex = RowIndex;
		ResetProxy->bResetRow = true;
		ResetButton->OnClicked.AddDynamic(ResetProxy, &UBTZKeyBindingRowProxy::HandleClicked);

		ScrollBox->AddChild(ResetButton);
		RowResetButtons.Add(ResetButton);

		UTextBlock* ConflictText = WidgetTree->ConstructWidget<UTextBlock>(
			UTextBlock::StaticClass(),
			*FString::Printf(TEXT("BindConflict_%d"), RowIndex));
		ConflictText->SetAutoWrapText(true);
		ConflictText->SetVisibility(ESlateVisibility::Collapsed);
		ScrollBox->AddChild(ConflictText);
		RowConflictWidgets.Add(ConflictText);

		++RowIndex;
	}

	RefreshRows();
}

void UBTZControlsSettingsPanel::HandleBindingRowClicked(const int32 RowIndex)
{
	if (bListening && ListeningRowIndex == RowIndex)
	{
		CancelListening();
	}
	else
	{
		StartListeningForRow(RowIndex);
	}
	RefreshRows();
}

void UBTZControlsSettingsPanel::NotifyConflictsChanged()
{
	if (UBTZSettingsMenuWidget* ParentSettings = OwnerSettingsMenu.Get())
	{
		ParentSettings->RefreshConflictWarning();
	}
}

void UBTZControlsSettingsPanel::HandleResetRow(const int32 RowIndex)
{
	if (!SettingsSubsystem || !RowStates.IsValidIndex(RowIndex))
	{
		return;
	}

	const FBindingRowState& Row = RowStates[RowIndex];
	if (Row.bIsAxis)
	{
		SettingsSubsystem->ResetPendingAxisToDefault(Row.Name, Row.AxisScale);
	}
	else
	{
		SettingsSubsystem->ResetPendingActionToDefault(Row.Name);
	}
	RefreshRows();
	NotifyConflictsChanged();
}

void UBTZControlsSettingsPanel::CancelBindingListen()
{
	CancelListening();
	RefreshRows();
}

void UBTZControlsSettingsPanel::RefreshRows()
{
	if (!SettingsSubsystem)
	{
		return;
	}

	for (int32 Index = 0; Index < RowStates.Num(); ++Index)
	{
		const FBindingRowState& Row = RowStates[Index];
		const FString Label = Row.bIsAxis
			? SettingsSubsystem->GetPrimaryAxisMappingLabel(Row.Name, Row.AxisScale)
			: SettingsSubsystem->GetPrimaryActionMappingLabel(Row.Name);

		if (!RowBindingButtons.IsValidIndex(Index))
		{
			continue;
		}

		UButton* Button = RowBindingButtons[Index];
		UTextBlock* Text = Button ? Cast<UTextBlock>(Button->GetContent()) : nullptr;
		if (!Text)
		{
			continue;
		}

		if (bListening && ListeningRowIndex == Index)
		{
			Text->SetText(FText::FromString(TEXT("Нажмите клавишу...")));
			Text->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.85f, 0.35f, 1.f)));
		}
		else
		{
			Text->SetText(FText::FromString(Label));
			const TArray<FString> Conflicts = SettingsSubsystem->GetRowConflictLabels(Row.Name, Row.bIsAxis, Row.AxisScale);
			if (Conflicts.IsEmpty())
			{
				Text->SetColorAndOpacity(FSlateColor(FLinearColor::White));
			}
			else
			{
				Text->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.45f, 0.35f, 1.f)));
			}
		}

		if (RowConflictWidgets.IsValidIndex(Index))
		{
			UTextBlock* ConflictText = RowConflictWidgets[Index];
			if (!ConflictText)
			{
				continue;
			}

			const TArray<FString> Conflicts = SettingsSubsystem->GetRowConflictLabels(Row.Name, Row.bIsAxis, Row.AxisScale);
			if (Conflicts.IsEmpty())
			{
				ConflictText->SetVisibility(ESlateVisibility::Collapsed);
			}
			else
			{
				ConflictText->SetVisibility(ESlateVisibility::HitTestInvisible);
				ConflictText->SetText(FText::FromString(FString::Printf(TEXT("Конфликт: %s"), *FString::Join(Conflicts, TEXT(", ")))));
				ConflictText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.45f, 0.35f, 1.f)));
			}
		}
	}
}

void UBTZControlsSettingsPanel::StartListeningForRow(const int32 RowIndex)
{
	bListening = true;
	ListeningRowIndex = RowIndex;
	RefreshRows();
	SetKeyboardFocus();
}

void UBTZControlsSettingsPanel::CancelListening()
{
	bListening = false;
	ListeningRowIndex = INDEX_NONE;
}

bool UBTZControlsSettingsPanel::TryCaptureKey(const FKeyEvent& InKeyEvent)
{
	if (!bListening || !SettingsSubsystem || !RowStates.IsValidIndex(ListeningRowIndex))
	{
		return false;
	}

	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape)
	{
		CancelListening();
		RefreshRows();
		return true;
	}

	if (Key == EKeys::LeftShift || Key == EKeys::RightShift
		|| Key == EKeys::LeftControl || Key == EKeys::RightControl
		|| Key == EKeys::LeftAlt || Key == EKeys::RightAlt)
	{
		return true;
	}

	const FBindingRowState& Row = RowStates[ListeningRowIndex];
	const bool bShift = InKeyEvent.IsShiftDown();
	const bool bCtrl = InKeyEvent.IsControlDown();
	const bool bAlt = InKeyEvent.IsAltDown();

	if (Row.bIsAxis)
	{
		FInputAxisKeyMapping Mapping;
		Mapping.AxisName = Row.Name;
		Mapping.Key = Key;
		Mapping.Scale = Row.AxisScale;
		SettingsSubsystem->SetPendingPrimaryAxisMapping(Row.Name, Row.AxisScale, Mapping);
	}
	else
	{
		FInputActionKeyMapping Mapping;
		Mapping.ActionName = Row.Name;
		Mapping.Key = Key;
		Mapping.bShift = bShift;
		Mapping.bCtrl = bCtrl;
		Mapping.bAlt = bAlt;
		SettingsSubsystem->SetPendingPrimaryActionMapping(Row.Name, Mapping);
	}

	CancelListening();
	RefreshRows();

	NotifyConflictsChanged();
	return true;
}

FReply UBTZControlsSettingsPanel::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (TryCaptureKey(InKeyEvent))
	{
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UBTZControlsSettingsPanel::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (TryCaptureKey(InKeyEvent))
	{
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}
