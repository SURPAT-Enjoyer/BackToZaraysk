#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BackToZaraysk/Inventory/InventoryNetTypes.h"
#include "BackToZaraysk/Trade/BTZShopTypes.h"
#include "BTZShopWidget.generated.h"

class UInventoryItemData;
class UInventoryComponent;
class UBTZHealthComponent;
class UBorder;
class UButton;
class UCanvasPanel;
class UEditableTextBox;
class UHorizontalBox;
class UImage;
class UScrollBox;
class UTextBlock;
class UVerticalBox;
class UWrapBox;

UENUM()
enum class EBTZShopTab : uint8
{
	Trade,
	Buyback,
};

UCLASS()
class BACKTOZARAYSK_API UBTZShopWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Open(const FBTZShopClientView& View);
	void Refresh(const FBTZShopClientView& View);
	void Close();
	bool IsOpen() const;

	void ShowStatusMessage(const FText& Message);

	void HandleBuyClicked(FName RowId);
	void HandleBarterClicked(FName RowId);
	void HandleCategoryFilterClicked(FName Category);
	void HandlePlayerItemClicked(UInventoryItemData* Item);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	struct FShopLayoutWidgetBinding
	{
		TWeakObjectPtr<UWidget> Widget;
		FVector2D DesignPos = FVector2D::ZeroVector;
		FVector2D DesignSize = FVector2D::ZeroVector;
	};

	struct FShopSellStagingEntry
	{
		TWeakObjectPtr<UInventoryItemData> Item;
		FInventoryNetDropLocation ItemLoc;
		int32 SellUnitCount = 0;
		int32 SellTotal = 0;
	};

	struct FPendingShopBuy
	{
		FName RowId;
		FText DisplayName;
		int32 UnitPrice = 0;
		int32 MaxCount = 1;
		bool bPurchaseByStack = false;
		int32 UnitsPerStack = 1;
	};

	bool bShown = false;
	bool bUIBuilt = false;
	float UiScale = 1.f;
	float LayoutCoordScale = 1.f;
	FVector2D LayoutOrigin = FVector2D::ZeroVector;
	FVector2D CachedAdaptiveViewportSize = FVector2D::ZeroVector;

	FBTZShopClientView LastShopView;
	EBTZShopTab ActiveTab = EBTZShopTab::Trade;
	FName ActiveCategoryFilter = NAME_None;
	FString SearchFilter;

	TArray<FShopSellStagingEntry> SellStaging;

	UPROPERTY()
	TObjectPtr<UCanvasPanel> RootCanvas = nullptr;

	UPROPERTY()
	TObjectPtr<UCanvasPanel> LayoutCanvas = nullptr;

	UPROPERTY()
	TObjectPtr<UImage> LayoutPlaceholderImage = nullptr;

	UPROPERTY()
	TObjectPtr<UBorder> LayoutFallbackBorder = nullptr;

	UPROPERTY()
	TObjectPtr<UBorder> BackdropBorder = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> CurrencyText = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> CloseButton = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> TabTradeButton = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> TabBuybackButton = nullptr;

	UPROPERTY()
	TObjectPtr<UScrollBox> PlayerItemsScroll = nullptr;

	UPROPERTY()
	TObjectPtr<UWrapBox> PlayerItemsWrap = nullptr;

	UPROPERTY()
	TObjectPtr<UScrollBox> TraderStockScroll = nullptr;

	UPROPERTY()
	TObjectPtr<UVerticalBox> TraderStockList = nullptr;

	UPROPERTY()
	TObjectPtr<UScrollBox> BuybackScroll = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> BuybackPlaceholderText = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> TraderNameText = nullptr;

	UPROPERTY()
	TObjectPtr<UImage> TraderPortraitImage = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> TraderDialogueText = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> DealReceiveText = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> DealGiveText = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> DealTotalText = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> DealConfirmButton = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> DealClearButton = nullptr;

	UPROPERTY()
	TObjectPtr<UHorizontalBox> CategoryFilterRow = nullptr;

	UPROPERTY()
	TObjectPtr<UEditableTextBox> SearchTextBox = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatusText = nullptr;

	struct FPendingShopSell
	{
		TWeakObjectPtr<UInventoryItemData> Item;
		FText DisplayName;
		int32 MaxUnits = 1;
		int32 UnitSellPrice = 0;
	};

	bool bBuyQuantityPopupVisible = false;
	FPendingShopBuy PendingBuy;

	UPROPERTY()
	TObjectPtr<UBorder> BuyQuantityPopupBorder = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> BuyQuantityTitleText = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> BuyQuantityHintText = nullptr;

	UPROPERTY()
	TObjectPtr<UEditableTextBox> BuyQuantityTextBox = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> BuyQuantityOkButton = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> BuyQuantityCancelButton = nullptr;

	bool bSellQuantityPopupVisible = false;
	FPendingShopSell PendingSell;

	UPROPERTY()
	TObjectPtr<UBorder> SellQuantityPopupBorder = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> SellQuantityTitleText = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> SellQuantityHintText = nullptr;

	UPROPERTY()
	TObjectPtr<UEditableTextBox> SellQuantityTextBox = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> SellQuantityOkButton = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> SellQuantityCancelButton = nullptr;

	TArray<FShopLayoutWidgetBinding> LayoutWidgetBindings;

	FTimerHandle StatusMessageTimerHandle;

	void EnsureUIBuilt();
	void BuildUI();
	void RecomputeLayoutScale();
	void ApplyLayoutPlaceholder();
	void RegisterLayoutWidget(UWidget* Widget, const FVector2D& DesignPos, const FVector2D& DesignSize);
	void RepositionLayoutWidgets();

	FVector2D LayoutDesignToPanel(const FVector2D& DesignPos) const;
	FVector2D LayoutDesignSizeToPanel(const FVector2D& DesignSize) const;
	FVector2D LayoutPanelToDesign(const FVector2D& PanelPos) const;
	bool SampleLayoutMouseCoords(FVector2D& OutPanel, FVector2D& OutDesign) const;
	bool TryCopyLayoutMouseCoordsToClipboard();

	void UpdateShopUI(const FBTZShopClientView& View);
	void RefreshPlayerItemsList();
	void RefreshTraderStockList();
	void RebuildCategoryFilters(const FBTZShopClientView& View);
	void UpdateDealSummary();
	void UpdateTabVisibility();
	void ClearSellStaging();

	const FBTZShopStockClientRow* FindShopRow(FName RowId) const;
	const FBTZShopPurchaseClientRow* FindPurchaseRowForItem(const UInventoryItemData* Item) const;
	int32 ComputeClientSellTotalForItem(
		const UInventoryItemData* Item,
		const FBTZShopPurchaseClientRow& Row,
		int32 UnitCount = -1) const;
	bool IsItemStagedForSell(UInventoryItemData* Item) const;
	bool IsItemEquippedForTrade(UInventoryComponent* Inv, UInventoryItemData* Item) const;

	void StagePlayerItemForSell(UInventoryItemData* Item, int32 SellUnitCount);

	void ShowBuyQuantityPopup(const FPendingShopBuy& Req);
	void HideBuyQuantityPopup();
	bool IsBuyQuantityPopupVisible() const;

	void ShowSellQuantityPopup(const FPendingShopSell& Req);
	void HideSellQuantityPopup();
	bool IsSellQuantityPopupVisible() const;

	UFUNCTION()
	void HandleCloseClicked();

	UFUNCTION()
	void HandleTabTradeClicked();

	UFUNCTION()
	void HandleTabBuybackClicked();

	UFUNCTION()
	void OnSearchTextChanged(const FText& Text);

	UFUNCTION()
	void OnBuyQuantityOkClicked();

	UFUNCTION()
	void OnBuyQuantityCancelClicked();

	UFUNCTION()
	void OnSellQuantityOkClicked();

	UFUNCTION()
	void OnSellQuantityCancelClicked();

	UFUNCTION()
	void HandleDealConfirmClicked();

	UFUNCTION()
	void HandleDealClearClicked();
};
