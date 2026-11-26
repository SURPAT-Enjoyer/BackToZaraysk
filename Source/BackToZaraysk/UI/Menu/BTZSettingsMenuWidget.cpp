#include "BackToZaraysk/UI/Menu/BTZSettingsMenuWidget.h"

#include "BackToZaraysk/Audio/BTZUIButtonSoundProxy.h"
#include "BackToZaraysk/Settings/BTZSettingsSubsystem.h"
#include "BackToZaraysk/UI/Menu/BTZAudioSettingsPanel.h"
#include "BackToZaraysk/UI/Menu/BTZControlsSettingsPanel.h"
#include "BackToZaraysk/UI/Menu/BTZGraphicsSettingsPanel.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"

namespace
{
	UButton* MakeSettingsButton(UWidgetTree* Tree, UUserWidget* AudioOwner, const FName& Name, const FText& Label)
	{
		if (!Tree)
		{
			return nullptr;
		}

		UButton* Button = Tree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
		if (!Button)
		{
			return nullptr;
		}

		Button->SetClickMethod(EButtonClickMethod::MouseDown);
		if (AudioOwner)
		{
			UBTZUIButtonSoundProxy* SoundProxy = NewObject<UBTZUIButtonSoundProxy>(AudioOwner);
			if (SoundProxy)
			{
				SoundProxy->WorldContext = AudioOwner;
				Button->OnClicked.AddDynamic(SoundProxy, &UBTZUIButtonSoundProxy::HandleButtonClicked);
			}
		}
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(*(Name.ToString() + TEXT("_Text"))));
		if (Text)
		{
			Text->SetText(Label);
			Text->SetJustification(ETextJustify::Center);
			Text->SetColorAndOpacity(FSlateColor(FLinearColor::White));
			Button->SetContent(Text);
		}
		return Button;
	}
}

UBTZSettingsMenuWidget::UBTZSettingsMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

void UBTZSettingsMenuWidget::NativeOnInitialized()
{
	EnsureBuilt();
	Super::NativeOnInitialized();
}

