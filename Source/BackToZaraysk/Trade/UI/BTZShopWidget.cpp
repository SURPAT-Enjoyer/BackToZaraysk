#include "BackToZaraysk/Trade/UI/BTZShopWidget.h"

#include "BackToZaraysk/Audio/BTZAudioSubsystem.h"
#include "BackToZaraysk/Audio/BTZUIButtonSoundProxy.h"
#include "BackToZaraysk/Characters/Controllers/BTZPlayerController.h"
#include "BackToZaraysk/Characters/PlayerCharacter.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/EquipmentSlotType.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "BackToZaraysk/Inventory/InventoryStackSplit.h"
#include "BackToZaraysk/Trade/BTZShopBuyClickProxy.h"
#include "BackToZaraysk/Trade/BTZShopCategoryClickProxy.h"
#include "BackToZaraysk/Trade/BTZShopUISettings.h"
#include "BackToZaraysk/UI/BTZUILayoutScaling.h"
#include "BackToZaraysk/Trade/UI/BTZShopPlayerItemClickProxy.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Input/Events.h"
#include "Styling/SlateTypes.h"
#include "TimerManager.h"

namespace BTZShopUILayout
{
	constexpr float LayoutDesignW = 1280.f;
	constexpr float LayoutDesignH = 853.f;

	struct FShopLayoutRect { float X; float Y; float W; float H; };

	// Внутренние области рамок макета trade_window (1280×853).
	constexpr float TraderStockContentScale = 1.f / 1.5f;
	constexpr float TraderStockFilterRowH = 22.f * TraderStockContentScale;
	constexpr FShopLayoutRect PlayerItemsArea   = { 43.f, 161.f, 367.f, 680.f };
	constexpr FShopLayoutRect TraderPortraitArea = { 517.f, 197.f, 250.f, 270.f };
	constexpr FShopLayoutRect DealArea          = { 410.f, 408.f, 250.f, 390.f };
	constexpr float TraderStockColumnDesignX = 843.f;
	constexpr float TraderStockColumnDesignRightX = 1239.f;
	constexpr float TraderStockColumnDesignW = TraderStockColumnDesignRightX - TraderStockColumnDesignX;
	constexpr FShopLayoutRect TraderStockFilterBarArea = {
		TraderStockColumnDesignX, 164.f, TraderStockColumnDesignW, TraderStockFilterRowH };
	constexpr float TraderStockCategoryBarW = 240.f * TraderStockContentScale;
	constexpr float TraderStockListYOffset = TraderStockFilterBarArea.Y + TraderStockFilterBarArea.H + 4.f;
	constexpr FShopLayoutRect TraderStockListArea = {
		TraderStockColumnDesignX, TraderStockListYOffset, TraderStockColumnDesignW,
		853.f - TraderStockListYOffset - 12.f };
	constexpr float TraderStockSearchX = TraderStockFilterBarArea.X + TraderStockCategoryBarW + 6.f;
	constexpr float TraderStockSearchW = TraderStockFilterBarArea.W - TraderStockCategoryBarW - 6.f;
	constexpr float TraderStockIconSize = 40.f * TraderStockContentScale;
	constexpr float TraderStockRowPad = 4.f;
	constexpr float TraderStockBuyButtonDesignX = 1168.f;
	constexpr float TraderStockTextBuyGap = 6.f;
	constexpr float TraderStockBuyButtonW = 72.f * TraderStockContentScale;
	constexpr float TraderStockBuyButtonH = 24.f * TraderStockContentScale;

	inline float GetTraderStockBuyButtonRowX()
	{
		return TraderStockBuyButtonDesignX - TraderStockListArea.X - TraderStockRowPad;
	}

	inline float GetTraderStockRowTextMaxW()
	{
		const float IconBlock = TraderStockIconSize + TraderStockRowPad;
		return FMath::Max(0.f, GetTraderStockBuyButtonRowX() - IconBlock - TraderStockTextBuyGap);
	}
	constexpr FShopLayoutRect TabTradeArea     = { 27.f, 83.f, 172.f, 28.f };
	constexpr FShopLayoutRect TabBuybackArea   = { 199.f, 83.f, 150.f, 28.f };
	constexpr FShopLayoutRect CurrencyArea     = { 1040.f, 45.f, 240.f, 28.f };
	constexpr FShopLayoutRect CloseButtonArea  = { 1220.f, 24.f, 40.f, 40.f };
	constexpr FShopLayoutRect TraderDialogueArea = { 520.f, 440.f, 240.f, 110.f };
	constexpr FShopLayoutRect DealReceiveArea  = { 675.f, 536.f, 210.f, 20.f };
	constexpr FShopLayoutRect DealGiveArea     = { 675.f, 587.f, 210.f, 20.f };
	constexpr FShopLayoutRect DealTotalArea    = { 671.f, 639.f, 210.f, 20.f };
	constexpr FShopLayoutRect DealConfirmArea  = { 499.f, 722.f, 230.f, 48.f };

	constexpr int32 PlayerCardsPerRow = 3;
	constexpr float PlayerCardGap = 6.f;
	constexpr float PlayerItemsFontScale = 0.5f;

	inline FVector2D GetPlayerCardDesignSize()
	{
		const float W = (PlayerItemsArea.W - PlayerCardGap * static_cast<float>(PlayerCardsPerRow - 1))
			/ static_cast<float>(PlayerCardsPerRow);
		return FVector2D(W, W * (108.f / 150.f));
	}
}

namespace
{
	static FString ResolveShopCategoryLabel(const FName Category)
	{
		if (Category.IsNone())
		{
			return TEXT("Всё");
		}

		static const TMap<FName, FString> Labels = {
			{ FName(TEXT("Ammo")), TEXT("Патроны") },
			{ FName(TEXT("Medical")), TEXT("Медицина") },
			{ FName(TEXT("Weapon")), TEXT("Оружие") },
			{ FName(TEXT("Armor")), TEXT("Броня") },
			{ FName(TEXT("Food")), TEXT("Еда") },
			{ FName(TEXT("Misc")), TEXT("Разное") },
			{ FName(TEXT("Mod")), TEXT("Модификации") },
			{ FName(TEXT("Throwable")), TEXT("Метательное") },
		};

		if (const FString* Found = Labels.Find(Category))
		{
			return *Found;
		}
		return Category.ToString();
	}

	static bool ShopRowMatchesFilters(
		const FBTZShopStockClientRow& Row,
		const FName ActiveCategory,
		const FString& SearchFilter)
	{
		if (!ActiveCategory.IsNone() && Row.Category != ActiveCategory)
		{
			return false;
		}
		if (!SearchFilter.IsEmpty())
		{
			const FString Haystack = Row.DisplayName.ToString();
			if (!Haystack.Contains(SearchFilter, ESearchCase::IgnoreCase))
			{
				return false;
			}
		}
		return true;
	}

	static void ScaleTextBlockFont(UTextBlock* Text, const float Scale)
	{
		if (!Text || Scale <= 0.f)
		{
			return;
		}
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = FMath::Max(1, FMath::RoundToInt(static_cast<float>(Font.Size) * Scale));
		Text->SetFont(Font);
	}

	static void ScaleEditableTextBoxFont(UEditableTextBox* Box, const float Scale)
	{
		if (!Box || Scale <= 0.f)
		{
			return;
		}
		FEditableTextBoxStyle Style = Box->GetWidgetStyle();
		Style.TextStyle.Font.Size = FMath::Max(
			1, FMath::RoundToInt(static_cast<float>(Style.TextStyle.Font.Size) * Scale));
		Style.Padding = FMargin(Style.Padding.Left * Scale, Style.Padding.Top * Scale);
		Box->SetWidgetStyle(Style);
	}

