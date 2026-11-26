#include "BackToZaraysk/UI/Menu/BTZGraphicsSettingsPanel.h"

#include "BackToZaraysk/Settings/BTZGraphicsQualityTypes.h"
#include "BackToZaraysk/Settings/BTZSettingsSubsystem.h"
#include "BackToZaraysk/UI/Menu/BTZGraphicsQualityComboProxy.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CheckBox.h"
#include "Components/ComboBoxString.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

namespace
{
	const TArray<FString>& GetWindowModeLabels()
	{
		static const TArray<FString> Labels = {
			TEXT("Оконный"),
			TEXT("Безрамочный"),
			TEXT("Полный экран"),
		};
		return Labels;
	}

	const TArray<FString>& GetFpsLimitLabels()
	{
		static const TArray<FString> Labels = {
			TEXT("Без лимита"),
			TEXT("30"),
			TEXT("60"),
			TEXT("120"),
			TEXT("144"),
		};
		return Labels;
	}

	UComboBoxString* MakeLabeledCombo(
		UWidgetTree* Tree,
		UVerticalBox* Parent,
		const FName& Name,
		const FText& Label,
		const TArray<FString>& Options)
	{
		if (!Tree || !Parent)
		{
			return nullptr;
		}

		UTextBlock* LabelText = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(*(Name.ToString() + TEXT("_Label"))));
		if (LabelText)
		{
			LabelText->SetText(Label);
			LabelText->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.85f, 1.f)));
			if (UVerticalBoxSlot* LabelSlot = Parent->AddChildToVerticalBox(LabelText))
			{
				LabelSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 2.f));
			}
		}

		UComboBoxString* Combo = Tree->ConstructWidget<UComboBoxString>(UComboBoxString::StaticClass(), Name);
		if (Combo)
		{
			for (const FString& Option : Options)
			{
				Combo->AddOption(Option);
			}
			if (UVerticalBoxSlot* ComboSlot = Parent->AddChildToVerticalBox(Combo))
			{
				ComboSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
			}
		}
		return Combo;
	}

	UTextBlock* MakeSectionHeader(UWidgetTree* Tree, UVerticalBox* Parent, const FName& Name, const FText& Label)
	{
		if (!Tree || !Parent)
		{
			return nullptr;
		}

		UTextBlock* Header = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Header->SetText(Label);
		Header->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.95f, 0.95f, 1.f)));
		if (UVerticalBoxSlot* HeaderSlot = Parent->AddChildToVerticalBox(Header))
		{
			HeaderSlot->SetPadding(FMargin(0.f, 14.f, 0.f, 4.f));
		}
		return Header;
	}
}

void UBTZGraphicsSettingsPanel::NativeOnInitialized()
{
	EnsureBuilt();
	Super::NativeOnInitialized();
}

void UBTZGraphicsSettingsPanel::InitializePanel(UBTZSettingsSubsystem* InSettings)
{
	SettingsSubsystem = InSettings;
	EnsureBuilt();
	RefreshFromSettings();
}