void UBTZSettingsMenuWidget::EnsureBuilt()
{
	if (bBuilt)
	{
		return;
	}

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("SettingsWidgetTree"));
	}

	if (UGameInstance* GI = GetGameInstance())
	{
		SettingsSubsystem = GI->GetSubsystem<UBTZSettingsSubsystem>();
		if (SettingsSubsystem)
		{
			SettingsSubsystem->BeginEdit();
		}
	}

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SettingsRoot"));
	WidgetTree->RootWidget = Root;

	UBorder* FullscreenBg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SettingsFullscreenBg"));
	FullscreenBg->SetBrushColor(FLinearColor(0.04f, 0.04f, 0.05f, 1.f));
	if (UCanvasPanelSlot* BgSlot = Root->AddChildToCanvas(FullscreenBg))
	{
		BgSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		BgSlot->SetOffsets(FMargin(0.f));
	}

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SettingsPanel"));
	Panel->SetBrushColor(FLinearColor(0.08f, 0.08f, 0.10f, 0.96f));
	if (UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PanelSlot->SetSize(FVector2D(520.f, 600.f));
		PanelSlot->SetZOrder(1);
	}

	UVerticalBox* MainBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SettingsVBox"));
	Panel->SetContent(MainBox);

	UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SettingsTitle"));
	Title->SetText(FText::FromString(TEXT("Настройки")));
	Title->SetJustification(ETextJustify::Center);
	Title->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	if (UVerticalBoxSlot* TitleSlot = MainBox->AddChildToVerticalBox(Title))
	{
		TitleSlot->SetPadding(FMargin(12.f, 12.f, 12.f, 12.f));
		TitleSlot->SetHorizontalAlignment(HAlign_Center);
	}

	UHorizontalBox* TabRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("TabRow"));
	if (UVerticalBoxSlot* TabRowSlot = MainBox->AddChildToVerticalBox(TabRow))
	{
		TabRowSlot->SetPadding(FMargin(16.f, 0.f, 16.f, 8.f));
		TabRowSlot->SetHorizontalAlignment(HAlign_Center);
	}

	GraphicsTabButton = MakeSettingsButton(WidgetTree, this, TEXT("GraphicsTab"), FText::FromString(TEXT("Графика")));
	ControlsTabButton = MakeSettingsButton(WidgetTree, this, TEXT("ControlsTab"), FText::FromString(TEXT("Управление")));
	AudioTabButton = MakeSettingsButton(WidgetTree, this, TEXT("AudioTab"), FText::FromString(TEXT("Звук")));
	if (GraphicsTabButton)
	{
		if (UHorizontalBoxSlot* GraphicsTabSlot = TabRow->AddChildToHorizontalBox(GraphicsTabButton))
		{
			GraphicsTabSlot->SetPadding(FMargin(4.f, 0.f));
		}
		GraphicsTabButton->OnClicked.AddDynamic(this, &UBTZSettingsMenuWidget::HandleGraphicsTabClicked);
	}
	if (ControlsTabButton)
	{
		if (UHorizontalBoxSlot* ControlsTabSlot = TabRow->AddChildToHorizontalBox(ControlsTabButton))
		{
			ControlsTabSlot->SetPadding(FMargin(4.f, 0.f));
		}
		ControlsTabButton->OnClicked.AddDynamic(this, &UBTZSettingsMenuWidget::HandleControlsTabClicked);
	}
	if (AudioTabButton)
	{
		if (UHorizontalBoxSlot* AudioTabSlot = TabRow->AddChildToHorizontalBox(AudioTabButton))
		{
			AudioTabSlot->SetPadding(FMargin(4.f, 0.f));
		}
		AudioTabButton->OnClicked.AddDynamic(this, &UBTZSettingsMenuWidget::HandleAudioTabClicked);
	}

	USizeBox* ContentSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ContentSize"));
	ContentSize->SetHeightOverride(420.f);
	ContentHost = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ContentHost"));
	ContentHost->SetBrushColor(FLinearColor(0.06f, 0.06f, 0.08f, 1.f));
	ContentSize->AddChild(ContentHost);
	if (UVerticalBoxSlot* ContentSlot = MainBox->AddChildToVerticalBox(ContentSize))
	{
		ContentSlot->SetPadding(FMargin(16.f, 0.f));
	}

	GraphicsPanel = CreateWidget<UBTZGraphicsSettingsPanel>(this, UBTZGraphicsSettingsPanel::StaticClass());
	ControlsPanel = CreateWidget<UBTZControlsSettingsPanel>(this, UBTZControlsSettingsPanel::StaticClass());
	AudioPanel = CreateWidget<UBTZAudioSettingsPanel>(this, UBTZAudioSettingsPanel::StaticClass());
	if (GraphicsPanel)
	{
		GraphicsPanel->InitializePanel(SettingsSubsystem);
	}
	if (ControlsPanel)
	{
		ControlsPanel->InitializePanel(SettingsSubsystem, this);
	}
	if (AudioPanel)
	{
		AudioPanel->InitializePanel(SettingsSubsystem);
	}

	ConflictWarningText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ConflictWarning"));
	if (ConflictWarningText)
	{
		ConflictWarningText->SetAutoWrapText(true);
		ConflictWarningText->SetJustification(ETextJustify::Center);
		ConflictWarningText->SetVisibility(ESlateVisibility::Collapsed);
		if (UVerticalBoxSlot* WarningSlot = MainBox->AddChildToVerticalBox(ConflictWarningText))
		{
			WarningSlot->SetPadding(FMargin(16.f, 0.f, 16.f, 4.f));
			WarningSlot->SetHorizontalAlignment(HAlign_Center);
		}
	}

	UHorizontalBox* FooterRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("FooterRow"));
	if (UVerticalBoxSlot* FooterSlot = MainBox->AddChildToVerticalBox(FooterRow))
	{
		FooterSlot->SetPadding(FMargin(16.f, 12.f));
		FooterSlot->SetHorizontalAlignment(HAlign_Center);
	}

	auto AddFooterButton = [&](UButton* Button)
	{
		if (Button && FooterRow)
		{
			USizeBox* SizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			SizeBox->SetMinDesiredHeight(40.f);
			SizeBox->SetWidthOverride(120.f);
			SizeBox->AddChild(Button);
			if (UHorizontalBoxSlot* FooterButtonSlot = FooterRow->AddChildToHorizontalBox(SizeBox))
			{
				FooterButtonSlot->SetPadding(FMargin(6.f, 0.f));
			}
		}
	};

	ApplyButton = MakeSettingsButton(WidgetTree, this, TEXT("ApplyButton"), FText::FromString(TEXT("Применить")));
	UButton* ResetButton = MakeSettingsButton(WidgetTree, this, TEXT("ResetButton"), FText::FromString(TEXT("Сбросить")));
	UButton* BackButton = MakeSettingsButton(WidgetTree, this, TEXT("BackButton"), FText::FromString(TEXT("Назад")));
	AddFooterButton(ApplyButton);
	AddFooterButton(ResetButton);
	AddFooterButton(BackButton);

	if (ApplyButton)
	{
		ApplyButton->OnClicked.AddDynamic(this, &UBTZSettingsMenuWidget::HandleApplyClicked);
	}
	if (ResetButton)
	{
		ResetButton->OnClicked.AddDynamic(this, &UBTZSettingsMenuWidget::HandleResetClicked);
	}
	if (BackButton)
	{
		BackButton->OnClicked.AddDynamic(this, &UBTZSettingsMenuWidget::HandleBackClicked);
	}

	ShowTab(ESettingsTab::Graphics);
	RefreshConflictWarning();
	bBuilt = true;
}