	static void ApplyRowIcon(UImage* Image, UTexture2D* IconTexture, const float IconSize = 40.f)
	{
		if (!Image)
		{
			return;
		}
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::Image;
		if (IconTexture)
		{
			Brush.SetResourceObject(IconTexture);
			Brush.ImageSize = FVector2D(IconSize, IconSize);
			Image->SetBrush(Brush);
			Image->SetVisibility(ESlateVisibility::Visible);
		}
		else
		{
			Image->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	static void ApplyCharacterPortrait(UImage* Image, UTexture2D* IconTexture, const FVector2D& DesignSize)
	{
		if (!Image)
		{
			return;
		}
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::Image;
		if (IconTexture)
		{
			const float Side = FMath::Min(DesignSize.X, DesignSize.Y);
			Brush.SetResourceObject(IconTexture);
			Brush.ImageSize = FVector2D(Side, Side);
			Image->SetBrush(Brush);
			Image->SetVisibility(ESlateVisibility::Visible);
		}
		else
		{
			Image->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	static void CollectPlayerTradeItems(UInventoryComponent* Inv, TArray<UInventoryItemData*>& OutItems)
	{
		if (!Inv)
		{
			return;
		}

		TSet<UInventoryItemData*> Seen;
		auto AddUnique = [&](UInventoryItemData* Item)
		{
			if (!Item || Seen.Contains(Item))
			{
				return;
			}
			Seen.Add(Item);
			OutItems.Add(Item);
		};

		for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : Inv->EquipmentSlots)
		{
			AddUnique(Pair.Value);
			if (UEquippableItemData* Eq = Pair.Value)
			{
				for (UInventoryItemData* Stored : Inv->GetEquipmentStorageItems(Eq))
				{
					AddUnique(Stored);
				}
			}
		}

		for (UInventoryItemData* Item : Inv->BackpackItems)
		{
			AddUnique(Item);
		}
		for (const TPair<TObjectPtr<UInventoryItemData>, int32>& Pair : Inv->ItemPositions)
		{
			AddUnique(Pair.Key.Get());
		}
		for (UInventoryItemData* Item : Inv->BeltStorageItems) { AddUnique(Item); }
		for (UInventoryItemData* Item : Inv->Pocket1Items) { AddUnique(Item); }
		for (UInventoryItemData* Item : Inv->Pocket2Items) { AddUnique(Item); }
		for (UInventoryItemData* Item : Inv->Pocket3Items) { AddUnique(Item); }
		for (UInventoryItemData* Item : Inv->Pocket4Items) { AddUnique(Item); }
	}
}

void UBTZShopWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	EnsureUIBuilt();
	SetVisibility(ESlateVisibility::Collapsed);
}

void UBTZShopWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bShown)
	{
		const FVector2D ViewportSize = UWidgetLayoutLibrary::GetViewportSize(this);
		if (!ViewportSize.Equals(CachedAdaptiveViewportSize, 0.5f))
		{
			CachedAdaptiveViewportSize = ViewportSize;
			RecomputeLayoutScale();
		}
	}
}

FReply UBTZShopWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		if (IsBuyQuantityPopupVisible())
		{
			HideBuyQuantityPopup();
			return FReply::Handled();
		}
		if (IsSellQuantityPopupVisible())
		{
			HideSellQuantityPopup();
			return FReply::Handled();
		}
		if (bShown)
		{
			HandleCloseClicked();
			return FReply::Handled();
		}
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UBTZShopWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (!bShown)
	{
		return FReply::Unhandled();
	}

	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Multiply || InKeyEvent.GetCharacter() == TCHAR('*'))
	{
		if (TryCopyLayoutMouseCoordsToClipboard())
		{
			return FReply::Handled();
		}
	}

	if (Key == EKeys::Escape)
	{
		if (IsBuyQuantityPopupVisible())
		{
			HideBuyQuantityPopup();
			return FReply::Handled();
		}
		if (IsSellQuantityPopupVisible())
		{
			HideSellQuantityPopup();
			return FReply::Handled();
		}
		HandleCloseClicked();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

bool UBTZShopWidget::IsOpen() const
{
	return bShown;
}

void UBTZShopWidget::Open(const FBTZShopClientView& View)
{
	if (!View.bSessionActive)
	{
		return;
	}

	EnsureUIBuilt();
	bShown = true;
	SetVisibility(ESlateVisibility::Visible);
	SetIsFocusable(true);

	ActiveTab = EBTZShopTab::Trade;
	ActiveCategoryFilter = NAME_None;
	SearchFilter.Empty();
	if (SearchTextBox)
	{
		SearchTextBox->SetText(FText::GetEmpty());
	}
	ClearSellStaging();

	UpdateShopUI(View);
	CachedAdaptiveViewportSize = FVector2D::ZeroVector;
	RecomputeLayoutScale();

	if (UBTZAudioSubsystem* Audio = UBTZAudioSubsystem::Get(this))
	{
		Audio->PlayShopOpen(this);
	}

	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeGameAndUI Mode;
		Mode.SetWidgetToFocus(TakeWidget());
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
		PC->SetShowMouseCursor(true);
		PC->SetIgnoreLookInput(true);
	}
}

void UBTZShopWidget::Refresh(const FBTZShopClientView& View)
{
	if (!View.bSessionActive)
	{
		Close();
		return;
	}
	ClearSellStaging();
	UpdateShopUI(View);
}

void UBTZShopWidget::Close()
{
	HideBuyQuantityPopup();
	HideSellQuantityPopup();
	ClearSellStaging();
	bShown = false;
	SetVisibility(ESlateVisibility::Collapsed);

	if (StatusText)
	{
		StatusText->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StatusMessageTimerHandle);
	}

	if (UBTZAudioSubsystem* Audio = UBTZAudioSubsystem::Get(this))
	{
		Audio->PlayShopClose(this);
	}

	if (APlayerController* PC = GetOwningPlayer())
	{
		UWidgetBlueprintLibrary::SetInputMode_GameOnly(PC);
		PC->SetIgnoreLookInput(false);
		PC->SetShowMouseCursor(false);
	}
}

void UBTZShopWidget::EnsureUIBuilt()
{
	if (!bUIBuilt)
	{
		BuildUI();
		bUIBuilt = true;
	}
}

