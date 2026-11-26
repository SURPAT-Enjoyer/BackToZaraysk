#include "BackToZaraysk/UI/Menu/BTZMenuUIBuilder.h"

#include "BackToZaraysk/Audio/BTZUIButtonSoundProxy.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

UButton* BTZMenuUIBuilder::MakeMenuButton(
	UWidgetTree* Tree,
	const FName Name,
	const FText& Label,
	const bool bEnabled,
	UUserWidget* AudioOwner)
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

	Button->SetIsEnabled(bEnabled);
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

void BTZMenuUIBuilder::AddMenuButtonRow(UWidgetTree* Tree, UVerticalBox* Box, UButton* Button)
{
	if (!Tree || !Box || !Button)
	{
		return;
	}

	USizeBox* SizeBox = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*(Button->GetFName().ToString() + TEXT("_Size"))));
	SizeBox->SetMinDesiredHeight(44.f);
	SizeBox->SetWidthOverride(300.f);
	SizeBox->AddChild(Button);

	if (UVerticalBoxSlot* RowSlot = Box->AddChildToVerticalBox(SizeBox))
	{
		RowSlot->SetPadding(FMargin(24.f, 6.f));
		RowSlot->SetHorizontalAlignment(HAlign_Center);
	}
}

UTextBlock* BTZMenuUIBuilder::AddMenuLabel(UWidgetTree* Tree, UVerticalBox* Box, const FName Name, const FText& Label)
{
	if (!Tree || !Box)
	{
		return nullptr;
	}

	UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
	if (!Text)
	{
		return nullptr;
	}

	Text->SetText(Label);
	Text->SetJustification(ETextJustify::Center);
	Text->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.88f, 1.f)));
	Text->SetAutoWrapText(true);

	if (UVerticalBoxSlot* Slot = Box->AddChildToVerticalBox(Text))
	{
		Slot->SetPadding(FMargin(20.f, 4.f));
		Slot->SetHorizontalAlignment(HAlign_Fill);
	}

	return Text;
}

UEditableTextBox* BTZMenuUIBuilder::AddMenuEditableText(
	UWidgetTree* Tree,
	UVerticalBox* Box,
	const FName Name,
	const FText& HintText,
	const FText& InitialText)
{
	if (!Tree || !Box)
	{
		return nullptr;
	}

	USizeBox* SizeBox = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(*(Name.ToString() + TEXT("_Size"))));
	SizeBox->SetMinDesiredHeight(40.f);
	SizeBox->SetWidthOverride(300.f);

	UEditableTextBox* Edit = Tree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), Name);
	if (!Edit)
	{
		return nullptr;
	}

	Edit->SetHintText(HintText);
	Edit->SetText(InitialText);
	Edit->SetJustification(ETextJustify::Center);
	SizeBox->AddChild(Edit);

	if (UVerticalBoxSlot* Slot = Box->AddChildToVerticalBox(SizeBox))
	{
		Slot->SetPadding(FMargin(24.f, 4.f));
		Slot->SetHorizontalAlignment(HAlign_Center);
	}

	return Edit;
}

FBTZMenuShellBuildResult BTZMenuUIBuilder::BuildMainMenuShell(
	UUserWidget* Owner,
	UWidgetTree* Tree,
	const FText& TitleText,
	const FVector2D PanelSize)
{
	FBTZMenuShellBuildResult Result;

	if (!Owner || !Tree)
	{
		return Result;
	}

	UCanvasPanel* Root = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MenuRoot"));
	Tree->RootWidget = Root;
	Result.Root = Root;

	UBorder* FullscreenBg = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MenuFullscreenBg"));
	FullscreenBg->SetBrushColor(FLinearColor(0.04f, 0.04f, 0.05f, 1.f));
	Result.FullscreenBg = FullscreenBg;
	if (UCanvasPanelSlot* BgSlot = Root->AddChildToCanvas(FullscreenBg))
	{
		BgSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		BgSlot->SetOffsets(FMargin(0.f));
	}

	UBorder* Panel = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MenuPanel"));
	Panel->SetBrushColor(FLinearColor(0.08f, 0.08f, 0.10f, 0.96f));
	Result.Panel = Panel;
	if (UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PanelSlot->SetPosition(FVector2D(0.f, 0.f));
		PanelSlot->SetSize(PanelSize);
		PanelSlot->SetZOrder(1);
	}

	UVerticalBox* Box = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MenuVBox"));
	Panel->SetContent(Box);
	Result.ButtonBox = Box;

	UTextBlock* Title = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("MenuTitle"));
	if (Title)
	{
		Title->SetText(TitleText);
		Title->SetJustification(ETextJustify::Center);
		Title->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		if (UVerticalBoxSlot* TitleSlot = Box->AddChildToVerticalBox(Title))
		{
			TitleSlot->SetPadding(FMargin(12.f, 12.f, 12.f, 24.f));
			TitleSlot->SetHorizontalAlignment(HAlign_Center);
		}
		Result.Title = Title;
	}

	return Result;
}
