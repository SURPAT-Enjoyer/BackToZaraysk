#include "BackToZaraysk/UI/BTZTravelCountdownWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"

UBTZTravelCountdownWidget::UBTZTravelCountdownWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(false);
}

void UBTZTravelCountdownWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	EnsureBuilt();
}

void UBTZTravelCountdownWidget::NativeConstruct()
{
	Super::NativeConstruct();
	EnsureBuilt();
}

void UBTZTravelCountdownWidget::EnsureBuilt()
{
	if (bBuilt)
	{
		return;
	}
	bBuilt = true;

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	}

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	Background = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Background"));
	Background->SetBrushColor(FLinearColor(0.05f, 0.55f, 0.12f, 0.92f));
	Background->SetPadding(FMargin(22.f, 10.f));

	CountdownText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CountdownText"));
	CountdownText->SetText(FText::FromString(TEXT("5")));
	CountdownText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	CountdownText->SetJustification(ETextJustify::Center);
	FSlateFontInfo Font = CountdownText->GetFont();
	Font.Size = 42;
	CountdownText->SetFont(Font);
	Background->SetContent(CountdownText);

	if (UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(Background))
	{
		CanvasSlot->SetAnchors(FAnchors(0.5f, 1.f, 0.5f, 1.f));
		CanvasSlot->SetAlignment(FVector2D(0.5f, 1.f));
		CanvasSlot->SetAutoSize(true);
		CanvasSlot->SetPosition(FVector2D(0.f, -48.f));
	}
}

void UBTZTravelCountdownWidget::SetSecondsRemaining(const float RemainingSec)
{
	EnsureBuilt();
	if (!CountdownText)
	{
		return;
	}

	const int32 SecondsLeft = FMath::Max(1, FMath::CeilToInt(RemainingSec));
	CountdownText->SetText(FText::AsNumber(SecondsLeft));
}