void UBTZShopWidget::BuildUI()
{
	WidgetTree->RootWidget = RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ShopRootCanvas"));

	BackdropBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ShopBackdrop"));
	BackdropBorder->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.72f));
	if (UCanvasPanelSlot* BackdropSlot = RootCanvas->AddChildToCanvas(BackdropBorder))
	{
		BackdropSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		BackdropSlot->SetOffsets(FMargin(0.f));
	}

	LayoutCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ShopLayoutCanvas"));
	if (UCanvasPanelSlot* LayoutSlot = RootCanvas->AddChildToCanvas(LayoutCanvas))
	{
		LayoutSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
		LayoutSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		LayoutSlot->SetAutoSize(true);
		LayoutSlot->SetZOrder(1);
	}

	LayoutFallbackBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ShopLayoutFallback"));
	LayoutFallbackBorder->SetBrushColor(FLinearColor(0.04f, 0.05f, 0.06f, 0.96f));
	LayoutFallbackBorder->SetPadding(FMargin(0.f));
	if (UCanvasPanelSlot* FallbackSlot = LayoutCanvas->AddChildToCanvas(LayoutFallbackBorder))
	{
		FallbackSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		FallbackSlot->SetAlignment(FVector2D(0.f, 0.f));
		FallbackSlot->SetZOrder(-20);
	}

	LayoutPlaceholderImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ShopLayoutPlaceholder"));
	if (UCanvasPanelSlot* PlaceholderSlot = LayoutCanvas->AddChildToCanvas(LayoutPlaceholderImage))
	{
		PlaceholderSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		PlaceholderSlot->SetAlignment(FVector2D(0.f, 0.f));
		PlaceholderSlot->SetZOrder(-10);
	}

	auto AddScrollZone = [&](const TCHAR* ZoneName, TObjectPtr<UScrollBox>& OutScroll, const BTZShopUILayout::FShopLayoutRect& Rect)
	{
		OutScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), ZoneName);
		OutScroll->SetScrollBarVisibility(ESlateVisibility::Visible);
		OutScroll->SetConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible);

		UPanelWidget* Content = nullptr;
		if (FCString::Strcmp(ZoneName, TEXT("PlayerItemsScroll")) == 0)
		{
			PlayerItemsWrap = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass(), TEXT("PlayerItemsWrap"));
			PlayerItemsWrap->SetInnerSlotPadding(
				FVector2D(BTZShopUILayout::PlayerCardGap, BTZShopUILayout::PlayerCardGap));
			Content = PlayerItemsWrap;
		}
		else if (FCString::Strcmp(ZoneName, TEXT("TraderStockScroll")) == 0)
		{
			TraderStockList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TraderStockList"));
			Content = TraderStockList;
		}
		else
		{
			UVerticalBox* BuybackBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BuybackVBox"));
			BuybackPlaceholderText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BuybackPlaceholder"));
			BuybackPlaceholderText->SetText(FText::FromString(TEXT("Нет предметов для выкупа")));
			BuybackPlaceholderText->SetColorAndOpacity(FSlateColor(FLinearColor(0.7f, 0.7f, 0.7f, 1.f)));
			BuybackBox->AddChildToVerticalBox(BuybackPlaceholderText);
			Content = BuybackBox;
		}

		OutScroll->AddChild(Content);
		if (UCanvasPanelSlot* ScrollHost = LayoutCanvas->AddChildToCanvas(OutScroll))
		{
			ScrollHost->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
			ScrollHost->SetAlignment(FVector2D(0.f, 0.f));
			ScrollHost->SetZOrder(2);
		}
		RegisterLayoutWidget(OutScroll, FVector2D(Rect.X, Rect.Y), FVector2D(Rect.W, Rect.H));
	};

	AddScrollZone(TEXT("PlayerItemsScroll"), PlayerItemsScroll, BTZShopUILayout::PlayerItemsArea);
	AddScrollZone(TEXT("TraderStockScroll"), TraderStockScroll, BTZShopUILayout::TraderStockListArea);
	AddScrollZone(TEXT("BuybackScroll"), BuybackScroll, BTZShopUILayout::TraderStockListArea);
	BuybackScroll->SetVisibility(ESlateVisibility::Collapsed);

	TraderPortraitImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("TraderPortrait"));
	if (UCanvasPanelSlot* PortraitSlot = LayoutCanvas->AddChildToCanvas(TraderPortraitImage))
	{
		PortraitSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		PortraitSlot->SetAlignment(FVector2D(0.f, 0.f));
		PortraitSlot->SetZOrder(3);
	}
	RegisterLayoutWidget(
		TraderPortraitImage,
		FVector2D(BTZShopUILayout::TraderPortraitArea.X, BTZShopUILayout::TraderPortraitArea.Y),
		FVector2D(BTZShopUILayout::TraderPortraitArea.W, BTZShopUILayout::TraderPortraitArea.H));

	TraderDialogueText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TraderDialogue"));
	TraderDialogueText->SetColorAndOpacity(FSlateColor(FLinearColor(0.82f, 0.82f, 0.82f, 1.f)));
	TraderDialogueText->SetAutoWrapText(true);
	ScaleTextBlockFont(TraderDialogueText, 0.5f);
	if (UCanvasPanelSlot* DialogueSlot = LayoutCanvas->AddChildToCanvas(TraderDialogueText))
	{
		DialogueSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		DialogueSlot->SetAlignment(FVector2D(0.f, 0.f));
		DialogueSlot->SetZOrder(3);
	}
	RegisterLayoutWidget(
		TraderDialogueText,
		FVector2D(BTZShopUILayout::TraderDialogueArea.X, BTZShopUILayout::TraderDialogueArea.Y),
		FVector2D(BTZShopUILayout::TraderDialogueArea.W, BTZShopUILayout::TraderDialogueArea.H));

	auto MakeDealValueLine = [&](const TCHAR* Name, const TCHAR* DefaultText, TObjectPtr<UTextBlock>& OutText, const BTZShopUILayout::FShopLayoutRect& Rect)
	{
		OutText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		OutText->SetText(FText::FromString(DefaultText));
		OutText->SetColorAndOpacity(FSlateColor(FLinearColor(0.9f, 0.9f, 0.9f, 1.f)));
		ScaleTextBlockFont(OutText, 0.5f);
		if (UCanvasPanelSlot* S = LayoutCanvas->AddChildToCanvas(OutText))
		{
			S->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
			S->SetAlignment(FVector2D(0.f, 0.f));
			S->SetZOrder(3);
		}
		RegisterLayoutWidget(OutText, FVector2D(Rect.X, Rect.Y), FVector2D(Rect.W, Rect.H));
	};

	MakeDealValueLine(TEXT("DealReceive"), TEXT("₽ 0"), DealReceiveText, BTZShopUILayout::DealReceiveArea);
	MakeDealValueLine(TEXT("DealGive"), TEXT("—"), DealGiveText, BTZShopUILayout::DealGiveArea);
	MakeDealValueLine(TEXT("DealTotal"), TEXT("₽ 0"), DealTotalText, BTZShopUILayout::DealTotalArea);

	DealConfirmButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("DealConfirm"));
	if (UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("DealConfirmLabel")))
	{
		Label->SetText(FText::FromString(TEXT("ПОДТВЕРДИТЬ СДЕЛКУ")));
		ScaleTextBlockFont(Label, 1.f / 1.5f);
		DealConfirmButton->SetContent(Label);
	}
	DealConfirmButton->OnClicked.AddDynamic(this, &UBTZShopWidget::HandleDealConfirmClicked);
	if (UCanvasPanelSlot* ConfirmSlot = LayoutCanvas->AddChildToCanvas(DealConfirmButton))
	{
		ConfirmSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		ConfirmSlot->SetAlignment(FVector2D(0.f, 0.f));
		ConfirmSlot->SetZOrder(4);
	}
	RegisterLayoutWidget(
		DealConfirmButton,
		FVector2D(BTZShopUILayout::DealConfirmArea.X, BTZShopUILayout::DealConfirmArea.Y),
		FVector2D(BTZShopUILayout::DealConfirmArea.W, BTZShopUILayout::DealConfirmArea.H));

	DealClearButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("DealClear"));
	if (UTextBlock* ClearLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("DealClearLabel")))
	{
		ClearLabel->SetText(FText::FromString(TEXT("ОЧИСТИТЬ")));
		DealClearButton->SetContent(ClearLabel);
	}
	DealClearButton->OnClicked.AddDynamic(this, &UBTZShopWidget::HandleDealClearClicked);
	if (UCanvasPanelSlot* ClearSlot = LayoutCanvas->AddChildToCanvas(DealClearButton))
	{
		ClearSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		ClearSlot->SetAlignment(FVector2D(0.f, 0.f));
		ClearSlot->SetZOrder(4);
	}
	RegisterLayoutWidget(
		DealClearButton,
		FVector2D(BTZShopUILayout::PlayerItemsArea.X + 8.f, BTZShopUILayout::PlayerItemsArea.Y + BTZShopUILayout::PlayerItemsArea.H + 8.f),
		FVector2D(140.f, 30.f));

	CurrencyText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CurrencyText"));
	CurrencyText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.25f, 1.f)));
	if (UCanvasPanelSlot* CurrencySlot = LayoutCanvas->AddChildToCanvas(CurrencyText))
	{
		CurrencySlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		CurrencySlot->SetAlignment(FVector2D(0.f, 0.f));
		CurrencySlot->SetZOrder(5);
	}
	RegisterLayoutWidget(
		CurrencyText,
		FVector2D(BTZShopUILayout::CurrencyArea.X, BTZShopUILayout::CurrencyArea.Y),
		FVector2D(BTZShopUILayout::CurrencyArea.W, BTZShopUILayout::CurrencyArea.H));

	CloseButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("CloseButton"));
	if (UTextBlock* CloseLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CloseLabel")))
	{
		CloseLabel->SetText(FText::FromString(TEXT("×")));
		CloseButton->SetContent(CloseLabel);
	}
	CloseButton->OnClicked.AddDynamic(this, &UBTZShopWidget::HandleCloseClicked);
	if (UCanvasPanelSlot* CloseSlot = LayoutCanvas->AddChildToCanvas(CloseButton))
	{
		CloseSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		CloseSlot->SetAlignment(FVector2D(0.f, 0.f));
		CloseSlot->SetZOrder(6);
	}
	RegisterLayoutWidget(
		CloseButton,
		FVector2D(BTZShopUILayout::CloseButtonArea.X, BTZShopUILayout::CloseButtonArea.Y),
		FVector2D(BTZShopUILayout::CloseButtonArea.W, BTZShopUILayout::CloseButtonArea.H));

	TabTradeButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("TabTrade"));
	if (UTextBlock* TabTradeLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TabTradeLabel")))
	{
		TabTradeLabel->SetText(FText::FromString(TEXT("ТОРГОВЛЯ")));
		TabTradeButton->SetContent(TabTradeLabel);
	}
	TabTradeButton->OnClicked.AddDynamic(this, &UBTZShopWidget::HandleTabTradeClicked);
	if (UCanvasPanelSlot* TabTradeSlot = LayoutCanvas->AddChildToCanvas(TabTradeButton))
	{
		TabTradeSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		TabTradeSlot->SetAlignment(FVector2D(0.f, 0.f));
		TabTradeSlot->SetZOrder(5);
	}
	RegisterLayoutWidget(
		TabTradeButton,
		FVector2D(BTZShopUILayout::TabTradeArea.X, BTZShopUILayout::TabTradeArea.Y),
		FVector2D(BTZShopUILayout::TabTradeArea.W, BTZShopUILayout::TabTradeArea.H));

	TabBuybackButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("TabBuyback"));
	if (UTextBlock* TabBuybackLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TabBuybackLabel")))
	{
		TabBuybackLabel->SetText(FText::FromString(TEXT("ВЫКУП")));
		TabBuybackButton->SetContent(TabBuybackLabel);
	}
	TabBuybackButton->OnClicked.AddDynamic(this, &UBTZShopWidget::HandleTabBuybackClicked);
	if (UCanvasPanelSlot* TabBuybackSlot = LayoutCanvas->AddChildToCanvas(TabBuybackButton))
	{
		TabBuybackSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		TabBuybackSlot->SetAlignment(FVector2D(0.f, 0.f));
		TabBuybackSlot->SetZOrder(5);
	}
	RegisterLayoutWidget(
		TabBuybackButton,
		FVector2D(BTZShopUILayout::TabBuybackArea.X, BTZShopUILayout::TabBuybackArea.Y),
		FVector2D(BTZShopUILayout::TabBuybackArea.W, BTZShopUILayout::TabBuybackArea.H));

	CategoryFilterRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("CategoryFilters"));
	if (UCanvasPanelSlot* FilterSlot = LayoutCanvas->AddChildToCanvas(CategoryFilterRow))
	{
		FilterSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		FilterSlot->SetAlignment(FVector2D(0.f, 0.f));
		FilterSlot->SetZOrder(4);
	}
	RegisterLayoutWidget(
		CategoryFilterRow,
		FVector2D(BTZShopUILayout::TraderStockFilterBarArea.X, BTZShopUILayout::TraderStockFilterBarArea.Y),
		FVector2D(BTZShopUILayout::TraderStockCategoryBarW, BTZShopUILayout::TraderStockFilterBarArea.H));

	SearchTextBox = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("SearchBox"));
	SearchTextBox->SetHintText(FText::FromString(TEXT("Поиск...")));
	ScaleEditableTextBoxFont(SearchTextBox, BTZShopUILayout::TraderStockContentScale);
	SearchTextBox->OnTextChanged.AddDynamic(this, &UBTZShopWidget::OnSearchTextChanged);
	if (UCanvasPanelSlot* SearchSlot = LayoutCanvas->AddChildToCanvas(SearchTextBox))
	{
		SearchSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		SearchSlot->SetAlignment(FVector2D(0.f, 0.f));
		SearchSlot->SetZOrder(4);
	}
	RegisterLayoutWidget(
		SearchTextBox,
		FVector2D(BTZShopUILayout::TraderStockSearchX, BTZShopUILayout::TraderStockFilterBarArea.Y),
		FVector2D(BTZShopUILayout::TraderStockSearchW, BTZShopUILayout::TraderStockFilterBarArea.H));

	StatusText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StatusText"));
	StatusText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.45f, 0.35f, 1.f)));
	StatusText->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* StatusSlot = LayoutCanvas->AddChildToCanvas(StatusText))
	{
		StatusSlot->SetAnchors(FAnchors(0.5f, 1.f, 0.5f, 1.f));
		StatusSlot->SetAlignment(FVector2D(0.5f, 1.f));
		StatusSlot->SetPosition(FVector2D(0.f, -24.f));
		StatusSlot->SetZOrder(20);
	}

	ApplyLayoutPlaceholder();
	RepositionLayoutWidgets();
	UpdateTabVisibility();
}

