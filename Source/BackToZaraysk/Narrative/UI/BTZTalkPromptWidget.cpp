#include "BackToZaraysk/Narrative/UI/BTZTalkPromptWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

void UBTZTalkPromptWidget::NativeConstruct()
{
	Super::NativeConstruct();
	EnsureBuilt();
}

void UBTZTalkPromptWidget::EnsureBuilt()
{
	if (bBuilt)
	{
		return;
	}

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	}

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("TalkPromptRoot"));
	WidgetTree->RootWidget = Root;

	RootBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TalkPromptBorder"));
	RootBorder->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.02f, 0.88f));
	if (UCanvasPanelSlot* BoxSlot = Root->AddChildToCanvas(RootBorder))
	{
		BoxSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
		BoxSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		BoxSlot->SetPosition(FVector2D(0.f, 0.f));
		BoxSlot->SetSize(FVector2D(220.f, 64.f));
		BoxSlot->SetZOrder(150000);
	}

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TalkPromptVBox"));
	RootBorder->SetContent(Box);

	ActionText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TalkActionText"));
	TargetText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TalkTargetText"));
	if (!ActionText || !TargetText)
	{
		return;
	}

	ActionText->SetText(FText::FromString(TEXT("Говорить [F]")));
	TargetText->SetText(FText::GetEmpty());

	auto AddRow = [&](UWidget* Child)
	{
		if (UVerticalBoxSlot* Slot = Box->AddChildToVerticalBox(Child))
		{
			Slot->SetHorizontalAlignment(HAlign_Center);
			Slot->SetPadding(FMargin(8.f, 2.f));
		}
	};
	AddRow(ActionText);
	AddRow(TargetText);

	bBuilt = true;
	SetTalkPromptVisible(true);
}

void UBTZTalkPromptWidget::SetTalkPromptVisible(const bool bVisible)
{
	EnsureBuilt();
	SetVisibility(bVisible ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

void UBTZTalkPromptWidget::UpdateTalkPrompt(
	const bool bHasTarget,
	const bool bTargetInRange,
	const FText& TargetName)
{
	EnsureBuilt();
	if (!ActionText || !TargetText)
	{
		return;
	}

	const FLinearColor Active = FLinearColor(1.f, 0.85f, 0.25f, 1.f);
	const FLinearColor Idle = FLinearColor(0.92f, 0.92f, 0.92f, 0.95f);
	const FLinearColor Dim = FLinearColor(0.55f, 0.55f, 0.55f, 0.85f);

	ActionText->SetColorAndOpacity(bTargetInRange ? Active : Idle);
	TargetText->SetVisibility(bHasTarget ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	TargetText->SetText(bHasTarget ? TargetName : FText::GetEmpty());
	TargetText->SetColorAndOpacity(bTargetInRange ? Idle : Dim);
}