void UBTZSettingsMenuWidget::ShowTab(const ESettingsTab Tab)
{
	ActiveTab = Tab;
	RefreshActivePanel();
}

void UBTZSettingsMenuWidget::RefreshActivePanel()
{
	if (!ContentHost)
	{
		return;
	}

	ContentHost->ClearChildren();

	if (ActiveTab == ESettingsTab::Graphics && GraphicsPanel)
	{
		GraphicsPanel->InitializePanel(SettingsSubsystem);
		ContentHost->AddChild(GraphicsPanel);
	}
	else if (ActiveTab == ESettingsTab::Controls && ControlsPanel)
	{
		ControlsPanel->InitializePanel(SettingsSubsystem, this);
		ContentHost->AddChild(ControlsPanel);
	}
	else if (ActiveTab == ESettingsTab::Audio && AudioPanel)
	{
		AudioPanel->InitializePanel(SettingsSubsystem);
		ContentHost->AddChild(AudioPanel);
	}

	RefreshConflictWarning();
}

void UBTZSettingsMenuWidget::RefreshConflictWarning()
{
	const bool bControlsTab = ActiveTab == ESettingsTab::Controls;
	const bool bHasConflicts = SettingsSubsystem && SettingsSubsystem->HasPendingInputConflicts();
	const bool bShowWarning = bControlsTab && bHasConflicts;

	if (ConflictWarningText)
	{
		if (bShowWarning)
		{
			const int32 Count = SettingsSubsystem->GetPendingInputConflictCount();
			ConflictWarningText->SetVisibility(ESlateVisibility::HitTestInvisible);
			ConflictWarningText->SetText(FText::FromString(FString::Printf(
				TEXT("Есть конфликты клавиш (%d). Исправьте перед применением."), Count)));
			ConflictWarningText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.45f, 0.35f, 1.f)));
		}
		else
		{
			ConflictWarningText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	if (ApplyButton)
	{
		ApplyButton->SetIsEnabled(!bShowWarning);
	}
}

void UBTZSettingsMenuWidget::HandleGraphicsTabClicked()
{
	ShowTab(ESettingsTab::Graphics);
}

void UBTZSettingsMenuWidget::HandleControlsTabClicked()
{
	ShowTab(ESettingsTab::Controls);
}

void UBTZSettingsMenuWidget::HandleAudioTabClicked()
{
	ShowTab(ESettingsTab::Audio);
}

void UBTZSettingsMenuWidget::HandleApplyClicked()
{
	if (SettingsSubsystem && ActiveTab == ESettingsTab::Controls && SettingsSubsystem->HasPendingInputConflicts())
	{
		RefreshConflictWarning();
		return;
	}

	if (SettingsSubsystem)
	{
		SettingsSubsystem->ApplyAndSave();
	}
	if (GraphicsPanel)
	{
		GraphicsPanel->InitializePanel(SettingsSubsystem);
	}
	if (ControlsPanel)
	{
		ControlsPanel->RefreshRows();
	}
	if (AudioPanel)
	{
		AudioPanel->InitializePanel(SettingsSubsystem);
	}
	RefreshConflictWarning();
}

void UBTZSettingsMenuWidget::HandleResetClicked()
{
	if (!SettingsSubsystem)
	{
		return;
	}

	if (ActiveTab == ESettingsTab::Graphics)
	{
		SettingsSubsystem->ResetGraphicsToDefaults();
		if (GraphicsPanel)
		{
			GraphicsPanel->InitializePanel(SettingsSubsystem);
		}
	}
	else if (ActiveTab == ESettingsTab::Audio)
	{
		SettingsSubsystem->ResetAudioToDefaults();
		if (AudioPanel)
		{
			AudioPanel->InitializePanel(SettingsSubsystem);
		}
	}
	else
	{
		SettingsSubsystem->ResetInputToDefaults();
		if (ControlsPanel)
		{
			ControlsPanel->InitializePanel(SettingsSubsystem, this);
		}
	}
}

void UBTZSettingsMenuWidget::HandleBackClicked()
{
	if (SettingsSubsystem)
	{
		SettingsSubsystem->RevertPendingChanges();
	}
	OnBackRequested.Broadcast();
	RemoveFromParent();
}

FReply UBTZSettingsMenuWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		if (ControlsPanel && ControlsPanel->IsListeningForBinding())
		{
			ControlsPanel->CancelBindingListen();
			return FReply::Handled();
		}

		HandleBackClicked();
		return FReply::Handled();
	}

	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}