void UBTZShopWidget::RegisterLayoutWidget(UWidget* Widget, const FVector2D& DesignPos, const FVector2D& DesignSize)
{
	if (!Widget)
	{
		return;
	}
	FShopLayoutWidgetBinding Binding;
	Binding.Widget = Widget;
	Binding.DesignPos = DesignPos;
	Binding.DesignSize = DesignSize;
	LayoutWidgetBindings.Add(Binding);
}

void UBTZShopWidget::RecomputeLayoutScale()
{
	const FVector2D ViewportSize = UWidgetLayoutLibrary::GetViewportSize(this);
	const UBTZShopUISettings* Settings = UBTZShopUISettings::Get();

	BTZUILayoutScaling::FAdaptiveLayoutParams Params;
	if (Settings)
	{
		Params.ReferenceViewport = Settings->ReferenceViewportSize;
		Params.DesignSize = Settings->LayoutPlaceholderDesignSize;
		Params.DesignOffset = Settings->LayoutPlaceholderDesignOffset;
		Params.SafeMarginFraction = Settings->ViewportSafeMargin;
		Params.MinUiScale = Settings->MinLayoutScale;
		Params.MaxUiScale = Settings->MaxLayoutScale;
		Params.MinFitScale = Settings->MinLayoutScale;
		Params.MaxFitScale = Settings->MaxLayoutScale;
	}
	else
	{
		Params.DesignSize = FVector2D(BTZShopUILayout::LayoutDesignW, BTZShopUILayout::LayoutDesignH);
	}

	const BTZUILayoutScaling::FAdaptiveLayoutResult Result =
		BTZUILayoutScaling::ComputeViewportFitLayout(ViewportSize, Params);

	UiScale = Result.UiScale;
	LayoutCoordScale = Result.LayoutCoordScale;
	LayoutOrigin = Result.LayoutOrigin;

	if (UCanvasPanelSlot* LayoutSlot = LayoutCanvas ? Cast<UCanvasPanelSlot>(LayoutCanvas->Slot) : nullptr)
	{
		LayoutSlot->SetSize(Result.ScaledDesignSize);
	}

	ApplyLayoutPlaceholder();
	RepositionLayoutWidgets();
}

void UBTZShopWidget::ApplyLayoutPlaceholder()
{
	const UBTZShopUISettings* Settings = UBTZShopUISettings::Get();
	const FVector2D DesignSize = Settings
		? Settings->LayoutPlaceholderDesignSize
		: FVector2D(BTZShopUILayout::LayoutDesignW, BTZShopUILayout::LayoutDesignH);
	const FVector2D PanelSize = DesignSize * LayoutCoordScale;

	auto ApplyPanelSize = [&](UWidget* Widget)
	{
		if (!Widget)
		{
			return;
		}
		if (UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(Widget->Slot))
		{
			Slot->SetPosition(FVector2D::ZeroVector);
			Slot->SetSize(PanelSize);
		}
	};

	if (!Settings || !Settings->bEnableLayoutPlaceholder)
	{
		if (LayoutPlaceholderImage)
		{
			LayoutPlaceholderImage->SetVisibility(ESlateVisibility::Collapsed);
		}
		if (LayoutFallbackBorder)
		{
			LayoutFallbackBorder->SetVisibility(ESlateVisibility::Collapsed);
		}
		return;
	}

	UTexture2D* PlaceholderTex = Settings->LayoutPlaceholderTexture.LoadSynchronous();
	const bool bHasTexture = PlaceholderTex != nullptr;

	if (LayoutFallbackBorder)
	{
		LayoutFallbackBorder->SetVisibility(bHasTexture ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		ApplyPanelSize(LayoutFallbackBorder);
	}

	if (!LayoutPlaceholderImage)
	{
		return;
	}

	if (!bHasTexture)
	{
		LayoutPlaceholderImage->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	FSlateBrush Brush;
	Brush.SetResourceObject(PlaceholderTex);
	Brush.ImageSize = DesignSize;
	Brush.DrawAs = ESlateBrushDrawType::Image;
	LayoutPlaceholderImage->SetBrush(Brush);
	LayoutPlaceholderImage->SetColorAndOpacity(
		FLinearColor(1.f, 1.f, 1.f, FMath::Clamp(Settings->LayoutPlaceholderOpacity, 0.f, 1.f)));
	LayoutPlaceholderImage->SetVisibility(ESlateVisibility::HitTestInvisible);
	ApplyPanelSize(LayoutPlaceholderImage);
}

void UBTZShopWidget::RepositionLayoutWidgets()
{
	for (const FShopLayoutWidgetBinding& Binding : LayoutWidgetBindings)
	{
		UWidget* W = Binding.Widget.Get();
		if (!W)
		{
			continue;
		}
		if (UCanvasPanelSlot* CS = Cast<UCanvasPanelSlot>(W->Slot))
		{
			CS->SetPosition(LayoutDesignToPanel(Binding.DesignPos));
			CS->SetSize(LayoutDesignSizeToPanel(Binding.DesignSize));
		}
	}
}

FVector2D UBTZShopWidget::LayoutDesignToPanel(const FVector2D& DesignPos) const
{
	return LayoutOrigin + DesignPos * LayoutCoordScale;
}

FVector2D UBTZShopWidget::LayoutDesignSizeToPanel(const FVector2D& DesignSize) const
{
	return DesignSize * LayoutCoordScale;
}

FVector2D UBTZShopWidget::LayoutPanelToDesign(const FVector2D& PanelPos) const
{
	if (LayoutCoordScale <= KINDA_SMALL_NUMBER)
	{
		return FVector2D::ZeroVector;
	}
	return (PanelPos - LayoutOrigin) / LayoutCoordScale;
}

bool UBTZShopWidget::SampleLayoutMouseCoords(FVector2D& OutPanel, FVector2D& OutDesign) const
{
	if (!LayoutCanvas)
	{
		return false;
	}

	const FVector2D ScreenPos = FSlateApplication::Get().GetCursorPos();
	const FGeometry& PanelGeo = LayoutCanvas->GetCachedGeometry();
	if (PanelGeo.GetLocalSize().X <= 1.f || !PanelGeo.IsUnderLocation(ScreenPos))
	{
		return false;
	}

	OutPanel = PanelGeo.AbsoluteToLocal(ScreenPos);
	OutDesign = LayoutPanelToDesign(OutPanel);
	return true;
}

bool UBTZShopWidget::TryCopyLayoutMouseCoordsToClipboard()
{
	if (!bShown)
	{
		return false;
	}

	RecomputeLayoutScale();

	FVector2D PanelLocal = FVector2D::ZeroVector;
	FVector2D Design = FVector2D::ZeroVector;
	if (!SampleLayoutMouseCoords(PanelLocal, Design))
	{
		return false;
	}

	const FString Text = FString::Printf(
		TEXT("panel: %.0f, %.0f / design: %.0f, %.0f"),
		PanelLocal.X, PanelLocal.Y, Design.X, Design.Y);
	FPlatformApplicationMisc::ClipboardCopy(*Text);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			92009, 2.f, FColor::Green,
			FString::Printf(TEXT("[ShopLayout] copied: %s"), *Text));
	}

	return true;
}

