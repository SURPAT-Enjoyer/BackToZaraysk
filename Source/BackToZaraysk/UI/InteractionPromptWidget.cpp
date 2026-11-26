#include "BackToZaraysk/UI/InteractionPromptWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"

void UInteractionPromptWidget::NativeConstruct()
{
    Super::NativeConstruct();
    EnsureBuilt();
}

void UInteractionPromptWidget::EnsureBuilt()
{
    if (bBuilt)
    {
        return;
    }

    if (!WidgetTree)
    {
        WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
    }

    UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
    WidgetTree->RootWidget = Root;

    RootBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PromptRootBorder"));
    if (!RootBorder) return;
    RootBorder->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.02f, 0.85f));

    if (UCanvasPanelSlot* BoxSlot = Root->AddChildToCanvas(RootBorder))
    {
        BoxSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
        BoxSlot->SetAlignment(FVector2D(0.5f, 0.5f));
        BoxSlot->SetPosition(FVector2D(0.f, 120.f));
        BoxSlot->SetSize(FVector2D(140.f, 88.f));
        BoxSlot->SetZOrder(100000);
    }

    UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PromptBox"));
    if (!Box) return;
    RootBorder->SetContent(Box);

    PickupRowBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PickupRowBorder"));
    OpenRowBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("OpenRowBorder"));
    DetailsRowBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("DetailsRowBorder"));
    HealRowBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HealRowBorder"));
    if (!PickupRowBorder || !OpenRowBorder || !DetailsRowBorder || !HealRowBorder) return;

    PickupRowBorder->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.10f));
    OpenRowBorder->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.10f));
    DetailsRowBorder->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.10f));
    HealRowBorder->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.10f));

    PickupText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PickupText"));
    OpenText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("OpenText"));
    DetailsText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("DetailsText"));
    HealText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HealText"));
    if (!PickupText || !OpenText || !DetailsText || !HealText) return;

    PickupText->SetText(FText::FromString(TEXT("Поднять")));
    OpenText->SetText(FText::FromString(TEXT("Открыть")));
    DetailsText->SetText(FText::FromString(TEXT("Подробно")));
    HealText->SetText(FText::FromString(TEXT("Лечить")));

    PickupRowBorder->SetContent(PickupText);
    OpenRowBorder->SetContent(OpenText);
    DetailsRowBorder->SetContent(DetailsText);
    HealRowBorder->SetContent(HealText);

    auto AddRow = [&](UBorder* Row)
    {
        if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(Row))
        {
            S->SetHorizontalAlignment(HAlign_Fill);
            S->SetPadding(FMargin(3.f, 2.f, 3.f, 2.f));
        }
    };
    AddRow(PickupRowBorder);
    AddRow(OpenRowBorder);
    AddRow(DetailsRowBorder);
    AddRow(HealRowBorder);

    bBuilt = true;
    SetPromptVisible(false);
}

void UInteractionPromptWidget::SetPromptVisible(bool bVisible)
{
    EnsureBuilt();
    SetVisibility(bVisible ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

void UInteractionPromptWidget::UpdatePrompt(
    const bool bCanPickup,
    const bool bCanOpen,
    const bool bCanDetails,
    const bool bShowHeal,
    const bool bCanHeal,
    const int32 SelectedChoice)
{
    EnsureBuilt();
    if (!PickupText || !OpenText || !DetailsText || !HealText
        || !PickupRowBorder || !OpenRowBorder || !DetailsRowBorder || !HealRowBorder)
    {
        return;
    }

    const FLinearColor Active = FLinearColor(1.f, 1.f, 1.f, 1.f);
    const FLinearColor Inactive = FLinearColor(0.45f, 0.45f, 0.45f, 0.9f);
    const FLinearColor Selected = FLinearColor(1.0f, 0.85f, 0.25f, 1.f);
    const FLinearColor RowNormal = FLinearColor(1.f, 1.f, 1.f, 0.10f);
    const FLinearColor RowSelected = FLinearColor(0.20f, 0.20f, 0.20f, 0.95f);

    PickupText->SetVisibility(bCanPickup ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    PickupRowBorder->SetVisibility(bCanPickup ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    OpenText->SetVisibility(bCanOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    OpenRowBorder->SetVisibility(bCanOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    DetailsText->SetVisibility(bCanDetails ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    DetailsRowBorder->SetVisibility(bCanDetails ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    HealText->SetVisibility(bShowHeal ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    HealRowBorder->SetVisibility(bShowHeal ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

    const bool bPickupSelected = (SelectedChoice == 0);
    const bool bOpenSelected = (SelectedChoice == 1);
    const bool bDetailsSelected = (SelectedChoice == 2);
    const bool bHealSelected = (SelectedChoice == 3);

    PickupText->SetColorAndOpacity(bCanPickup ? (bPickupSelected ? Selected : Active) : Inactive);
    OpenText->SetColorAndOpacity(bCanOpen ? (bOpenSelected ? Selected : Active) : Inactive);
    DetailsText->SetColorAndOpacity(bCanDetails ? (bDetailsSelected ? Selected : Active) : Inactive);
    HealText->SetColorAndOpacity(bCanHeal ? (bHealSelected ? Selected : Active) : Inactive);

    PickupRowBorder->SetBrushColor(bPickupSelected ? RowSelected : RowNormal);
    OpenRowBorder->SetBrushColor(bOpenSelected ? RowSelected : RowNormal);
    DetailsRowBorder->SetBrushColor(bDetailsSelected ? RowSelected : RowNormal);
    HealRowBorder->SetBrushColor(bHealSelected ? RowSelected : RowNormal);
}