void UBTZGraphicsSettingsPanel::EnsureBuilt()
{
	if (bBuilt)
	{
		return;
	}

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("GraphicsWidgetTree"));
	}

	ScrollBox = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("GraphicsScroll"));
	WidgetTree->RootWidget = ScrollBox;

	UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("GraphicsVBox"));
	ScrollBox->AddChild(Root);

	const TArray<FString>& QualityLevels = FBTZGraphicsQualityLibrary::GetQualityLevelLabels();

	MakeSectionHeader(WidgetTree, Root, TEXT("DisplayHeader"), FText::FromString(TEXT("Экран")));
	ResolutionCombo = MakeLabeledCombo(WidgetTree, Root, TEXT("ResolutionCombo"), FText::FromString(TEXT("Разрешение")), {});
	WindowModeCombo = MakeLabeledCombo(WidgetTree, Root, TEXT("WindowModeCombo"), FText::FromString(TEXT("Режим окна")), GetWindowModeLabels());
	FpsLimitCombo = MakeLabeledCombo(WidgetTree, Root, TEXT("FpsLimitCombo"), FText::FromString(TEXT("Лимит FPS")), GetFpsLimitLabels());

	UTextBlock* VSyncLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("VSyncLabel"));
	if (VSyncLabel)
	{
		VSyncLabel->SetText(FText::FromString(TEXT("Вертикальная синхронизация")));
		VSyncLabel->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.85f, 1.f)));
		if (UVerticalBoxSlot* LabelSlot = Root->AddChildToVerticalBox(VSyncLabel))
		{
			LabelSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 2.f));
		}
	}

	VSyncCheckBox = WidgetTree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass(), TEXT("VSyncCheckBox"));
	if (VSyncCheckBox)
	{
		if (UVerticalBoxSlot* CheckSlot = Root->AddChildToVerticalBox(VSyncCheckBox))
		{
			CheckSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
		}
	}

	MakeSectionHeader(WidgetTree, Root, TEXT("QualityHeader"), FText::FromString(TEXT("Качество")));
	OverallQualityCombo = MakeLabeledCombo(
		WidgetTree,
		Root,
		TEXT("OverallQualityCombo"),
		FText::FromString(TEXT("Общее качество")),
		QualityLevels);

	MakeSectionHeader(WidgetTree, Root, TEXT("DetailQualityHeader"), FText::FromString(TEXT("Детальные настройки")));

	int32 RowIndex = 0;
	for (const FBTZGraphicsQualityGroupDescriptor& Desc : FBTZGraphicsQualityLibrary::GetGroupDescriptors())
	{
		const FName ComboName = FName(*FString::Printf(TEXT("QualityCombo_%d"), RowIndex));
		UComboBoxString* Combo = MakeLabeledCombo(
			WidgetTree,
			Root,
			ComboName,
			FText::FromString(Desc.DisplayName),
			QualityLevels);

		if (Combo)
		{
			UBTZGraphicsQualityComboProxy* Proxy = NewObject<UBTZGraphicsQualityComboProxy>(this);
			Proxy->OwnerPanel = this;
			Proxy->QualityGroup = Desc.Group;
			Combo->OnSelectionChanged.AddDynamic(Proxy, &UBTZGraphicsQualityComboProxy::HandleSelectionChanged);

			FQualityComboRow Row;
			Row.Group = Desc.Group;
			Row.Combo = Combo;
			QualityComboRows.Add(Row);
		}

		++RowIndex;
	}

	BindControls();
	bBuilt = true;
}

void UBTZGraphicsSettingsPanel::BindControls()
{
	if (ResolutionCombo)
	{
		ResolutionCombo->OnSelectionChanged.AddDynamic(this, &UBTZGraphicsSettingsPanel::HandleResolutionChanged);
	}
	if (WindowModeCombo)
	{
		WindowModeCombo->OnSelectionChanged.AddDynamic(this, &UBTZGraphicsSettingsPanel::HandleWindowModeChanged);
	}
	if (OverallQualityCombo)
	{
		OverallQualityCombo->OnSelectionChanged.AddDynamic(this, &UBTZGraphicsSettingsPanel::HandleOverallQualityChanged);
	}
	if (FpsLimitCombo)
	{
		FpsLimitCombo->OnSelectionChanged.AddDynamic(this, &UBTZGraphicsSettingsPanel::HandleFpsLimitChanged);
	}
	if (VSyncCheckBox)
	{
		VSyncCheckBox->OnCheckStateChanged.AddDynamic(this, &UBTZGraphicsSettingsPanel::HandleVSyncChanged);
	}
}

void UBTZGraphicsSettingsPanel::SetComboSelection(UComboBoxString* Combo, const int32 Level) const
{
	if (Combo)
	{
		Combo->SetSelectedOption(FBTZGraphicsQualityLibrary::QualityLevelToLabel(Level));
	}
}

void UBTZGraphicsSettingsPanel::RefreshFromSettings()
{
	if (!SettingsSubsystem)
	{
		return;
	}

	if (ResolutionCombo)
	{
		ResolutionCombo->ClearOptions();
		const TArray<FString> Resolutions = SettingsSubsystem->GetSupportedResolutionStrings();
		for (const FString& Item : Resolutions)
		{
			ResolutionCombo->AddOption(Item);
		}

		const FIntPoint Current = SettingsSubsystem->GetPendingGraphics().Resolution;
		const FString CurrentLabel = FString::Printf(TEXT("%d x %d"), Current.X, Current.Y);
		if (ResolutionCombo->FindOptionIndex(CurrentLabel) == INDEX_NONE)
		{
			ResolutionCombo->AddOption(CurrentLabel);
		}
		ResolutionCombo->SetSelectedOption(CurrentLabel);
	}

	const FBTZPendingGraphicsSettings& Gfx = SettingsSubsystem->GetPendingGraphics();

	if (WindowModeCombo)
	{
		switch (Gfx.WindowMode)
		{
		case EWindowMode::Windowed: WindowModeCombo->SetSelectedOption(TEXT("Оконный")); break;
		case EWindowMode::Fullscreen: WindowModeCombo->SetSelectedOption(TEXT("Полный экран")); break;
		default: WindowModeCombo->SetSelectedOption(TEXT("Безрамочный")); break;
		}
	}

	SetComboSelection(OverallQualityCombo, Gfx.OverallQuality);

	for (const FQualityComboRow& Row : QualityComboRows)
	{
		SetComboSelection(Row.Combo, SettingsSubsystem->GetPendingQualityLevel(Row.Group));
	}

	if (FpsLimitCombo)
	{
		const float Limit = Gfx.FrameRateLimit;
		if (Limit <= 0.f) FpsLimitCombo->SetSelectedOption(TEXT("Без лимита"));
		else if (FMath::IsNearlyEqual(Limit, 30.f)) FpsLimitCombo->SetSelectedOption(TEXT("30"));
		else if (FMath::IsNearlyEqual(Limit, 60.f)) FpsLimitCombo->SetSelectedOption(TEXT("60"));
		else if (FMath::IsNearlyEqual(Limit, 120.f)) FpsLimitCombo->SetSelectedOption(TEXT("120"));
		else if (FMath::IsNearlyEqual(Limit, 144.f)) FpsLimitCombo->SetSelectedOption(TEXT("144"));
		else FpsLimitCombo->SetSelectedOption(TEXT("Без лимита"));
	}

	if (VSyncCheckBox)
	{
		VSyncCheckBox->SetIsChecked(Gfx.bVSync);
	}
}