void UBTZShopWidget::UpdateShopUI(const FBTZShopClientView& View)
{
	LastShopView = View;

	if (CurrencyText)
	{
		const FString CurrencyName = View.CurrencyDisplayName.IsEmpty() ? TEXT("₽") : View.CurrencyDisplayName.ToString();
		CurrencyText->SetText(FText::FromString(FString::Printf(TEXT("%d %s"), View.CurrencyTotal, *CurrencyName)));
	}

	if (TraderDialogueText)
	{
		TraderDialogueText->SetText(FText::FromString(TEXT("Приветствую, сталкер. Посмотрим, что у тебя есть.")));
	}

	if (TraderPortraitImage)
	{
		ApplyCharacterPortrait(
			TraderPortraitImage,
			View.VendorIcon,
			FVector2D(BTZShopUILayout::TraderPortraitArea.W, BTZShopUILayout::TraderPortraitArea.H));
	}

	RebuildCategoryFilters(View);
	RefreshPlayerItemsList();
	RefreshTraderStockList();
	UpdateDealSummary();
	UpdateTabVisibility();
}

void UBTZShopWidget::UpdateTabVisibility()
{
	const bool bTradeTab = ActiveTab == EBTZShopTab::Trade;
	if (TraderStockScroll)
	{
		TraderStockScroll->SetVisibility(bTradeTab ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (BuybackScroll)
	{
		BuybackScroll->SetVisibility(bTradeTab ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	}
	if (CategoryFilterRow)
	{
		CategoryFilterRow->SetVisibility(bTradeTab ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (SearchTextBox)
	{
		SearchTextBox->SetVisibility(bTradeTab ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (TabTradeButton)
	{
		TabTradeButton->SetIsEnabled(!bTradeTab);
	}
	if (TabBuybackButton)
	{
		TabBuybackButton->SetIsEnabled(bTradeTab);
	}
}

void UBTZShopWidget::RebuildCategoryFilters(const FBTZShopClientView& View)
{
	if (!CategoryFilterRow)
	{
		return;
	}
	CategoryFilterRow->ClearChildren();

	auto AddCategoryButton = [&](const FName Category, const FString& Label)
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		if (UTextBlock* LabelText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass()))
		{
			LabelText->SetText(FText::FromString(Label));
			ScaleTextBlockFont(LabelText, BTZShopUILayout::TraderStockContentScale);
			Button->SetContent(LabelText);
		}

		UBTZShopCategoryClickProxy* Proxy = NewObject<UBTZShopCategoryClickProxy>(this);
		Proxy->OwnerWidget = this;
		Proxy->Category = Category;
		Button->OnClicked.AddDynamic(Proxy, &UBTZShopCategoryClickProxy::OnCategoryClicked);
		Button->SetIsEnabled(ActiveCategoryFilter != Category);

		if (UHorizontalBoxSlot* BtnSlot = CategoryFilterRow->AddChildToHorizontalBox(Button))
		{
			BtnSlot->SetPadding(FMargin(1.f, 0.f));
		}
	};

	AddCategoryButton(NAME_None, TEXT("Всё"));
	for (const FName Category : View.SaleCategories)
	{
		if (!Category.IsNone())
		{
			AddCategoryButton(Category, ResolveShopCategoryLabel(Category));
		}
	}

	CategoryFilterRow->SetVisibility(View.SaleCategories.Num() > 0 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

void UBTZShopWidget::RefreshTraderStockList()
{
	if (!TraderStockList || !WidgetTree)
	{
		return;
	}
	TraderStockList->ClearChildren();

	for (const FBTZShopStockClientRow& Row : LastShopView.StockRows)
	{
		if (!ShopRowMatchesFilters(Row, ActiveCategoryFilter, SearchFilter))
		{
			continue;
		}

		UBorder* Card = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Card->SetBrushColor(FLinearColor(0.05f, 0.06f, 0.05f, 0.85f));
		Card->SetPadding(FMargin(BTZShopUILayout::TraderStockRowPad));

		UHorizontalBox* RowBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Card->SetContent(RowBox);

		UImage* RowIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		ApplyRowIcon(RowIcon, Row.Icon, BTZShopUILayout::TraderStockIconSize);
		if (UHorizontalBoxSlot* IconSlot = RowBox->AddChildToHorizontalBox(RowIcon))
		{
			IconSlot->SetPadding(FMargin(0.f, 0.f, BTZShopUILayout::TraderStockRowPad, 0.f));
		}

		UTextBlock* RowText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FString StockSuffix;
		if (Row.StockRemaining >= 0)
		{
			StockSuffix = FString::Printf(TEXT("  x%d"), Row.StockRemaining);
		}
		RowText->SetText(FText::FromString(FString::Printf(
			TEXT("%s — %d ₽%s"),
			*Row.DisplayName.ToString(),
			Row.BuyPrice,
			*StockSuffix)));
		RowText->SetColorAndOpacity(FSlateColor(FLinearColor(0.92f, 0.92f, 0.92f, 1.f)));
		RowText->SetClipping(EWidgetClipping::ClipToBounds);
		ScaleTextBlockFont(RowText, BTZShopUILayout::TraderStockContentScale);
		USizeBox* RowTextSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		RowTextSize->SetWidthOverride(BTZShopUILayout::GetTraderStockRowTextMaxW());
		RowTextSize->SetContent(RowText);
		RowBox->AddChildToHorizontalBox(RowTextSize);

		UButton* BuyButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		if (UTextBlock* BuyLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass()))
		{
			BuyLabel->SetText(FText::FromString(TEXT("Купить")));
			ScaleTextBlockFont(BuyLabel, BTZShopUILayout::TraderStockContentScale);
			BuyButton->SetContent(BuyLabel);
		}
		UBTZShopBuyClickProxy* Proxy = NewObject<UBTZShopBuyClickProxy>(this);
		Proxy->OwnerWidget = this;
		Proxy->RowId = Row.RowId;
		BuyButton->OnClicked.AddDynamic(Proxy, &UBTZShopBuyClickProxy::OnBuyClicked);
		const bool bSoldOut = Row.StockRemaining == 0;
		const bool bCanBuy = !bSoldOut && Row.BuyPrice >= 0 && Row.MaxPurchaseCount > 0;
		BuyButton->SetIsEnabled(bCanBuy);

		USizeBox* BuyButtonSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		BuyButtonSize->SetWidthOverride(BTZShopUILayout::TraderStockBuyButtonW);
		BuyButtonSize->SetHeightOverride(BTZShopUILayout::TraderStockBuyButtonH);
		BuyButtonSize->SetContent(BuyButton);
		if (UHorizontalBoxSlot* BuySlot = RowBox->AddChildToHorizontalBox(BuyButtonSize))
		{
			BuySlot->SetPadding(FMargin(BTZShopUILayout::TraderStockTextBuyGap, 0.f, 0.f, 0.f));
		}

		if (UVerticalBoxSlot* CardSlot = TraderStockList->AddChildToVerticalBox(Card))
		{
			CardSlot->SetPadding(FMargin(0.f, 0.f, 0.f, BTZShopUILayout::TraderStockRowPad));
		}
	}
}

void UBTZShopWidget::RefreshPlayerItemsList()
{
	if (!PlayerItemsWrap || !WidgetTree)
	{
		return;
	}
	PlayerItemsWrap->ClearChildren();

	const FVector2D CardDesignSize = BTZShopUILayout::GetPlayerCardDesignSize();

	APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
	UInventoryComponent* InvComp = PlayerChar ? PlayerChar->InventoryComponent : nullptr;
	if (!InvComp)
	{
		return;
	}

	TArray<UInventoryItemData*> Items;
	CollectPlayerTradeItems(InvComp, Items);

	for (UInventoryItemData* Item : Items)
	{
		if (!Item)
		{
			continue;
		}

		const bool bEquipped = IsItemEquippedForTrade(InvComp, Item);
		const FBTZShopPurchaseClientRow* PurchaseRow = FindPurchaseRowForItem(Item);
		const bool bSellable = PurchaseRow && PurchaseRow->SellPrice > 0;
		const bool bStaged = IsItemStagedForSell(Item);

		UBorder* Card = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		if (bEquipped)
		{
			Card->SetBrushColor(FLinearColor(0.12f, 0.48f, 0.22f, 0.92f));
		}
		else if (bStaged)
		{
			Card->SetBrushColor(FLinearColor(0.35f, 0.28f, 0.08f, 0.92f));
		}
		else
		{
			Card->SetBrushColor(FLinearColor(0.05f, 0.06f, 0.05f, 0.85f));
		}
		Card->SetPadding(FMargin(6.f));

		UVerticalBox* CardBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Card->SetContent(CardBox);

		UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		ApplyRowIcon(Icon, Item->Icon);

		UTextBlock* NameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		NameText->SetText(Item->DisplayName.IsEmpty() ? FText::FromString(Item->GetName()) : Item->DisplayName);
		NameText->SetAutoWrapText(true);
		NameText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		ScaleTextBlockFont(NameText, BTZShopUILayout::PlayerItemsFontScale);

		CardBox->AddChildToVerticalBox(Icon);
		CardBox->AddChildToVerticalBox(NameText);

		if (bSellable)
		{
			int32 StackCount = 1;
			int32 MaxStack = 1;
			if (BTZInventoryStackSplit::GetStackCounts(Item, StackCount, MaxStack) && StackCount > 1)
			{
				UTextBlock* CountText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
				CountText->SetText(FText::FromString(FString::Printf(TEXT("x%d"), StackCount)));
				CountText->SetColorAndOpacity(FSlateColor(FLinearColor(0.75f, 0.85f, 1.f, 1.f)));
				ScaleTextBlockFont(CountText, BTZShopUILayout::PlayerItemsFontScale * 0.5f);
				CardBox->AddChildToVerticalBox(CountText);
			}

			UTextBlock* PriceText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			PriceText->SetText(FText::FromString(FString::Printf(
				TEXT("%d ₽"),
				ComputeClientSellTotalForItem(Item, *PurchaseRow))));
			PriceText->SetColorAndOpacity(FSlateColor(FLinearColor(0.75f, 0.9f, 0.7f, 1.f)));
			ScaleTextBlockFont(PriceText, BTZShopUILayout::PlayerItemsFontScale);
			CardBox->AddChildToVerticalBox(PriceText);
		}

		UButton* ClickButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		ClickButton->SetBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.f));
		ClickButton->SetContent(Card);
		ClickButton->SetIsEnabled(bSellable && !bEquipped);

		UBTZShopPlayerItemClickProxy* Proxy = NewObject<UBTZShopPlayerItemClickProxy>(this);
		Proxy->OwnerWidget = this;
		Proxy->Item = Item;
		ClickButton->OnClicked.AddDynamic(Proxy, &UBTZShopPlayerItemClickProxy::OnClicked);

		USizeBox* CardSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		CardSize->SetWidthOverride(CardDesignSize.X);
		CardSize->SetHeightOverride(CardDesignSize.Y);
		CardSize->SetContent(ClickButton);

		if (UWrapBoxSlot* WrapSlot = PlayerItemsWrap->AddChildToWrapBox(CardSize))
		{
			WrapSlot->SetPadding(FMargin(0.f));
		}
	}
}

bool UBTZShopWidget::IsItemEquippedForTrade(UInventoryComponent* Inv, UInventoryItemData* Item) const
{
	if (!Inv || !Item)
	{
		return false;
	}
	if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
	{
		if (Eq->bIsEquipped)
		{
			return true;
		}
	}
	for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : Inv->EquipmentSlots)
	{
		if (Pair.Value == Item)
		{
			return true;
		}
	}
	return false;
}

void UBTZShopWidget::HandlePlayerItemClicked(UInventoryItemData* Item)
{
	if (!Item)
	{
		return;
	}

	APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
	UInventoryComponent* InvComp = PlayerChar ? PlayerChar->InventoryComponent : nullptr;
	if (!InvComp)
	{
		return;
	}

	if (IsItemEquippedForTrade(InvComp, Item))
	{
		ShowStatusMessage(FText::FromString(TEXT("Нельзя продать экипированный предмет")));
		return;
	}

	const FBTZShopPurchaseClientRow* Row = FindPurchaseRowForItem(Item);
	if (!Row || Row->SellPrice <= 0)
	{
		ShowStatusMessage(FText::FromString(TEXT("Торговец не скупает этот предмет")));
		return;
	}

	for (int32 Index = SellStaging.Num() - 1; Index >= 0; --Index)
	{
		if (SellStaging[Index].Item.Get() == Item)
		{
			SellStaging.RemoveAt(Index);
			RefreshPlayerItemsList();
			UpdateDealSummary();
			return;
		}
	}

	FInventoryNetDropLocation ItemLoc;
	if (!InvComp->TryBuildNetDropLocationFromItem(Item, ItemLoc))
	{
		ShowStatusMessage(FText::FromString(TEXT("Не удалось подготовить предмет к продаже")));
		return;
	}

	if (Row->bSellByStack && BTZInventoryStackSplit::CanSplitStackItem(Item))
	{
		int32 StackCount = 1;
		int32 MaxStack = 1;
		BTZInventoryStackSplit::GetStackCounts(Item, StackCount, MaxStack);
		const int32 MaxUnits = FMath::Max(1, StackCount);

		FPendingShopSell Req;
		Req.Item = Item;
		Req.DisplayName = Item->DisplayName.IsEmpty() ? FText::FromString(Item->GetName()) : Item->DisplayName;
		Req.MaxUnits = MaxUnits;
		Req.UnitSellPrice = ComputeClientSellTotalForItem(Item, *Row, 1);
		ShowSellQuantityPopup(Req);
		return;
	}

	StagePlayerItemForSell(Item, 1);
}

void UBTZShopWidget::StagePlayerItemForSell(UInventoryItemData* Item, const int32 SellUnitCount)
{
	if (!Item || SellUnitCount <= 0)
	{
		return;
	}

	APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
	UInventoryComponent* InvComp = PlayerChar ? PlayerChar->InventoryComponent : nullptr;
	if (!InvComp)
	{
		return;
	}

	const FBTZShopPurchaseClientRow* Row = FindPurchaseRowForItem(Item);
	if (!Row || Row->SellPrice <= 0)
	{
		return;
	}

	FInventoryNetDropLocation ItemLoc;
	if (!InvComp->TryBuildNetDropLocationFromItem(Item, ItemLoc))
	{
		ShowStatusMessage(FText::FromString(TEXT("Не удалось подготовить предмет к продаже")));
		return;
	}

	int32 UnitsToSell = SellUnitCount;
	int32 StackCount = 1;
	int32 MaxStack = 1;
	if (Row->bSellByStack && BTZInventoryStackSplit::GetStackCounts(Item, StackCount, MaxStack))
	{
		UnitsToSell = FMath::Clamp(UnitsToSell, 1, FMath::Max(1, StackCount));
	}

	FShopSellStagingEntry Entry;
	Entry.Item = Item;
	Entry.ItemLoc = ItemLoc;
	Entry.SellUnitCount = UnitsToSell;
	Entry.SellTotal = ComputeClientSellTotalForItem(Item, *Row, UnitsToSell);
	SellStaging.Add(Entry);

	RefreshPlayerItemsList();
	UpdateDealSummary();
}

void UBTZShopWidget::UpdateDealSummary()
{
	int32 SellTotal = 0;
	for (const FShopSellStagingEntry& Entry : SellStaging)
	{
		SellTotal += Entry.SellTotal;
	}

	if (DealReceiveText)
	{
		const FString CurrencyName = LastShopView.CurrencyDisplayName.IsEmpty() ? TEXT("₽") : LastShopView.CurrencyDisplayName.ToString();
		DealReceiveText->SetText(FText::FromString(FString::Printf(TEXT("%s %d"), *CurrencyName, SellTotal)));
	}
	if (DealGiveText)
	{
		DealGiveText->SetText(FText::FromString(TEXT("—")));
	}
	if (DealTotalText)
	{
		const FString CurrencyName = LastShopView.CurrencyDisplayName.IsEmpty() ? TEXT("₽") : LastShopView.CurrencyDisplayName.ToString();
		DealTotalText->SetText(FText::FromString(FString::Printf(TEXT("%s %d"), *CurrencyName, SellTotal)));
	}
	if (DealConfirmButton)
	{
		DealConfirmButton->SetIsEnabled(SellStaging.Num() > 0);
	}
}

void UBTZShopWidget::ClearSellStaging()
{
	SellStaging.Empty();
	RefreshPlayerItemsList();
	UpdateDealSummary();
}

void UBTZShopWidget::ShowStatusMessage(const FText& Message)
{
	if (!StatusText)
	{
		return;
	}
	if (Message.IsEmpty())
	{
		StatusText->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	StatusText->SetText(Message);
	StatusText->SetVisibility(ESlateVisibility::Visible);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StatusMessageTimerHandle);
		World->GetTimerManager().SetTimer(
			StatusMessageTimerHandle,
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				if (StatusText)
				{
					StatusText->SetVisibility(ESlateVisibility::Collapsed);
				}
			}),
			4.f,
			false);
	}
}

