#pragma once

#include "CoreMinimal.h"
#include "TimerManager.h"
#include "Blueprint/UserWidget.h"
#include "BackToZaraysk/Inventory/EquipmentSlotType.h"
#include "BackToZaraysk/Inventory/InventoryNetTypes.h"
#include "InventoryWidget.generated.h"
class UInventoryItemData;
class UEquipModBaseItemData;
class AArmorModPreviewActor;
class AWeaponModPreviewActor;
class UWeaponBaseItemData;
class UTextureRenderTarget2D;
class UBorder;
class UEditableTextBox;
class UButton;
class UAmmoBaseItemData;
class UWpnModMagBaseItemData;
class UInventoryItemTooltipWidget;
class UTextBlock;
class UBTZHealthComponent;
class ABTZBaseCharacter;
class UInventoryComponent;
class UButton;
class UScrollBox;
class UVerticalBox;
class UImage;
class UCanvasPanel;

UENUM(BlueprintType)
enum class EBTZInventoryMainTab : uint8
{
	Inventory UMETA(DisplayName = "Инвентарь"),
	Journal UMETA(DisplayName = "Журнал"),
	Encyclopedia UMETA(DisplayName = "Энциклопедия"),
};

UCLASS()
class BACKTOZARAYSK_API UInventoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable)
	void SetVisible(bool bIsVisible);

	UFUNCTION(BlueprintCallable, BlueprintPure)
	bool IsInventoryVisible() const { return bShown; }

	/** Закрепить / открепить квест в журнале (вызывается из UInventoryJournalQuestPinHandler). */
	void ApplyJournalQuestPin(FName QuestId, bool bPin);

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeConstruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual void NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent) override { Super::NativeOnAddedToFocusPath(InFocusEvent); }
    virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
    virtual bool NativeOnDragOver(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
    FReply HandleItemRotation(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent);
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

public:
    virtual void NativeOnDragCancelled(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
    
    // Функции для слотов экипировки
    void UpdateEquipmentSlots();
    void CreateEquipmentSlotWidget(const class UEquippableItemData* Item, int32 SlotIndex, const FString& SlotName, EEquipmentSlotType SlotType);
    void UpdateStaticEquipmentSlots(); // Обновляем статические слоты в левой панели
    
    
    
    // Функции для грида жилета
    void CreateVestGrid();
    void DestroyVestGrid();
    void UpdateVestGrid();

    // Гриды хранилищ модов брони (в зоне жилета: при броне с модами показываются здесь)
    void CreateArmorModGrids();
    void DestroyArmorModGrids();
    void UpdateArmorModGrids();

    // Гриды пояса и модов пояса (между разгрузкой и рюкзаком в правой панели)
    void CreateBeltGrid();
    void DestroyBeltGrid();
    void CreateBeltModGrids();
    void DestroyBeltModGrids();
    void UpdateBeltModGrids();
    void UpdateBeltStorageGrid();
    void AddVestGridItemIcon(class UInventoryItemData* ItemData, int32 Index);
    void ForceClearVestGrids(); // Принудительная очистка всех гридов жилета
    
    // Drag&Drop для грида жилета
    bool CanDropOnVestGrid(const FGeometry& Geometry, const FVector2D& ScreenPosition) const;
    bool HandleVestGridDrop(class UInventoryItemData* ItemData, const FVector2D& Position);
    bool HandleVestGridItemDrag(class UInventoryItemData* ItemData);
    FVector2D GetVestGridCellPosition(int32 CellX, int32 CellY) const;

    // Окно модификации брони: вызов из InventoryItemWidget при ЛКМ по моду в режиме «установить в ячейку»
    bool TryInstallModOnArmorFromWaiting(class UInventoryItemData* ModItem);
    bool IsArmorModInstallWaitingForClick() const { return bArmorModInstallWaitingClick; }
    class UEquippableItemData* GetOpenedArmorForMods() const { return OpenedArmorForMods; }
    void CancelArmorModInstallWaitingClick();

    bool TryInstallWeaponModFromWaiting(class UInventoryItemData* ModItem);
    bool IsWeaponModInstallWaitingForClick() const { return bWeaponModInstallWaitingClick; }
    class UWeaponBaseItemData* GetOpenedWeaponForMods() const { return OpenedWeaponForMods; }
    void CancelWeaponModInstallWaitingClick();

	// Зарядка магазина: после «Зарядить» в меню магазина следующий ЛКМ по стаку патронов запускает зарядку
	bool TryLoadMagazineFromWaiting(class UInventoryItemData* AmmoItem);
	bool IsMagazineLoadWaitingForClick() const { return bMagazineLoadWaitingClick; }
	void CancelMagazineLoadWaitingClick();
	void BeginMagazineLoadWaiting(class UWpnModMagBaseItemData* Magazine);
	void RequestStackSplitAutoPlace(UInventoryItemData* SourceItem);

private:
	bool bShown = false;
    bool bUIBuilt = false;

	// === Health UI (по частям тела на силуэте + общее) ===
	UPROPERTY()
	TArray<UTextBlock*> HealthPartTexts;

	UPROPERTY()
	TObjectPtr<UTextBlock> HealthTotalText = nullptr;

	UPROPERTY(Transient)
	TWeakObjectPtr<UBTZHealthComponent> BoundHealthComp;

	UFUNCTION()
	void HandleHealthChanged();

	void UpdateHealthTextNow();

	UFUNCTION()
	void HandleInventoryTabClicked();

	UFUNCTION()
	void HandleJournalTabClicked();

	void SetInventoryMainTab(EBTZInventoryMainTab NewTab);
	void ApplyInventoryMainTabVisibility();
	void BuildInventoryTabBar(class UCanvasPanel* RootCanvas);
	void BuildJournalPage(class UCanvasPanel* RootCanvas);
	void ApplyJournalBackground();
	void RefreshJournalPage();
	void StyleMainTabButton(UButton* Button, UTextBlock* Label, bool bActive, bool bEnabled) const;

    struct FPendingAmmoSplit
    {
        enum class EDest : uint8
        {
            Backpack,
            Pocket,
            Vest,
            EquipModStorage,
            AutoPlace
        };

        TWeakObjectPtr<UInventoryItemData> SourceItem;
        EDest Dest = EDest::Backpack;
        int32 BackpackGridIdx = 0;
        int32 PocketIndex = 0; // 1..4
        int32 VestLocalIdx = 0;
        int32 CellX = 0;
        int32 CellY = 0;
        bool bRotated = false;

        // EquipMod storage / external container
        TWeakObjectPtr<AActor> StorageContextActor;
        FInventoryNetDropLocation StorageOwnerFallbackLoc;
        int32 StorageMiniGridIdx = 0;
        // Source index inside StorageOwner->PersistentStorage for external storages (avoid sending UObject pointer in RPC).
        int32 SourceIndexInStorageOwner = -1;
    };

    void ShowAmmoSplitPopup(const FPendingAmmoSplit& Req);
    void HideAmmoSplitPopup();

    UFUNCTION()
    void OnAmmoSplitOkClicked();

    UFUNCTION()
    void OnAmmoSplitCancelClicked();

    bool bAmmoSplitPopupVisible = false;
    FPendingAmmoSplit PendingAmmoSplit;

    UPROPERTY()
    UBorder* AmmoSplitPopupBorder = nullptr;
    UPROPERTY()
    UEditableTextBox* AmmoSplitPopupTextBox = nullptr;
    UPROPERTY()
    UButton* AmmoSplitPopupOkButton = nullptr;
    UPROPERTY()
    UButton* AmmoSplitPopupCancelButton = nullptr;

protected:
	UPROPERTY()
	class UInventoryGridWidget* GridWidget = nullptr;

    // Левая половина экрана: слоты экипировки, карманы, силуэт
    UPROPERTY(BlueprintReadOnly)
    class UCanvasPanel* LeftPanelRef = nullptr;

    UPROPERTY()
    class UImage* LayoutPlaceholderImageRef = nullptr;

    UPROPERTY()
    class UImage* SilhouetteImageRef = nullptr;

    // Правая половина экрана: гриды содержимого надетой экипировки
    UPROPERTY(BlueprintReadOnly)
    class UCanvasPanel* RightPanelRef = nullptr;
    
    // Система отслеживания занятых ячеек
    TArray<TArray<bool>> OccupiedCells; // Двумерный массив занятых ячеек
    void InitializeOccupiedCells();
    void MarkCellsAsOccupied(int32 X, int32 Y, int32 SizeX, int32 SizeY);
    void MarkCellsAsFree(int32 X, int32 Y, int32 SizeX, int32 SizeY);
    bool AreCellsFree(int32 X, int32 Y, int32 SizeX, int32 SizeY) const;
    
    // Описание областей гридов справа
    struct FGridArea
    {
        FVector2D Position = FVector2D::ZeroVector; // в локалях RightPanel
        FVector2D Size = FVector2D::ZeroVector;
        int32 CellsX = 0;
        int32 CellsY = 0;
        FString Name;
    };
    TArray<FGridArea> GridAreas;
    void RegisterGrid(const FString& Name, const FVector2D& Pos, const FVector2D& Size, int32 CellsX, int32 CellsY);
    int32 FindGridAtPoint(const FVector2D& LocalPoint) const;
    FVector2D SnapToCellInGrid(int32 GridIndex, const FVector2D& LocalPoint) const;
    bool TryAutoPlaceInGrid(int32 GridIndex, int32 SizeX, int32 SizeY, int32& OutCellX, int32& OutCellY) const;

    // === UI scaling (resolution-independent layout) ===
    void RecomputeUiScale();
    void UpdateLayoutMetrics();
    void ApplyAdaptivePanelChrome();
    void RefreshAdaptiveLayoutIfNeeded(bool bForce = false);
    void ApplyInventoryLayoutPlaceholder();
    void RepositionLeftPanelLayoutWidgets();
    FVector2D LayoutDesignToPanel(const FVector2D& DesignPos) const;
    FVector2D LayoutDesignSizeToPanel(const FVector2D& DesignSize) const;
    FVector2D LayoutPanelToDesign(const FVector2D& PanelPos) const;
    bool SampleLayoutMouseCoords(FVector2D& OutPanel, FVector2D& OutDesign) const;
    bool TryCopyLayoutMouseCoordsToClipboard();
    void RegisterLayoutWidget(UWidget* Widget, const FVector2D& DesignPos, const FVector2D& DesignSize, bool bHideWithPlaceholder = false, bool bHitTestable = false);
    float ScalePx(float Px) const { return Px * UiScale; }
    FVector2D ScaleVec(const FVector2D& V) const { return V * UiScale; }
    
    /** Масштаб UI относительно дизайн-разрешения (1920x1080). */
    float UiScale = 1.f;
    /** Масштаб координат макета слотов (UiScale * fit-to-panel). */
    float LayoutCoordScale = 1.f;
    FVector2D LayoutOrigin = FVector2D::ZeroVector;
    FVector2D CachedAdaptiveViewportSize = FVector2D::ZeroVector;

    UPROPERTY()
    TObjectPtr<UTextBlock> InventoryTitleText = nullptr;

	/** Корневой Canvas, в который вешаются вкладки / страницы. */
	UPROPERTY()
	TObjectPtr<UCanvasPanel> RootCanvasRef = nullptr;

	UPROPERTY()
	TObjectPtr<UCanvasPanel> InventoryTabBarRef = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> InventoryTabButton = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> InventoryTabLabel = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> JournalTabButton = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> JournalTabLabel = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> EncyclopediaTabButton = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> EncyclopediaTabLabel = nullptr;

	UPROPERTY()
	TObjectPtr<UCanvasPanel> JournalPageRef = nullptr;

	UPROPERTY()
	TObjectPtr<UImage> JournalBackgroundImageRef = nullptr;

	UPROPERTY()
	TObjectPtr<UScrollBox> JournalScrollBoxRef = nullptr;

	UPROPERTY()
	TObjectPtr<UVerticalBox> JournalEntriesBoxRef = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> JournalEmptyTextRef = nullptr;

	UPROPERTY(Transient)
	TArray<TObjectPtr<class UInventoryJournalQuestPinHandler>> JournalPinHandlers;

	EBTZInventoryMainTab ActiveMainTab = EBTZInventoryMainTab::Inventory;

    struct FInventoryLayoutWidgetBinding
    {
        TWeakObjectPtr<UWidget> Widget;
        FVector2D DesignPos = FVector2D::ZeroVector;
        FVector2D DesignSize = FVector2D::ZeroVector;
        bool bHideWithPlaceholder = false;
        bool bHitTestable = false;
    };
    TArray<FInventoryLayoutWidgetBinding> LayoutWidgetBindings;
    /** Базовый пиксельный размер клетки грида, после Scale (по умолчанию 60). */
    float ScaledGridCellPx = 60.f;
    /** Зазор между мини-гридами, после Scale (по умолчанию 6). */
    float ScaledGridGapPx = 6.f;

    // Размещение предметов и проверка занятости
    struct FPlacedItem
    {
        class UInventoryItemWidget* Widget = nullptr;
        int32 GridIndex = INDEX_NONE;
        int32 CellX = 0;
        int32 CellY = 0;
        int32 SizeX = 1;
        int32 SizeY = 1;
        bool bRotated = false;
    };
    TArray<FPlacedItem> Placed;
    bool IsAreaFree(int32 GridIndex, int32 CellX, int32 CellY, int32 SizeX, int32 SizeY, class UInventoryItemWidget* Ignore) const;
    void UpsertPlacement(class UInventoryItemWidget* Widget, int32 GridIndex, int32 CellX, int32 CellY);
    bool IsAreaFreeInEquipment(const class UEquippableItemData* EquipmentData,
                               int32 StartCellX,
                               int32 StartCellY,
                               int32 SizeX,
                               int32 SizeY,
                               const class UInventoryItemData* IgnoredItem) const;

    bool FindNearestFreeCellInEquipment(const class UEquippableItemData* EquipmentData,
                                        int32 SizeX,
                                        int32 SizeY,
                                        int32 StartX,
                                        int32 StartY,
                                        int32& OutX,
                                        int32& OutY,
                                        const class UInventoryItemData* IgnoredItem) const;
    
    // Текущий dnd
    UPROPERTY()
    class UBorder* Highlight = nullptr;
    UPROPERTY()
    class UInventoryItemWidget* DragItem = nullptr;
    bool bDragActive = false;
    /** Пока активен глобальный drag — полный Refresh откладываем (пересборка UI в NativeOnDrop до снятия drag ломает DnD). */
    FTimerHandle DeferredRefreshWhileDragHandle;
    FVector2D DragStartPos = FVector2D::ZeroVector;
    FVector2D DragStartSize = FVector2D::ZeroVector;
    int32 DragStartGridIndex = INDEX_NONE;
    int32 DragStartCellX = 0;
    int32 DragStartCellY = 0;
    
    // Связь данных предмета с его виджетом для сохранения положения между открытиями
    UPROPERTY(BlueprintReadOnly)
    TMap<TObjectPtr<class UInventoryItemData>, TObjectPtr<class UInventoryItemWidget>> ItemToWidget;
    
public:
    // Функции для работы с рюкзаком (legacy - kept for compatibility)
    void RemoveItemWidget(class UInventoryItemWidget* Widget);
    void RemoveItemMapping(class UInventoryItemData* ItemData);
    void ClearItemPosition(class UInventoryItemData* ItemData);
    void SyncBackpack(const TArray<class UInventoryItemData*>& Items);
    void AddBackpackItemIcon(class UInventoryItemData* ItemData);

    

    // Слоты экипировки
    UPROPERTY(BlueprintReadOnly)
    class UCanvasPanel* EquipmentPanelRef = nullptr;
    FVector2D EquipmentSlotSize = FVector2D(80.f, 80.f);
    UPROPERTY()
    TArray<TObjectPtr<class UWidget>> EquipmentSlotWidgets;
    
    // Ссылки на статические слоты экипировки в левой панели
    UPROPERTY()
    class UBorder* VestSlotRef = nullptr; // Ссылка на слот "разгрузка"
    UPROPERTY()
    class UInventoryItemWidget* VestItemWidgetRef = nullptr; // Ссылка на виджет предмета в слоте разгрузки
    
    // Слот бронежилета
    UPROPERTY()
    class UBorder* ArmorSlotRef = nullptr; // Ссылка на слот "бронежилет"
    UPROPERTY()
    class UInventoryItemWidget* ArmorItemWidgetRef = nullptr; // Ссылка на виджет предмета в слоте бронежилета

    // Слот головы (шлем)
    UPROPERTY()
    class UBorder* HelmetSlotRef = nullptr; // Ссылка на слот "голова"
    UPROPERTY()
    class UInventoryItemWidget* HelmetItemWidgetRef = nullptr; // Ссылка на виджет предмета в слоте головы

    // Слот пояса
    UPROPERTY()
    class UBorder* BeltSlotRef = nullptr; // Ссылка на слот "пояс"
    UPROPERTY()
    class UInventoryItemWidget* BeltItemWidgetRef = nullptr; // Ссылка на виджет предмета в слоте пояса

    UPROPERTY()
    class UBorder* PrimaryWeaponSlotRef = nullptr;
    UPROPERTY()
    class UInventoryItemWidget* PrimaryWeaponItemWidgetRef = nullptr;
    UPROPERTY()
    class UBorder* WeaponBackSlotRef = nullptr;
    UPROPERTY()
    class UInventoryItemWidget* WeaponBackItemWidgetRef = nullptr;
    UPROPERTY()
    class UBorder* HolsterSlotRef = nullptr;
    UPROPERTY()
    class UInventoryItemWidget* HolsterItemWidgetRef = nullptr;
    UPROPERTY()
    class UBorder* MeleeWeaponSlotRef = nullptr;
    UPROPERTY()
    class UInventoryItemWidget* MeleeWeaponItemWidgetRef = nullptr;

    // Декоративные спец-слоты (пока без DnD / данных)
    UPROPERTY()
    TArray<class UBorder*> SpecialSlotRefs;
    
    // Гриды жилета (6 отдельных гридов)
    UPROPERTY()
    TArray<class UCanvasPanel*> VestGrids;
    
    // Размеры гридов жилета
    UPROPERTY()
    TArray<FVector2D> VestGridSizes;
    
    // Занятые ячейки гридов жилета (6 гридов)
    TArray<TArray<TArray<bool>>> VestOccupiedCells;

    // Гриды хранилищ модов брони (одна панель на каждый мини‑грид каждого мода с bHasAdditionalStorage)
    UPROPERTY()
    TArray<class UCanvasPanel*> ArmorModGrids;
    UPROPERTY()
    TArray<FVector2D> ArmorModGridSizes;
    // Для каждого элемента ArmorModGrids храним, к какому модулю он относится и индекс мини‑грида внутри этого модуля.
    TArray<class UEquipModBaseItemData*> ArmorModGridModData;
    TArray<int32> ArmorModGridMiniIndices;

    // Гриды хранилища надетого пояса
    UPROPERTY()
    TArray<class UCanvasPanel*> BeltGrids;
    UPROPERTY()
    TArray<FVector2D> BeltGridSizes;
    uint32 CachedBeltLayoutHash = 0;
    float CachedBeltSectionTopY = -1.f;

    // Гриды хранилищ модов пояса
    UPROPERTY()
    TArray<class UCanvasPanel*> BeltModGrids;
    UPROPERTY()
    TArray<FVector2D> BeltModGridSizes;
    UPROPERTY()
    TArray<class UEquipModBaseItemData*> BeltModGridModData;
    UPROPERTY()
    TArray<int32> BeltModGridMiniIndices;
    
    // Ссылки на слот рюкзака
    UPROPERTY()
    class UBorder* BackpackSlotRef = nullptr; // Ссылка на слот "рюкзак"
    UPROPERTY()
    class UInventoryItemWidget* BackpackItemWidgetRef = nullptr; // Ссылка на виджет предмета в слоте рюкзака

    // Мини‑гриды хранилища рюкзака (в новом формате)
    UPROPERTY()
    TArray<class UCanvasPanel*> BackpackGrids;

    UPROPERTY()
    TArray<FVector2D> BackpackGridSizes;

    // Кеш лэйаута, чтобы не пересоздавать гриды каждый апдейт (иначе начинает лагать)
    uint32 CachedVestLayoutHash = 0;
    uint32 CachedBackpackLayoutHash = 0;
    float CachedBackpackTopY = -1.f;

    UPROPERTY()
    class UTextBlock* VestStorageHeaderRef = nullptr;
    UPROPERTY()
    class UTextBlock* BeltStorageHeaderRef = nullptr;
    UPROPERTY()
    class UTextBlock* BackpackStorageHeaderRef = nullptr;

    /** Y подзаголовка (X) и Y начала мини‑гридов (Y) в координатах RightPanelRef. */
    FVector2D ComputeRightPanelBeltLayoutY() const;
    FVector2D ComputeRightPanelBackpackLayoutY() const;
	void EnsureBeltStorageHeader(float LabelY);
	void EnsureBackpackStorageHeader(float LabelY);
    void RepositionBackpackGrids(const FVector2D& BaseTopLeft, const TArray<FIntPoint>& GridSizes, const TArray<FIntPoint>& GridOffsets);
    
    

public:

public:




    // Hover
    UPROPERTY()
    class UInventoryItemWidget* HoverItem = nullptr;


public:
    // Полный рефреш UI
    void RefreshInventoryUI();

	/** Current adaptive inventory grid cell size in panel pixels. */
	float GetScaledGridCellPx() const { return ScaledGridCellPx; }

    // Hover helpers from item widgets
    void SetHoveredItem(class UInventoryItemWidget* Item) { HoverItem = Item; }
    void ClearHoveredItem(class UInventoryItemWidget* Item) { if (HoverItem == Item) HoverItem = nullptr; }

	/** Context menu action: show/toggle centered details window for item. */
	void ToggleItemDetailsWindow(class UInventoryItemData* Item);

    // Обновление отображения грида карманов
    void UpdatePocketsGrid();
    void SyncPocketGridAreasFromWidgets();
    void SyncBackpackGridAreasFromWidgets();
    bool TryDropOnPlayerPocketsByGeometry(class UInventoryItemWidget* DraggedWidget, const FDragDropEvent& InDragDropEvent, const FVector2D& ScreenPos);
    
    // Обновление отображения грида хранилища рюкзака
    void UpdateBackpackStorageGrid();

    // Проверка свободной области для размещения предмета в гриде рюкзака
    bool IsAreaFreeInBackpack(const class UEquippableItemData* BackpackData,
                              int32 StartCellX,
                              int32 StartCellY,
                              int32 SizeX,
                              int32 SizeY,
                              const class UInventoryItemData* IgnoredItem) const;

    // Удаляет ранее созданный виджет данного ItemData из любых контейнеров UI
    void RemoveExistingItemWidget(class UInventoryItemData* ItemData);

    // === Окно хранилища внешнего предмета (модуль/экипировка) ===
    void OpenEquipModStorage(UInventoryItemData* ModItem);
    /** Открыть окно хранилища и явно задать контекст-актор (world pickup/контейнер). */
    void OpenEquipModStorageWithContext(UInventoryItemData* ModItem, class AActor* ContextActor);
    void CloseEquipModStorage();
    void RefreshOpenedEquipModStorage();

    /** Полноэкранная панель лута трупа поверх инвентаря игрока. */
    void OpenCorpseLootView(class ABTZBaseCharacter* Corpse);
    void RefreshCorpseLootSearchUI();
    void CloseCorpseLootView();
    class ABTZBaseCharacter* GetCorpseLootTarget() const { return CorpseLootTarget.Get(); }

    // === Окно модификации бронежилета (ArmorBase и его наследников) ===
    void OpenArmorModWindow(class UEquippableItemData* ArmorItem);
    UFUNCTION()
    void CloseArmorModWindow();

    // === Окно модификации оружия (UWeaponBaseItemData и наследники): сокеты, без сетки ===
    void OpenWeaponModWindow(class UWeaponBaseItemData* WeaponItem);
    UFUNCTION()
    void CloseWeaponModWindow();

private:
	/** Half viewport size, centered — applied every time a mod window opens. */
	void ApplyHalfScreenModWindowLayout(UBorder* WindowBorder, float MinWidth, float MinHeight) const;
    // Текущий открытый предмет внешнего хранилища (модуль/экипировка)
    UPROPERTY()
    TObjectPtr<UInventoryItemData> OpenedEquipMod = nullptr;
    /** Контекст-актор для OpenedEquipMod (world pickup/контейнер). Используется для DnD, когда ItemData не ведёт к актору по Outer-цепочке. */
    UPROPERTY()
    TObjectPtr<class AActor> OpenedEquipModContextActor = nullptr;

    // Виджеты модального окна
    UPROPERTY()
    TObjectPtr<class UImage> EquipModBackdrop = nullptr;
    UPROPERTY()
    TObjectPtr<class UBorder> EquipModWindowBorder = nullptr;
    UPROPERTY()
    TObjectPtr<class UCanvasPanel> EquipModWindowCanvas = nullptr;
    UPROPERTY()
    TObjectPtr<class UTextBlock> EquipModLootSearchProgressText = nullptr;

    void UpdateEquipModLootSearchProgress();

    // Мини‑гриды окна модуля
    UPROPERTY()
    TArray<class UCanvasPanel*> EquipModGrids;
    UPROPERTY()
    TArray<FVector2D> EquipModGridSizes;
    // Для агрегированного внешнего окна: владелец каждого мини‑грида и локальный индекс внутри владельца.
    UPROPERTY()
    TArray<TObjectPtr<UInventoryItemData>> EquipModGridOwners;
    UPROPERTY()
    TArray<int32> EquipModGridOwnerMiniIndices;
    uint32 CachedEquipModLayoutHash = 0;

    void UpdateEquipModStorageGrid();

    UFUNCTION()
    void HandleEquipModCloseClicked();

    // Drag window
    bool bDraggingEquipModWindow = false;
    FVector2D EquipModDragStartMouseScreen = FVector2D::ZeroVector;
    FVector2D EquipModDragStartWindowPos = FVector2D::ZeroVector;

    // Состояние окна модификации бронежилета
    UPROPERTY()
    TObjectPtr<class UEquippableItemData> OpenedArmorForMods = nullptr;

    UPROPERTY()
    TObjectPtr<class UBorder> ArmorModWindowBorder = nullptr;
    UPROPERTY()
    TObjectPtr<class UCanvasPanel> ArmorModWindowCanvas = nullptr;
    UPROPERTY()
    TObjectPtr<class UViewport> ArmorModViewport = nullptr;
    UPROPERTY()
    TObjectPtr<class UImage> ArmorModImage = nullptr;

    /** Актор превью 3D-модели в окне модификации. */
    UPROPERTY()
    TObjectPtr<class AArmorModPreviewActor> ArmorModPreviewActor = nullptr;
    /** Render target для отображения 3D-превью в UImage. */
    UPROPERTY()
    TObjectPtr<class UTextureRenderTarget2D> ArmorModRenderTarget = nullptr;
    /** UE57 migration note: материал для принудительно непрозрачного вывода RT в UImage. */
    UPROPERTY(Transient)
    TObjectPtr<class UMaterialInstanceDynamic> ArmorModPreviewMID = nullptr;

    bool bDraggingArmorModWindow = false;
    FVector2D ArmorModDragStartMouseScreen = FVector2D::ZeroVector;
    FVector2D ArmorModDragStartWindowPos = FVector2D::ZeroVector;

    /** Масштаб изображения превью (колесо мыши). */
    float ArmorModPreviewScale = 1.f;

    /** Ресайз окна модификации за рамку. */
    bool bResizingArmorModWindow = false;
    FVector2D ArmorModResizeStartMouseScreen = FVector2D::ZeroVector;
    FVector2D ArmorModResizeStartSize = FVector2D::ZeroVector;
    FVector2D ArmorModResizeStartPosition = FVector2D::ZeroVector;
    bool bArmorModResizeRight = false;
    bool bArmorModResizeBottom = false;

    // Вращение превью (пока 2D‑вращение картинки как заглушка)
    bool bRotatingArmorPreview = false;
    bool bPanningArmorPreview = false;
    bool bArmorPreviewRmbClickCandidate = false;
    FVector2D ArmorPreviewRmbStartMouse = FVector2D::ZeroVector;
    FVector2D ArmorPreviewLastMouse = FVector2D::ZeroVector;

    /** Ширина зоны ресайза по краю окна (пиксели). */
    static constexpr float ArmorModResizeEdgePx = 8.f;
    static constexpr float ArmorModMinWidth = 320.f;
    static constexpr float ArmorModMinHeight = 240.f;

    /** Режим «выберите мод для установки» после ПКМ → Установить: следующий ЛКМ по моду в инвентаре установит его в сохранённую ячейку. */
    bool bArmorModInstallWaitingClick = false;
    int32 ArmorModInstallSide = 0;
    int32 ArmorModInstallCellX = 0;
    int32 ArmorModInstallCellY = 0;
    /** Индекс мода в InstalledMods для контекстного меню «Снять». */
    int32 ArmorModContextMenuModIndex = -1;

    bool AnyModCanInstallAtArmorCell(int32 Side, int32 CellX, int32 CellY) const;
    void TryInstallModOnArmor(UInventoryItemData* ModItem, int32 Side, int32 CellX, int32 CellY);
    void ClearArmorModHighlight();
    UFUNCTION()
    void OnArmorModContextInstallClicked();
    UFUNCTION()
    void OnArmorModContextUninstallClicked();

    // --- Окно модификации оружия (сокеты) ---
    UPROPERTY()
    TObjectPtr<class UWeaponBaseItemData> OpenedWeaponForMods = nullptr;

    UPROPERTY()
    TObjectPtr<class UBorder> WeaponModWindowBorder = nullptr;
    UPROPERTY()
    TObjectPtr<class UCanvasPanel> WeaponModWindowCanvas = nullptr;
    UPROPERTY()
    TObjectPtr<class UViewport> WeaponModViewport = nullptr;
    UPROPERTY()
    TObjectPtr<class UImage> WeaponModImage = nullptr;

    UPROPERTY()
    TObjectPtr<class AWeaponModPreviewActor> WeaponModPreviewActor = nullptr;
    UPROPERTY()
    TObjectPtr<class UTextureRenderTarget2D> WeaponModRenderTarget = nullptr;
    UPROPERTY(Transient)
    TObjectPtr<class UMaterialInstanceDynamic> WeaponModPreviewMID = nullptr;

    bool bDraggingWeaponModWindow = false;
    FVector2D WeaponModDragStartMouseScreen = FVector2D::ZeroVector;
    FVector2D WeaponModDragStartWindowPos = FVector2D::ZeroVector;
    float WeaponModPreviewScale = 1.f;

    bool bResizingWeaponModWindow = false;
    FVector2D WeaponModResizeStartMouseScreen = FVector2D::ZeroVector;
    FVector2D WeaponModResizeStartSize = FVector2D::ZeroVector;
    FVector2D WeaponModResizeStartPosition = FVector2D::ZeroVector;
    bool bWeaponModResizeRight = false;
    bool bWeaponModResizeBottom = false;

    bool bRotatingWeaponPreview = false;
    FVector2D WeaponPreviewLastMouse = FVector2D::ZeroVector;

    static constexpr float WeaponModResizeEdgePx = 8.f;
    static constexpr float WeaponModMinWidth = 320.f;
    static constexpr float WeaponModMinHeight = 240.f;

    int32 WeaponModContextSocketIndex = INDEX_NONE;

    /** После «Установить» в меню сокета — ЛКМ по модулю в инвентаре. */
    bool bWeaponModInstallWaitingClick = false;
    FName WeaponModPendingInstallSocketName = NAME_None;
    /** Для пункта «Снять»: индекс в InstalledWeaponMods. */
    int32 WeaponModContextMenuInstalledIndex = INDEX_NONE;

	// --- Магазины: режим «выберите стак патронов» ---
	bool bMagazineLoadWaitingClick = false;
	UPROPERTY()
	TObjectPtr<UWpnModMagBaseItemData> PendingMagazineForLoad = nullptr;

	// Details window (invoked from inventory context menu "Подробно")
	UPROPERTY()
	TObjectPtr<UInventoryItemTooltipWidget> ItemDetailsWindow = nullptr;
	UPROPERTY()
	TObjectPtr<UBorder> ItemDetailsOverlayBorder = nullptr;
	TWeakObjectPtr<UInventoryItemData> ItemDetailsWindowItem;

    void TryInstallWeaponModOnWeapon(class UInventoryItemData* ModItem, FName SocketName);

    bool AnyWeaponModCanInstallOnSocket(FName SocketName) const;

    UFUNCTION()
    void OnWeaponModContextInstallClicked();
    UFUNCTION()
    void OnWeaponModContextUninstallClicked();

    // === Лут трупа (оверлей слева) ===
    TWeakObjectPtr<class ABTZBaseCharacter> CorpseLootTarget;
    bool bCorpseLootPanelBuilt = false;

    UPROPERTY()
    TObjectPtr<class UBorder> CorpseLootOverlayBorder = nullptr;
    UPROPERTY()
    TObjectPtr<class UCanvasPanel> CorpseLootCanvas = nullptr;
    UPROPERTY()
    TObjectPtr<class UCanvasPanel> CorpseLootRightPanel = nullptr;

    UPROPERTY()
    TObjectPtr<class UBorder> CorpseVestSlotRef = nullptr;
    UPROPERTY()
    TObjectPtr<class UBorder> CorpseArmorSlotRef = nullptr;
    UPROPERTY()
    TObjectPtr<class UBorder> CorpseHelmetSlotRef = nullptr;
    UPROPERTY()
    TObjectPtr<class UBorder> CorpseBeltSlotRef = nullptr;
    UPROPERTY()
    TObjectPtr<class UBorder> CorpseBackpackSlotRef = nullptr;
    UPROPERTY()
    TObjectPtr<class UBorder> CorpsePrimaryWeaponSlotRef = nullptr;
    UPROPERTY()
    TObjectPtr<class UBorder> CorpseWeaponBackSlotRef = nullptr;
    UPROPERTY()
    TObjectPtr<class UBorder> CorpseHolsterSlotRef = nullptr;

    UPROPERTY()
    TArray<class UCanvasPanel*> CorpseVestGrids;
    UPROPERTY()
    TArray<FVector2D> CorpseVestGridSizes;
    TArray<TArray<TArray<bool>>> CorpseVestOccupiedCells;
    uint32 CachedCorpseVestLayoutHash = 0;

    UPROPERTY()
    TArray<class UCanvasPanel*> CorpseBackpackGrids;
    UPROPERTY()
    TArray<FVector2D> CorpseBackpackGridSizes;
    uint32 CachedCorpseBackpackLayoutHash = 0;

    UPROPERTY()
    TObjectPtr<class UBorder> CorpseLootDragBar = nullptr;
    UPROPERTY()
    TObjectPtr<class UButton> CorpseLootCloseButton = nullptr;
    UPROPERTY()
    TObjectPtr<class UTextBlock> CorpseLootSearchProgressText = nullptr;

    bool bDraggingCorpseLootWindow = false;
    FVector2D CorpseLootDragStartMouseScreen = FVector2D::ZeroVector;
    FVector2D CorpseLootDragStartWindowPos = FVector2D::ZeroVector;

    bool bResizingCorpseLootWindow = false;
    FVector2D CorpseLootResizeStartMouseScreen = FVector2D::ZeroVector;
    FVector2D CorpseLootResizeStartSize = FVector2D::ZeroVector;
    FVector2D CorpseLootResizeStartPosition = FVector2D::ZeroVector;
    bool bCorpseLootResizeRight = false;
    bool bCorpseLootResizeBottom = false;

    static constexpr float CorpseLootResizeEdgePx = 10.f;
    static constexpr float CorpseLootMinWidth = 420.f;
    static constexpr float CorpseLootMinHeight = 320.f;

    UFUNCTION()
    void HandleCorpseLootCloseClicked();

    void EnsureCorpseLootPanelBuilt();
    void UpdateCorpseLootUI();
    void UpdateCorpseLootSearchProgress();
    bool ShouldRevealCorpseLootItem(class UInventoryItemData* Item) const;
    void UpdateCorpseEquipmentSlots();
    void UpdateCorpsePocketsGrid();
    void UpdateCorpseVestGrid();
    void UpdateCorpseBackpackStorageGrid();
    class ABTZBaseCharacter* ResolveLootCorpseForGridName(const FString& GridName) const;
    UInventoryComponent* GetCorpseLootInventory() const;
};