void UBTZGraphicsSettingsPanel::HandleResolutionChanged(FString SelectedItem, ESelectInfo::Type SelectionType)
{
	if (!SettingsSubsystem || SelectionType == ESelectInfo::Direct)
	{
		return;
	}

	FString Left;
	FString Right;
	if (SelectedItem.Split(TEXT(" x "), &Left, &Right))
	{
		const FIntPoint Resolution(FCString::Atoi(*Left), FCString::Atoi(*Right));
		const int32 Index = SettingsSubsystem->GetResolutionIndex(Resolution);
		if (Index != INDEX_NONE)
		{
			SettingsSubsystem->SetPendingResolutionByIndex(Index);
		}
		else
		{
			SettingsSubsystem->SetPendingResolution(Resolution);
		}
	}
}

void UBTZGraphicsSettingsPanel::HandleWindowModeChanged(FString SelectedItem, ESelectInfo::Type SelectionType)
{
	if (!SettingsSubsystem || SelectionType == ESelectInfo::Direct)
	{
		return;
	}

	if (SelectedItem == TEXT("Оконный"))
	{
		SettingsSubsystem->SetPendingWindowMode(EWindowMode::Windowed);
	}
	else if (SelectedItem == TEXT("Полный экран"))
	{
		SettingsSubsystem->SetPendingWindowMode(EWindowMode::Fullscreen);
	}
	else
	{
		SettingsSubsystem->SetPendingWindowMode(EWindowMode::WindowedFullscreen);
	}
}

void UBTZGraphicsSettingsPanel::HandleOverallQualityChanged(FString SelectedItem, ESelectInfo::Type SelectionType)
{
	if (!SettingsSubsystem || SelectionType == ESelectInfo::Direct)
	{
		return;
	}

	const int32 Level = FBTZGraphicsQualityLibrary::QualityLevelFromLabel(SelectedItem);
	SettingsSubsystem->SetPendingOverallQuality(Level);
	RefreshFromSettings();
}

void UBTZGraphicsSettingsPanel::HandleQualityGroupChanged(
	const EBTZGraphicsQualityGroup Group,
	const FString& SelectedItem,
	const ESelectInfo::Type SelectionType)
{
	if (!SettingsSubsystem || SelectionType == ESelectInfo::Direct)
	{
		return;
	}

	SettingsSubsystem->SetPendingQualityLevel(Group, FBTZGraphicsQualityLibrary::QualityLevelFromLabel(SelectedItem));
}

void UBTZGraphicsSettingsPanel::HandleFpsLimitChanged(FString SelectedItem, ESelectInfo::Type SelectionType)
{
	if (!SettingsSubsystem || SelectionType == ESelectInfo::Direct)
	{
		return;
	}

	float Limit = 0.f;
	if (SelectedItem == TEXT("30")) Limit = 30.f;
	else if (SelectedItem == TEXT("60")) Limit = 60.f;
	else if (SelectedItem == TEXT("120")) Limit = 120.f;
	else if (SelectedItem == TEXT("144")) Limit = 144.f;
	SettingsSubsystem->SetPendingFrameRateLimit(Limit);
}

void UBTZGraphicsSettingsPanel::HandleVSyncChanged(const bool bIsChecked)
{
	if (SettingsSubsystem)
	{
		SettingsSubsystem->SetPendingVSync(bIsChecked);
	}
}