void UBTZShopWidget::HandleCategoryFilterClicked(const FName Category)
{
	ActiveCategoryFilter = Category;
	RebuildCategoryFilters(LastShopView);
	RefreshTraderStockList();
}

void UBTZShopWidget::OnSearchTextChanged(const FText& Text)
{
	SearchFilter = Text.ToString().TrimStartAndEnd();
	RefreshTraderStockList();
}

void UBTZShopWidget::HandleBuyClicked(const FName RowId)
{
	const FBTZShopStockClientRow* Row = FindShopRow(RowId);
	if (!Row || Row->MaxPurchaseCount <= 0)
	{
		return;
	}

	FPendingShopBuy Req;
	Req.RowId = RowId;
	Req.DisplayName = Row->DisplayName;
	Req.UnitPrice = Row->BuyPrice;
	Req.MaxCount = Row->MaxPurchaseCount;
	Req.bPurchaseByStack = Row->bPurchaseByStack;
	Req.UnitsPerStack = Row->UnitsPerStack;
	ShowBuyQuantityPopup(Req);
}

void UBTZShopWidget::HandleBarterClicked(const FName RowId)
{
	if (RowId.IsNone())
	{
		return;
	}
	if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
	{
		if (UBTZAudioSubsystem* Audio = UBTZAudioSubsystem::Get(PC))
		{
			Audio->PlayShopBarter(PC);
		}
		PC->RequestBarterExchange(RowId);
	}
}

