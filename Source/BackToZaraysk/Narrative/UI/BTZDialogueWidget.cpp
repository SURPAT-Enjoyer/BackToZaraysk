#include "BackToZaraysk/Narrative/UI/BTZDialogueWidget.h"

#include "BackToZaraysk/Audio/BTZUIButtonSoundProxy.h"
#include "BackToZaraysk/Narrative/UI/BTZDialogueChoiceClickHandler.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

void UBTZDialogueWidget::NativeConstruct()
{
	Super::NativeConstruct();
	EnsureBuilt();
}

void UBTZDialogueWidget::EnsureBuilt()
{
	if (bBuilt)
	{
		return;
	}

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	}

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("DialogueRoot"));
	WidgetTree->RootWidget = Root;

	RootBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("DialogueBorder"));
	RootBorder->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.05f, 0.92f));
	if (UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(RootBorder))
	{
		CanvasSlot->SetAnchors(FAnchors(0.5f, 1.f, 0.5f, 1.f));
		CanvasSlot->SetAlignment(FVector2D(0.5f, 1.f));
		CanvasSlot->SetPosition(FVector2D(0.f, -40.f));
		CanvasSlot->SetSize(FVector2D(720.f, 220.f));
		CanvasSlot->SetZOrder(13000);
	}

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DialogueVBox"));
	RootBorder->SetContent(Box);

	SpeakerText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SpeakerText"));
	LineText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("LineText"));
	ChoiceBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ChoiceBox"));
	AdvanceButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("AdvanceButton"));

	if (!SpeakerText || !LineText || !ChoiceBox || !AdvanceButton)
	{
		return;
	}

	SpeakerText->SetColorAndOpacity(FLinearColor(1.f, 0.85f, 0.25f, 1.f));
	LineText->SetAutoWrapText(true);
	LineText->SetWrappingPolicy(ETextWrappingPolicy::DefaultWrapping);

	UTextBlock* AdvanceLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("AdvanceLabel"));
	AdvanceLabel->SetText(FText::FromString(TEXT("Далее (F)")));
	AdvanceButton->SetContent(AdvanceLabel);
	if (UBTZUIButtonSoundProxy* AdvanceSound = NewObject<UBTZUIButtonSoundProxy>(this))
	{
		AdvanceSound->WorldContext = this;
		AdvanceButton->OnClicked.AddDynamic(AdvanceSound, &UBTZUIButtonSoundProxy::HandleButtonClicked);
	}
	AdvanceButton->OnClicked.AddDynamic(this, &UBTZDialogueWidget::HandleAdvanceClicked);

	auto AddRow = [&](UWidget* Child)
	{
		if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(Child))
		{
			S->SetPadding(FMargin(8.f, 4.f));
			S->SetHorizontalAlignment(HAlign_Fill);
		}
	};

	AddRow(SpeakerText);
	AddRow(LineText);
	AddRow(ChoiceBox);
	AddRow(AdvanceButton);

	bBuilt = true;
	SetDialogueVisible(false);
}

void UBTZDialogueWidget::ApplyView(const FBTZDialogueClientView& View)
{
	EnsureBuilt();
	CachedView = View;

	if (!View.bSessionActive)
	{
		SetDialogueVisible(false);
		return;
	}

	SetDialogueVisible(true);

	if (SpeakerText)
	{
		SpeakerText->SetText(View.SpeakerName);
	}
	if (LineText)
	{
		LineText->SetText(View.LineText);
	}

	if (ChoiceBox)
	{
		ChoiceBox->SetVisibility(View.bIsChoiceNode ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (AdvanceButton)
	{
		AdvanceButton->SetVisibility(
			!View.bIsChoiceNode ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}

	if (View.bIsChoiceNode)
	{
		RebuildChoiceButtons();
	}
}

void UBTZDialogueWidget::SetDialogueVisible(const bool bVisible)
{
	SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UBTZDialogueWidget::RebuildChoiceButtons()
{
	if (!ChoiceBox || !WidgetTree)
	{
		return;
	}

	ChoiceBox->ClearChildren();
	ChoiceButtons.Reset();
	ChoiceClickHandlers.Reset();

	for (int32 Index = 0; Index < CachedView.ChoiceTexts.Num(); ++Index)
	{
		UBorder* RowBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		RowBorder->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.08f));

		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Label->SetText(FText::FromString(FString::Printf(
			TEXT("%d) %s"),
			Index + 1,
			*CachedView.ChoiceTexts[Index].ToString())));
		Button->SetContent(Label);

		if (UBTZUIButtonSoundProxy* SoundProxy = NewObject<UBTZUIButtonSoundProxy>(this))
		{
			SoundProxy->WorldContext = this;
			Button->OnClicked.AddDynamic(SoundProxy, &UBTZUIButtonSoundProxy::HandleButtonClicked);
		}

		UBTZDialogueChoiceClickHandler* Handler = NewObject<UBTZDialogueChoiceClickHandler>(this);
		Handler->Widget = this;
		Handler->ChoiceIndex = Index;
		Button->OnClicked.AddDynamic(Handler, &UBTZDialogueChoiceClickHandler::OnClicked);
		ChoiceClickHandlers.Add(Handler);

		RowBorder->SetContent(Button);
		if (UVerticalBoxSlot* S = ChoiceBox->AddChildToVerticalBox(RowBorder))
		{
			S->SetPadding(FMargin(0.f, 2.f));
		}
		ChoiceButtons.Add(Button);
	}
}

void UBTZDialogueWidget::HandleAdvanceClicked()
{
	OnAdvanceRequested.Broadcast();
}

void UBTZDialogueWidget::NotifyChoiceClicked(const int32 ChoiceIndex)
{
	OnChoiceRequested.Broadcast(ChoiceIndex);
}