const FBTZShopStockClientRow* UBTZShopWidget::FindShopRow(const FName RowId) const
{
	for (const FBTZShopStockClientRow& Row : LastShopView.StockRows)
	{
		if (Row.RowId == RowId)
		{
			return &Row;
		}
	}
	return nullptr;
}

const FBTZShopPurchaseClientRow* UBTZShopWidget::FindPurchaseRowForItem(const UInventoryItemData* Item) const
{
	if (!Item)
	{
		return nullptr;
	}
	for (const FBTZShopPurchaseClientRow& Row : LastShopView.PurchaseRows)
	{
		if (Row.PickupBlueprintClass && Item->AuthoritativePickupActorClass == Row.PickupBlueprintClass)
		{
			return &Row;
		}
	}
	return nullptr;
}

int32 UBTZShopWidget::ComputeClientSellTotalForItem(
	const UInventoryItemData* Item,
	const FBTZShopPurchaseClientRow& Row,
	const int32 UnitCount) const
{
	if (!Item || Row.SellPrice <= 0)
	{
		return 0;
	}
	if (Row.bSellByStack)
	{
		int32 StackCount = 0;
		int32 MaxStack = 1;
		if (BTZInventoryStackSplit::GetStackCounts(Item, StackCount, MaxStack))
		{
			const int32 UnitsToPrice = UnitCount > 0 ? UnitCount : FMath::Max(0, StackCount);
			const int32 UnitsPerStack = FMath::Max(1, Row.UnitsPerStack);
			const float PerPiece = static_cast<float>(Row.SellPrice) / static_cast<float>(UnitsPerStack);
			return FMath::Max(0, FMath::RoundToInt(PerPiece * static_cast<float>(UnitsToPrice)));
		}
	}
	return Row.SellPrice;
}

bool UBTZShopWidget::IsItemStagedForSell(UInventoryItemData* Item) const
{
	if (!Item)
	{
		return false;
	}
	for (const FShopSellStagingEntry& Entry : SellStaging)
	{
		if (Entry.Item.Get() == Item)
		{
			return true;
		}
	}
	return false;
}

void UBTZShopWidget::ShowBuyQuantityPopup(const FPendingShopBuy& Req)
{
	PendingBuy = Req;
	bBuyQuantityPopupVisible = true;

	if (!BuyQuantityPopupBorder)
	{
		BuyQuantityPopupBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BuyQtyPopup"));
		BuyQuantityPopupBorder->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.94f));
		BuyQuantityPopupBorder->SetPadding(FMargin(12.f));

		UVerticalBox* VBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BuyQtyVBox"));
		BuyQuantityPopupBorder->SetContent(VBox);

		BuyQuantityTitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BuyQtyTitle"));
		BuyQuantityTitleText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.25f, 1.f)));
		VBox->AddChildToVerticalBox(BuyQuantityTitleText);

		BuyQuantityHintText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BuyQtyHint"));
		BuyQuantityHintText->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.85f, 1.f)));
		VBox->AddChildToVerticalBox(BuyQuantityHintText);

		BuyQuantityTextBox = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("BuyQtyTextBox"));
		BuyQuantityTextBox->SetHintText(FText::FromString(TEXT("Количество")));
		VBox->AddChildToVerticalBox(BuyQuantityTextBox);

		UHorizontalBox* BtnRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("BuyQtyBtnRow"));
		VBox->AddChildToVerticalBox(BtnRow);

		BuyQuantityOkButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BuyQtyOk"));
		if (UTextBlock* OkLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BuyQtyOkLabel")))
		{
			OkLabel->SetText(FText::FromString(TEXT("Купить")));
			BuyQuantityOkButton->SetContent(OkLabel);
		}
		BuyQuantityOkButton->OnClicked.AddDynamic(this, &UBTZShopWidget::OnBuyQuantityOkClicked);
		if (UHorizontalBoxSlot* OkSlot = BtnRow->AddChildToHorizontalBox(BuyQuantityOkButton))
		{
			OkSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		}

		BuyQuantityCancelButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BuyQtyCancel"));
		if (UTextBlock* CancelLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BuyQtyCancelLabel")))
		{
			CancelLabel->SetText(FText::FromString(TEXT("Отмена")));
			BuyQuantityCancelButton->SetContent(CancelLabel);
		}
		BuyQuantityCancelButton->OnClicked.AddDynamic(this, &UBTZShopWidget::OnBuyQuantityCancelClicked);
		BtnRow->AddChildToHorizontalBox(BuyQuantityCancelButton);

		if (UCanvasPanelSlot* PopupSlot = RootCanvas->AddChildToCanvas(BuyQuantityPopupBorder))
		{
			PopupSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
			PopupSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			PopupSlot->SetSize(FVector2D(300.f, 150.f));
			PopupSlot->SetZOrder(100);
		}
	}

	const FString ItemName = Req.DisplayName.IsEmpty() ? Req.RowId.ToString() : Req.DisplayName.ToString();
	if (BuyQuantityTitleText)
	{
		BuyQuantityTitleText->SetText(FText::FromString(FString::Printf(TEXT("Купить: %s"), *ItemName)));
	}
	if (BuyQuantityHintText)
	{
		BuyQuantityHintText->SetText(FText::FromString(
			FString::Printf(TEXT("Цена: %d ₽   Макс.: %d"), Req.UnitPrice, Req.MaxCount)));
	}
	if (BuyQuantityTextBox)
	{
		BuyQuantityTextBox->SetText(FText::AsNumber(1));
	}
	BuyQuantityPopupBorder->SetVisibility(ESlateVisibility::Visible);
}

void UBTZShopWidget::HideBuyQuantityPopup()
{
	bBuyQuantityPopupVisible = false;
	PendingBuy = FPendingShopBuy();
	if (BuyQuantityPopupBorder)
	{
		BuyQuantityPopupBorder->SetVisibility(ESlateVisibility::Collapsed);
	}
}

bool UBTZShopWidget::IsBuyQuantityPopupVisible() const
{
	return bBuyQuantityPopupVisible;
}

void UBTZShopWidget::OnBuyQuantityOkClicked()
{
	if (PendingBuy.RowId.IsNone() || PendingBuy.MaxCount <= 0)
	{
		HideBuyQuantityPopup();
		return;
	}

	int32 Amount = 1;
	if (BuyQuantityTextBox)
	{
		Amount = FCString::Atoi(*BuyQuantityTextBox->GetText().ToString());
	}
	Amount = FMath::Clamp(Amount, 1, PendingBuy.MaxCount);
	const FName RowId = PendingBuy.RowId;
	HideBuyQuantityPopup();

	if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
	{
		if (UBTZAudioSubsystem* Audio = UBTZAudioSubsystem::Get(PC))
		{
			Audio->PlayShopBuy(PC);
		}
		PC->RequestBuyShopItem(RowId, Amount);
	}
}

void UBTZShopWidget::OnBuyQuantityCancelClicked()
{
	HideBuyQuantityPopup();
}

void UBTZShopWidget::ShowSellQuantityPopup(const FPendingShopSell& Req)
{
	PendingSell = Req;
	bSellQuantityPopupVisible = true;

	if (!SellQuantityPopupBorder)
	{
		SellQuantityPopupBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SellQtyPopup"));
		SellQuantityPopupBorder->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.94f));
		SellQuantityPopupBorder->SetPadding(FMargin(12.f));

		UVerticalBox* VBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SellQtyVBox"));
		SellQuantityPopupBorder->SetContent(VBox);

		SellQuantityTitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SellQtyTitle"));
		SellQuantityTitleText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.25f, 1.f)));
		VBox->AddChildToVerticalBox(SellQuantityTitleText);

		SellQuantityHintText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SellQtyHint"));
		SellQuantityHintText->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.85f, 1.f)));
		VBox->AddChildToVerticalBox(SellQuantityHintText);

		SellQuantityTextBox = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("SellQtyTextBox"));
		SellQuantityTextBox->SetHintText(FText::FromString(TEXT("Количество")));
		VBox->AddChildToVerticalBox(SellQuantityTextBox);

		UHorizontalBox* BtnRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("SellQtyBtnRow"));

		SellQuantityOkButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("SellQtyOk"));
		if (UTextBlock* OkLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SellQtyOkLabel")))
		{
			OkLabel->SetText(FText::FromString(TEXT("OK")));
			SellQuantityOkButton->SetContent(OkLabel);
		}
		SellQuantityOkButton->OnClicked.AddDynamic(this, &UBTZShopWidget::OnSellQuantityOkClicked);
		if (UHorizontalBoxSlot* OkSlot = BtnRow->AddChildToHorizontalBox(SellQuantityOkButton))
		{
			OkSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		}

		SellQuantityCancelButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("SellQtyCancel"));
		if (UTextBlock* CancelLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SellQtyCancelLabel")))
		{
			CancelLabel->SetText(FText::FromString(TEXT("Отмена")));
			SellQuantityCancelButton->SetContent(CancelLabel);
		}
		SellQuantityCancelButton->OnClicked.AddDynamic(this, &UBTZShopWidget::OnSellQuantityCancelClicked);
		BtnRow->AddChildToHorizontalBox(SellQuantityCancelButton);

		VBox->AddChildToVerticalBox(BtnRow);

		if (UCanvasPanelSlot* PopupSlot = RootCanvas->AddChildToCanvas(SellQuantityPopupBorder))
		{
			PopupSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
			PopupSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			PopupSlot->SetAutoSize(true);
			PopupSlot->SetZOrder(100);
		}
	}

	const FString ItemName = Req.DisplayName.IsEmpty() ? TEXT("Предмет") : Req.DisplayName.ToString();
	if (SellQuantityTitleText)
	{
		SellQuantityTitleText->SetText(FText::FromString(FString::Printf(TEXT("Продать: %s"), *ItemName)));
	}
	if (SellQuantityHintText)
	{
		SellQuantityHintText->SetText(FText::FromString(FString::Printf(
			TEXT("Цена за 1: %d ₽   Макс.: %d"),
			Req.UnitSellPrice,
			Req.MaxUnits)));
	}
	if (SellQuantityTextBox)
	{
		SellQuantityTextBox->SetText(FText::AsNumber(1));
	}
	SellQuantityPopupBorder->SetVisibility(ESlateVisibility::Visible);
}

void UBTZShopWidget::HideSellQuantityPopup()
{
	bSellQuantityPopupVisible = false;
	PendingSell = FPendingShopSell();
	if (SellQuantityPopupBorder)
	{
		SellQuantityPopupBorder->SetVisibility(ESlateVisibility::Collapsed);
	}
}

bool UBTZShopWidget::IsSellQuantityPopupVisible() const
{
	return bSellQuantityPopupVisible;
}

void UBTZShopWidget::OnSellQuantityOkClicked()
{
	UInventoryItemData* Item = PendingSell.Item.Get();
	if (!Item || PendingSell.MaxUnits <= 0)
	{
		HideSellQuantityPopup();
		return;
	}

	int32 Amount = 1;
	if (SellQuantityTextBox)
	{
		Amount = FCString::Atoi(*SellQuantityTextBox->GetText().ToString());
	}
	Amount = FMath::Clamp(Amount, 1, PendingSell.MaxUnits);
	HideSellQuantityPopup();
	StagePlayerItemForSell(Item, Amount);
}

void UBTZShopWidget::OnSellQuantityCancelClicked()
{
	HideSellQuantityPopup();
}

void UBTZShopWidget::HandleDealConfirmClicked()
{
	if (SellStaging.Num() <= 0)
	{
		return;
	}

	TArray<FBTZShopSellItemRequest> Requests;
	Requests.Reserve(SellStaging.Num());
	for (const FShopSellStagingEntry& Entry : SellStaging)
	{
		FBTZShopSellItemRequest Req;
		Req.Location = Entry.ItemLoc;
		Req.SellUnitCount = Entry.SellUnitCount;
		Requests.Add(Req);
	}

	if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
	{
		if (UBTZAudioSubsystem* Audio = UBTZAudioSubsystem::Get(PC))
		{
			Audio->PlayShopSell(PC);
		}
		PC->RequestSellShopItems(Requests);
	}
}

void UBTZShopWidget::HandleDealClearClicked()
{
	ClearSellStaging();
}

void UBTZShopWidget::HandleCloseClicked()
{
	if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
	{
		PC->RequestCloseShop();
	}
}

void UBTZShopWidget::HandleTabTradeClicked()
{
	ActiveTab = EBTZShopTab::Trade;
	UpdateTabVisibility();
}

void UBTZShopWidget::HandleTabBuybackClicked()
{
	ActiveTab = EBTZShopTab::Buyback;
	UpdateTabVisibility();
}
