#include "InventoryWidget.h"
#include "InventoryJournalQuestPinHandler.h"
#include "BackToZaraysk/Inventory/BTZInventoryUISettings.h"
#include "BackToZaraysk/UI/BTZUILayoutScaling.h"
#include "InventoryItemData.h"
#include "BackToZaraysk/Audio/BTZAudioSubsystem.h"
#include "EquippableItemData.h"
#include "EquipmentSlotType.h"
#include "BackToZaraysk/Characters/PlayerCharacter.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Inventory/InventoryStackSplit.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Characters/PlayerCharacter.h"
#include "BackToZaraysk/Inventory/InventoryItemWidget.h"
#include "BackToZaraysk/Components/EquipmentComponent.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/PanelWidget.h"
#include "Components/Image.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Viewport.h"
#include "InventoryGridWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "BackToZaraysk/UI/BTZContextMenuPositioning.h"
#include "Slate/SlateBrushAsset.h"
#include "Styling/SlateColor.h"
#include "Styling/CoreStyle.h"
#include "InventoryItemTooltipWidget.h"
#include "Engine/Texture2D.h"
#include "Components/Border.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "BackToZaraysk/Characters/Controllers/BTZPlayerController.h"
#include "BackToZaraysk/Characters/BTZGameState.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSubsystem.h"
#include "BackToZaraysk/Narrative/Components/BTZPlayerNarrativeComponent.h"
#include "BackToZaraysk/Narrative/Quest/BTZQuestDefinition.h"
#include "BackToZaraysk/Narrative/Quest/BTZQuestRegistry.h"
#include "BackToZaraysk/Inventory/LootSearch/BTZLootSearchQueueBuilder.h"
#include "BackToZaraysk/Inventory/LootSearch/BTZLootSearchSubsystem.h"
#include "BackToZaraysk/Inventory/LootSearch/BTZLootSearchSettings.h"
#include "BackToZaraysk/Health/BTZHealthComponent.h"
#include "BackToZaraysk/Characters/PlayerCharacter.h"
#include "BackToZaraysk/Inventory/InventoryItemWidget.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/GameData/Items/ArmorModPreviewActor.h"
#include "BackToZaraysk/GameData/Items/WeaponModPreviewActor.h"
#include "BackToZaraysk/GameData/Items/WpnModBase.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "BackToZaraysk/Characters/Controllers/BTZPlayerController.h"
#include "BackToZaraysk/GameData/Items/WeaponBase.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "BackToZaraysk/GameData/Items/AmmoBase.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Framework/Application/SlateApplication.h"

namespace BTZInvUILayout
{
	// Координаты в дизайн-пространстве текстуры макета (859x1024, локаль LeftPanel).
	constexpr float LayoutDesignW = 859.f;
	constexpr float LayoutDesignH = 1024.f;

	constexpr float LeftColX = 33.f;
	constexpr float RightColX = 690.f;
	constexpr float LeftSlotW = 135.f;
	constexpr float RightSlotW = 140.7f; // 210 * 0.67 — правая колонка на 33% уже (кроме карманов)

	constexpr float GridCellDesign = 60.f;

	struct FRect { float X; float Y; float W; float H; };

	// Координаты внутренних рамок слотов (design 859x1024, левый верхний угол).
	// Левая колонка
	constexpr FRect SlotPrimaryWeapon = { LeftColX, 70.f, LeftSlotW, 36.f };
	constexpr FRect SlotWeaponBack    = { LeftColX, 165.f, LeftSlotW, 42.f };
	constexpr FRect SlotHolster       = { LeftColX, 305.f, LeftSlotW, 49.f };
	constexpr FRect SlotMeleeWeapon   = { LeftColX, 392.f, LeftSlotW, 49.f };
	constexpr FRect SlotArmor         = { LeftColX, 511.f, LeftSlotW, 59.f };
	constexpr FRect SlotVest          = { LeftColX, 610.f, LeftSlotW, 59.f };
	constexpr FRect SlotBelt          = { LeftColX, 704.f, LeftSlotW, 59.f };
	constexpr FRect SlotOuterwear     = { LeftColX, 827.f, LeftSlotW, 59.f };
	constexpr FRect SlotPants         = { LeftColX, 922.f, LeftSlotW, 59.f };

	// Правая колонка
	constexpr FRect SlotHelmet        = { RightColX, 55.f, RightSlotW, 72.f };
	constexpr FRect SlotHeadphones    = { RightColX, 147.f, RightSlotW, 79.f };
	constexpr FRect SlotGlasses       = { RightColX, 241.f, RightSlotW, 79.f };
	constexpr FRect SlotFace          = { RightColX, 322.f, RightSlotW, 79.f };
	constexpr FRect SlotBackpack      = { RightColX, 465.f, RightSlotW, 59.f };

	constexpr float PocketsY = 608.f;
	constexpr float PocketCellW = GridCellDesign;
	constexpr float PocketCellH = GridCellDesign;

	constexpr FRect SlotGloves        = { RightColX, 734.f, RightSlotW, 59.f };
	constexpr FRect SlotBoots         = { RightColX, 809.f, RightSlotW, 59.f };

	constexpr float SpecSlotsY = 927.f;
	constexpr float SpecSlotsStartX = 623.f;
	constexpr float SpecSlotW = 40.f;
	constexpr float SpecSlotH = 56.f;
	constexpr float SpecSlotGap = 48.f;

	inline float GridColumnX(int32 Index)
	{
		static const float Xs[4] = { 630.f, 678.f, 726.f, 774.f };
		return Xs[FMath::Clamp(Index, 0, 3)];
	}

	inline float SpecColumnX(int32 Index)
	{
		return SpecSlotsStartX + (float)FMath::Clamp(Index, 0, 3) * SpecSlotGap;
	}

	// Правая панель экрана: хранилища экипировки.
	constexpr float StorageMainHeaderH = 26.f;
	constexpr float StorageSubHeaderH = 20.f;
	constexpr float StorageSectionGap = 12.f;
	constexpr float StorageLabelToGridGap = 8.f;
	constexpr float VestBlockTopY = 28.f;
	constexpr float VestGridTopY = VestBlockTopY + StorageSubHeaderH + StorageLabelToGridGap;

	// Показатели здоровья на силуэте (design, левый верхний угол).
	constexpr float HealthTextW = 56.f;
	constexpr float HealthTextH = 14.f;
	constexpr FRect HealthHead     = { 400.f, 164.f, HealthTextW, HealthTextH };
	constexpr FRect HealthThorax   = { 402.f, 319.f, HealthTextW, HealthTextH };
	constexpr FRect HealthStomach  = { 400.f, 431.f, HealthTextW, HealthTextH };
	constexpr FRect HealthLeftArm  = { 288.f, 442.f, HealthTextW, HealthTextH };
	constexpr FRect HealthRightArm = { 527.f, 442.f, HealthTextW, HealthTextH };
	constexpr FRect HealthLeftLeg  = { 342.f, 690.f, HealthTextW, HealthTextH };
	constexpr FRect HealthRightLeg = { 467.f, 690.f, HealthTextW, HealthTextH };

	// Общее здоровье: panel 372,914 / design 297,911.
	constexpr float HealthTotalTextW = 72.f;
	constexpr float HealthTotalTextH = 16.f;
	constexpr FRect HealthTotal = { 297.f, 911.f, HealthTotalTextW, HealthTotalTextH };
}

namespace
{
constexpr bool bShowInventoryHealthPanel = true;
constexpr bool bShowInventoryLayoutMouseCoords = true;

static bool TryDropWeaponOnSlot(UInventoryWidget* Self, UBorder* SlotBorder, const FVector2D& ScreenPos,
	UInventoryItemWidget* DraggedWidget, ABTZPlayerController* PC, EEquipmentSlotType TargetSlot)
{
	if (!Self || !SlotBorder || !DraggedWidget || !PC)
	{
		return false;
	}
	if (!SlotBorder->GetCachedGeometry().IsUnderLocation(ScreenPos))
	{
		return false;
	}
	if (!DraggedWidget->ItemData || !DraggedWidget->ItemData->IsA(UWeaponBaseItemData::StaticClass()))
	{
		return false;
	}
	if (DraggedWidget->ItemData->IsA(UPistolBaseItemData::StaticClass()) && TargetSlot != Holster)
	{
		return false;
	}
	APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(Self->GetOwningPlayerPawn());
	if (!PlayerChar || !PlayerChar->InventoryComponent)
	{
		return false;
	}
	if (PlayerChar->InventoryComponent->GetEquippedItem(TargetSlot))
	{
		return false;
	}
	UEquippableItemData* W = Cast<UEquippableItemData>(DraggedWidget->ItemData);
	if (!W)
	{
		return false;
	}
	AWeaponBase::ApplyWeaponSlotToEquippableData(W, TargetSlot);
	PC->Server_DndEquipToSlot(W);
	DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));
	return true;
}

static bool TryDragOverWeaponSlot(UInventoryWidget* Self, UBorder* SlotBorder, const FVector2D& ScreenPos,
	UInventoryItemWidget* DraggedWidget, EEquipmentSlotType TargetSlot)
{
	if (!Self || !SlotBorder || !DraggedWidget)
	{
		return false;
	}
	if (!SlotBorder->GetCachedGeometry().IsUnderLocation(ScreenPos))
	{
		return false;
	}
	if (!DraggedWidget->ItemData || !DraggedWidget->ItemData->IsA(UWeaponBaseItemData::StaticClass()))
	{
		return false;
	}
	if (DraggedWidget->ItemData->IsA(UPistolBaseItemData::StaticClass()) && TargetSlot != Holster)
	{
		return false;
	}
	APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(Self->GetOwningPlayerPawn());
	if (!PlayerChar || !PlayerChar->InventoryComponent)
	{
		return false;
	}
	if (PlayerChar->InventoryComponent->GetEquippedItem(TargetSlot))
	{
		return false;
	}
	return true;
}

static bool TryDropWeaponOnCorpseSlot(UInventoryWidget* Self, UBorder* SlotBorder, const FVector2D& ScreenPos,
	UInventoryItemWidget* DraggedWidget, ABTZPlayerController* PC, EEquipmentSlotType TargetSlot)
{
	if (!Self || !SlotBorder || !DraggedWidget || !PC)
	{
		return false;
	}
	ABTZBaseCharacter* Corpse = Self->GetCorpseLootTarget();
	if (!Corpse || !SlotBorder->GetCachedGeometry().IsUnderLocation(ScreenPos))
	{
		return false;
	}
	if (!DraggedWidget->ItemData || !DraggedWidget->ItemData->IsA(UWeaponBaseItemData::StaticClass()))
	{
		return false;
	}
	if (DraggedWidget->ItemData->IsA(UPistolBaseItemData::StaticClass()) && TargetSlot != Holster)
	{
		return false;
	}
	UInventoryComponent* CInv = Corpse->FindComponentByClass<UInventoryComponent>();
	if (!CInv || CInv->GetEquippedItem(TargetSlot))
	{
		return false;
	}
	UEquippableItemData* W = Cast<UEquippableItemData>(DraggedWidget->ItemData);
	if (!W)
	{
		return false;
	}
	AWeaponBase::ApplyWeaponSlotToEquippableData(W, TargetSlot);
	PC->Server_DndCorpseEquipToSlot(Corpse, W);
	DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));
	return true;
}

static bool TryDragOverCorpseWeaponSlot(UInventoryWidget* Self, UBorder* SlotBorder, const FVector2D& ScreenPos,
	UInventoryItemWidget* DraggedWidget, EEquipmentSlotType TargetSlot)
{
	if (!Self || !SlotBorder || !DraggedWidget)
	{
		return false;
	}
	ABTZBaseCharacter* Corpse = Self->GetCorpseLootTarget();
	if (!Corpse || !SlotBorder->GetCachedGeometry().IsUnderLocation(ScreenPos))
	{
		return false;
	}
	if (!DraggedWidget->ItemData || !DraggedWidget->ItemData->IsA(UWeaponBaseItemData::StaticClass()))
	{
		return false;
	}
	if (DraggedWidget->ItemData->IsA(UPistolBaseItemData::StaticClass()) && TargetSlot != Holster)
	{
		return false;
	}
	UInventoryComponent* CInv = Corpse->FindComponentByClass<UInventoryComponent>();
	if (!CInv || CInv->GetEquippedItem(TargetSlot))
	{
		return false;
	}
	return true;
}
}
#include "BackToZaraysk/Actors/ContainerBase.h"
#include "EngineUtils.h"
#include "BackToZaraysk/GameData/Items/VestBase.h"
#include "BackToZaraysk/GameData/Items/TacticalVest.h"
#include "BackToZaraysk/GameData/Items/BackpackBase.h"
#include "BackToZaraysk/GameData/Items/BeltBase.h"
#include "BackToZaraysk/GameData/Items/EquipModBase.h"
#include "BackToZaraysk/GameData/Items/EquipmentBase.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBackpack.h"
#include "InputCoreTypes.h"
#include "Framework/Application/SlateApplication.h"

namespace
{
    inline uint32 HashIntPoint(const FIntPoint& P)
    {
        // Не полагаемся на GetTypeHash(FIntPoint) (в некоторых конфигурациях его может не быть)
        return HashCombineFast(::GetTypeHash(P.X), ::GetTypeHash(P.Y));
    }

    inline uint32 HashGridLayout(const TArray<FIntPoint>& Sizes, const TArray<FIntPoint>& Offsets)
    {
        uint32 H = ::GetTypeHash(Sizes.Num());
        for (int32 i = 0; i < Sizes.Num(); ++i)
        {
            H = HashCombineFast(H, HashIntPoint(Sizes[i]));
            const FIntPoint Off = Offsets.IsValidIndex(i) ? Offsets[i] : FIntPoint(0, 0);
            H = HashCombineFast(H, HashIntPoint(Off));
        }
        return H;
    }

    // Табличная раскладка: Offset=(Col,Row) задаёт номер столбца/строки.
    // Позиции считаются по max ширинам столбцов и max высотам строк + фиксированный GapPx.
    inline void BuildTableLayoutPx(const TArray<FIntPoint>& SizesCells,
        const TArray<FIntPoint>& OffsetsCR,
        int32 CellSizePx,
        int32 GapPx,
        TMap<int32, float>& OutColStartPx,
        TMap<int32, float>& OutRowStartPx)
    {
        OutColStartPx.Reset();
        OutRowStartPx.Reset();

        TMap<int32, int32> ColMaxW;
        TMap<int32, int32> RowMaxH;
        for (int32 i = 0; i < SizesCells.Num(); ++i)
        {
            const FIntPoint Sz = SizesCells[i];
            const FIntPoint Off = OffsetsCR.IsValidIndex(i) ? OffsetsCR[i] : FIntPoint(i, 0);
            const int32 Col = Off.X;
            const int32 Row = Off.Y;
            ColMaxW.FindOrAdd(Col) = FMath::Max(ColMaxW.FindOrAdd(Col), FMath::Max(1, Sz.X));
            RowMaxH.FindOrAdd(Row) = FMath::Max(RowMaxH.FindOrAdd(Row), FMath::Max(1, Sz.Y));
        }

        TArray<int32> Cols;
        ColMaxW.GetKeys(Cols);
        Cols.Sort();
        float XCursor = 0.f;
        for (const int32 Col : Cols)
        {
            OutColStartPx.Add(Col, XCursor);
            XCursor += (float)(ColMaxW[Col] * CellSizePx + GapPx);
        }

        TArray<int32> Rows;
        RowMaxH.GetKeys(Rows);
        Rows.Sort();
        float YCursor = 0.f;
        for (const int32 Row : Rows)
        {
            OutRowStartPx.Add(Row, YCursor);
            YCursor += (float)(RowMaxH[Row] * CellSizePx + GapPx);
        }
    }

	static bool TArrayHasPositiveGridSizesLocal(const TArray<FIntPoint>& Sizes)
	{
		for (const FIntPoint& P : Sizes)
		{
			if (P.X > 0 && P.Y > 0)
			{
				return true;
			}
		}
		return false;
	}

	/** Гриды на реплицированном акторе (цепочка outer от ItemData), без «открыть всё под пикапом». */
	static bool PickupOuterChainHasReplicatedStorageGrids(const UInventoryItemData* Data)
	{
		if (!Data)
		{
			return false;
		}
		for (UObject* W = Data->GetOuter(); W; W = W->GetOuter())
		{
			if (const AVestBase* V = Cast<AVestBase>(W))
			{
				return V->StorageGridCount > 0 && TArrayHasPositiveGridSizesLocal(V->StorageGridSizes);
			}
			if (const ABackpackBase* B = Cast<ABackpackBase>(W))
			{
				return B->StorageGridCount > 0 && TArrayHasPositiveGridSizesLocal(B->StorageGridSizes);
			}
			if (const ABeltBase* Be = Cast<ABeltBase>(W))
			{
				return Be->StorageGridCount > 0 && TArrayHasPositiveGridSizesLocal(Be->StorageGridSizes);
			}
			if (const AEquipModBase* M = Cast<AEquipModBase>(W))
			{
				return M->bIsHasGrid && TArrayHasPositiveGridSizesLocal(M->StorageGridSizes);
			}
		}
		return false;
	}

    static bool TryGetOuterChainStorageGridSizes(const UInventoryItemData* Data, TArray<FIntPoint>& OutSizes)
    {
        OutSizes.Reset();
        if (!Data)
        {
            return false;
        }
        for (UObject* W = Data->GetOuter(); W; W = W->GetOuter())
        {
            if (const AVestBase* V = Cast<AVestBase>(W))
            {
                if (V->StorageGridSizes.Num() > 0 && TArrayHasPositiveGridSizesLocal(V->StorageGridSizes))
                {
                    OutSizes = V->StorageGridSizes;
                    return true;
                }
            }
            if (const ABackpackBase* B = Cast<ABackpackBase>(W))
            {
                if (B->StorageGridSizes.Num() > 0 && TArrayHasPositiveGridSizesLocal(B->StorageGridSizes))
                {
                    OutSizes = B->StorageGridSizes;
                    return true;
                }
            }
            if (const ABeltBase* Be = Cast<ABeltBase>(W))
            {
                if (Be->StorageGridSizes.Num() > 0 && TArrayHasPositiveGridSizesLocal(Be->StorageGridSizes))
                {
                    OutSizes = Be->StorageGridSizes;
                    return true;
                }
            }
            if (const AEquipModBase* M = Cast<AEquipModBase>(W))
            {
                if (M->StorageGridSizes.Num() > 0 && TArrayHasPositiveGridSizesLocal(M->StorageGridSizes))
                {
                    OutSizes = M->StorageGridSizes;
                    return true;
                }
            }
        }
        return false;
    }

	/** После OnRep RepEquipmentMirror stub-объекты пересоздаются; виджет может держать старый UObject*. */
	UInventoryItemData* ResolveCurrentOpenStorageItem(UInventoryItemData* Requested, class APlayerCharacter* PC)
	{
		if (!Requested || !PC)
		{
			return Requested;
		}
		// Экземпляр на пикапе/снаряжении в мире: bIsEquipped может остаться true после снятия —
		// иначе ниже подмена на GetEquippedItem открывает ЧУЖОЙ предмет из инвентаря, не лежащий в мире.
		for (UObject* W = Requested->GetOuter(); W; W = W->GetOuter())
		{
			if (Cast<APickupBase>(W) || Cast<AEquipmentBase>(W) || Cast<AEquipModBase>(W) || Cast<APickupBackpack>(W))
			{
				return Requested;
			}
		}
		if (!PC->InventoryComponent)
		{
			return Requested;
		}
		UInventoryComponent* Inv = PC->InventoryComponent;

		if (UEquippableItemData* Eq = Cast<UEquippableItemData>(Requested))
		{
			if (Eq->bIsEquipped && Eq->EquipmentSlot != EEquipmentSlotType::None)
			{
				if (UEquippableItemData* Cur = Inv->GetEquippedItem(Eq->EquipmentSlot))
				{
					return Cur;
				}
			}
		}

		if (UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(Requested))
		{
			if (UEquippableItemData* ArmorItem = Inv->GetEquippedItem(EEquipmentSlotType::Armor))
			{
				for (const FInstalledArmorMod& Im : ArmorItem->InstalledMods)
				{
					if (Im.ModItemData == Requested)
					{
						return Requested;
					}
				}
				for (const FInstalledArmorMod& Im : ArmorItem->InstalledMods)
				{
					UEquipModBaseItemData* Cur = Cast<UEquipModBaseItemData>(Im.ModItemData);
					if (!Cur)
					{
						continue;
					}
					if (Cur->GetClass() == Mod->GetClass() && Cur->ModSlotSize == Mod->ModSlotSize)
					{
						return Cur;
					}
				}
			}
		}
		return Requested;
	}

	// Размер мини‑грида жилета по индексу. Если VestData->AdditionalGrids заполнен — используем его,
	// иначе фолбэк на старую конфигурацию 6 мини‑гридов: 1x1,1x1,1x2,1x2,1x1,1x1
	inline FIntPoint VestMiniGridSizeByIndex(const UEquippableItemData* VestData, int32 GridIdx)
	{
		if (VestData && VestData->AdditionalGrids.Num() > 0 && VestData->AdditionalGrids.IsValidIndex(GridIdx))
		{
			const FIntPoint P = VestData->AdditionalGrids[GridIdx];
			return FIntPoint(FMath::Max(1, P.X), FMath::Max(1, P.Y));
		}
		if (GridIdx == 2 || GridIdx == 3) return FIntPoint(1, 2);
		return FIntPoint(1, 1);
	}

	inline int32 VestGridIndexFromVestGridWidgetName(const FString& WidgetName)
	{
		// "VestGrid_жилет3" -> 2
		FString Name = WidgetName;
		Name.RemoveFromStart(TEXT("VestGrid_"));
		if (Name.RemoveFromStart(TEXT("жилет")))
		{
			const int32 Parsed = FCString::Atoi(*Name);
			if (Parsed > 0) return Parsed - 1;
		}
		return INDEX_NONE;
	}

	// Новый формат жилета: StoredGridByItem/PersistentGridByItem = индекс мини‑грида 0..5,
	// StoredCellByItem/PersistentCellByItem = локальная клетка внутри мини‑грида.
	// Поддерживаем миграцию со старого формата, где StoredCellByItem было "глобальным" (X=секция 0..5, Y=ряд 0..1).
	inline bool GetVestPlacement(const UEquippableItemData* VestData, const UInventoryItemData* Item, int32& OutGridIdx, FIntPoint& OutLocalCell)
	{
		if (!VestData || !Item) return false;

		const int32* GridPtr = VestData->PersistentGridByItem.Find(Item);
		if (!GridPtr) GridPtr = VestData->StoredGridByItem.Find(Item);

		const FIntPoint* CellPtr = VestData->PersistentCellByItem.Find(Item);
		if (!CellPtr) CellPtr = VestData->StoredCellByItem.Find(Item);

		if (!CellPtr && !GridPtr) return false;

		if (GridPtr)
		{
			OutGridIdx = *GridPtr;
			OutLocalCell = CellPtr ? *CellPtr : FIntPoint(0, 0);
			return true;
		}

		// Миграция: X трактуем как GridIdx, Y — как local Y, local X всегда 0
		OutGridIdx = CellPtr->X;
		OutLocalCell = FIntPoint(0, CellPtr->Y);
		return true;
	}

	inline bool GetVestRotation(const UEquippableItemData* VestData, const UInventoryItemData* Item, bool& bOutRotated)
	{
		bOutRotated = false;
		if (!VestData || !Item) return false;
		if (const bool* R = VestData->PersistentRotByItem.Find(Item)) { bOutRotated = *R; return true; }
		if (const bool* R2 = VestData->StoredRotByItem.Find(Item)) { bOutRotated = *R2; return true; }
		return false;
	}

	inline bool IsAreaFreeInVestMiniGrid(const UEquippableItemData* VestData,
		int32 GridIdx,
		int32 StartCellX,
		int32 StartCellY,
		int32 SizeX,
		int32 SizeY,
		const UInventoryItemData* IgnoredItem)
	{
		if (!VestData) return false;
		const int32 MaxGrids = (VestData->AdditionalGrids.Num() > 0) ? VestData->AdditionalGrids.Num() : 6;
		if (GridIdx < 0 || GridIdx >= MaxGrids) return false;

		const FIntPoint GridSize = VestMiniGridSizeByIndex(VestData, GridIdx);
		if (StartCellX < 0 || StartCellY < 0) return false;
		if (StartCellX + SizeX > GridSize.X || StartCellY + SizeY > GridSize.Y) return false;

		for (const TPair<TObjectPtr<UInventoryItemData>, FIntPoint>& Pair : VestData->StoredCellByItem)
		{
			UInventoryItemData* Other = Pair.Key;
			if (!Other || Other == IgnoredItem) continue;

			int32 OtherGridIdx = INDEX_NONE;
			FIntPoint OtherCell(0, 0);
			if (!GetVestPlacement(VestData, Other, OtherGridIdx, OtherCell)) continue;
			if (OtherGridIdx != GridIdx) continue;

			bool bOtherRot = false;
			GetVestRotation(VestData, Other, bOtherRot);
			const int32 OtherSizeX = bOtherRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
			const int32 OtherSizeY = bOtherRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);

			const bool bOverlapX = !(StartCellX + SizeX <= OtherCell.X || OtherCell.X + OtherSizeX <= StartCellX);
			const bool bOverlapY = !(StartCellY + SizeY <= OtherCell.Y || OtherCell.Y + OtherSizeY <= StartCellY);
			if (bOverlapX && bOverlapY)
			{
				return false;
			}
		}
		return true;
	}

    inline int32 BackpackGridIndexFromAreaName(const FString& AreaName)
    {
        // "рюкзак3" -> 2
        FString Name = AreaName;
        if (Name.RemoveFromStart(TEXT("рюкзак")))
        {
            const int32 Parsed = FCString::Atoi(*Name);
            if (Parsed > 0) return Parsed - 1;
        }
        return 0;
    }

    inline int32 EquipModGridIndexFromAreaName(const FString& AreaName)
    {
        // "модуль3" -> 2
        FString Name = AreaName;
        if (Name.RemoveFromStart(TEXT("модуль")))
        {
            const int32 Parsed = FCString::Atoi(*Name);
            if (Parsed > 0) return Parsed - 1;
        }
        return 0;
    }

    inline const UEquipModBaseItemData* AsEquipModStorage(const UInventoryItemData* Data)
    {
        return Cast<UEquipModBaseItemData>(Data);
    }

    inline const UEquippableItemData* AsEquippableStorage(const UInventoryItemData* Data)
    {
        return Cast<UEquippableItemData>(Data);
    }

    inline bool EquipModActorHasReplicatedStorageGrid(const UInventoryItemData* Data)
    {
        const UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(Data);
        if (!Mod)
        {
            return false;
        }
        if (const AEquipModBase* A = Cast<AEquipModBase>(Mod->GetOuter()))
        {
            return A->bIsHasGrid && A->StorageGridSizes.Num() > 0;
        }
        return false;
    }

    inline bool HasAdditionalStorage(const UInventoryItemData* Data)
    {
        if (const UEquipModBaseItemData* Mod = AsEquipModStorage(Data))
        {
            if (Mod->bHasAdditionalStorage)
            {
                return true;
            }
            // Пока поля ItemInstance догоняют сервер, грид уже может быть на реплицированном акторе мода.
            return EquipModActorHasReplicatedStorageGrid(Data);
        }
        if (const UEquippableItemData* Eq = AsEquippableStorage(Data))
        {
            if (Eq->bHasAdditionalStorage)
            {
                return true;
            }
            // Для выброшенной экипировки размеры/конфигурация хранилища часто живут на акторе (ABackpackBase/AVestBase/ABeltBase)
            // и реплицируются раньше, чем успевают приехать/обновиться флаги в ItemInstance.
            return PickupOuterChainHasReplicatedStorageGrids(Data);
        }
        return false;
    }

    /** Outer — пикап жилета/рюкзака/пояса/мода: хранилище задано на акторе в BP и реплицируется раньше полей ItemInstance. */
    inline bool IsWorldStoragePickupActor(const UInventoryItemData* Data)
    {
        if (!Data) return false;
        const bool bEqOrMod = Cast<UEquippableItemData>(Data) || Cast<UEquipModBaseItemData>(Data);
        if (!bEqOrMod)
        {
            return false;
        }
        // Репликация иногда даёт не прямой outer = пикап — обходим цепочку вверх.
        for (UObject* W = Data->GetOuter(); W; W = W->GetOuter())
        {
            if (Cast<AEquipmentBase>(W) || Cast<AEquipModBase>(W) || Cast<APickupBackpack>(W) || Cast<APickupBase>(W))
            {
                return true;
            }
        }
        return false;
    }

    inline bool HasAdditionalStorageOrWorldPickup(const UInventoryItemData* Data)
    {
        return HasAdditionalStorage(Data) || IsWorldStoragePickupActor(Data);
    }

    inline const TArray<TObjectPtr<UInventoryItemData>>* GetPersistentStorage(const UInventoryItemData* Data)
    {
        if (const UEquipModBaseItemData* Mod = AsEquipModStorage(Data)) return &Mod->PersistentStorage;
        if (const UEquippableItemData* Eq = AsEquippableStorage(Data)) return &Eq->PersistentStorage;
        return nullptr;
    }

    inline TArray<TObjectPtr<UInventoryItemData>>* GetPersistentStorageMutable(UInventoryItemData* Data)
    {
        if (UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(Data)) return &Mod->PersistentStorage;
        if (UEquippableItemData* Eq = Cast<UEquippableItemData>(Data)) return &Eq->PersistentStorage;
        return nullptr;
    }

    inline void GetStorageItemsForInstallChecks(const UInventoryItemData* Owner, TArray<UInventoryItemData*>& OutItems)
    {
        OutItems.Reset();
        if (const UEquipModBaseItemData* ModOwner = Cast<UEquipModBaseItemData>(Owner))
        {
            if (ModOwner->RepPersistentStorageRows.Num() > 0)
            {
                for (const FRepPersistentStorageRow& Row : ModOwner->RepPersistentStorageRows)
                {
                    if (Row.Item) OutItems.AddUnique(Row.Item);
                }
            }
            else
            {
                for (UInventoryItemData* It : ModOwner->PersistentStorage)
                {
                    if (It) OutItems.AddUnique(It);
                }
            }
            return;
        }
        if (const UEquippableItemData* EqOwner = Cast<UEquippableItemData>(Owner))
        {
            if (EqOwner->RepPersistentStorageRows.Num() > 0)
            {
                for (const FRepPersistentStorageRow& Row : EqOwner->RepPersistentStorageRows)
                {
                    if (Row.Item) OutItems.AddUnique(Row.Item);
                }
            }
            else
            {
                for (UInventoryItemData* It : EqOwner->PersistentStorage)
                {
                    if (It) OutItems.AddUnique(It);
                }
            }
        }
    }

    static bool AnyItemMatchesInstallSources(const UInventoryComponent* Inv, TFunctionRef<bool(UInventoryItemData*)> Predicate)
    {
        if (!Inv)
        {
            return false;
        }

        auto CheckArray = [&](const TArray<TObjectPtr<UInventoryItemData>>& Items) -> bool
        {
            for (UInventoryItemData* Item : Items)
            {
                if (Item && Predicate(Item))
                {
                    return true;
                }
            }
            return false;
        };

        auto CheckOwnerStorage = [&](const UInventoryItemData* Owner) -> bool
        {
            TArray<UInventoryItemData*> StorageItems;
            GetStorageItemsForInstallChecks(Owner, StorageItems);
            for (UInventoryItemData* Item : StorageItems)
            {
                if (Item && Predicate(Item))
                {
                    return true;
                }
            }
            return false;
        };

        if (CheckArray(Inv->BackpackItems) || CheckArray(Inv->BeltStorageItems) ||
            CheckArray(Inv->Pocket1Items) || CheckArray(Inv->Pocket2Items) ||
            CheckArray(Inv->Pocket3Items) || CheckArray(Inv->Pocket4Items))
        {
            return true;
        }

        static const EEquipmentSlotType SlotsToInspect[] =
        {
            Helmet, Vest, Belt, Backpack, PrimaryWeapon, SecondaryWeapon, Melee, Armor, WeaponBack, Holster
        };

        for (EEquipmentSlotType SlotType : SlotsToInspect)
        {
            UEquippableItemData* Equipped = Inv->GetEquippedItem(SlotType);
            if (!Equipped)
            {
                continue;
            }
            if (CheckOwnerStorage(Equipped))
            {
                return true;
            }
            for (const FInstalledArmorMod& Inst : Equipped->InstalledMods)
            {
                if (Inst.ModItemData && CheckOwnerStorage(Inst.ModItemData))
                {
                    return true;
                }
            }
        }

        return false;
    }

    inline void SetStoragePlacement(UInventoryItemData* Owner, UInventoryItemData* Item, int32 GridIdx, FIntPoint Cell, bool bRot)
    {
        if (UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(Owner))
        {
            Mod->StoredGridByItem.Add(Item, GridIdx);
            Mod->PersistentGridByItem.Add(Item, GridIdx);
            Mod->StoredCellByItem.Add(Item, Cell);
            Mod->PersistentCellByItem.Add(Item, Cell);
            Mod->StoredRotByItem.Add(Item, bRot);
            Mod->PersistentRotByItem.Add(Item, bRot);
            return;
        }
        if (UEquippableItemData* Eq = Cast<UEquippableItemData>(Owner))
        {
            Eq->StoredGridByItem.Add(Item, GridIdx);
            Eq->PersistentGridByItem.Add(Item, GridIdx);
            Eq->StoredCellByItem.Add(Item, Cell);
            Eq->PersistentCellByItem.Add(Item, Cell);
            Eq->StoredRotByItem.Add(Item, bRot);
            Eq->PersistentRotByItem.Add(Item, bRot);
            return;
        }
    }

    inline FIntPoint EquipModMiniGridSizeByIndex(const UInventoryItemData* ModData, int32 GridIdx)
    {
        if (const UEquipModBaseItemData* Mod = AsEquipModStorage(ModData))
        {
            if (Mod->AdditionalGrids.Num() > 0 && Mod->AdditionalGrids.IsValidIndex(GridIdx))
            {
                const FIntPoint P = Mod->AdditionalGrids[GridIdx];
                return FIntPoint(FMath::Max(1, P.X), FMath::Max(1, P.Y));
            }
            return FIntPoint(FMath::Max(1, Mod->AdditionalGridSize.X), FMath::Max(1, Mod->AdditionalGridSize.Y));
        }
        if (const UEquippableItemData* Eq = AsEquippableStorage(ModData))
        {
            // Для world-pickup'ов размеры мини-гридов могут жить только на акторе (ABackpackBase/AVestBase/ABeltBase)
            // и приходить раньше, чем заполнится AdditionalGrids в ItemInstance.
            TArray<FIntPoint> OuterSizes;
            if (TryGetOuterChainStorageGridSizes(ModData, OuterSizes) && OuterSizes.IsValidIndex(GridIdx))
            {
                const FIntPoint P = OuterSizes[GridIdx];
                return FIntPoint(FMath::Max(1, P.X), FMath::Max(1, P.Y));
            }
            if (Eq->AdditionalGrids.Num() > 0 && Eq->AdditionalGrids.IsValidIndex(GridIdx))
            {
                const FIntPoint P = Eq->AdditionalGrids[GridIdx];
                return FIntPoint(FMath::Max(1, P.X), FMath::Max(1, P.Y));
            }
            return FIntPoint(FMath::Max(1, Eq->AdditionalGridSize.X), FMath::Max(1, Eq->AdditionalGridSize.Y));
        }
        return FIntPoint(1, 1);
    }

    inline bool GetEquipModPlacement(const UInventoryItemData* ModData, const UInventoryItemData* Item, int32& OutGridIdx, FIntPoint& OutLocalCell)
    {
        if (!ModData || !Item) return false;
        const int32* GridPtr = nullptr;
        const FIntPoint* CellPtr = nullptr;
        if (const UEquipModBaseItemData* Mod = AsEquipModStorage(ModData))
        {
            GridPtr = Mod->PersistentGridByItem.Find(Item);
            if (!GridPtr) GridPtr = Mod->StoredGridByItem.Find(Item);
            CellPtr = Mod->PersistentCellByItem.Find(Item);
            if (!CellPtr) CellPtr = Mod->StoredCellByItem.Find(Item);
        }
        else if (const UEquippableItemData* Eq = AsEquippableStorage(ModData))
        {
            GridPtr = Eq->PersistentGridByItem.Find(Item);
            if (!GridPtr) GridPtr = Eq->StoredGridByItem.Find(Item);
            CellPtr = Eq->PersistentCellByItem.Find(Item);
            if (!CellPtr) CellPtr = Eq->StoredCellByItem.Find(Item);
        }
        else
        {
            return false;
        }

        if (!CellPtr && !GridPtr) return false;
        OutGridIdx = GridPtr ? *GridPtr : 0;
        OutLocalCell = CellPtr ? *CellPtr : FIntPoint(0, 0);
        return true;
    }

    inline bool GetEquipModRotation(const UInventoryItemData* ModData, const UInventoryItemData* Item, bool& bOutRotated)
    {
        bOutRotated = false;
        if (!ModData || !Item) return false;
        if (const UEquipModBaseItemData* Mod = AsEquipModStorage(ModData))
        {
            if (const bool* R = Mod->PersistentRotByItem.Find(Item)) { bOutRotated = *R; return true; }
            if (const bool* R2 = Mod->StoredRotByItem.Find(Item)) { bOutRotated = *R2; return true; }
            return false;
        }
        if (const UEquippableItemData* Eq = AsEquippableStorage(ModData))
        {
            if (const bool* R = Eq->PersistentRotByItem.Find(Item)) { bOutRotated = *R; return true; }
            if (const bool* R2 = Eq->StoredRotByItem.Find(Item)) { bOutRotated = *R2; return true; }
            return false;
        }
        return false;
    }

    inline bool IsAreaFreeInEquipModMiniGrid(const UInventoryItemData* ModData,
        int32 GridIdx,
        int32 StartCellX,
        int32 StartCellY,
        int32 SizeX,
        int32 SizeY,
        const UInventoryItemData* IgnoredItem)
    {
        if (!ModData || !HasAdditionalStorage(ModData)) return false;
        int32 MaxGrids = 1;
        if (const UEquipModBaseItemData* Mod = AsEquipModStorage(ModData))
        {
            MaxGrids = (Mod->AdditionalGrids.Num() > 0) ? Mod->AdditionalGrids.Num() : 1;
        }
        else if (const UEquippableItemData* Eq = AsEquippableStorage(ModData))
        {
            TArray<FIntPoint> OuterSizes;
            if (TryGetOuterChainStorageGridSizes(ModData, OuterSizes))
            {
                MaxGrids = FMath::Max(1, OuterSizes.Num());
            }
            else
            {
                MaxGrids = (Eq->AdditionalGrids.Num() > 0) ? Eq->AdditionalGrids.Num() : 1;
            }
        }
        if (GridIdx < 0 || GridIdx >= MaxGrids) return false;

        const FIntPoint GridSize = EquipModMiniGridSizeByIndex(ModData, GridIdx);
        if (StartCellX < 0 || StartCellY < 0) return false;
        if (StartCellX + SizeX > GridSize.X || StartCellY + SizeY > GridSize.Y) return false;

        // Проверяем пересечения только с теми предметами, которые реально лежат в хранилище мода
        // (PersistentStorage) — так мы не зависим от возможных "висячих" записей в StoredCellByItem.
        const TArray<TObjectPtr<UInventoryItemData>>* PersistentStoragePtr = nullptr;
        if (const UEquipModBaseItemData* Mod = AsEquipModStorage(ModData))
        {
            PersistentStoragePtr = &Mod->PersistentStorage;
        }
        else if (const UEquippableItemData* Eq = AsEquippableStorage(ModData))
        {
            PersistentStoragePtr = &Eq->PersistentStorage;
        }
        if (!PersistentStoragePtr) return false;

        for (UInventoryItemData* Other : *PersistentStoragePtr)
        {
            if (!Other || Other == IgnoredItem) continue;

            int32 OtherGridIdx = 0;
            FIntPoint OtherCell(0, 0);
            if (!GetEquipModPlacement(ModData, Other, OtherGridIdx, OtherCell)) continue;
            if (OtherGridIdx != GridIdx) continue;

            bool bOtherRot = false;
            GetEquipModRotation(ModData, Other, bOtherRot);
            const int32 OtherSizeX = bOtherRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
            const int32 OtherSizeY = bOtherRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);

            const bool bOverlapX = !(StartCellX + SizeX <= OtherCell.X || OtherCell.X + OtherSizeX <= StartCellX);
            const bool bOverlapY = !(StartCellY + SizeY <= OtherCell.Y || OtherCell.Y + OtherSizeY <= StartCellY);
            if (bOverlapX && bOverlapY) return false;
        }
        return true;
    }

    inline FIntPoint BackpackMiniGridSizeByIndex(const UEquippableItemData* BackpackData, int32 GridIdx)
    {
        if (BackpackData && BackpackData->AdditionalGrids.Num() > 0 && BackpackData->AdditionalGrids.IsValidIndex(GridIdx))
        {
            const FIntPoint P = BackpackData->AdditionalGrids[GridIdx];
            return FIntPoint(FMath::Max(1, P.X), FMath::Max(1, P.Y));
        }
        if (BackpackData)
        {
            return FIntPoint(FMath::Max(1, BackpackData->AdditionalGridSize.X), FMath::Max(1, BackpackData->AdditionalGridSize.Y));
        }
        return FIntPoint(1, 1);
    }

    // Новый формат рюкзака: StoredGridByItem/PersistentGridByItem = индекс мини‑грида,
    // StoredCellByItem/PersistentCellByItem = локальная клетка внутри мини‑грида.
    // Миграция со старого формата: если StoredGridByItem отсутствует, считаем что GridIdx=0, а StoredCellByItem — локальная клетка.
    inline bool GetBackpackPlacement(const UEquippableItemData* BackpackData, const UInventoryItemData* Item, int32& OutGridIdx, FIntPoint& OutLocalCell)
    {
        if (!BackpackData || !Item) return false;
        const int32* GridPtr = BackpackData->PersistentGridByItem.Find(Item);
        if (!GridPtr) GridPtr = BackpackData->StoredGridByItem.Find(Item);

        const FIntPoint* CellPtr = BackpackData->PersistentCellByItem.Find(Item);
        if (!CellPtr) CellPtr = BackpackData->StoredCellByItem.Find(Item);

        if (!CellPtr && !GridPtr) return false;
        OutGridIdx = GridPtr ? *GridPtr : 0;
        OutLocalCell = CellPtr ? *CellPtr : FIntPoint(0, 0);
        return true;
    }

    inline bool GetBackpackRotation(const UEquippableItemData* BackpackData, const UInventoryItemData* Item, bool& bOutRotated)
    {
        bOutRotated = false;
        if (!BackpackData || !Item) return false;
        if (const bool* R = BackpackData->PersistentRotByItem.Find(Item)) { bOutRotated = *R; return true; }
        if (const bool* R2 = BackpackData->StoredRotByItem.Find(Item)) { bOutRotated = *R2; return true; }
        return false;
    }

    inline bool IsAreaFreeInBackpackMiniGrid(const UEquippableItemData* BackpackData,
        int32 GridIdx,
        int32 StartCellX,
        int32 StartCellY,
        int32 SizeX,
        int32 SizeY,
        const UInventoryItemData* IgnoredItem)
    {
        if (!BackpackData) return false;
        const int32 MaxGrids = (BackpackData->AdditionalGrids.Num() > 0) ? BackpackData->AdditionalGrids.Num() : 1;
        if (GridIdx < 0 || GridIdx >= MaxGrids) return false;

        const FIntPoint GridSize = BackpackMiniGridSizeByIndex(BackpackData, GridIdx);
        if (StartCellX < 0 || StartCellY < 0) return false;
        if (StartCellX + SizeX > GridSize.X || StartCellY + SizeY > GridSize.Y) return false;

        for (const TPair<TObjectPtr<UInventoryItemData>, FIntPoint>& Pair : BackpackData->StoredCellByItem)
        {
            UInventoryItemData* Other = Pair.Key;
            if (!Other || Other == IgnoredItem) continue;

            int32 OtherGridIdx = 0;
            FIntPoint OtherCell(0, 0);
            if (!GetBackpackPlacement(BackpackData, Other, OtherGridIdx, OtherCell))
            {
                if (!BackpackData->PersistentStorage.Contains(Other)) continue;
                OtherGridIdx = 0;
                OtherCell = FIntPoint(0, 0);
            }
            if (OtherGridIdx != GridIdx) continue;

            bool bOtherRot = false;
            GetBackpackRotation(BackpackData, Other, bOtherRot);
            const int32 OtherSizeX = bOtherRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
            const int32 OtherSizeY = bOtherRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);

            const bool bOverlapX = !(StartCellX + SizeX <= OtherCell.X || OtherCell.X + OtherSizeX <= StartCellX);
            const bool bOverlapY = !(StartCellY + SizeY <= OtherCell.Y || OtherCell.Y + OtherSizeY <= StartCellY);
            if (bOverlapX && bOverlapY) return false;
        }
        for (UInventoryItemData* Stored : BackpackData->PersistentStorage)
        {
            if (!Stored || Stored == IgnoredItem) continue;
            if (BackpackData->StoredCellByItem.Contains(Stored) || BackpackData->PersistentCellByItem.Contains(Stored)) continue;

            const int32 OtherGridIdx = 0;
            const FIntPoint OtherCell(0, 0);
            if (OtherGridIdx != GridIdx) continue;

            bool bOtherRot = false;
            GetBackpackRotation(BackpackData, Stored, bOtherRot);
            const int32 OtherSizeX = bOtherRot ? FMath::Max(1, Stored->SizeInCellsY) : FMath::Max(1, Stored->SizeInCellsX);
            const int32 OtherSizeY = bOtherRot ? FMath::Max(1, Stored->SizeInCellsX) : FMath::Max(1, Stored->SizeInCellsY);

            const bool bOverlapX = !(StartCellX + SizeX <= OtherCell.X || OtherCell.X + OtherSizeX <= StartCellX);
            const bool bOverlapY = !(StartCellY + SizeY <= OtherCell.Y || OtherCell.Y + OtherSizeY <= StartCellY);
            if (bOverlapX && bOverlapY) return false;
        }
        return true;
    }
}

void UInventoryWidget::RequestStackSplitAutoPlace(UInventoryItemData* SourceItem)
{
    if (!SourceItem || !BTZInventoryStackSplit::CanSplitStackItem(SourceItem))
    {
        return;
    }

    FPendingAmmoSplit Req;
    Req.SourceItem = SourceItem;
    Req.Dest = FPendingAmmoSplit::EDest::AutoPlace;
    ShowAmmoSplitPopup(Req);
}

void UInventoryWidget::ShowAmmoSplitPopup(const FPendingAmmoSplit& Req)
{
    PendingAmmoSplit = Req;
    bAmmoSplitPopupVisible = true;

    UCanvasPanel* Root = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr);
    if (!Root || !WidgetTree)
    {
        return;
    }

    if (!AmmoSplitPopupBorder)
    {
        AmmoSplitPopupBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("AmmoSplitPopup"));
        AmmoSplitPopupBorder->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.92f));
        AmmoSplitPopupBorder->SetPadding(FMargin(10.f));

        UVerticalBox* VBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("AmmoSplitVBox"));
        AmmoSplitPopupBorder->SetContent(VBox);

        UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("AmmoSplitTitle"));
        Title->SetText(FText::FromString(TEXT("Разделить стак")));
        Title->SetColorAndOpacity(FSlateColor(FLinearColor::White));
        VBox->AddChildToVerticalBox(Title);

        AmmoSplitPopupTextBox = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("AmmoSplitTextBox"));
        AmmoSplitPopupTextBox->SetHintText(FText::FromString(TEXT("Количество")));
        VBox->AddChildToVerticalBox(AmmoSplitPopupTextBox);

        UHorizontalBox* BtnRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("AmmoSplitBtnRow"));
        VBox->AddChildToVerticalBox(BtnRow);

        AmmoSplitPopupOkButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("AmmoSplitOk"));
        UTextBlock* OkTxt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("AmmoSplitOkTxt"));
        OkTxt->SetText(FText::FromString(TEXT("OK")));
        OkTxt->SetColorAndOpacity(FSlateColor(FLinearColor::White));
        AmmoSplitPopupOkButton->AddChild(OkTxt);
        AmmoSplitPopupOkButton->OnClicked.Clear();
        AmmoSplitPopupOkButton->OnClicked.AddDynamic(this, &UInventoryWidget::OnAmmoSplitOkClicked);
        BtnRow->AddChildToHorizontalBox(AmmoSplitPopupOkButton);

        AmmoSplitPopupCancelButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("AmmoSplitCancel"));
        UTextBlock* CancelTxt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("AmmoSplitCancelTxt"));
        CancelTxt->SetText(FText::FromString(TEXT("Отмена")));
        CancelTxt->SetColorAndOpacity(FSlateColor(FLinearColor::White));
        AmmoSplitPopupCancelButton->AddChild(CancelTxt);
        AmmoSplitPopupCancelButton->OnClicked.Clear();
        AmmoSplitPopupCancelButton->OnClicked.AddDynamic(this, &UInventoryWidget::OnAmmoSplitCancelClicked);
        BtnRow->AddChildToHorizontalBox(AmmoSplitPopupCancelButton);

        if (UCanvasPanelSlot* S = Root->AddChildToCanvas(AmmoSplitPopupBorder))
        {
            S->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
            S->SetAlignment(FVector2D(0.5f, 0.5f));
            S->SetPosition(FVector2D(0.f, 0.f));
            S->SetSize(FVector2D(240.f, 120.f));
            S->SetZOrder(100000);
        }
    }

    if (AmmoSplitPopupTextBox)
    {
        AmmoSplitPopupTextBox->SetText(FText::AsNumber(1));
        AmmoSplitPopupTextBox->SetKeyboardFocus();
    }

    AmmoSplitPopupBorder->SetVisibility(ESlateVisibility::Visible);
}

void UInventoryWidget::HideAmmoSplitPopup()
{
    bAmmoSplitPopupVisible = false;
    PendingAmmoSplit = FPendingAmmoSplit();
    if (AmmoSplitPopupBorder)
    {
        AmmoSplitPopupBorder->SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UInventoryWidget::OnAmmoSplitOkClicked()
{
    UInventoryItemData* Src = PendingAmmoSplit.SourceItem.Get();
    if (!Src)
    {
        HideAmmoSplitPopup();
        return;
    }

    int32 CurrentStack = 0;
    int32 MaxStack = 1;
    BTZInventoryStackSplit::GetStackCounts(Src, CurrentStack, MaxStack);
    const int32 MaxAllowed = FMath::Max(0, CurrentStack - 1);
    int32 Amount = 0;
    if (AmmoSplitPopupTextBox)
    {
        Amount = FCString::Atoi(*AmmoSplitPopupTextBox->GetText().ToString());
    }
    Amount = FMath::Clamp(Amount, 1, MaxAllowed);
    if (Amount <= 0)
    {
        HideAmmoSplitPopup();
        return;
    }

    if (APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn()))
    {
        if (UInventoryComponent* InvComp = PlayerChar->InventoryComponent)
        {
            FInventoryNetDropLocation SrcLoc;
            const bool bHasSrcLoc = InvComp->TryBuildNetDropLocationFromItem(Src, SrcLoc);
            if (!bHasSrcLoc) SrcLoc = FInventoryNetDropLocation();

            if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
            {
                if (GEngine)
                {
                    const TCHAR* DestStr =
                        (PendingAmmoSplit.Dest == FPendingAmmoSplit::EDest::Backpack) ? TEXT("Backpack") :
                        (PendingAmmoSplit.Dest == FPendingAmmoSplit::EDest::Pocket) ? TEXT("Pocket") :
                        (PendingAmmoSplit.Dest == FPendingAmmoSplit::EDest::Vest) ? TEXT("Vest") :
                        (PendingAmmoSplit.Dest == FPendingAmmoSplit::EDest::EquipModStorage) ? TEXT("EquipModStorage") :
                        TEXT("Unknown");
                    GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Green,
                        FString::Printf(TEXT("AMMO SPLIT OK: dest=%s amount=%d cell=%d,%d"), DestStr, Amount, PendingAmmoSplit.CellX, PendingAmmoSplit.CellY));
                }
                if (PendingAmmoSplit.Dest == FPendingAmmoSplit::EDest::AutoPlace)
                {
                    PC->Server_SplitStackAutoPlace(Src, SrcLoc, Amount);
                }
                else if (PendingAmmoSplit.Dest == FPendingAmmoSplit::EDest::Pocket)
                {
                    PC->Server_DndSplitAmmoStackToPocketCell(
                        Src, SrcLoc,
                        PendingAmmoSplit.PocketIndex,
                        PendingAmmoSplit.CellX,
                        PendingAmmoSplit.CellY,
                        PendingAmmoSplit.bRotated,
                        Amount);
                }
                else if (PendingAmmoSplit.Dest == FPendingAmmoSplit::EDest::Vest)
                {
                    PC->Server_DndSplitAmmoStackToVestCell(
                        Src, SrcLoc,
                        PendingAmmoSplit.VestLocalIdx,
                        PendingAmmoSplit.CellX,
                        PendingAmmoSplit.CellY,
                        PendingAmmoSplit.bRotated,
                        Amount);
                }
                else if (PendingAmmoSplit.Dest == FPendingAmmoSplit::EDest::EquipModStorage)
                {
                    if (GEngine)
                    {
                        GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Cyan,
                            FString::Printf(TEXT("AMMO SPLIT -> EquipModStorage: ctx=%s mini=%d"),
                                PendingAmmoSplit.StorageContextActor.IsValid() ? *PendingAmmoSplit.StorageContextActor->GetName() : TEXT("null"),
                                PendingAmmoSplit.StorageMiniGridIdx));
                    }
					// IMPORTANT: for external storages (containers / world pickups) the source item UObject pointer
					// may be a non-network-supported client instance, which would crash RPC serialization.
					// Use the safe-by-index RPC when possible.
					if (PendingAmmoSplit.SourceIndexInStorageOwner >= 0)
					{
						PC->Server_DndSplitAmmoStackToEquipModStorageCell_ByIndex(
							PendingAmmoSplit.StorageContextActor.Get(),
							PendingAmmoSplit.StorageOwnerFallbackLoc,
							PendingAmmoSplit.SourceIndexInStorageOwner,
							PendingAmmoSplit.StorageMiniGridIdx,
							PendingAmmoSplit.CellX,
							PendingAmmoSplit.CellY,
							PendingAmmoSplit.bRotated,
							Amount);
					}
					else
					{
						PC->Server_DndSplitAmmoStackToEquipModStorageCell(
							PendingAmmoSplit.StorageContextActor.Get(),
							PendingAmmoSplit.StorageOwnerFallbackLoc,
							PendingAmmoSplit.StorageMiniGridIdx,
							PendingAmmoSplit.CellX,
							PendingAmmoSplit.CellY,
							PendingAmmoSplit.bRotated,
							nullptr,
							SrcLoc,
							Amount);
					}
                }
                else
                {
                    PC->Server_DndSplitAmmoStackToBackpackCell(
                        Src, SrcLoc,
                        PendingAmmoSplit.BackpackGridIdx,
                        PendingAmmoSplit.CellX,
                        PendingAmmoSplit.CellY,
                        PendingAmmoSplit.bRotated,
                        Amount);
                }
            }
        }
    }

    HideAmmoSplitPopup();
    RefreshInventoryUI();
}

void UInventoryWidget::OnAmmoSplitCancelClicked()
{
    HideAmmoSplitPopup();
}

void UInventoryWidget::RecomputeUiScale()
{
    const FVector2D ViewportSize = UWidgetLayoutLibrary::GetViewportSize(this);
    const UBTZInventoryUISettings* Settings = UBTZInventoryUISettings::Get();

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
        Params.DesignSize = FVector2D(BTZInvUILayout::LayoutDesignW, BTZInvUILayout::LayoutDesignH);
    }

    UiScale = BTZUILayoutScaling::ComputeUiScale(
        ViewportSize,
        Params.ReferenceViewport,
        Params.MinUiScale,
        Params.MaxUiScale);

    ScaledGridCellPx = ScalePx(60.f);
    ScaledGridGapPx = ScalePx(6.f);

    UpdateLayoutMetrics();
    ApplyInventoryLayoutPlaceholder();
    RepositionLeftPanelLayoutWidgets();
}

void UInventoryWidget::UpdateLayoutMetrics()
{
    const UBTZInventoryUISettings* Settings = UBTZInventoryUISettings::Get();

    BTZUILayoutScaling::FAdaptiveLayoutParams Params;
    if (Settings)
    {
        Params.DesignSize = Settings->LayoutPlaceholderDesignSize;
        Params.DesignOffset = Settings->LayoutPlaceholderDesignOffset;
        Params.MinFitScale = Settings->MinLayoutScale;
        Params.MaxFitScale = Settings->MaxLayoutScale;
    }
    else
    {
        Params.DesignSize = FVector2D(BTZInvUILayout::LayoutDesignW, BTZInvUILayout::LayoutDesignH);
    }

    FVector2D PanelPx(1920.f * 0.5f - 18.f, 1080.f - 70.f);
    if (LeftPanelRef)
    {
        const FVector2D Measured = LeftPanelRef->GetCachedGeometry().GetLocalSize();
        if (Measured.X > 1.f && Measured.Y > 1.f)
        {
            PanelPx = Measured;
        }
    }

    const BTZUILayoutScaling::FAdaptiveLayoutResult Result =
        BTZUILayoutScaling::ComputePanelFitLayout(PanelPx, UiScale, Params);

    LayoutCoordScale = Result.LayoutCoordScale;
    LayoutOrigin = Result.LayoutOrigin;
}

void UInventoryWidget::ApplyAdaptivePanelChrome()
{
    const auto SP = [&](const float Px) { return ScalePx(Px); };

    if (LeftPanelRef)
    {
        if (UCanvasPanelSlot* LeftSlot = Cast<UCanvasPanelSlot>(LeftPanelRef->Slot))
        {
            LeftSlot->SetOffsets(FMargin(SP(12.f), SP(72.f), SP(6.f), SP(12.f)));
        }
    }
    if (RightPanelRef)
    {
        if (UCanvasPanelSlot* RightSlot = Cast<UCanvasPanelSlot>(RightPanelRef->Slot))
        {
            RightSlot->SetOffsets(FMargin(SP(6.f), SP(72.f), SP(12.f), SP(12.f)));
        }
    }
    if (InventoryTitleText)
    {
        if (UCanvasPanelSlot* TitleSlot = Cast<UCanvasPanelSlot>(InventoryTitleText->Slot))
        {
            TitleSlot->SetPosition(FVector2D(0.f, SP(44.f)));
        }
    }
    if (InventoryTabBarRef)
    {
        if (UCanvasPanelSlot* TabSlot = Cast<UCanvasPanelSlot>(InventoryTabBarRef->Slot))
        {
            TabSlot->SetPosition(FVector2D(0.f, SP(8.f)));
            TabSlot->SetSize(FVector2D(SP(720.f), SP(34.f)));
        }
    }
    if (JournalPageRef)
    {
        if (UCanvasPanelSlot* JournalSlot = Cast<UCanvasPanelSlot>(JournalPageRef->Slot))
        {
            JournalSlot->SetOffsets(FMargin(SP(24.f), SP(72.f), SP(24.f), SP(24.f)));
        }
    }
    ApplyJournalBackground();
}

void UInventoryWidget::RefreshAdaptiveLayoutIfNeeded(const bool bForce)
{
    const FVector2D ViewportSize = UWidgetLayoutLibrary::GetViewportSize(this);
    if (!bForce && CachedAdaptiveViewportSize.Equals(ViewportSize, 0.5f))
    {
        return;
    }
    CachedAdaptiveViewportSize = ViewportSize;

    RecomputeUiScale();
    ApplyAdaptivePanelChrome();

    if (LeftPanelRef)
    {
        UpdatePocketsGrid();
    }
    UpdateBackpackStorageGrid();
    UpdateBeltStorageGrid();
}

void UInventoryWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    if (bShown)
    {
        RefreshAdaptiveLayoutIfNeeded(false);
    }
}

FVector2D UInventoryWidget::LayoutDesignToPanel(const FVector2D& DesignPos) const
{
    return LayoutOrigin + DesignPos * LayoutCoordScale;
}

FVector2D UInventoryWidget::LayoutDesignSizeToPanel(const FVector2D& DesignSize) const
{
    return DesignSize * LayoutCoordScale;
}

FVector2D UInventoryWidget::LayoutPanelToDesign(const FVector2D& PanelPos) const
{
    if (LayoutCoordScale <= KINDA_SMALL_NUMBER)
    {
        return FVector2D::ZeroVector;
    }
    return (PanelPos - LayoutOrigin) / LayoutCoordScale;
}

bool UInventoryWidget::SampleLayoutMouseCoords(FVector2D& OutPanel, FVector2D& OutDesign) const
{
    if (!LeftPanelRef)
    {
        return false;
    }

    const FVector2D ScreenPos = FSlateApplication::Get().GetCursorPos();
    const FGeometry& PanelGeo = LeftPanelRef->GetCachedGeometry();
    if (PanelGeo.GetLocalSize().X <= 1.f || !PanelGeo.IsUnderLocation(ScreenPos))
    {
        return false;
    }

    OutPanel = PanelGeo.AbsoluteToLocal(ScreenPos);
    OutDesign = LayoutPanelToDesign(OutPanel);
    return true;
}

bool UInventoryWidget::TryCopyLayoutMouseCoordsToClipboard()
{
    if (!bShown)
    {
        return false;
    }

    UpdateLayoutMetrics();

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
            92008, 2.f, FColor::Green,
            FString::Printf(TEXT("[InvLayout] copied: %s"), *Text));
    }
    return true;
}

void UInventoryWidget::RegisterLayoutWidget(UWidget* Widget, const FVector2D& DesignPos, const FVector2D& DesignSize, bool bHideWithPlaceholder, bool bHitTestable)
{
    if (!Widget) return;
    FInventoryLayoutWidgetBinding Binding;
    Binding.Widget = Widget;
    Binding.DesignPos = DesignPos;
    Binding.DesignSize = DesignSize;
    Binding.bHideWithPlaceholder = bHideWithPlaceholder;
    Binding.bHitTestable = bHitTestable;
    LayoutWidgetBindings.Add(Binding);
}

void UInventoryWidget::RepositionLeftPanelLayoutWidgets()
{
    const UBTZInventoryUISettings* Settings = UBTZInventoryUISettings::Get();
    const bool bHideChrome = Settings && Settings->bEnableLayoutPlaceholder;

    for (const FInventoryLayoutWidgetBinding& Binding : LayoutWidgetBindings)
    {
        UWidget* W = Binding.Widget.Get();
        if (!W) continue;

        if (Binding.bHideWithPlaceholder && bHideChrome)
        {
            W->SetVisibility(ESlateVisibility::Collapsed);
            continue;
        }

        W->SetVisibility(Binding.bHitTestable ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::HitTestInvisible);
        if (UCanvasPanelSlot* CS = Cast<UCanvasPanelSlot>(W->Slot))
        {
            CS->SetPosition(LayoutDesignToPanel(Binding.DesignPos));
            CS->SetSize(LayoutDesignSizeToPanel(Binding.DesignSize));
        }
    }

    EquipmentSlotSize = LayoutDesignSizeToPanel(FVector2D(80.f, 80.f));
}

void UInventoryWidget::ApplyInventoryLayoutPlaceholder()
{
    if (!LayoutPlaceholderImageRef)
    {
        return;
    }

    const UBTZInventoryUISettings* Settings = UBTZInventoryUISettings::Get();
    if (!Settings || !Settings->bEnableLayoutPlaceholder)
    {
        LayoutPlaceholderImageRef->SetVisibility(ESlateVisibility::Collapsed);
        if (SilhouetteImageRef)
        {
            SilhouetteImageRef->SetVisibility(ESlateVisibility::HitTestInvisible);
        }
        return;
    }

    UTexture2D* PlaceholderTex = Settings->LayoutPlaceholderTexture.LoadSynchronous();
    if (!PlaceholderTex)
    {
        LayoutPlaceholderImageRef->SetVisibility(ESlateVisibility::Collapsed);
        if (SilhouetteImageRef)
        {
            SilhouetteImageRef->SetVisibility(ESlateVisibility::HitTestInvisible);
        }
        return;
    }

    const FVector2D DesignSize = Settings->LayoutPlaceholderDesignSize;
    FSlateBrush Brush;
    Brush.SetResourceObject(PlaceholderTex);
    Brush.ImageSize = DesignSize;
    LayoutPlaceholderImageRef->SetBrush(Brush);
    LayoutPlaceholderImageRef->SetColorAndOpacity(
        FLinearColor(1.f, 1.f, 1.f, FMath::Clamp(Settings->LayoutPlaceholderOpacity, 0.f, 1.f)));

    if (UCanvasPanelSlot* PlaceholderSlot = Cast<UCanvasPanelSlot>(LayoutPlaceholderImageRef->Slot))
    {
        PlaceholderSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
        PlaceholderSlot->SetAlignment(FVector2D(0.f, 0.f));
        PlaceholderSlot->SetPosition(LayoutOrigin);
        PlaceholderSlot->SetSize(LayoutDesignSizeToPanel(DesignSize));
        PlaceholderSlot->SetZOrder(-20);
    }
    LayoutPlaceholderImageRef->SetVisibility(ESlateVisibility::HitTestInvisible);

    if (SilhouetteImageRef)
    {
        SilhouetteImageRef->SetVisibility(
            Settings->bHideSilhouetteWhenPlaceholderShown
                ? ESlateVisibility::Collapsed
                : ESlateVisibility::HitTestInvisible);
    }
}

void UInventoryWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    // Строим UI один раз на экземпляр (важно для нового PIE сеанса)
    if (bUIBuilt) return;
    bUIBuilt = true;
    
    // Инициализируем ссылки на виджеты
    VestItemWidgetRef = nullptr;

    // Построим простой UI прямо в C++, даже если класс — Blueprint с уже существующим корневым виджетом
    if (WidgetTree)
    {
        RecomputeUiScale();
        const auto SP = [&](float Px) { return ScalePx(Px); };
        const auto SV = [&](FVector2D V) { return ScaleVec(V); };

        UPanelWidget* RootPanel = Cast<UPanelWidget>(WidgetTree->RootWidget);
        if (!RootPanel)
        {
            UCanvasPanel* NewRoot = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
            WidgetTree->RootWidget = NewRoot;
            RootPanel = NewRoot;
        }

            if (UCanvasPanel* Canvas = Cast<UCanvasPanel>(RootPanel))
        {
            // Полноэкранная подложка через UImage с цветом и альфой
            UImage* Backdrop = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Backdrop"));
            Backdrop->SetColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.7f));
            if (UCanvasPanelSlot* BackdropSlot = Canvas->AddChildToCanvas(Backdrop))
            {
                BackdropSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
                BackdropSlot->SetOffsets(FMargin(0.f));
                BackdropSlot->SetZOrder(-100); // Фон всегда ниже остальных элементов
            }

            UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Title"));
            InventoryTitleText = Title;
            Title->SetText(FText::FromString(TEXT("I — закрыть")));
            Title->SetJustification(ETextJustify::Center);
            Title->SetColorAndOpacity(FSlateColor(FLinearColor(0.7f, 0.7f, 0.7f, 0.85f)));
            Title->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
            Title->SetShadowOffset(FVector2D(1.f, 1.f));
            {
                FSlateFontInfo TitleFont = Title->GetFont();
                TitleFont.Size = FMath::Max(8, TitleFont.Size - 2);
                Title->SetFont(TitleFont);
            }
            if (UCanvasPanelSlot* TitleSlot = Canvas->AddChildToCanvas(Title))
            {
                TitleSlot->SetAnchors(FAnchors(0.5f, 0.f, 0.5f, 0.f));
                TitleSlot->SetAlignment(FVector2D(0.5f, 0.f));
                TitleSlot->SetPosition(FVector2D(0.f, SP(44.f)));
                TitleSlot->SetZOrder(50);
            }

            RootCanvasRef = Canvas;
            BuildInventoryTabBar(Canvas);
            BuildJournalPage(Canvas);

            // Левая половина: слоты экипировки, карманы, силуэт
            UCanvasPanel* LeftPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("LeftPanel"));
            if (UCanvasPanelSlot* LeftSlot = Canvas->AddChildToCanvas(LeftPanel))
            {
                LeftSlot->SetAnchors(FAnchors(0.f, 0.f, 0.5f, 1.f));
                LeftSlot->SetOffsets(FMargin(SP(12.f), SP(72.f), SP(6.f), SP(12.f)));
            }
            LeftPanelRef = LeftPanel;
            EquipmentPanelRef = LeftPanel;

            LayoutPlaceholderImageRef = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("LayoutPlaceholder"));
            if (UCanvasPanelSlot* PlaceholderSlot = LeftPanel->AddChildToCanvas(LayoutPlaceholderImageRef))
            {
                PlaceholderSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                PlaceholderSlot->SetAlignment(FVector2D(0.f, 0.f));
                PlaceholderSlot->SetZOrder(-20);
            }
            ApplyInventoryLayoutPlaceholder();

            // Правая половина: гриды содержимого надетой экипировки
            UCanvasPanel* RightPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RightPanel"));
            if (UCanvasPanelSlot* RightSlot = Canvas->AddChildToCanvas(RightPanel))
            {
                RightSlot->SetAnchors(FAnchors(0.5f, 0.f, 1.f, 1.f));
                RightSlot->SetOffsets(FMargin(SP(6.f), SP(72.f), SP(12.f), SP(12.f)));
            }
            RightPanelRef = RightPanel;

            ApplyInventoryMainTabVisibility();

            {
                UTextBlock* StorageHeader = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StorageHeader"));
                StorageHeader->SetText(FText::FromString(TEXT("СОДЕРЖИМОЕ ЭКИПИРОВКИ")));
                StorageHeader->SetColorAndOpacity(FSlateColor(FLinearColor(0.75f, 0.75f, 0.75f, 1.f)));
                if (UCanvasPanelSlot* HS = RightPanel->AddChildToCanvas(StorageHeader))
                {
                    HS->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                    HS->SetAlignment(FVector2D(0.f, 0.f));
                    HS->SetPosition(FVector2D(0.f, 0.f));
                    HS->SetSize(SV(FVector2D(420.f, BTZInvUILayout::StorageMainHeaderH)));
                }
            }

            auto RegisterGridInPanel = [&](UCanvasPanel* Panel, const FString& Name, const FVector2D& LocalPos, const FVector2D& Size, int32 CellsX, int32 CellsY)
            {
                if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Panel->Slot))
                {
                    RegisterGrid(Name, PanelSlot->GetPosition() + LocalPos, Size, CellsX, CellsY);
                }
                else
                {
                    RegisterGrid(Name, LocalPos, Size, CellsX, CellsY);
                }
            };

            auto AddSectionHeader = [&](UCanvasPanel* Panel, const TCHAR* Title, float X, float Y)
            {
                UTextBlock* H = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
                H->SetText(FText::FromString(Title));
                H->SetColorAndOpacity(FSlateColor(FLinearColor(0.72f, 0.72f, 0.72f, 1.f)));
                if (UCanvasPanelSlot* S = Panel->AddChildToCanvas(H))
                {
                    S->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                    S->SetAlignment(FVector2D(0.f, 0.f));
                    S->SetZOrder(1);
                }
                RegisterLayoutWidget(H, FVector2D(X, Y), FVector2D(220.f, 20.f), true);
            };

            auto AddDecorSlot = [&](UCanvasPanel* Panel, const TCHAR* Label, const BTZInvUILayout::FRect& Rect)
            {
                UTextBlock* L = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
                L->SetText(FText::FromString(Label));
                L->SetColorAndOpacity(FSlateColor(FLinearColor::White));
                UBorder* Slot = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
                Slot->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.05f));
                if (UCanvasPanelSlot* LS = Panel->AddChildToCanvas(L))
                {
                    LS->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                    LS->SetAlignment(FVector2D(0.f, 0.f));
                    LS->SetZOrder(2);
                }
                RegisterLayoutWidget(L, FVector2D(Rect.X, Rect.Y), FVector2D(Rect.W, 18.f), true);
                if (UCanvasPanelSlot* SS = Panel->AddChildToCanvas(Slot))
                {
                    SS->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                    SS->SetAlignment(FVector2D(0.f, 0.f));
                    SS->SetZOrder(2);
                }
                RegisterLayoutWidget(Slot, FVector2D(Rect.X, Rect.Y), FVector2D(Rect.W, Rect.H), false);
            };

            auto AddInteractiveSlot = [&](UCanvasPanel* Panel, const TCHAR* Label, const BTZInvUILayout::FRect& Rect, UBorder*& OutBorder)
            {
                UTextBlock* L = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
                L->SetText(FText::FromString(Label));
                L->SetColorAndOpacity(FSlateColor(FLinearColor::White));
                OutBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
                OutBorder->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.05f));
                if (UCanvasPanelSlot* LS = Panel->AddChildToCanvas(L))
                {
                    LS->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                    LS->SetAlignment(FVector2D(0.f, 0.f));
                    LS->SetZOrder(3);
                }
                RegisterLayoutWidget(L, FVector2D(Rect.X, Rect.Y), FVector2D(Rect.W, 18.f), true);
                if (UCanvasPanelSlot* SS = Panel->AddChildToCanvas(OutBorder))
                {
                    SS->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                    SS->SetAlignment(FVector2D(0.f, 0.f));
                    SS->SetZOrder(3);
                }
                RegisterLayoutWidget(OutBorder, FVector2D(Rect.X, Rect.Y), FVector2D(Rect.W, Rect.H), false, true);
            };

            using namespace BTZInvUILayout;

            // Левая колонка слотов (оружие, экипировка, одежда)
            AddSectionHeader(LeftPanel, TEXT("ОРУЖИЕ"), LeftColX, 8.f);
            AddInteractiveSlot(LeftPanel, TEXT("основное оружие"), SlotPrimaryWeapon, PrimaryWeaponSlotRef);
            AddInteractiveSlot(LeftPanel, TEXT("оружие на спине"), SlotWeaponBack, WeaponBackSlotRef);

            AddSectionHeader(LeftPanel, TEXT("ВТОРИЧНОЕ ОРУЖИЕ"), LeftColX, 285.f);
            AddInteractiveSlot(LeftPanel, TEXT("кобура"), SlotHolster, HolsterSlotRef);
            AddInteractiveSlot(LeftPanel, TEXT("холодное оружие"), SlotMeleeWeapon, MeleeWeaponSlotRef);

            AddSectionHeader(LeftPanel, TEXT("ЭКИПИРОВКА"), LeftColX, 491.f);
            AddInteractiveSlot(LeftPanel, TEXT("бронежилет"), SlotArmor, ArmorSlotRef);
            AddInteractiveSlot(LeftPanel, TEXT("разгрузка"), SlotVest, VestSlotRef);
            AddInteractiveSlot(LeftPanel, TEXT("пояс"), SlotBelt, BeltSlotRef);

            AddSectionHeader(LeftPanel, TEXT("ОДЕЖДА"), LeftColX, 808.f);
            AddDecorSlot(LeftPanel, TEXT("верхняя одежда"), SlotOuterwear);
            AddDecorSlot(LeftPanel, TEXT("штаны"), SlotPants);

            // Правая колонка внутри макета (защита, рюкзак, карманы, спец-слоты)
            AddSectionHeader(LeftPanel, TEXT("ЗАЩИТА"), RightColX, 8.f);
            AddInteractiveSlot(LeftPanel, TEXT("голова"), SlotHelmet, HelmetSlotRef);
            AddDecorSlot(LeftPanel, TEXT("наушники"), SlotHeadphones);
            AddDecorSlot(LeftPanel, TEXT("очки"), SlotGlasses);
            AddDecorSlot(LeftPanel, TEXT("лицо"), SlotFace);

            AddSectionHeader(LeftPanel, TEXT("РЮКЗАК"), RightColX, 445.f);
            AddInteractiveSlot(LeftPanel, TEXT("рюкзак"), SlotBackpack, BackpackSlotRef);

            // Карманы
            GridAreas.RemoveAll([](const FGridArea& A) { return A.Name == TEXT("пояс"); });
            AddSectionHeader(LeftPanel, TEXT("КАРМАНЫ"), RightColX, 588.f);
            {
                const FIntPoint DefaultPocketCells(1, 1);

                APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
                const int32 MaxPockets = 4;
                const int32 PocketCount = PlayerChar ? FMath::Clamp(PlayerChar->PocketMiniGridCount, 0, MaxPockets) : MaxPockets;

                auto GetPocketCells = [&](int32 Index) -> FIntPoint
                {
                    if (PlayerChar && PlayerChar->PocketMiniGridSizes.IsValidIndex(Index))
                    {
                        const FIntPoint C = PlayerChar->PocketMiniGridSizes[Index];
                        return FIntPoint(FMath::Max(1, C.X), FMath::Max(1, C.Y));
                    }
                    return DefaultPocketCells;
                };

                auto AddPocket = [&](const TCHAR* Name, int32 PocketIndex, int32 CellsX, int32 CellsY)
                {
                    const float DesignX = BTZInvUILayout::GridColumnX(PocketIndex);
                    const FVector2D DesignSize(BTZInvUILayout::PocketCellW * CellsX, BTZInvUILayout::PocketCellH * CellsY);
                    UCanvasPanel* Grid = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), FName(Name));
                    Grid->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
                    if (UCanvasPanelSlot* GS = LeftPanel->AddChildToCanvas(Grid))
                    {
                        GS->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                        GS->SetAlignment(FVector2D(0.f, 0.f));
                        GS->SetAutoSize(false);
                        GS->SetZOrder(3);
                    }
                    RegisterLayoutWidget(Grid, FVector2D(DesignX, PocketsY), DesignSize, false, true);
                    if (UBorder* Bg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), FName(*FString::Printf(TEXT("%s_bg"), Name))))
                    {
                        Bg->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.05f));
                        Bg->SetVisibility(ESlateVisibility::HitTestInvisible);
                        if (UCanvasPanelSlot* BGS = Grid->AddChildToCanvas(Bg))
                        {
                            BGS->SetAnchors(FAnchors(0.0f, 0.0f, 1.f, 1.f));
                            BGS->SetOffsets(FMargin(0.0f));
                        }
                    }
                    RegisterGridInPanel(LeftPanel, Name, LayoutDesignToPanel(FVector2D(DesignX, PocketsY)), LayoutDesignSizeToPanel(DesignSize), CellsX, CellsY);
                };

                const int32 ActualPockets = FMath::Min(PocketCount, MaxPockets);
                for (int32 i = 0; i < ActualPockets; ++i)
                {
                    const FIntPoint Cells = GetPocketCells(i);
                    AddPocket(*FString::Printf(TEXT("карман%d"), i + 1), i, Cells.X, Cells.Y);
                }
            }

            AddDecorSlot(LeftPanel, TEXT("перчатки"), SlotGloves);
            AddDecorSlot(LeftPanel, TEXT("обувь"), SlotBoots);

            AddSectionHeader(LeftPanel, TEXT("СПЕЦ-СЛОТЫ"), RightColX, 903.f);
            SpecialSlotRefs.Empty();
            {
                for (int32 i = 0; i < 4; ++i)
                {
                    UBorder* SpecSlot = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("SpecialSlot%d"), i + 1));
                    SpecSlot->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.05f));
                    if (UCanvasPanelSlot* SS = LeftPanel->AddChildToCanvas(SpecSlot))
                    {
                        SS->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                        SS->SetAlignment(FVector2D(0.f, 0.f));
                        SS->SetZOrder(3);
                    }
                    FInventoryLayoutWidgetBinding SpecBinding;
                    SpecBinding.Widget = SpecSlot;
                    SpecBinding.DesignPos = FVector2D(BTZInvUILayout::SpecColumnX(i), SpecSlotsY);
                    SpecBinding.DesignSize = FVector2D(SpecSlotW, SpecSlotH);
                    SpecBinding.bHideWithPlaceholder = false;
                    SpecBinding.bHitTestable = true;
                    LayoutWidgetBindings.Add(SpecBinding);
                    SpecialSlotRefs.Add(SpecSlot);
                }
            }

            // Показатели здоровья на силуэте (только xx/yy) + общее
            HealthPartTexts.Empty();
            HealthTotalText = nullptr;
            {
                const FRect HealthRects[] = {
                    HealthHead,
                    HealthThorax,
                    HealthStomach,
                    HealthLeftArm,
                    HealthRightArm,
                    HealthLeftLeg,
                    HealthRightLeg,
                };
                static const TCHAR* HealthPartNames[] = {
                    TEXT("HealthHead"),
                    TEXT("HealthThorax"),
                    TEXT("HealthStomach"),
                    TEXT("HealthLeftArm"),
                    TEXT("HealthRightArm"),
                    TEXT("HealthLeftLeg"),
                    TEXT("HealthRightLeg"),
                };

                auto MakeHealthLabel = [&](const TCHAR* Name, const FRect& R, bool bSlightlyLarger) -> UTextBlock*
                {
                    UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
                    T->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.95f)));
                    T->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
                    T->SetShadowOffset(FVector2D(1.f, 1.f));
                    T->SetText(FText::FromString(TEXT("0/0")));
                    {
                        FSlateFontInfo F = T->GetFont();
                        F.Size = FMath::Max(1, bSlightlyLarger ? FMath::Max(8, F.Size / 2 + 1) : F.Size / 2);
                        T->SetFont(F);
                    }
                    if (UCanvasPanelSlot* TS = LeftPanel->AddChildToCanvas(T))
                    {
                        TS->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                        TS->SetAlignment(FVector2D(0.f, 0.f));
                        TS->SetZOrder(10);
                    }
                    RegisterLayoutWidget(T, FVector2D(R.X, R.Y), FVector2D(R.W, R.H), false);
                    if (!bShowInventoryHealthPanel)
                    {
                        T->SetVisibility(ESlateVisibility::Collapsed);
                    }
                    return T;
                };

                for (int32 i = 0; i < UE_ARRAY_COUNT(HealthRects); ++i)
                {
                    HealthPartTexts.Add(MakeHealthLabel(HealthPartNames[i], HealthRects[i], false));
                }

                HealthTotalText = MakeHealthLabel(TEXT("HealthTotal"), HealthTotal, true);
            }

            RepositionLeftPanelLayoutWidgets();

            InitializeOccupiedCells();
            VestOccupiedCells.Empty();
        }
        else
        {
            // Если корень — не Canvas, добавим затемнение как Image
            UImage* BackdropSimple = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("BackdropSimple"));
            BackdropSimple->SetColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.7f));
            RootPanel->AddChild(BackdropSimple);
        }
    }
}

void UInventoryWidget::NativeConstruct()
{
    Super::NativeConstruct();
    RecomputeUiScale();
    RepositionLeftPanelLayoutWidgets();
    SetIsFocusable(true); // принимать клавиатурные события
    SetKeyboardFocus();
    SetVisible(false);
    // При конструкте не пересоздаём виджеты, а если уже есть отображаемые — рееставрируем позиции из Placed
    if (RightPanelRef)
    {
        for (const FPlacedItem& P : Placed)
        {
            if (!P.Widget) continue;
            if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(P.Widget->Slot))
            {
                if (GridAreas.IsValidIndex(P.GridIndex))
                {
                    const FGridArea& A = GridAreas[P.GridIndex];
                    const FVector2D CellSize(A.Size.X / FMath::Max(1, A.CellsX), A.Size.Y / FMath::Max(1, A.CellsY));
                    S->SetPosition(A.Position + FVector2D(CellSize.X * P.CellX, CellSize.Y * P.CellY));
                    S->SetSize(FVector2D(CellSize.X * P.SizeX, CellSize.Y * P.SizeY));
                }
            }
        }
    }
}

void UInventoryWidget::SetVisible(bool bIsVisible)
{
	const bool bWasVisible = bShown;
	bShown = bIsVisible;
    SetVisibility(bIsVisible ? ESlateVisibility::Visible : ESlateVisibility::Hidden);

	if (bIsVisible && !bWasVisible)
	{
		if (UBTZAudioSubsystem* Audio = UBTZAudioSubsystem::Get(this))
		{
			Audio->PlayInventoryOpen(this);
		}
	}
	else if (!bIsVisible && bWasVisible)
	{
		if (UBTZAudioSubsystem* Audio = UBTZAudioSubsystem::Get(this))
		{
			Audio->PlayInventoryClose(this);
		}
	}

	// Bind/unbind health updates when inventory is shown.
	if (bIsVisible)
	{
		CachedAdaptiveViewportSize = FVector2D::ZeroVector;
		RefreshAdaptiveLayoutIfNeeded(true);
		ApplyInventoryMainTabVisibility();
		if (ActiveMainTab == EBTZInventoryMainTab::Journal)
		{
			RefreshJournalPage();
		}

		if (ABTZBaseCharacter* C = Cast<ABTZBaseCharacter>(GetOwningPlayerPawn()))
		{
			if (C->HealthComponent)
			{
				BoundHealthComp = C->HealthComponent;
				C->HealthComponent->OnHealthChanged.AddDynamic(this, &UInventoryWidget::HandleHealthChanged);
				UpdateHealthTextNow();
			}
		}
	}
	else
	{
		if (UBTZHealthComponent* HC = BoundHealthComp.Get())
		{
			HC->OnHealthChanged.RemoveDynamic(this, &UInventoryWidget::HandleHealthChanged);
		}
		BoundHealthComp = nullptr;
		CloseCorpseLootView();
	}
    // При скрытии инвентаря сохраняем позиции всех предметов жилета и рюкзака в их данные
    if (!bIsVisible)
    {
        if (APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn()))
        {
            if (UInventoryComponent* Inv = PlayerChar->InventoryComponent)
            {
                // Жилет: сохраняем позиции как независимые гриды (GridIndex + LocalCell)
                if (UEquippableItemData* VestData = Inv->GetEquippedItem(Vest))
                {
                    for (UCanvasPanel* Grid : VestGrids)
                    {
                        if (!Grid) continue;
                        const int32 VestIdx = VestGridIndexFromVestGridWidgetName(Grid->GetName());
                        if (VestIdx == INDEX_NONE) continue;
                        TArray<UWidget*> Children = Grid->GetAllChildren();
            for (UWidget* W : Children)
            {
                            if (UInventoryItemWidget* IW = Cast<UInventoryItemWidget>(W))
                            {
                                if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(IW->Slot))
                                {
                                    const int32 CellX = FMath::RoundToInt(S->GetPosition().X / 60.f);
                                    const int32 CellY = FMath::RoundToInt(S->GetPosition().Y / 60.f);
                                    const FIntPoint GridSize = VestMiniGridSizeByIndex(VestData, VestIdx);
                                    const FIntPoint LocalCell(
                                        FMath::Clamp(CellX, 0, FMath::Max(0, GridSize.X - 1)),
                                        FMath::Clamp(CellY, 0, FMath::Max(0, GridSize.Y - 1))
                                    );
                                    VestData->StoredGridByItem.Add(IW->ItemData, VestIdx);
                                    VestData->PersistentGridByItem.Add(IW->ItemData, VestIdx);
                                    VestData->StoredCellByItem.Add(IW->ItemData, LocalCell);
                                    VestData->PersistentCellByItem.Add(IW->ItemData, LocalCell);
                                    VestData->StoredRotByItem.Add(IW->ItemData, IW->bRotated);
                                    VestData->PersistentRotByItem.Add(IW->ItemData, IW->bRotated);
                                }
                            }
                        }
                    }
                }
                // Рюкзак: сохраняем позиции как независимые мини‑гриды (GridIndex + LocalCell)
                if (UEquippableItemData* BackpackData = Inv->GetEquippedItem(Backpack))
                {
                    for (int32 GridIdx = 0; GridIdx < BackpackGrids.Num(); ++GridIdx)
                    {
                        UCanvasPanel* Grid = BackpackGrids[GridIdx];
                        if (!Grid) continue;
                        TArray<UWidget*> Children = Grid->GetAllChildren();
                        for (UWidget* W : Children)
                        {
                            if (UInventoryItemWidget* IW = Cast<UInventoryItemWidget>(W))
                            {
                                if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(IW->Slot))
                                {
                                    const int32 CellX = FMath::RoundToInt(S->GetPosition().X / 60.f);
                                    const int32 CellY = FMath::RoundToInt(S->GetPosition().Y / 60.f);
                                    BackpackData->StoredGridByItem.Add(IW->ItemData, GridIdx);
                                    BackpackData->PersistentGridByItem.Add(IW->ItemData, GridIdx);
                                    BackpackData->StoredCellByItem.Add(IW->ItemData, FIntPoint(CellX, CellY));
                                    BackpackData->PersistentCellByItem.Add(IW->ItemData, FIntPoint(CellX, CellY));
                                    BackpackData->StoredRotByItem.Add(IW->ItemData, IW->bRotated);
                                    BackpackData->PersistentRotByItem.Add(IW->ItemData, IW->bRotated);
                                }
                            }
                        }
                    }
                }

                // Открытое окно модуля: сохраняем позиции и закрываем окно
                if (OpenedEquipMod && HasAdditionalStorage(OpenedEquipMod))
                {
                    for (int32 GridIdx = 0; GridIdx < EquipModGrids.Num(); ++GridIdx)
                    {
                        UCanvasPanel* Grid = EquipModGrids[GridIdx];
                        if (!Grid) continue;
                        TArray<UWidget*> Children = Grid->GetAllChildren();
                        for (UWidget* W : Children)
                        {
                            if (UInventoryItemWidget* IW = Cast<UInventoryItemWidget>(W))
                            {
                                if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(IW->Slot))
                                {
                                    const int32 CellX = FMath::RoundToInt(S->GetPosition().X / 60.f);
                                    const int32 CellY = FMath::RoundToInt(S->GetPosition().Y / 60.f);
                                    UInventoryItemData* Owner = EquipModGridOwners.IsValidIndex(GridIdx) ? EquipModGridOwners[GridIdx] : OpenedEquipMod;
                                    const int32 LocalMini = EquipModGridOwnerMiniIndices.IsValidIndex(GridIdx) ? EquipModGridOwnerMiniIndices[GridIdx] : GridIdx;
                                    SetStoragePlacement(Owner, IW->ItemData, LocalMini, FIntPoint(CellX, CellY), IW->bRotated);
                                }
                            }
                        }
                    }
                    CloseEquipModStorage();
                }

                // Гриды модов брони: позиции предметов уже хранятся в Stored*/Persistent* при dnd,
                // здесь дополнительной синхронизации не требуется.
            }
        }
    }
}

void UInventoryWidget::SyncBackpack(const TArray<UInventoryItemData*>& Items)
{
    // Legacy: грид рюкзака в правой панели убран; состояние берётся из UpdateBackpackStorageGrid / экипировки.
    (void)Items;
}

void UInventoryWidget::UpdateStaticEquipmentSlots()
{
    // Все слоты создаются один раз в NativeOnInitialized на LeftPanelRef.
}

void UInventoryWidget::UpdateEquipmentSlots()
{
    UpdateStaticEquipmentSlots();

    // Очищаем виджеты в слотах, если они уже есть
    if (BackpackSlotRef && BackpackItemWidgetRef)
    {
        BackpackSlotRef->ClearChildren();
        BackpackItemWidgetRef = nullptr;
    }
    if (VestSlotRef && VestItemWidgetRef)
    {
        VestSlotRef->ClearChildren();
        VestItemWidgetRef = nullptr;
    }
    if (ArmorSlotRef && ArmorItemWidgetRef)
    {
        ArmorSlotRef->ClearChildren();
        ArmorItemWidgetRef = nullptr;
    }
    if (HelmetSlotRef && HelmetItemWidgetRef)
    {
        HelmetSlotRef->ClearChildren();
        HelmetItemWidgetRef = nullptr;
    }
    if (BeltSlotRef && BeltItemWidgetRef)
    {
        BeltSlotRef->ClearChildren();
        BeltItemWidgetRef = nullptr;
    }
    if (PrimaryWeaponSlotRef && PrimaryWeaponItemWidgetRef)
    {
        PrimaryWeaponSlotRef->ClearChildren();
        PrimaryWeaponItemWidgetRef = nullptr;
    }
    if (WeaponBackSlotRef && WeaponBackItemWidgetRef)
    {
        WeaponBackSlotRef->ClearChildren();
        WeaponBackItemWidgetRef = nullptr;
    }
    if (HolsterSlotRef && HolsterItemWidgetRef)
    {
        HolsterSlotRef->ClearChildren();
        HolsterItemWidgetRef = nullptr;
    }
    if (MeleeWeaponSlotRef && MeleeWeaponItemWidgetRef)
    {
        MeleeWeaponSlotRef->ClearChildren();
        MeleeWeaponItemWidgetRef = nullptr;
    }

    // Получаем экипированный рюкзак и отображаем его в слоте
    if (APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn()))
    {
        if (UInventoryComponent* InvComp = PlayerChar->InventoryComponent)
        {
            // Шлем
            if (UEquippableItemData* EquippedHelmet = InvComp->GetEquippedItem(Helmet))
            {
                if (HelmetSlotRef)
                {
                    UInventoryItemWidget* ItemW = WidgetTree->ConstructWidget<UInventoryItemWidget>(UInventoryItemWidget::StaticClass());
                    ItemW->bIsStaticEquipmentSlot = true;
                    ItemW->Init(EquippedHelmet, EquippedHelmet->Icon, EquipmentSlotSize);
                    HelmetSlotRef->SetContent(ItemW);
                    HelmetItemWidgetRef = ItemW;
                }
            }

            // Бронежилет
            if (UEquippableItemData* EquippedArmor = InvComp->GetEquippedItem(Armor))
            {
                if (ArmorSlotRef)
                {
                    UInventoryItemWidget* ItemW = WidgetTree->ConstructWidget<UInventoryItemWidget>(UInventoryItemWidget::StaticClass());
                    ItemW->bIsStaticEquipmentSlot = true;
                    ItemW->Init(EquippedArmor, EquippedArmor->Icon, EquipmentSlotSize);
                    ArmorSlotRef->SetContent(ItemW);
                    ArmorItemWidgetRef = ItemW;
                }
            }

            // Жилет
            if (UEquippableItemData* EquippedVest = InvComp->GetEquippedItem(Vest))
            {
                if (VestSlotRef)
                {
                    UInventoryItemWidget* ItemW = WidgetTree->ConstructWidget<UInventoryItemWidget>(UInventoryItemWidget::StaticClass());
                    ItemW->bIsStaticEquipmentSlot = true;
                    ItemW->Init(EquippedVest, EquippedVest->Icon, EquipmentSlotSize);
                    VestSlotRef->SetContent(ItemW);
                    VestItemWidgetRef = ItemW;
                }
            }

            // Пояс
            if (UEquippableItemData* EquippedBelt = InvComp->GetEquippedItem(Belt))
            {
                if (BeltSlotRef)
                {
                    UInventoryItemWidget* ItemW = WidgetTree->ConstructWidget<UInventoryItemWidget>(UInventoryItemWidget::StaticClass());
                    ItemW->bIsStaticEquipmentSlot = true;
                    ItemW->Init(EquippedBelt, EquippedBelt->Icon, FVector2D(60.f, 60.f));
                    BeltSlotRef->SetContent(ItemW);
                    BeltItemWidgetRef = ItemW;
                }
            }

            if (UEquippableItemData* EquippedBackpack = InvComp->GetEquippedItem(Backpack))
            {
                if (BackpackSlotRef)
                {
                    UInventoryItemWidget* ItemW = WidgetTree->ConstructWidget<UInventoryItemWidget>(UInventoryItemWidget::StaticClass());
                    ItemW->bIsStaticEquipmentSlot = true;
                    // Инициализируем виджет предмета (иконка может быть nullptr — в виджете должен быть дефолт)
                    ItemW->Init(EquippedBackpack, EquippedBackpack->Icon, EquipmentSlotSize);
                    BackpackSlotRef->SetContent(ItemW);
                    BackpackItemWidgetRef = ItemW;
                }
            }

            auto SetWeaponSlotWidget = [&](UBorder* Border, UInventoryItemWidget*& OutRef, EEquipmentSlotType SlotType)
            {
                if (UEquippableItemData* Eq = InvComp->GetEquippedItem(SlotType))
                {
                    if (Eq->IsA(UWeaponBaseItemData::StaticClass()) && Border)
                    {
                        UInventoryItemWidget* ItemW = WidgetTree->ConstructWidget<UInventoryItemWidget>(UInventoryItemWidget::StaticClass());
                        ItemW->bIsStaticEquipmentSlot = true;
                        ItemW->Init(Eq, Eq->Icon, EquipmentSlotSize);
                        Border->SetContent(ItemW);
                        OutRef = ItemW;
                    }
                }
            };
            SetWeaponSlotWidget(PrimaryWeaponSlotRef, PrimaryWeaponItemWidgetRef, PrimaryWeapon);
            SetWeaponSlotWidget(WeaponBackSlotRef, WeaponBackItemWidgetRef, WeaponBack);
            SetWeaponSlotWidget(HolsterSlotRef, HolsterItemWidgetRef, Holster);
            SetWeaponSlotWidget(MeleeWeaponSlotRef, MeleeWeaponItemWidgetRef, Melee);
        }
    }

    // Всегда синхронизируем грид хранилища рюкзака: при снятом рюкзаке — убираем старые виджеты и области dnd.
    UpdateBackpackStorageGrid();
}

void UInventoryWidget::UpdatePocketsGrid()
{
    if (!LeftPanelRef) return;
    RecomputeUiScale();

    const float PocketCellPxW = LayoutCoordScale * BTZInvUILayout::PocketCellW;
    const float PocketCellPxH = LayoutCoordScale * BTZInvUILayout::PocketCellH;

    // Получаем компонент инвентаря
    APlayerController* PC = GetOwningPlayer();
    if (!PC) return;
    
    APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(PC->GetPawn());
    if (!PlayerChar || !PlayerChar->InventoryComponent) return;
    
    UInventoryComponent* InvComp = PlayerChar->InventoryComponent;
    
    // Обновляем каждый карман
    const TArray<TArray<TObjectPtr<UInventoryItemData>>*> PocketArrays = {
        &InvComp->Pocket1Items,
        &InvComp->Pocket2Items, 
        &InvComp->Pocket3Items,
        &InvComp->Pocket4Items
    };
    
    for (int32 PocketIndex = 0; PocketIndex < 4; ++PocketIndex)
    {
        FString PocketName = FString::Printf(TEXT("карман%d"), PocketIndex + 1);
        
        // Находим грид кармана
        UCanvasPanel* PocketGrid = nullptr;
        TArray<UWidget*> Children = LeftPanelRef->GetAllChildren();
        for (UWidget* Child : Children)
        {
            if (Child && Child->GetFName() == FName(*PocketName))
            {
                PocketGrid = Cast<UCanvasPanel>(Child);
                break;
            }
        }
        
        if (!PocketGrid) continue;

        // Полностью очищаем грид и рисуем сетку маленьких клеток,
        // размеры которых берём из настроек персонажа (PocketMiniGridSizes).
        PocketGrid->ClearChildren();

        const float CellSizeW = PocketCellPxW;
        const float CellSizeH = PocketCellPxH;
        const FIntPoint DefaultCells(3, 2);
        FIntPoint Cells(DefaultCells);
        if (PlayerChar && PlayerChar->PocketMiniGridSizes.IsValidIndex(PocketIndex))
        {
            const FIntPoint C = PlayerChar->PocketMiniGridSizes[PocketIndex];
            Cells = FIntPoint(FMath::Max(1, C.X), FMath::Max(1, C.Y));
        }
        const int32 CellsX = Cells.X;
        const int32 CellsY = Cells.Y;

        for (int32 Row = 0; Row < CellsY; ++Row)
        {
            for (int32 Col = 0; Col < CellsX; ++Col)
            {
                UCanvasPanel* CellContainer = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
                if (CellContainer)
                {
                    UBorder* CellBg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
                    if (CellBg)
                    {
                        CellBg->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.05f));
                        if (UCanvasPanelSlot* BgSlot = CellContainer->AddChildToCanvas(CellBg))
                        {
                            BgSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
                            BgSlot->SetOffsets(FMargin(1.f));
                        }
                    }
                    if (UCanvasPanelSlot* CellSlot = PocketGrid->AddChildToCanvas(CellContainer))
                    {
                        CellSlot->SetPosition(FVector2D(Col * CellSizeW, Row * CellSizeH));
                        CellSlot->SetSize(FVector2D(CellSizeW, CellSizeH));
                    }
                }
            }
        }

        // Добавляем предметы из кармана. Теперь каждый карман — полноценный мини‑грид,
        // и каждый предмет имеет свои координаты ячейки внутри него.
        const TArray<TObjectPtr<UInventoryItemData>>& PocketItems = *PocketArrays[PocketIndex];
        for (UInventoryItemData* Item : PocketItems)
        {
            if (!Item) continue;

            const int32* PocketIdxPtr = InvComp->PocketIndexByItem.Find(Item);
            const FIntPoint* CellPtr = InvComp->PocketCellByItem.Find(Item);
            const bool* bRotPtr = InvComp->PocketRotByItem.Find(Item);
            const int32 ExpectedPocket = PocketIndex + 1;
            if (PocketIdxPtr && *PocketIdxPtr != ExpectedPocket)
            {
                continue;
            }
            // RepPocketRows иногда приходит кадром позже TArray кармана: без ячейки предмет «пропадает» в UI.
            if (!PocketIdxPtr || !CellPtr)
            {
                if (!(PocketItems.Num() == 1 && PocketItems[0] == Item))
                {
                    continue;
                }
            }

            const bool bRotated = bRotPtr ? *bRotPtr : false;
            const int32 ItemCellsX = bRotated ? FMath::Max(1, Item->SizeInCellsY) : FMath::Max(1, Item->SizeInCellsX);
            const int32 ItemCellsY = bRotated ? FMath::Max(1, Item->SizeInCellsX) : FMath::Max(1, Item->SizeInCellsY);

            UInventoryItemWidget* ItemWidget = WidgetTree->ConstructWidget<UInventoryItemWidget>(UInventoryItemWidget::StaticClass());
            ItemWidget->bRotated = bRotated;
            ItemWidget->Init(Item, Item->Icon, FVector2D(ItemCellsX * CellSizeW, ItemCellsY * CellSizeH));
            ItemWidget->SetVisibility(ESlateVisibility::Visible);
            ItemWidget->SetIsEnabled(true);

            const FIntPoint DrawCell = CellPtr ? *CellPtr : FIntPoint(0, 0);
            if (UCanvasPanelSlot* ItemSlot = Cast<UCanvasPanelSlot>(PocketGrid->AddChildToCanvas(ItemWidget)))
            {
                ItemSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                ItemSlot->SetAlignment(FVector2D(0.f, 0.f));
                ItemSlot->SetPosition(FVector2D(DrawCell.X * CellSizeW, DrawCell.Y * CellSizeH));
                ItemSlot->SetSize(FVector2D(ItemCellsX * CellSizeW, ItemCellsY * CellSizeH));
            }
        }
    }

    SyncPocketGridAreasFromWidgets();
    RepositionLeftPanelLayoutWidgets();
}

static void RemoveItemFromAnyOpenedExternalOwner(UInventoryItemData* OpenedRoot, const TArray<TObjectPtr<UInventoryItemData>>& GridOwners, UInventoryItemData* Item);

void UInventoryWidget::SyncPocketGridAreasFromWidgets()
{
    if (!LeftPanelRef || !WidgetTree) return;

    UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree->RootWidget);
    if (!RootCanvas) return;

    RecomputeUiScale();

    for (int32 PocketNum = 1; PocketNum <= 4; ++PocketNum)
    {
        const FString PocketName = FString::Printf(TEXT("карман%d"), PocketNum);
        UCanvasPanel* PocketGrid = nullptr;
        for (UWidget* Child : LeftPanelRef->GetAllChildren())
        {
            if (Child && Child->GetFName() == FName(*PocketName))
            {
                PocketGrid = Cast<UCanvasPanel>(Child);
                break;
            }
        }
        if (!PocketGrid) continue;

        const FGeometry Geom = PocketGrid->GetCachedGeometry();
        const FVector2D Size = Geom.GetLocalSize();
        if (Size.X <= 0.f || Size.Y <= 0.f) continue;

        const FVector2D RootPos = RootCanvas->GetCachedGeometry().AbsoluteToLocal(Geom.LocalToAbsolute(FVector2D::ZeroVector));
        const float CellPx = FMath::Max(1.f, ScaledGridCellPx);
        const int32 CellsX = FMath::Max(1, FMath::RoundToInt(Size.X / CellPx));
        const int32 CellsY = FMath::Max(1, FMath::RoundToInt(Size.Y / CellPx));

        bool bUpdated = false;
        for (FGridArea& Area : GridAreas)
        {
            if (Area.Name == PocketName)
            {
                Area.Position = RootPos;
                Area.Size = Size;
                Area.CellsX = CellsX;
                Area.CellsY = CellsY;
                bUpdated = true;
                break;
            }
        }
        if (!bUpdated)
        {
            RegisterGrid(PocketName, RootPos, Size, CellsX, CellsY);
        }
    }
}

void UInventoryWidget::SyncBackpackGridAreasFromWidgets()
{
    if (!RightPanelRef || !WidgetTree || BackpackGrids.Num() == 0)
    {
        return;
    }

    UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree->RootWidget);
    if (!RootCanvas)
    {
        return;
    }

    RecomputeUiScale();
    GridAreas.RemoveAll([](const FGridArea& A) { return A.Name.StartsWith(TEXT("рюкзак")); });

    for (int32 i = 0; i < BackpackGrids.Num(); ++i)
    {
        UCanvasPanel* Grid = BackpackGrids[i];
        if (!Grid)
        {
            continue;
        }

        const FGeometry Geom = Grid->GetCachedGeometry();
        const FVector2D Size = Geom.GetLocalSize();
        if (Size.X <= 0.f || Size.Y <= 0.f)
        {
            continue;
        }

        const FVector2D RootPos = RootCanvas->GetCachedGeometry().AbsoluteToLocal(Geom.LocalToAbsolute(FVector2D::ZeroVector));
        const float CellPx = FMath::Max(1.f, ScaledGridCellPx);
        const int32 CellsX = FMath::Max(1, FMath::RoundToInt(Size.X / CellPx));
        const int32 CellsY = FMath::Max(1, FMath::RoundToInt(Size.Y / CellPx));
        const FString Label = FString::Printf(TEXT("рюкзак%d"), i + 1);
        RegisterGrid(Label, RootPos, Size, CellsX, CellsY);
    }
}

bool UInventoryWidget::TryDropOnPlayerPocketsByGeometry(UInventoryItemWidget* DraggedWidget, const FDragDropEvent& InDragDropEvent, const FVector2D& ScreenPos)
{
    if (!DraggedWidget || !DraggedWidget->ItemData || !LeftPanelRef) return false;

    APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
    if (!PlayerChar || !PlayerChar->InventoryComponent) return false;
    UInventoryComponent* InvComp = PlayerChar->InventoryComponent;

    RecomputeUiScale();
    const float CellSizePx = ScaledGridCellPx;

    for (int32 i = 0; i < LeftPanelRef->GetChildrenCount(); ++i)
    {
        UWidget* Child = LeftPanelRef->GetChildAt(i);
        if (!Child || !Child->GetCachedGeometry().IsUnderLocation(ScreenPos)) continue;

        int32 PocketIndex = 0;
        const FName Nm = Child->GetFName();
        if (Nm == TEXT("карман1")) PocketIndex = 1;
        else if (Nm == TEXT("карман2")) PocketIndex = 2;
        else if (Nm == TEXT("карман3")) PocketIndex = 3;
        else if (Nm == TEXT("карман4")) PocketIndex = 4;
        else continue;

        if (HoverItem && HoverItem != DraggedWidget && HoverItem->GetCachedGeometry().IsUnderLocation(ScreenPos))
        {
            if (HasAdditionalStorage(HoverItem->ItemData))
            {
                return false;
            }
        }

        FIntPoint PocketCells(1, 1);
        if (PlayerChar->PocketMiniGridSizes.IsValidIndex(PocketIndex - 1))
        {
            const FIntPoint C = PlayerChar->PocketMiniGridSizes[PocketIndex - 1];
            PocketCells = FIntPoint(FMath::Max(1, C.X), FMath::Max(1, C.Y));
        }

        const FGeometry ChildGeom = Child->GetCachedGeometry();
        const FVector2D LocalInChild = ChildGeom.AbsoluteToLocal(ScreenPos);
        const int32 CellsX = PocketCells.X;
        const int32 CellsY = PocketCells.Y;
        const int32 LocalCellX = FMath::Clamp((int32)FMath::FloorToInt(LocalInChild.X / CellSizePx), 0, CellsX - 1);
        const int32 LocalCellY = FMath::Clamp((int32)FMath::FloorToInt(LocalInChild.Y / CellSizePx), 0, CellsY - 1);

        auto TryPocketPlace = [&](bool bRotate) -> bool
        {
            const int32 FitX = bRotate ? DraggedWidget->SizeY : DraggedWidget->SizeX;
            const int32 FitY = bRotate ? DraggedWidget->SizeX : DraggedWidget->SizeY;
            if (LocalCellX + FitX > CellsX || LocalCellY + FitY > CellsY) return false;
            return InvComp->IsRectFreeInPocket(PocketIndex, LocalCellX, LocalCellY, FitX, FitY, DraggedWidget->ItemData);
        };

        bool bUseRot = DraggedWidget->bRotated;
        if (!TryPocketPlace(bUseRot))
        {
            const bool bAltRot = !bUseRot;
            if (!TryPocketPlace(bAltRot)) return false;
            bUseRot = bAltRot;
            DraggedWidget->bRotated = bUseRot;
            DraggedWidget->UpdateVisualSize(FVector2D(CellSizePx, CellSizePx));
        }

        ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer());
        if (!PC) return false;

        if (InDragDropEvent.IsControlDown() && BTZInventoryStackSplit::CanSplitStackItem(DraggedWidget->ItemData))
        {
            FPendingAmmoSplit Req;
            Req.SourceItem = DraggedWidget->ItemData;
            Req.Dest = FPendingAmmoSplit::EDest::Pocket;
            Req.PocketIndex = PocketIndex;
            Req.CellX = LocalCellX;
            Req.CellY = LocalCellY;
            Req.bRotated = DraggedWidget->bRotated;
            ShowAmmoSplitPopup(Req);
            return true;
        }

        PC->Server_DndMovePocketAt(nullptr, PocketIndex, LocalCellX, LocalCellY, DraggedWidget->bRotated, DraggedWidget->ItemData);
        if (OpenedEquipMod)
        {
            RemoveItemFromAnyOpenedExternalOwner(OpenedEquipMod.Get(), EquipModGridOwners, DraggedWidget->ItemData);
            UpdateEquipModStorageGrid();
        }
        DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));
        RefreshInventoryUI();
        return true;
    }

    return false;
}

void UInventoryWidget::HandleHealthChanged()
{
	UpdateHealthTextNow();
}

static FString HealthValueInv(float Cur, float Max)
{
	return FString::Printf(TEXT("%d/%d"), FMath::RoundToInt(Cur), FMath::RoundToInt(Max));
}

void UInventoryWidget::UpdateHealthTextNow()
{
	if (!bShowInventoryHealthPanel)
	{
		return;
	}

	if (HealthPartTexts.Num() != 7)
	{
		return;
	}

	auto SetPart = [&](int32 Index, float Cur, float Max)
	{
		if (UTextBlock* T = HealthPartTexts[Index])
		{
			T->SetText(FText::FromString(HealthValueInv(Cur, Max)));
		}
	};

	auto SetTotal = [&](float Cur, float Max)
	{
		if (HealthTotalText)
		{
			HealthTotalText->SetText(FText::FromString(HealthValueInv(Cur, Max)));
		}
	};

	ABTZBaseCharacter* C = Cast<ABTZBaseCharacter>(GetOwningPlayerPawn());
	UBTZHealthComponent* HC = C ? C->HealthComponent : nullptr;
	if (!HC)
	{
		for (int32 i = 0; i < 7; ++i)
		{
			SetPart(i, 0.f, 0.f);
		}
		SetTotal(0.f, 0.f);
		return;
	}

	const FBTZCharacterBodyHealth& B = HC->GetBodyHealth();
	SetPart(0, B.Head.Current, B.Head.Max);
	SetPart(1, B.Thorax.Current, B.Thorax.Max);
	SetPart(2, B.Stomach.Current, B.Stomach.Max);
	SetPart(3, B.LeftArm.Current, B.LeftArm.Max);
	SetPart(4, B.RightArm.Current, B.RightArm.Max);
	SetPart(5, B.LeftLeg.Current, B.LeftLeg.Max);
	SetPart(6, B.RightLeg.Current, B.RightLeg.Max);
	SetTotal(HC->GetTotalHealth(), HC->GetMaxTotalHealth());
}

void UInventoryWidget::HandleInventoryTabClicked()
{
	SetInventoryMainTab(EBTZInventoryMainTab::Inventory);
}

void UInventoryWidget::HandleJournalTabClicked()
{
	SetInventoryMainTab(EBTZInventoryMainTab::Journal);
}

void UInventoryWidget::StyleMainTabButton(UButton* Button, UTextBlock* Label, const bool bActive, const bool bEnabled) const
{
	if (!Button)
	{
		return;
	}

	Button->SetIsEnabled(bEnabled);
	FLinearColor Normal = bActive
		? FLinearColor(0.18f, 0.18f, 0.2f, 0.95f)
		: FLinearColor(0.08f, 0.08f, 0.09f, 0.75f);
	if (!bEnabled)
	{
		Normal = FLinearColor(0.05f, 0.05f, 0.05f, 0.45f);
	}

	FButtonStyle Style = Button->GetStyle();
	Style.Normal.TintColor = FSlateColor(Normal);
	Style.Hovered.TintColor = FSlateColor(bEnabled
		? FLinearColor(0.24f, 0.24f, 0.26f, 0.95f)
		: Normal);
	Style.Pressed.TintColor = FSlateColor(FLinearColor(0.12f, 0.12f, 0.14f, 0.95f));
	Style.Disabled.TintColor = FSlateColor(Normal);
	Button->SetStyle(Style);

	if (Label)
	{
		const FLinearColor TextColor = !bEnabled
			? FLinearColor(0.45f, 0.45f, 0.45f, 0.7f)
			: (bActive ? FLinearColor(1.f, 0.9f, 0.55f, 1.f) : FLinearColor(0.85f, 0.85f, 0.85f, 0.9f));
		Label->SetColorAndOpacity(FSlateColor(TextColor));
	}
}

void UInventoryWidget::SetInventoryMainTab(const EBTZInventoryMainTab NewTab)
{
	if (NewTab == EBTZInventoryMainTab::Encyclopedia)
	{
		return;
	}

	ActiveMainTab = NewTab;
	ApplyInventoryMainTabVisibility();
	if (ActiveMainTab == EBTZInventoryMainTab::Journal)
	{
		RefreshJournalPage();
	}
}

void UInventoryWidget::ApplyInventoryMainTabVisibility()
{
	const bool bInventory = ActiveMainTab == EBTZInventoryMainTab::Inventory;
	const bool bJournal = ActiveMainTab == EBTZInventoryMainTab::Journal;

	if (LeftPanelRef)
	{
		LeftPanelRef->SetVisibility(bInventory ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (RightPanelRef)
	{
		RightPanelRef->SetVisibility(bInventory ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (JournalPageRef)
	{
		JournalPageRef->SetVisibility(bJournal ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}

	StyleMainTabButton(InventoryTabButton, InventoryTabLabel, bInventory, true);
	StyleMainTabButton(JournalTabButton, JournalTabLabel, bJournal, true);
	StyleMainTabButton(EncyclopediaTabButton, EncyclopediaTabLabel, false, false);
}

void UInventoryWidget::BuildInventoryTabBar(UCanvasPanel* RootCanvas)
{
	if (!RootCanvas || !WidgetTree)
	{
		return;
	}

	const auto SP = [&](const float Px) { return ScalePx(Px); };

	UHorizontalBox* TabBar = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("InventoryMainTabBar"));
	InventoryTabBarRef = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("InventoryMainTabBarHost"));
	if (UCanvasPanelSlot* HostSlot = RootCanvas->AddChildToCanvas(InventoryTabBarRef))
	{
		HostSlot->SetAnchors(FAnchors(0.5f, 0.f, 0.5f, 0.f));
		HostSlot->SetAlignment(FVector2D(0.5f, 0.f));
		HostSlot->SetPosition(FVector2D(0.f, SP(8.f)));
		HostSlot->SetSize(FVector2D(SP(720.f), SP(34.f)));
		HostSlot->SetZOrder(60);
	}
	if (UCanvasPanelSlot* BarSlot = InventoryTabBarRef->AddChildToCanvas(TabBar))
	{
		BarSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		BarSlot->SetOffsets(FMargin(0.f));
	}

	auto MakeTab = [&](const TCHAR* Name, const FText& LabelText, TObjectPtr<UButton>& OutButton, TObjectPtr<UTextBlock>& OutLabel, const bool bEnabled)
	{
		OutButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
		OutLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		OutLabel->SetText(LabelText);
		OutLabel->SetJustification(ETextJustify::Center);
		OutButton->AddChild(OutLabel);
		OutButton->SetIsEnabled(bEnabled);
		if (UHorizontalBoxSlot* HS = TabBar->AddChildToHorizontalBox(OutButton))
		{
			HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			HS->SetPadding(FMargin(SP(4.f), 0.f));
			HS->SetHorizontalAlignment(HAlign_Fill);
			HS->SetVerticalAlignment(VAlign_Fill);
		}
	};

	MakeTab(TEXT("TabInventory"), FText::FromString(TEXT("ИНВЕНТАРЬ")), InventoryTabButton, InventoryTabLabel, true);
	MakeTab(TEXT("TabJournal"), FText::FromString(TEXT("ЖУРНАЛ")), JournalTabButton, JournalTabLabel, true);
	MakeTab(TEXT("TabEncyclopedia"), FText::FromString(TEXT("ЭНЦИКЛОПЕДИЯ")), EncyclopediaTabButton, EncyclopediaTabLabel, false);

	if (InventoryTabButton)
	{
		InventoryTabButton->OnClicked.AddDynamic(this, &UInventoryWidget::HandleInventoryTabClicked);
	}
	if (JournalTabButton)
	{
		JournalTabButton->OnClicked.AddDynamic(this, &UInventoryWidget::HandleJournalTabClicked);
	}

	StyleMainTabButton(InventoryTabButton, InventoryTabLabel, true, true);
	StyleMainTabButton(JournalTabButton, JournalTabLabel, false, true);
	StyleMainTabButton(EncyclopediaTabButton, EncyclopediaTabLabel, false, false);
}

void UInventoryWidget::BuildJournalPage(UCanvasPanel* RootCanvas)
{
	if (!RootCanvas || !WidgetTree)
	{
		return;
	}

	const auto SP = [&](const float Px) { return ScalePx(Px); };

	JournalPageRef = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("JournalPage"));
	if (UCanvasPanelSlot* PageSlot = RootCanvas->AddChildToCanvas(JournalPageRef))
	{
		PageSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		PageSlot->SetOffsets(FMargin(SP(24.f), SP(72.f), SP(24.f), SP(24.f)));
		PageSlot->SetZOrder(40);
	}
	JournalPageRef->SetVisibility(ESlateVisibility::Collapsed);

	JournalBackgroundImageRef = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("JournalBackground"));
	if (UCanvasPanelSlot* BgSlot = JournalPageRef->AddChildToCanvas(JournalBackgroundImageRef))
	{
		BgSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		BgSlot->SetOffsets(FMargin(0.f));
		BgSlot->SetZOrder(0);
	}
	ApplyJournalBackground();

	UTextBlock* Header = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("JournalHeader"));
	Header->SetText(FText::FromString(TEXT("ЖУРНАЛ ЗАДАНИЙ")));
	Header->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.9f, 0.55f, 1.f)));
	Header->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));
	Header->SetShadowOffset(FVector2D(1.f, 1.f));
	{
		FSlateFontInfo HeaderFont = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), FMath::Max(14, static_cast<int32>(SP(22.f))));
		Header->SetFont(HeaderFont);
	}
	if (UCanvasPanelSlot* HeaderSlot = JournalPageRef->AddChildToCanvas(Header))
	{
		HeaderSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		HeaderSlot->SetPosition(FVector2D(SP(28.f), SP(18.f)));
		HeaderSlot->SetAutoSize(true);
		HeaderSlot->SetZOrder(2);
	}

	JournalScrollBoxRef = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("JournalScroll"));
	if (UCanvasPanelSlot* ScrollSlot = JournalPageRef->AddChildToCanvas(JournalScrollBoxRef))
	{
		ScrollSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		ScrollSlot->SetOffsets(FMargin(SP(28.f), SP(60.f), SP(28.f), SP(28.f)));
		ScrollSlot->SetZOrder(2);
	}

	JournalEntriesBoxRef = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("JournalEntries"));
	JournalScrollBoxRef->AddChild(JournalEntriesBoxRef);

	JournalEmptyTextRef = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("JournalEmpty"));
	JournalEmptyTextRef->SetText(FText::FromString(TEXT("Нет активных заданий.")));
	JournalEmptyTextRef->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.85f, 0.95f)));
	{
		FSlateFontInfo EmptyFont = FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), FMath::Max(12, static_cast<int32>(SP(16.f))));
		JournalEmptyTextRef->SetFont(EmptyFont);
	}
	if (UCanvasPanelSlot* EmptySlot = JournalPageRef->AddChildToCanvas(JournalEmptyTextRef))
	{
		EmptySlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
		EmptySlot->SetAlignment(FVector2D(0.5f, 0.5f));
		EmptySlot->SetPosition(FVector2D::ZeroVector);
		EmptySlot->SetAutoSize(true);
		EmptySlot->SetZOrder(3);
	}
}

void UInventoryWidget::ApplyJournalBackground()
{
	if (!JournalBackgroundImageRef)
	{
		return;
	}

	const UBTZInventoryUISettings* Settings = UBTZInventoryUISettings::Get();
	UTexture2D* Tex = Settings ? Settings->JournalBackgroundTexture.LoadSynchronous() : nullptr;
	if (!Tex)
	{
		JournalBackgroundImageRef->SetBrush(FSlateBrush());
		JournalBackgroundImageRef->SetColorAndOpacity(FLinearColor(0.06f, 0.06f, 0.07f, 0.92f));
		return;
	}

	FSlateBrush Brush;
	Brush.SetResourceObject(Tex);
	const FVector2D DesignSize = Settings->JournalBackgroundDesignSize;
	if (DesignSize.X > 1.f && DesignSize.Y > 1.f)
	{
		Brush.ImageSize = DesignSize;
	}
	else
	{
		Brush.ImageSize = FVector2D(static_cast<float>(Tex->GetSizeX()), static_cast<float>(Tex->GetSizeY()));
	}
	JournalBackgroundImageRef->SetBrush(Brush);
	JournalBackgroundImageRef->SetColorAndOpacity(
		FLinearColor(1.f, 1.f, 1.f, FMath::Clamp(Settings->JournalBackgroundOpacity, 0.f, 1.f)));
}

void UInventoryWidget::RefreshJournalPage()
{
	if (!JournalEntriesBoxRef || !JournalEmptyTextRef)
	{
		return;
	}

	JournalEntriesBoxRef->ClearChildren();
	JournalPinHandlers.Reset();
	ApplyJournalBackground();

	TArray<FBTZQuestJournalEntry> Entries;
	UBTZPlayerNarrativeComponent* PlayerNarrative = nullptr;
	if (const UWorld* World = GetWorld())
	{
		if (const UBTZNarrativeSubsystem* Narrative = UBTZNarrativeSubsystem::Get(World))
		{
			Entries = Narrative->GetJournalSnapshotForUI().JournalEntries;
		}
		if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
		{
			PlayerNarrative = PC->GetPlayerNarrativeComponent();
			if (PlayerNarrative)
			{
				PlayerNarrative->SanitizePinnedQuest(Entries);
			}
		}
	}

	if (Entries.Num() == 0)
	{
		JournalEmptyTextRef->SetVisibility(ESlateVisibility::HitTestInvisible);
		return;
	}

	JournalEmptyTextRef->SetVisibility(ESlateVisibility::Collapsed);

	const auto SP = [&](const float Px) { return ScalePx(Px); };
	for (const FBTZQuestJournalEntry& Entry : Entries)
	{
		UHorizontalBox* HeaderRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

		UCheckBox* PinBox = WidgetTree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass());
		const bool bPinned = PlayerNarrative && PlayerNarrative->IsQuestPinned(Entry.QuestId);
		PinBox->SetIsChecked(bPinned);

		UInventoryJournalQuestPinHandler* PinHandler = NewObject<UInventoryJournalQuestPinHandler>(this);
		PinHandler->Owner = this;
		PinHandler->QuestId = Entry.QuestId;
		PinBox->OnCheckStateChanged.AddDynamic(PinHandler, &UInventoryJournalQuestPinHandler::OnCheckChanged);
		JournalPinHandlers.Add(PinHandler);

		if (UHorizontalBoxSlot* PinSlot = Cast<UHorizontalBoxSlot>(HeaderRow->AddChildToHorizontalBox(PinBox)))
		{
			PinSlot->SetPadding(FMargin(0.f, SP(2.f), SP(10.f), 0.f));
			PinSlot->SetVerticalAlignment(VAlign_Top);
			PinSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
		}

		UVerticalBox* Row = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());

		UTextBlock* Name = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FString Title = Entry.DisplayName.IsEmpty() ? Entry.QuestId.ToString() : Entry.DisplayName.ToString();
		if (Entry.StageIndex > 0)
		{
			Title += FString::Printf(TEXT("  · этап %d"), Entry.StageIndex);
		}
		Name->SetText(FText::FromString(Title));
		Name->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.93f, 0.85f, 1.f)));
		Name->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
		Name->SetShadowOffset(FVector2D(1.f, 1.f));
		Name->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), FMath::Max(12, static_cast<int32>(SP(18.f)))));
		Row->AddChildToVerticalBox(Name);

		FText Description;
		if (const UBTZQuestDefinition* Def = BTZQuestRegistry::FindDefinition(Entry.QuestId))
		{
			Description = Def->Description;
		}
		if (!Description.IsEmpty())
		{
			UTextBlock* Desc = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Desc->SetText(Description);
			Desc->SetColorAndOpacity(FSlateColor(FLinearColor(0.82f, 0.82f, 0.82f, 0.95f)));
			Desc->SetAutoWrapText(true);
			Desc->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), FMath::Max(11, static_cast<int32>(SP(14.f)))));
			if (UVerticalBoxSlot* DescSlot = Cast<UVerticalBoxSlot>(Row->AddChildToVerticalBox(Desc)))
			{
				DescSlot->SetPadding(FMargin(0.f, SP(4.f), 0.f, 0.f));
			}
		}

		if (UHorizontalBoxSlot* TextSlot = Cast<UHorizontalBoxSlot>(HeaderRow->AddChildToHorizontalBox(Row)))
		{
			TextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			TextSlot->SetVerticalAlignment(VAlign_Top);
		}

		UVerticalBox* EntryBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		EntryBox->AddChildToVerticalBox(HeaderRow);

		if (UVerticalBoxSlot* RowSlot = Cast<UVerticalBoxSlot>(JournalEntriesBoxRef->AddChildToVerticalBox(EntryBox)))
		{
			RowSlot->SetPadding(FMargin(0.f, 0.f, 0.f, SP(14.f)));
		}
	}
}

void UInventoryWidget::ApplyJournalQuestPin(const FName QuestId, const bool bPin)
{
	if (QuestId.IsNone())
	{
		return;
	}

	ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer());
	if (!PC)
	{
		return;
	}

	UBTZPlayerNarrativeComponent* PlayerNarrative = PC->GetPlayerNarrativeComponent();
	if (!PlayerNarrative)
	{
		return;
	}

	if (bPin)
	{
		PlayerNarrative->SetPinnedQuest(QuestId);
	}
	else if (PlayerNarrative->IsQuestPinned(QuestId))
	{
		PlayerNarrative->SetPinnedQuest(NAME_None);
	}

	RefreshJournalPage();
}

FVector2D UInventoryWidget::ComputeRightPanelBeltLayoutY() const
{
	using namespace BTZInvUILayout;

	float BlockBottom = ScalePx(StorageMainHeaderH + StorageSectionGap);

	auto AccumulateBottom = [&](const UCanvasPanel* Grid, const FVector2D& Size)
	{
		if (!Grid || !Grid->Slot) return;
		if (const UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(Grid->Slot))
		{
			BlockBottom = FMath::Max(BlockBottom, Slot->GetPosition().Y + Size.Y);
		}
	};

	for (int32 i = 0; i < VestGrids.Num(); ++i)
	{
		AccumulateBottom(VestGrids[i], VestGridSizes.IsValidIndex(i) ? VestGridSizes[i] : FVector2D::ZeroVector);
	}
	for (int32 i = 0; i < ArmorModGrids.Num(); ++i)
	{
		AccumulateBottom(ArmorModGrids[i], ArmorModGridSizes.IsValidIndex(i) ? ArmorModGridSizes[i] : FVector2D::ZeroVector);
	}

	const float LabelY = BlockBottom + ScalePx(StorageSectionGap);
	const float GridTopY = LabelY + ScalePx(StorageSubHeaderH + StorageLabelToGridGap);
	return FVector2D(LabelY, GridTopY);
}

FVector2D UInventoryWidget::ComputeRightPanelBackpackLayoutY() const
{
	using namespace BTZInvUILayout;

	float BlockBottom = ScalePx(StorageMainHeaderH + StorageSectionGap);

	auto AccumulateBottom = [&](const UCanvasPanel* Grid, const FVector2D& Size)
	{
		if (!Grid || !Grid->Slot) return;
		if (const UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(Grid->Slot))
		{
			BlockBottom = FMath::Max(BlockBottom, Slot->GetPosition().Y + Size.Y);
		}
	};

	for (int32 i = 0; i < VestGrids.Num(); ++i)
	{
		AccumulateBottom(VestGrids[i], VestGridSizes.IsValidIndex(i) ? VestGridSizes[i] : FVector2D::ZeroVector);
	}
	for (int32 i = 0; i < ArmorModGrids.Num(); ++i)
	{
		AccumulateBottom(ArmorModGrids[i], ArmorModGridSizes.IsValidIndex(i) ? ArmorModGridSizes[i] : FVector2D::ZeroVector);
	}
	for (int32 i = 0; i < BeltGrids.Num(); ++i)
	{
		AccumulateBottom(BeltGrids[i], BeltGridSizes.IsValidIndex(i) ? BeltGridSizes[i] : FVector2D::ZeroVector);
	}
	for (int32 i = 0; i < BeltModGrids.Num(); ++i)
	{
		AccumulateBottom(BeltModGrids[i], BeltModGridSizes.IsValidIndex(i) ? BeltModGridSizes[i] : FVector2D::ZeroVector);
	}

	const float LabelY = BlockBottom + ScalePx(StorageSectionGap);
	const float GridTopY = LabelY + ScalePx(StorageSubHeaderH + StorageLabelToGridGap);
	return FVector2D(LabelY, GridTopY);
}

void UInventoryWidget::EnsureBackpackStorageHeader(float LabelY)
{
	if (!RightPanelRef || !WidgetTree) return;

	if (!BackpackStorageHeaderRef)
	{
		BackpackStorageHeaderRef = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BackpackStorageHeader"));
		BackpackStorageHeaderRef->SetText(FText::FromString(TEXT("РЮКЗАК")));
		BackpackStorageHeaderRef->SetColorAndOpacity(FSlateColor(FLinearColor(0.72f, 0.72f, 0.72f, 1.f)));
		RightPanelRef->AddChildToCanvas(BackpackStorageHeaderRef);
	}

	if (UCanvasPanelSlot* HS = Cast<UCanvasPanelSlot>(BackpackStorageHeaderRef->Slot))
	{
		HS->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		HS->SetAlignment(FVector2D(0.f, 0.f));
		HS->SetPosition(FVector2D(0.f, LabelY));
		HS->SetSize(FVector2D(ScalePx(420.f), ScalePx(BTZInvUILayout::StorageSubHeaderH)));
		HS->SetZOrder(12);
	}
	BackpackStorageHeaderRef->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UInventoryWidget::EnsureBeltStorageHeader(float LabelY)
{
	if (!RightPanelRef || !WidgetTree) return;

	if (!BeltStorageHeaderRef)
	{
		BeltStorageHeaderRef = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BeltStorageHeader"));
		BeltStorageHeaderRef->SetText(FText::FromString(TEXT("ПОЯС")));
		BeltStorageHeaderRef->SetColorAndOpacity(FSlateColor(FLinearColor(0.72f, 0.72f, 0.72f, 1.f)));
		RightPanelRef->AddChildToCanvas(BeltStorageHeaderRef);
	}

	if (UCanvasPanelSlot* HS = Cast<UCanvasPanelSlot>(BeltStorageHeaderRef->Slot))
	{
		HS->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		HS->SetAlignment(FVector2D(0.f, 0.f));
		HS->SetPosition(FVector2D(0.f, LabelY));
		HS->SetSize(FVector2D(ScalePx(420.f), ScalePx(BTZInvUILayout::StorageSubHeaderH)));
		HS->SetZOrder(12);
	}
	BeltStorageHeaderRef->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UInventoryWidget::RepositionBackpackGrids(const FVector2D& BaseTopLeft, const TArray<FIntPoint>& GridSizes, const TArray<FIntPoint>& GridOffsets)
{
	if (!RightPanelRef || BackpackGrids.Num() != GridSizes.Num()) return;

	TMap<int32, float> ColStartPx;
	TMap<int32, float> RowStartPx;
	BuildTableLayoutPx(GridSizes, GridOffsets, ScaledGridCellPx, ScaledGridGapPx, ColStartPx, RowStartPx);

	UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr);
	GridAreas.RemoveAll([](const FGridArea& A) { return A.Name.StartsWith(TEXT("рюкзак")); });

	for (int32 i = 0; i < GridSizes.Num(); ++i)
	{
		UCanvasPanel* Grid = BackpackGrids[i];
		if (!Grid) continue;

		const FIntPoint Sz(FMath::Max(1, GridSizes[i].X), FMath::Max(1, GridSizes[i].Y));
		const FIntPoint Off = GridOffsets.IsValidIndex(i) ? GridOffsets[i] : FIntPoint(0, 0);
		const float X0 = ColStartPx.Contains(Off.X) ? ColStartPx[Off.X] : 0.f;
		const float Y0 = RowStartPx.Contains(Off.Y) ? RowStartPx[Off.Y] : 0.f;
		const FVector2D Pos = BaseTopLeft + FVector2D(X0, Y0);
		const FVector2D SizePx = BackpackGridSizes.IsValidIndex(i) ? BackpackGridSizes[i] : FVector2D(ScaledGridCellPx * Sz.X, ScaledGridCellPx * Sz.Y);

		if (UCanvasPanelSlot* GS = Cast<UCanvasPanelSlot>(Grid->Slot))
		{
			GS->SetPosition(Pos);
			GS->SetSize(SizePx);
		}

		const FString Label = FString::Printf(TEXT("рюкзак%d"), i + 1);
		FVector2D RootPos = Pos;
		if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(RightPanelRef->Slot))
		{
			RootPos = PanelSlot->GetPosition() + Pos;
		}
		else if (RootCanvas)
		{
			RootPos = RootCanvas->GetCachedGeometry().AbsoluteToLocal(Grid->GetCachedGeometry().LocalToAbsolute(FVector2D::ZeroVector));
		}
		RegisterGrid(Label, RootPos, SizePx, Sz.X, Sz.Y);
	}
}

void UInventoryWidget::UpdateBackpackStorageGrid()
{
    RecomputeUiScale();
    UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr);
    UCanvasPanel* StoragePanel = RightPanelRef;
    if (!RootCanvas || !StoragePanel) return;

    // Дальше: определим лэйаут; если он не поменялся — НЕ пересоздаём гриды (это и вызывало лаги),
    // а просто переотрисуем предметы.

    const auto ClearBackpackGridUi = [&]()
    {
        TArray<UWidget*> ToRemove;
        const int32 NumChildren = StoragePanel->GetChildrenCount();
        for (int32 i = 0; i < NumChildren; ++i)
        {
            if (UWidget* C = StoragePanel->GetChildAt(i))
            {
                if (C->GetName().StartsWith(TEXT("BackpackGrid_")) || C->GetFName() == TEXT("BackpackStorageCanvas"))
                {
                    ToRemove.Add(C);
                }
            }
        }
        for (UWidget* R : ToRemove)
        {
            StoragePanel->RemoveChild(R);
        }
        if (BackpackStorageHeaderRef)
        {
            StoragePanel->RemoveChild(BackpackStorageHeaderRef);
            BackpackStorageHeaderRef = nullptr;
        }
        BackpackGrids.Empty();
        BackpackGridSizes.Empty();
        CachedBackpackLayoutHash = 0;
        CachedBackpackTopY = -1.f;
        GridAreas.RemoveAll([](const FGridArea& A) { return A.Name.StartsWith(TEXT("рюкзак")); });
    };

    UInventoryComponent* InvComp = nullptr;
    if (APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn()))
    {
        InvComp = PlayerChar->InventoryComponent;
    }

    if (!InvComp || !InvComp->GetEquippedItem(Backpack))
    {
        ClearBackpackGridUi();
        return;
    }

    UEquippableItemData* EquippedBackpack = InvComp->GetEquippedItem(Backpack);
    if (EquippedBackpack)
    {
                const float CellSizePx = ScaledGridCellPx;
                const float LocalGridGapPx = ScaledGridGapPx;
                const FVector2D BackpackLayoutY = ComputeRightPanelBackpackLayoutY();
                EnsureBackpackStorageHeader(BackpackLayoutY.X);
                const FVector2D BaseTopLeft(0.f, BackpackLayoutY.Y);

                TArray<FIntPoint> GridSizes = EquippedBackpack->AdditionalGrids;
                TArray<FIntPoint> GridOffsets = EquippedBackpack->AdditionalGridOffsets;
                if (GridSizes.Num() == 0)
                {
                    const int32 GX = (EquippedBackpack->AdditionalGridSize.X > 0 ? EquippedBackpack->AdditionalGridSize.X : 8);
                    const int32 GY = (EquippedBackpack->AdditionalGridSize.Y > 0 ? EquippedBackpack->AdditionalGridSize.Y : 6);
                    GridSizes = { FIntPoint(GX, GY) };
                    GridOffsets = { FIntPoint(0, 0) };
                }
                if (GridOffsets.Num() != GridSizes.Num())
                {
                    GridOffsets.SetNum(GridSizes.Num());
                    for (int32 i = 0; i < GridOffsets.Num(); ++i) GridOffsets[i] = FIntPoint(i, 0);
                }

                const uint32 LayoutHash = HashGridLayout(GridSizes, GridOffsets);
                const bool bLayoutChanged = (BackpackGrids.Num() != GridSizes.Num()) || (CachedBackpackLayoutHash != LayoutHash);
                const bool bTopYChanged = !FMath::IsNearlyEqual(CachedBackpackTopY, BaseTopLeft.Y, 0.5f);
                const bool bNeedRebuild = bLayoutChanged;

                if (bNeedRebuild)
                {
                    // Удаляем старые канвы мини‑гридов
                    TArray<UWidget*> ToRemove;
                    const int32 NumChildren = StoragePanel->GetChildrenCount();
                    for (int32 i = 0; i < NumChildren; ++i)
                    {
                        if (UWidget* C = StoragePanel->GetChildAt(i))
                        {
                            if (C->GetName().StartsWith(TEXT("BackpackGrid_")))
                            {
                                ToRemove.Add(C);
                            }
                            if (C->GetFName() == TEXT("BackpackStorageCanvas"))
                            {
                                ToRemove.Add(C);
                            }
                        }
                    }
                    for (UWidget* R : ToRemove) { StoragePanel->RemoveChild(R); }
                    BackpackGrids.Empty();
                    BackpackGridSizes.Empty();

                    // Очищаем старые grid-areas "рюкзак*", чтобы FindGridAtPoint не перехватывал старые области
                    GridAreas.RemoveAll([](const FGridArea& A) { return A.Name.StartsWith(TEXT("рюкзак")); });
                }
                else
                {
                    // Лэйаут тот же — чистим только предметы (не фон/ячейки)
                    for (UCanvasPanel* G : BackpackGrids)
                    {
                        if (!G) continue;
                        TArray<UWidget*> Children = G->GetAllChildren();
                        for (UWidget* W : Children)
                        {
                            if (Cast<UInventoryItemWidget>(W))
                            {
                                W->RemoveFromParent();
                            }
                        }
                    }
                }

                auto AddBackpackMiniGrid = [&](int32 GridIdx, const FVector2D& Pos, const FIntPoint& Cells)
                {
                    const FString Label = FString::Printf(TEXT("рюкзак%d"), GridIdx + 1);
                    const FName GridName(*FString::Printf(TEXT("BackpackGrid_%s"), *Label));
                    UCanvasPanel* Grid = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), GridName);
                    if (!Grid) return;

                    const FVector2D SizePx((float)(Cells.X * CellSizePx), (float)(Cells.Y * CellSizePx));
                    BackpackGrids.Add(Grid);
                    BackpackGridSizes.Add(SizePx);

                    if (UCanvasPanelSlot* GS = Cast<UCanvasPanelSlot>(StoragePanel->AddChildToCanvas(Grid)))
                    {
                        GS->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                        GS->SetAlignment(FVector2D(0.f, 0.f));
                        GS->SetPosition(Pos);
                        GS->SetSize(SizePx);
                        GS->SetZOrder(15);
                    }

                    if (UBorder* GridBackground = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass()))
                    {
                        GridBackground->SetBrushColor(FLinearColor(1.f,1.f,1.f,0.05f));
                        GridBackground->SetVisibility(ESlateVisibility::HitTestInvisible);
                        if (UCanvasPanelSlot* BgSlot = Grid->AddChildToCanvas(GridBackground))
                        {
                            BgSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
                            BgSlot->SetOffsets(FMargin(0.0f));
                            BgSlot->SetZOrder(0);
                        }
                    }

                    FVector2D RootPos = Pos;
                    if (UCanvasPanel* RootCanvasLocal = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr))
                    {
                        RootPos = RootCanvasLocal->GetCachedGeometry().AbsoluteToLocal(
                            Grid->GetCachedGeometry().LocalToAbsolute(FVector2D::ZeroVector));
                    }
                    else if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(StoragePanel->Slot))
                    {
                        RootPos = PanelSlot->GetPosition() + Pos;
                    }
                    RegisterGrid(Label, RootPos, SizePx, Cells.X, Cells.Y);

                    // Рисуем видимую сетку (1px зазоры)
                    for (int32 yCell = 0; yCell < Cells.Y; ++yCell)
                    {
                        for (int32 xCell = 0; xCell < Cells.X; ++xCell)
                        {
                            UBorder* Cell = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
                            if (!Cell) continue;
                            Cell->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.06f));
                            Cell->SetVisibility(ESlateVisibility::HitTestInvisible);
                            if (UCanvasPanelSlot* CellSlot = Grid->AddChildToCanvas(Cell))
                            {
                                CellSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                                CellSlot->SetAlignment(FVector2D(0.f, 0.f));
                                CellSlot->SetPosition(FVector2D(xCell * CellSizePx + 1.f, yCell * CellSizePx + 1.f));
                                CellSlot->SetSize(FVector2D(CellSizePx - 2.f, CellSizePx - 2.f));
                                CellSlot->SetZOrder(1);
                            }
                        }
                    }
                };

                if (bNeedRebuild)
                {
                    TMap<int32, float> ColStartPx;
                    TMap<int32, float> RowStartPx;
                    BuildTableLayoutPx(GridSizes, GridOffsets, CellSizePx, LocalGridGapPx, ColStartPx, RowStartPx);

                    for (int32 i = 0; i < GridSizes.Num(); ++i)
                    {
                        const FIntPoint Sz(FMath::Max(1, GridSizes[i].X), FMath::Max(1, GridSizes[i].Y));
                        const FIntPoint Off = GridOffsets.IsValidIndex(i) ? GridOffsets[i] : FIntPoint(0, 0);
                        const float X0 = ColStartPx.Contains(Off.X) ? ColStartPx[Off.X] : 0.f;
                        const float Y0 = RowStartPx.Contains(Off.Y) ? RowStartPx[Off.Y] : 0.f;
                        const FVector2D Pos = BaseTopLeft + FVector2D(X0, Y0);
                        AddBackpackMiniGrid(i, Pos, Sz);
                    }
                    CachedBackpackLayoutHash = LayoutHash;
                    CachedBackpackTopY = BaseTopLeft.Y;
                }
                else if (bTopYChanged)
                {
                    RepositionBackpackGrids(BaseTopLeft, GridSizes, GridOffsets);
                    CachedBackpackTopY = BaseTopLeft.Y;
                }

                // Отрисовываем предметы из хранилища рюкзака (с учётом GridIdx + LocalCell)
                TArray<UInventoryItemData*> Stored = InvComp->GetEquipmentStorageItems(EquippedBackpack);
                const FVector2D CellSize(CellSizePx, CellSizePx);
                for (UInventoryItemData* It : Stored)
                {
                    if (!It) continue;
                    UInventoryItemWidget* W = WidgetTree->ConstructWidget<UInventoryItemWidget>(UInventoryItemWidget::StaticClass());
                    W->Init(It, It->Icon, CellSize);
                    W->SetVisibility(ESlateVisibility::Visible);
                    W->SetIsEnabled(true);
                    int32 GridIdx = 0;
                    FIntPoint LocalCell(0, 0);
                    if (!GetBackpackPlacement(EquippedBackpack, It, GridIdx, LocalCell))
                    {
                        continue;
                    }
                    UCanvasPanel* TargetGrid = BackpackGrids.IsValidIndex(GridIdx) ? BackpackGrids[GridIdx] : (BackpackGrids.Num() > 0 ? BackpackGrids[0] : nullptr);
                    if (TargetGrid)
                    {
                        if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(TargetGrid->AddChildToCanvas(W)))
                        {
                            S->SetAnchors(FAnchors(0.f,0.f,0.f,0.f));
                            S->SetAlignment(FVector2D(0.f,0.f));
                            S->SetPosition(FVector2D(LocalCell.X * CellSize.X, LocalCell.Y * CellSize.Y));
                            bool bRot = false;
                            GetBackpackRotation(EquippedBackpack, It, bRot);
                            const int32 SX = bRot ? FMath::Max(1, It->SizeInCellsY) : FMath::Max(1, It->SizeInCellsX);
                            const int32 SY = bRot ? FMath::Max(1, It->SizeInCellsX) : FMath::Max(1, It->SizeInCellsY);
                            W->bRotated = bRot;
                            S->SetSize(FVector2D(CellSize.X * SX, CellSize.Y * SY));
                            S->SetZOrder(2);
                        }
                    }
                }

                SyncBackpackGridAreasFromWidgets();
    }
}

bool UInventoryWidget::IsAreaFreeInBackpack(const UEquippableItemData* BackpackData,
                              int32 StartCellX,
                              int32 StartCellY,
                              int32 SizeX,
                              int32 SizeY,
                              const UInventoryItemData* IgnoredItem) const
{
    // Legacy wrapper: считаем, что это grid 0 и координаты локальные.
    return IsAreaFreeInBackpackMiniGrid(BackpackData, 0, StartCellX, StartCellY, SizeX, SizeY, IgnoredItem);
}

// Универсальная проверка для любого Equipment-хранилища (в т.ч. жилета)
bool UInventoryWidget::IsAreaFreeInEquipment(const UEquippableItemData* EquipmentData,
                              int32 StartCellX,
                              int32 StartCellY,
                              int32 SizeX,
                              int32 SizeY,
                              const UInventoryItemData* IgnoredItem) const
{
    if (!EquipmentData) return false;
    const int32 GridX = FMath::Max(1, EquipmentData->AdditionalGridSize.X);
    const int32 GridY = FMath::Max(1, EquipmentData->AdditionalGridSize.Y);
    if (StartCellX < 0 || StartCellY < 0) return false;
    if (StartCellX + SizeX > GridX || StartCellY + SizeY > GridY) return false;

    for (const TPair<TObjectPtr<UInventoryItemData>, FIntPoint>& Pair : EquipmentData->StoredCellByItem)
    {
        UInventoryItemData* Other = Pair.Key;
        if (!Other || Other == IgnoredItem) continue;
        const FIntPoint OtherCell = Pair.Value;
        const bool bOtherRot =
            (EquipmentData->PersistentRotByItem.Contains(Other) ? EquipmentData->PersistentRotByItem[Other] :
             (EquipmentData->StoredRotByItem.Contains(Other) ? EquipmentData->StoredRotByItem[Other] : false));
        const int32 OtherSizeX = bOtherRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
        const int32 OtherSizeY = bOtherRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);
        const bool bOverlapX = !(StartCellX + SizeX <= OtherCell.X || OtherCell.X + OtherSizeX <= StartCellX);
        const bool bOverlapY = !(StartCellY + SizeY <= OtherCell.Y || OtherCell.Y + OtherSizeY <= StartCellY);
        if (bOverlapX && bOverlapY)
        {
            return false;
        }
    }
    return true;
}

// Поиск ближайшей свободной ячейки вокруг стартовой точки (по манхэттену), учитывая размер предмета
bool UInventoryWidget::FindNearestFreeCellInEquipment(const UEquippableItemData* EquipmentData,
                                        int32 SizeX,
                                        int32 SizeY,
                                        int32 StartX,
                                        int32 StartY,
                                        int32& OutX,
                                        int32& OutY,
                                        const UInventoryItemData* IgnoredItem) const
{
    if (!EquipmentData) return false;
    const int32 GridX = FMath::Max(1, EquipmentData->AdditionalGridSize.X);
    const int32 GridY = FMath::Max(1, EquipmentData->AdditionalGridSize.Y);

    auto InBounds = [&](int32 X, int32 Y){ return X >= 0 && Y >= 0 && X + SizeX <= GridX && Y + SizeY <= GridY; };

    // Спиральный поиск по возрастанию расстояния Манхэттена
    const int32 MaxR = GridX + GridY; // верхняя граница
    for (int32 r = 0; r <= MaxR; ++r)
    {
        for (int32 dy = -r; dy <= r; ++dy)
        {
            const int32 dx = r - FMath::Abs(dy);
            const int32 candX1 = StartX + dx;
            const int32 candY1 = StartY + dy;
            if (InBounds(candX1, candY1) && IsAreaFreeInEquipment(EquipmentData, candX1, candY1, SizeX, SizeY, IgnoredItem))
            {
                OutX = candX1; OutY = candY1; return true;
            }
            const int32 candX2 = StartX - dx;
            const int32 candY2 = StartY + dy;
            if (dx != 0 && InBounds(candX2, candY2) && IsAreaFreeInEquipment(EquipmentData, candX2, candY2, SizeX, SizeY, IgnoredItem))
            {
                OutX = candX2; OutY = candY2; return true;
            }
        }
    }
    return false;
}

void UInventoryWidget::RemoveExistingItemWidget(UInventoryItemData* ItemData)
{
    if (!ItemData)
    {
        return;
    }

    auto RemoveFromCanvas = [&](UCanvasPanel* Panel)
    {
        if (!Panel) return;
        TArray<UWidget*> Children = Panel->GetAllChildren();
        for (UWidget* W : Children)
        {
            if (UInventoryItemWidget* I = Cast<UInventoryItemWidget>(W))
            {
                if (I->ItemData == ItemData)
                {
                    Panel->RemoveChild(I);
                }
            }
            else if (UCanvasPanel* Nested = Cast<UCanvasPanel>(W))
            {
                // На всякий случай: некоторые панели вложены (фон/ячейки/слоты).
                // Удаляем и там, чтобы не получать "дубликаты" при переносах между окнами.
                TArray<UWidget*> NestedChildren = Nested->GetAllChildren();
                for (UWidget* NW : NestedChildren)
                {
                    if (UInventoryItemWidget* NI = Cast<UInventoryItemWidget>(NW))
                    {
                        if (NI->ItemData == ItemData)
                        {
                            Nested->RemoveChild(NI);
                        }
                    }
                }
            }
        }
    };

    // 1) Правая панель (карманы/жилетные гриды/прочее)
    if (RightPanelRef)
    {
        const int32 Count = RightPanelRef->GetChildrenCount();
        for (int32 i = 0; i < Count; ++i)
        {
            if (UWidget* Child = RightPanelRef->GetChildAt(i))
            {
                if (UCanvasPanel* Panel = Cast<UCanvasPanel>(Child))
                {
                    RemoveFromCanvas(Panel);
                }
            }
        }
    }

    // 2) Рут-канва: рюкзак-минигриды, внешнее окно (EquipModGrid_*), любые плавающие панели.
    if (UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr))
    {
        const int32 RCount = RootCanvas->GetChildrenCount();
        for (int32 i = 0; i < RCount; ++i)
        {
            if (UWidget* Child = RootCanvas->GetChildAt(i))
            {
                if (UCanvasPanel* Panel = Cast<UCanvasPanel>(Child))
                {
                    RemoveFromCanvas(Panel);
                }
            }
        }
    }

    // 3) Явные списки гридов (на случай, если они не дочерние по дереву из-за RemoveFromParent/пересоздания)
    for (UCanvasPanel* G : BackpackGrids)
    {
        RemoveFromCanvas(G);
    }
    for (UCanvasPanel* G : VestGrids)
    {
        RemoveFromCanvas(G);
    }
    for (UCanvasPanel* G : EquipModGrids)
    {
        RemoveFromCanvas(G);
    }

    ItemToWidget.Remove(ItemData);
}

// Убираем предмет из client-side данных открытого внешнего хранилища.
// Нужен, чтобы при optimistic UI (перемещение в грид игрока) предмет не рисовался
// одновременно и в source (старом окне), и в destination (новом месте) до прихода OnRep.
static void RemoveItemFromOpenedEquipModClientData(UInventoryItemData* OpenedOwner, UInventoryItemData* Item)
{
	if (!OpenedOwner || !Item)
	{
		return;
	}

	if (UEquipModBaseItemData* ModOwner = Cast<UEquipModBaseItemData>(OpenedOwner))
	{
		ModOwner->PersistentStorage.RemoveSingle(Item);
		ModOwner->StoredGridByItem.Remove(Item);
		ModOwner->PersistentGridByItem.Remove(Item);
		ModOwner->StoredCellByItem.Remove(Item);
		ModOwner->PersistentCellByItem.Remove(Item);
		ModOwner->StoredRotByItem.Remove(Item);
		ModOwner->PersistentRotByItem.Remove(Item);
		ModOwner->RepPersistentStorageRows.RemoveAll([&](const FRepPersistentStorageRow& Row) { return Row.Item == Item; });
		return;
	}

	if (UEquippableItemData* EqOwner = Cast<UEquippableItemData>(OpenedOwner))
	{
		EqOwner->PersistentStorage.RemoveSingle(Item);
		EqOwner->StoredGridByItem.Remove(Item);
		EqOwner->PersistentGridByItem.Remove(Item);
		EqOwner->StoredCellByItem.Remove(Item);
		EqOwner->PersistentCellByItem.Remove(Item);
		EqOwner->StoredRotByItem.Remove(Item);
		EqOwner->PersistentRotByItem.Remove(Item);
		EqOwner->RepPersistentStorageRows.RemoveAll([&](const FRepPersistentStorageRow& Row) { return Row.Item == Item; });
		return;
	}
}

static bool OpenedExternalOwnerContainsItem(UInventoryItemData* Owner, UInventoryItemData* Item)
{
	if (!Owner || !Item) return false;
	if (const UEquipModBaseItemData* ModOwner = Cast<UEquipModBaseItemData>(Owner))
	{
		return ModOwner->PersistentStorage.Contains(Item) || ModOwner->StoredCellByItem.Contains(Item) || ModOwner->PersistentCellByItem.Contains(Item);
	}
	if (const UEquippableItemData* EqOwner = Cast<UEquippableItemData>(Owner))
	{
		return EqOwner->PersistentStorage.Contains(Item) || EqOwner->StoredCellByItem.Contains(Item) || EqOwner->PersistentCellByItem.Contains(Item);
	}
	return false;
}

static void RemoveItemFromAnyOpenedExternalOwner(UInventoryItemData* OpenedRoot, const TArray<TObjectPtr<UInventoryItemData>>& GridOwners, UInventoryItemData* Item)
{
	if (!Item) return;

	// Prefer actual owner that contains item (important for installed-mod storages shown in the same window).
	if (OpenedExternalOwnerContainsItem(OpenedRoot, Item))
	{
		RemoveItemFromOpenedEquipModClientData(OpenedRoot, Item);
		return;
	}
	for (UInventoryItemData* Owner : GridOwners)
	{
		if (!Owner || Owner == OpenedRoot) continue;
		if (OpenedExternalOwnerContainsItem(Owner, Item))
		{
			RemoveItemFromOpenedEquipModClientData(Owner, Item);
			return;
		}
	}
	// Fallback: remove from root anyway (better than leaving a visual duplicate).
	RemoveItemFromOpenedEquipModClientData(OpenedRoot, Item);
}

void UInventoryWidget::RefreshInventoryUI()
{
    // Полный рефреш пересобирает гриды/виджеты. Пока UMG ещё держит активный drag, это срывает drop (payload указывает на виджет, который исчезает).
    // Откладываем на следующий тик после завершения drag.
    const bool bIsDragCurrentlyActive = (UWidgetBlueprintLibrary::GetDragDroppingContent() != nullptr);
    bool bIsMouseButtonDown = false;
    if (FSlateApplication::IsInitialized())
    {
        const TSet<FKey>& Pressed = FSlateApplication::Get().GetPressedMouseButtons();
        bIsMouseButtonDown =
            Pressed.Contains(EKeys::LeftMouseButton) ||
            Pressed.Contains(EKeys::RightMouseButton);
    }

    if (bIsDragCurrentlyActive || bIsMouseButtonDown)
    {
        if (UWorld* W = GetWorld())
        {
            W->GetTimerManager().ClearTimer(DeferredRefreshWhileDragHandle);
            W->GetTimerManager().SetTimer(
                DeferredRefreshWhileDragHandle,
                FTimerDelegate::CreateWeakLambda(this, [this]()
                {
                    RefreshInventoryUI();
                }),
                0.016f,
                false);
        }
        return;
    }

    if (OpenedEquipMod)
    {
        UInventoryItemData* Data = OpenedEquipMod.Get();
        if (!IsValid(Data))
        {
            CloseEquipModStorage();
        }
        else
        {
            APickupBase* WorldPickup = nullptr;
            for (UObject* W = Data->GetOuter(); W; W = W->GetOuter())
            {
                if (APickupBase* P = Cast<APickupBase>(W))
                {
                    WorldPickup = P;
                    break;
                }
            }
            if (WorldPickup)
            {
                if (!IsValid(WorldPickup) || WorldPickup->IsPendingKillPending())
                {
                    CloseEquipModStorage();
                }
                else if (WorldPickup->ItemInstance && WorldPickup->ItemInstance != Data)
                {
                    CloseEquipModStorage();
                }
            }
        }
    }

    if (APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn()))
    {
        if (UInventoryComponent* InvComp = PlayerChar->InventoryComponent)
        {
            UpdateEquipmentSlots();
            // Обновляем грид жилета, если он экипирован
            UpdateVestGrid();
            UpdateBeltStorageGrid();
            // Обновляем карманы
            UpdatePocketsGrid();
            UpdateBackpackStorageGrid();
            SyncBackpack(InvComp->BackpackItems);

            if (CorpseLootTarget.IsValid())
            {
                UpdateCorpseLootUI();
            }

            // После OnRep RepEquipmentMirror stub-объекты пересоздаются; окно модификации может держать старый UObject*.
            if (OpenedArmorForMods)
            {
                if (UInventoryItemData* Remapped = ResolveCurrentOpenStorageItem(OpenedArmorForMods.Get(), PlayerChar))
                {
                    OpenedArmorForMods = Cast<UEquippableItemData>(Remapped);
                }
            }
            if (OpenedWeaponForMods)
            {
                if (UInventoryItemData* Remapped = ResolveCurrentOpenStorageItem(OpenedWeaponForMods.Get(), PlayerChar))
                {
                    OpenedWeaponForMods = Cast<UWeaponBaseItemData>(Remapped);
                }
            }
        }
    }

    // ВАЖНО: при DnD исходный виджет подсвечивается жёлтым (см. InventoryItemWidget::NativeOnDragDetected),
    // но при полном пересоздании UI/неуспешном drop эта подсветка может "залипнуть".
    // Нормализуем tint всех item-виджетов при каждом полноценном Refresh.
    for (auto& Pair : ItemToWidget)
    {
        if (UInventoryItemWidget* W = Pair.Value.Get())
        {
            W->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));
        }
    }
    if (HoverItem)
    {
        HoverItem->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));
    }

    // Не вызываем SetInstalledMods / SetInstalledWeaponMods на каждом Refresh: оба метода уничтожают и заново
    // создают дочерние меши — при частом Refresh (пока ЛКМ не зажата) это даёт «тряску» в SceneCapture.
    // Обновление превью — при открытии окна и после установки/снятия модов (см. Spawn/таймеры в TryInstall*).
}

void UInventoryWidget::ToggleItemDetailsWindow(UInventoryItemData* Item)
{
	if (!Item)
	{
		return;
	}
	APlayerController* PC = GetOwningPlayer();
	if (!PC)
	{
		PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	}
	if (!PC)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(92002, 3.0f, FColor::Red, TEXT("[Details] ToggleItemDetailsWindow: PC is null"));
		}
		return;
	}

	// Always render inside the inventory root canvas so it is guaranteed to be above inventory UI.
	UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr);
	if (!RootCanvas)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(92006, 3.0f, FColor::Red, TEXT("[Details] ToggleItemDetailsWindow: RootCanvas is null"));
		}
		return;
	}

	if (!ItemDetailsWindow)
	{
		ItemDetailsWindow = CreateWidget<UInventoryItemTooltipWidget>(PC, UInventoryItemTooltipWidget::StaticClass());
		if (ItemDetailsWindow)
		{
			ItemDetailsWindow->SetVisibility(ESlateVisibility::Collapsed);
			ItemDetailsWindow->SetRenderOpacity(1.f);
		}
	}
	if (!ItemDetailsWindow)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(92003, 3.0f, FColor::Red, TEXT("[Details] ToggleItemDetailsWindow: failed to create widget"));
		}
		return;
	}

	const bool bSameItem = (ItemDetailsWindowItem.IsValid() && ItemDetailsWindowItem.Get() == Item);
	const bool bOverlayVisible = (ItemDetailsOverlayBorder && ItemDetailsOverlayBorder->GetVisibility() != ESlateVisibility::Collapsed);
	if (bSameItem && bOverlayVisible)
	{
		// Close details overlay
		if (ItemDetailsOverlayBorder)
		{
			ItemDetailsOverlayBorder->SetVisibility(ESlateVisibility::Collapsed);
			ItemDetailsOverlayBorder->SetContent(nullptr);
		}
		ItemDetailsWindow->SetVisibility(ESlateVisibility::Collapsed);
		ItemDetailsWindowItem.Reset();
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(92004, 2.0f, FColor::Yellow, TEXT("[Details] Closed (same item)"));
		}
		return;
	}

	ItemDetailsWindowItem = Item;
	ItemDetailsWindow->SetItemData(Item);
	ItemDetailsWindow->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	// Ensure overlay border exists on inventory canvas.
	if (!ItemDetailsOverlayBorder)
	{
		ItemDetailsOverlayBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ItemDetailsOverlayBorder"));
		ItemDetailsOverlayBorder->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.f));
		ItemDetailsOverlayBorder->SetPadding(FMargin(0.f));
		ItemDetailsOverlayBorder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		if (UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(ItemDetailsOverlayBorder))
		{
			S->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
			S->SetAlignment(FVector2D(0.5f, 0.5f));
			S->SetPosition(FVector2D(0.f, 0.f));
			S->SetAutoSize(true);
			S->SetZOrder(999999);
		}
	}

	// Reparent details widget under overlay border.
	if (ItemDetailsWindow->GetParent())
	{
		ItemDetailsWindow->RemoveFromParent();
	}
	if (ItemDetailsOverlayBorder)
	{
		ItemDetailsOverlayBorder->SetContent(ItemDetailsWindow);
		ItemDetailsOverlayBorder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		ItemDetailsOverlayBorder->InvalidateLayoutAndVolatility();
	}

	ItemDetailsWindow->ForceLayoutPrepass();
	FVector2D D = ItemDetailsWindow->GetDesiredSize();
	D.X = FMath::Clamp(D.X, 220.f, 1600.f);
	D.Y = FMath::Clamp(D.Y, 80.f, 1000.f);
	// Keep widget from exploding layout; also lets AutoSize slot size correctly.
	ItemDetailsWindow->SetDesiredSizeInViewport(D);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(92005, 2.5f, FColor::Green,
			FString::Printf(TEXT("[Details] Shown: %s | size=%.0fx%.0f (centered)"),
				*Item->GetClass()->GetName(), D.X, D.Y));
	}
}

void UInventoryWidget::AddBackpackItemIcon(UInventoryItemData* ItemData)
{
    (void)ItemData;
}

void UInventoryWidget::RemoveItemWidget(UInventoryItemWidget* Widget)
{
    if (Widget && RightPanelRef)
    {
        RightPanelRef->RemoveChild(Widget);
    }
}

void UInventoryWidget::RemoveItemMapping(UInventoryItemData* ItemData)
{
    if (ItemData)
    {
        ItemToWidget.Remove(ItemData);
    }
}

void UInventoryWidget::ClearItemPosition(UInventoryItemData* ItemData)
{
    // Remove from Placed array by finding the widget that corresponds to this ItemData
    for (int32 i = Placed.Num() - 1; i >= 0; --i)
    {
        if (Placed[i].Widget && Placed[i].Widget->ItemData == ItemData)
        {
            Placed.RemoveAt(i);
            break;
        }
    }
}

FReply UInventoryWidget::HandleItemRotation(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    if (InKeyEvent.GetKey() == EKeys::R)
    {
        // 1) Если есть активный dnd — вращаем перетаскиваемый
        if (UDragDropOperation* Op = UWidgetBlueprintLibrary::GetDragDroppingContent())
        {
            if (UInventoryItemWidget* Dragged = Cast<UInventoryItemWidget>(Op->Payload))
            {
				if (!Dragged->ItemData || !Dragged->ItemData->bRotatable)
				{
					return FReply::Unhandled();
				}

				const FVector2D PrevSize = Dragged->ComputeDragVisualLocalSize();
                Dragged->bRotated = !Dragged->bRotated;
				const FVector2D DragLocalSize(PrevSize.Y, PrevSize.X);
				const int32 SX = FMath::Max(1, Dragged->bRotated ? Dragged->SizeY : Dragged->SizeX);
				const int32 SY = FMath::Max(1, Dragged->bRotated ? Dragged->SizeX : Dragged->SizeY);
				const FVector2D CellSize(
					FMath::Max(1.f, DragLocalSize.X / static_cast<float>(SX)),
					FMath::Max(1.f, DragLocalSize.Y / static_cast<float>(SY)));

                if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Dragged->Slot))
                {
                    CanvasSlot->SetSize(DragLocalSize);
                }
                if (UInventoryItemWidget* DragVisual = Cast<UInventoryItemWidget>(Op->DefaultDragVisual))
                {
                    DragVisual->bRotated = Dragged->bRotated;
                    DragVisual->UpdateVisualSize(CellSize);
					UInventoryItemWidget::SyncDragVisualLayout(DragVisual, DragLocalSize);
                }
                return FReply::Handled();
            }
        }
        // 2) Иначе, если есть наведённый предмет — вращаем его
        if (HoverItem && HoverItem->ItemData && HoverItem->ItemData->bRotatable)
        {
            HoverItem->bRotated = !HoverItem->bRotated;
            const int32 SX = HoverItem->bRotated ? HoverItem->SizeY : HoverItem->SizeX;
            const int32 SY = HoverItem->bRotated ? HoverItem->SizeX : HoverItem->SizeY;
            if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(HoverItem->Slot))
            {
                CanvasSlot->SetSize(FVector2D(ScaledGridCellPx * SX, ScaledGridCellPx * SY));
            }
            else
            {
                HoverItem->UpdateVisualSize(FVector2D(ScaledGridCellPx, ScaledGridCellPx));
            }
            return FReply::Handled();
        }
    }
    return FReply::Unhandled();
}

void UInventoryWidget::InitializeOccupiedCells()
{
    // Clear the occupied cells array since backpack grid is removed
    OccupiedCells.Empty();
}

bool UInventoryWidget::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
    if (!InOperation) return false;
    UInventoryItemWidget* DraggedWidget = Cast<UInventoryItemWidget>(InOperation->Payload);
    if (!DraggedWidget || !DraggedWidget->ItemData) return false;

    const FVector2D ScreenPos = InDragDropEvent.GetScreenSpacePosition();

    UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr);
    if (!RootCanvas) return false;

    // Дроп мода на превью брони в окне модификации
    UWidget* ArmorPreviewSurface = ArmorModViewport ? Cast<UWidget>(ArmorModViewport) : Cast<UWidget>(ArmorModImage);
    if (ArmorModWindowBorder && ArmorModWindowBorder->GetVisibility() == ESlateVisibility::Visible &&
        ArmorPreviewSurface && ArmorPreviewSurface->GetCachedGeometry().IsUnderLocation(ScreenPos) &&
        OpenedArmorForMods && ArmorModPreviewActor)
    {
        if (UEquipModBaseItemData* ModData = Cast<UEquipModBaseItemData>(DraggedWidget->ItemData))
        {
            const FGeometry& ImgGeo = ArmorPreviewSurface->GetCachedGeometry();
            FVector2D LocalPos = ImgGeo.AbsoluteToLocal(ScreenPos);
            FVector2D WidgetSize = ImgGeo.GetLocalSize();
            int32 Side = 0, CellX = 0, CellY = 0;
            if (ArmorModPreviewActor->HitTestGridFromWidgetPosition(LocalPos, WidgetSize, Side, CellX, CellY))
            {
                FIntPoint Foot = UEquippableItemData::GetModFootprint(ModData);
                if (OpenedArmorForMods->CanInstallModAt(Side, CellX, CellY, Foot))
                {
                    TryInstallModOnArmor(ModData, Side, CellX, CellY);
                    return true;
                }
            }
            ClearArmorModHighlight();
        }
    }

    // Дроп мода оружия на сокет в окне модификации оружия
    UWidget* WeaponPreviewDropSurface = WeaponModViewport ? Cast<UWidget>(WeaponModViewport) : Cast<UWidget>(WeaponModImage);
    if (WeaponModWindowBorder && WeaponModWindowBorder->GetVisibility() == ESlateVisibility::Visible &&
        WeaponPreviewDropSurface && WeaponPreviewDropSurface->GetCachedGeometry().IsUnderLocation(ScreenPos) &&
        OpenedWeaponForMods && WeaponModPreviewActor)
    {
        if (UWpnModBaseItemData* WpnMod = Cast<UWpnModBaseItemData>(DraggedWidget->ItemData))
        {
            const FGeometry& ImgGeoW = WeaponPreviewDropSurface->GetCachedGeometry();
            FVector2D LocalPosW = ImgGeoW.AbsoluteToLocal(ScreenPos);
            FVector2D WidgetSizeW = ImgGeoW.GetLocalSize();
            int32 SockIdx = INDEX_NONE;
            if (WeaponModPreviewActor->HitTestSocketFromWidgetPosition(LocalPosW, WidgetSizeW, SockIdx))
            {
                const FName SocketName = WeaponModPreviewActor->GetSocketNameByIndex(SockIdx);
                if (OpenedWeaponForMods->CanInstallWeaponMod(SocketName, WpnMod))
                {
                    TryInstallWeaponModOnWeapon(WpnMod, SocketName);
                    WeaponModPreviewActor->ClearWeaponSocketDragFeedback();
                    return true;
                }
            }
            WeaponModPreviewActor->ClearWeaponSocketDragFeedback();
        }
    }

    // Находим зарегистрированную область грида в корневых координатах (для размера/кол-ва ячеек)
    const FVector2D RootLocal = RootCanvas->GetCachedGeometry().AbsoluteToLocal(ScreenPos);
    SyncBackpackGridAreasFromWidgets();

	// Сначала обрабатываем карманы трупа по реальной геометрии виджетов. Это важнее GridAreas:
	// окно трупа можно двигать, а старые areas могут ещё не совпадать с фактической позицией.
	if (CorpseLootTarget.IsValid() && CorpseLootRightPanel)
	{
		ABTZBaseCharacter* Corpse = CorpseLootTarget.Get();
		UInventoryComponent* CorpseInv = GetCorpseLootInventory();
		ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer());
		if (Corpse && CorpseInv && PC)
		{
			for (UWidget* Child : CorpseLootRightPanel->GetAllChildren())
			{
				if (!Child || !Child->GetCachedGeometry().IsUnderLocation(ScreenPos))
				{
					continue;
				}
				const FString NmStr = Child->GetName();
				if (!NmStr.StartsWith(TEXT("corpse_карман")))
				{
					continue;
				}
				// Если дроп прямо на предмет-контейнер в кармане трупа, пусть ниже отработает ветка
				// "дроп на иконку хранилища", а не обычное перемещение по карману.
				bool bDropOnStorageItem = false;
				if (WidgetTree)
				{
					TArray<UWidget*> AllWidgets;
					WidgetTree->GetAllWidgets(AllWidgets);
					for (UWidget* W : AllWidgets)
					{
						UInventoryItemWidget* IW = Cast<UInventoryItemWidget>(W);
						if (!IW || IW == DraggedWidget || !IW->ItemData)
						{
							continue;
						}
						if (IW->GetCachedGeometry().IsUnderLocation(ScreenPos) && HasAdditionalStorage(IW->ItemData))
						{
							bDropOnStorageItem = true;
							break;
						}
					}
				}
				if (bDropOnStorageItem)
				{
					break;
				}
				static const FString CorpsePocketPref = TEXT("corpse_карман");
				const int32 PocketIndex = FCString::Atoi(*NmStr.Mid(CorpsePocketPref.Len()));
				if (PocketIndex < 1 || PocketIndex > 4)
				{
					return false;
				}
				const FGeometry ChildGeom = Child->GetCachedGeometry();
				const FVector2D TargetSize = ChildGeom.GetLocalSize();
				const float CellSizePx = 60.f;
				const FVector2D LocalInChild = ChildGeom.AbsoluteToLocal(ScreenPos);
				const int32 CellsX = FMath::Max(1, FMath::RoundToInt(TargetSize.X / CellSizePx));
				const int32 CellsY = FMath::Max(1, FMath::RoundToInt(TargetSize.Y / CellSizePx));
				const int32 LocalCellX = FMath::Clamp((int32)FMath::FloorToInt(LocalInChild.X / CellSizePx), 0, CellsX - 1);
				const int32 LocalCellY = FMath::Clamp((int32)FMath::FloorToInt(LocalInChild.Y / CellSizePx), 0, CellsY - 1);
				PC->Server_DndMovePocketAt(Corpse, PocketIndex, LocalCellX, LocalCellY, DraggedWidget->bRotated, DraggedWidget->ItemData);
				if (OpenedEquipMod)
				{
					RemoveItemFromAnyOpenedExternalOwner(OpenedEquipMod.Get(), EquipModGridOwners, DraggedWidget->ItemData);
					UpdateEquipModStorageGrid();
				}
				DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));
				UpdateCorpseLootUI();
				RefreshInventoryUI();
				return true;
			}
		}
	}

	// Ammo stacking: drop ammo stack onto another ammo stack of the same class.
	{
		UInventoryItemWidget* TargetItem = nullptr;
		if (HoverItem && HoverItem != DraggedWidget && HoverItem->GetCachedGeometry().IsUnderLocation(ScreenPos))
		{
			TargetItem = HoverItem;
		}
		if (!TargetItem)
		{
			for (const auto& Pair : ItemToWidget)
			{
				UInventoryItemWidget* W = Pair.Value.Get();
				if (!W || W == DraggedWidget) continue;
				if (W->GetCachedGeometry().IsUnderLocation(ScreenPos))
				{
					TargetItem = W;
					break;
				}
			}
		}
		// Fallback: some UI areas may not register into ItemToWidget (or may contain nested widgets).
		if (!TargetItem && WidgetTree)
		{
			TArray<UWidget*> All;
			WidgetTree->GetAllWidgets(All);
			for (UWidget* W : All)
			{
				UInventoryItemWidget* IW = Cast<UInventoryItemWidget>(W);
				if (!IW || IW == DraggedWidget) continue;
				if (IW->GetCachedGeometry().IsUnderLocation(ScreenPos))
				{
					TargetItem = IW;
					break;
				}
			}
		}
		if (TargetItem && TargetItem->ItemData)
		{
			UAmmoBaseItemData* SrcAmmo = Cast<UAmmoBaseItemData>(DraggedWidget->ItemData);
			UAmmoBaseItemData* DstAmmo = Cast<UAmmoBaseItemData>(TargetItem->ItemData);
			UWpnModMagBaseItemData* DstMag = Cast<UWpnModMagBaseItemData>(TargetItem->ItemData);

			// Magazine loading: drop ammo stack onto magazine.
			if (SrcAmmo && DstMag)
			{
				const bool bCaliberOk = (DstMag->Caliber != EFirearmCaliber::None) && (SrcAmmo->Caliber == DstMag->Caliber);
				const bool bHasRoom = (DstMag->AmmoCapacity > 0) && (DstMag->CurrentCapacity < DstMag->AmmoCapacity);
				if (bCaliberOk && bHasRoom)
				{
					if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
					{
						if (APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn()))
						{
							if (UInventoryComponent* InvComp = PlayerChar->InventoryComponent)
							{
								FInventoryNetDropLocation SrcLoc;
								const bool bHasSrcLoc = InvComp->TryBuildNetDropLocationFromItem(SrcAmmo, SrcLoc);
								if (!bHasSrcLoc) SrcLoc = FInventoryNetDropLocation();
								FInventoryNetDropLocation DstLoc;
								const bool bHasDstLoc = InvComp->TryBuildNetDropLocationFromItem(DstMag, DstLoc);
								if (!bHasDstLoc) DstLoc = FInventoryNetDropLocation();

								PC->Server_StartLoadMagazine(DstMag, DstLoc, SrcAmmo, SrcLoc);
								RefreshInventoryUI();
								RefreshOpenedEquipModStorage();
								return true;
							}
						}
					}
				}
				// Not valid caliber/room -> no-op.
			}

			// Firearm chamber loading: drop ammo stack onto firearm (ammo -> firearm only).
			if (SrcAmmo)
			{
				if (UFirearmBaseItemData* DstFirearm = Cast<UFirearmBaseItemData>(TargetItem->ItemData))
				{
					// IMPORTANT: Do not gate client-side by chamber/caliber checks.
					// Client may have stale stub data; server will validate everything.
					if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
					{
						if (APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn()))
						{
							if (UInventoryComponent* InvComp = PlayerChar->InventoryComponent)
							{
								FInventoryNetDropLocation SrcLoc;
								const bool bHasSrcLoc = InvComp->TryBuildNetDropLocationFromItem(SrcAmmo, SrcLoc);
								if (!bHasSrcLoc) SrcLoc = FInventoryNetDropLocation();
								FInventoryNetDropLocation DstLoc;
								const bool bHasDstLoc = InvComp->TryBuildNetDropLocationFromItem(DstFirearm, DstLoc);
								if (!bHasDstLoc) DstLoc = FInventoryNetDropLocation();

								UInventoryItemData* FirearmForRpc = DstFirearm;
								if (UEquippableItemData* EqStub = Cast<UEquippableItemData>(DstFirearm))
								{
									if (EqStub->bIsClientVisualStub && bHasDstLoc)
									{
										FirearmForRpc = nullptr;
									}
								}
								PC->Server_LoadAmmoIntoFirearmChambers(FirearmForRpc, DstLoc, SrcAmmo, SrcLoc);
								RefreshInventoryUI();
								RefreshOpenedEquipModStorage();
								return true;
							}
						}
					}
				}
			}

			// Weapon mod install (magazine -> firearm): drop magazine onto firearm icon.
			if (UWpnModMagBaseItemData* SrcMag = Cast<UWpnModMagBaseItemData>(DraggedWidget->ItemData))
			{
				if (UFirearmBaseItemData* DstFirearm = Cast<UFirearmBaseItemData>(TargetItem->ItemData))
				{
					if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
					{
						if (APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn()))
						{
							if (UInventoryComponent* InvComp = PlayerChar->InventoryComponent)
							{
								FInventoryNetDropLocation SrcLoc;
								const bool bHasSrcLoc = InvComp->TryBuildNetDropLocationFromItem(SrcMag, SrcLoc);
								if (!bHasSrcLoc) SrcLoc = FInventoryNetDropLocation();
								FInventoryNetDropLocation DstLoc;
								const bool bHasDstLoc = InvComp->TryBuildNetDropLocationFromItem(DstFirearm, DstLoc);
								if (!bHasDstLoc) DstLoc = FInventoryNetDropLocation();

								// Choose a socket name for magazine install.
								FName SocketName = NAME_None;
								auto TryPick = [&](FName N)
								{
									if (!SocketName.IsNone()) return;
									if (N.IsNone()) return;
									if (DstFirearm->CanInstallWeaponMod(N, SrcMag))
									{
										SocketName = N;
									}
								};
								for (const FName& N : SrcMag->AvailableSocketNames)
								{
									TryPick(N);
								}
								TryPick(FName(TEXT("mag")));
								TryPick(FName(TEXT("Mag")));
								TryPick(FName(TEXT("magazine")));
								TryPick(FName(TEXT("Magazine")));

								if (!SocketName.IsNone())
								{
									PC->Server_InstallWeaponMod(DstLoc, SrcLoc, SocketName);
									RefreshInventoryUI();
									RefreshOpenedEquipModStorage();
									return true;
								}
							}
						}
					}
				}
			}

			if (DraggedWidget->ItemData && TargetItem->ItemData
				&& BTZInventoryStackSplit::CanMergeStackItems(TargetItem->ItemData, DraggedWidget->ItemData))
			{
				if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
				{
					if (APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn()))
					{
						if (UInventoryComponent* InvComp = PlayerChar->InventoryComponent)
						{
							FInventoryNetDropLocation SrcLoc;
							const bool bHasSrcLoc = InvComp->TryBuildNetDropLocationFromItem(DraggedWidget->ItemData, SrcLoc);
							if (!bHasSrcLoc) SrcLoc = FInventoryNetDropLocation();
							FInventoryNetDropLocation DstLoc;
							const bool bHasDstLoc = InvComp->TryBuildNetDropLocationFromItem(TargetItem->ItemData, DstLoc);
							if (!bHasDstLoc) DstLoc = FInventoryNetDropLocation();

							PC->Server_DndMergeAmmoStacks(TargetItem->ItemData, DstLoc, DraggedWidget->ItemData, SrcLoc);
							RefreshInventoryUI();
							return true;
						}
					}
				}
			}
			else if (SrcAmmo && DstAmmo)
			{
				if (GEngine)
				{
					const FString SrcPick = SrcAmmo->AuthoritativePickupActorClass ? SrcAmmo->AuthoritativePickupActorClass->GetName() : TEXT("null");
					const FString DstPick = DstAmmo->AuthoritativePickupActorClass ? DstAmmo->AuthoritativePickupActorClass->GetName() : TEXT("null");
					GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Yellow,
						FString::Printf(TEXT("AMMO NO MERGE: srcPick=%s dstPick=%s srcData=%s dstData=%s"),
							*SrcPick, *DstPick,
							*SrcAmmo->GetClass()->GetName(), *DstAmmo->GetClass()->GetName()));
				}
			}
		}
		else
		{
			// Debug: show that we didn't find a target under cursor.
			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(-1, 1.5f, FColor::Red, TEXT("AMMO MERGE: no target item under cursor"));
			}
		}
	}

	if (TryDropOnPlayerPocketsByGeometry(DraggedWidget, InDragDropEvent, ScreenPos))
	{
		return true;
	}

    // Дроп на ИКОНКУ EquipModBase: перемещаем предмет во внутреннее хранилище модуля (если оно есть),
    // без наслоения виджетов и без необходимости открывать окно.
    {
        UInventoryItemWidget* TargetItem = nullptr;
        if (HoverItem && HoverItem != DraggedWidget && HoverItem->GetCachedGeometry().IsUnderLocation(ScreenPos))
        {
            TargetItem = HoverItem;
        }
        if (!TargetItem)
        {
            for (const auto& Pair : ItemToWidget)
            {
                UInventoryItemWidget* W = Pair.Value.Get();
                if (!W || W == DraggedWidget) continue;
                if (W->GetCachedGeometry().IsUnderLocation(ScreenPos))
                {
                    TargetItem = W;
                    break;
                }
            }
        }

        if (TargetItem)
        {
            UEquipModBaseItemData* TargetMod = Cast<UEquipModBaseItemData>(TargetItem->ItemData);
            if (TargetMod && TargetMod->bHasAdditionalStorage)
            {
                // Нельзя класть модуль в самого себя
                if (DraggedWidget->ItemData == TargetMod)
                {
                    return false;
                }

                auto FindPlacementInMod = [&](bool bRot, int32& OutGrid, int32& OutX, int32& OutY) -> bool
                {
                    const int32 SX = bRot ? DraggedWidget->SizeY : DraggedWidget->SizeX;
                    const int32 SY = bRot ? DraggedWidget->SizeX : DraggedWidget->SizeY;

                    const int32 MaxGrids = (TargetMod->AdditionalGrids.Num() > 0) ? TargetMod->AdditionalGrids.Num() : 1;
                    for (int32 GridIdx = 0; GridIdx < MaxGrids; ++GridIdx)
                    {
                        const FIntPoint GridSize = EquipModMiniGridSizeByIndex(TargetMod, GridIdx);
                        for (int32 Y = 0; Y <= GridSize.Y - SY; ++Y)
                        {
                            for (int32 X = 0; X <= GridSize.X - SX; ++X)
                            {
                                if (IsAreaFreeInEquipModMiniGrid(TargetMod, GridIdx, X, Y, SX, SY, DraggedWidget->ItemData))
                                {
                                    OutGrid = GridIdx;
                                    OutX = X;
                                    OutY = Y;
                                    return true;
                                }
                            }
                        }
                    }
                    return false;
                };

                int32 PlaceGrid = 0;
                int32 PlaceX = 0;
                int32 PlaceY = 0;
                bool bPlaceRot = DraggedWidget->bRotated;

                if (!FindPlacementInMod(bPlaceRot, PlaceGrid, PlaceX, PlaceY))
                {
                    bPlaceRot = !bPlaceRot;
                    if (!FindPlacementInMod(bPlaceRot, PlaceGrid, PlaceX, PlaceY))
                    {
                        return false;
                    }
                }

                // Логика хранения — сервер
                APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
                if (!PlayerChar || !PlayerChar->InventoryComponent)
                {
                    return false;
                }
                UInventoryComponent* InvComp = PlayerChar->InventoryComponent;
				UInventoryComponent* StorageInvForLoc = InvComp;
				if (OpenedEquipModContextActor)
				{
					if (ABTZBaseCharacter* CorpseCtx = Cast<ABTZBaseCharacter>(OpenedEquipModContextActor))
					{
						if (CorpseCtx->IsDead())
						{
							if (UInventoryComponent* CInv = CorpseCtx->FindComponentByClass<UInventoryComponent>())
							{
								StorageInvForLoc = CInv;
							}
						}
					}
				}
				else if (ABTZBaseCharacter* LootCorpse = CorpseLootTarget.Get())
				{
					if (UInventoryComponent* CInv = LootCorpse->FindComponentByClass<UInventoryComponent>())
					{
						if (CInv->ContainsItem(TargetMod))
						{
							StorageInvForLoc = CInv;
						}
					}
				}
                FInventoryNetDropLocation StorageFallback;
                bool bHasStorageLoc = StorageInvForLoc->TryBuildNetDropLocationFromItem(TargetMod, StorageFallback);
				// Corpse loot: for stub objects (not owned), fallback to "equipped slot" so the server resolves the real item.
				// NOTE: TargetMod is UEquipModBaseItemData (not equippable), so no equipped-slot fallback here.
                FInventoryNetDropLocation ItemLoc;
                // В world pickup'ах (выброшенная экипировка) клиент часто не может построить ItemLoc через
                // локальные массивы инвентаря (BackpackItems/EquipmentStorage и т.п.), т.к. родитель хранится не в InvComp.
                // Но серверу уже передаётся сам ItemMaybeNull (DraggedWidget->ItemData), поэтому можно продолжать
                // и передавать пустой fallback.
				UInventoryComponent* ItemInvForLoc = InvComp;
				if (OpenedEquipModContextActor)
				{
					if (ABTZBaseCharacter* CorpseCtx = Cast<ABTZBaseCharacter>(OpenedEquipModContextActor))
					{
						if (CorpseCtx->IsDead())
						{
							if (UInventoryComponent* CInv = CorpseCtx->FindComponentByClass<UInventoryComponent>())
							{
								if (CInv->ContainsItem(DraggedWidget->ItemData))
								{
									ItemInvForLoc = CInv;
								}
							}
						}
					}
				}
				else if (ABTZBaseCharacter* LootCorpse = CorpseLootTarget.Get())
				{
					if (UInventoryComponent* CInv = LootCorpse->FindComponentByClass<UInventoryComponent>())
					{
						if (CInv->ContainsItem(DraggedWidget->ItemData))
						{
							ItemInvForLoc = CInv;
						}
					}
				}
                bool bHasItemLoc = ItemInvForLoc->TryBuildNetDropLocationFromItem(DraggedWidget->ItemData, ItemLoc);
                if (!bHasItemLoc)
                {
					// Corpse loot: equipped stub dragged from corpse slot -> send equipped-slot loc.
					if (ABTZBaseCharacter* CorpseCtx = Cast<ABTZBaseCharacter>(OpenedEquipModContextActor))
					{
						if (CorpseCtx->IsDead())
						{
							if (UEquippableItemData* Eq = Cast<UEquippableItemData>(DraggedWidget->ItemData))
							{
								if (Eq->bIsEquipped && Eq->EquipmentSlot != EEquipmentSlotType::None)
								{
									ItemLoc = FInventoryNetDropLocation();
									ItemLoc.Source = EInventoryNetDropSource::EquippedSlot;
									ItemLoc.EquippedSlot = Eq->EquipmentSlot;
									bHasItemLoc = true;
								}
							}
						}
					}
					if (!bHasItemLoc)
					{
						ItemLoc = FInventoryNetDropLocation();
					}
                }
                // Контекст-актор хранилища нужен серверу, чтобы корректно зарегистрировать сабобъекты на акторе world pickup.
                // Раньше тут принимались только APickupBase/AContainerBase, из-за чего dropped equipment (AEquipmentBase)
                // не работал: drag стартует, но drop сразу возвращает false и RPC не вызывается.
                AActor* Ctx = nullptr;
                if (OpenedEquipModContextActor)
                {
                    Ctx = OpenedEquipModContextActor;
                }
                if (!Ctx)
                {
					if (ABTZBaseCharacter* LootCorpse = CorpseLootTarget.Get())
					{
						if (UInventoryComponent* CInv = LootCorpse->FindComponentByClass<UInventoryComponent>())
						{
							if (CInv->ContainsItem(TargetMod))
							{
								Ctx = LootCorpse;
							}
						}
					}
					if (!Ctx)
					{
						Ctx = Cast<AActor>(TargetMod->GetOuter());
					}
                }
                if (Ctx && !Cast<AContainerBase>(Ctx) && !Cast<APickupBase>(Ctx) && !Cast<AEquipmentBase>(Ctx) && !Cast<AEquipModBase>(Ctx)
                    && !(Cast<ABTZBaseCharacter>(Ctx) && Cast<ABTZBaseCharacter>(Ctx)->IsDead()))
                {
                    Ctx = nullptr;
                }
                if (!Ctx && !bHasStorageLoc)
                {
                    return false;
                }
                ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer());
                if (!PC)
                {
                    return false;
                }
                PC->Server_DndApplyEquipModStoragePlacement(
                    Ctx,
                    bHasStorageLoc ? StorageFallback : FInventoryNetDropLocation(),
                    PlaceGrid,
                    PlaceX,
                    PlaceY,
                    bPlaceRot,
                    DraggedWidget->ItemData,
                    ItemLoc);

				if (TArray<TObjectPtr<UInventoryItemData>>* Items = GetPersistentStorageMutable(TargetMod))
				{
					Items->AddUnique(DraggedWidget->ItemData);
					SetStoragePlacement(TargetMod, DraggedWidget->ItemData, PlaceGrid, FIntPoint(PlaceX, PlaceY), bPlaceRot);
				}

                DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));

                if (OpenedEquipMod == TargetMod)
                {
                    UpdateEquipModStorageGrid();
                }
                UpdateArmorModGrids();
                RefreshInventoryUI();
                return true;
            }
        }
    }
    
    // Проверяем, не перетаскиваем ли экипированный предмет из слота экипировки
    bool bIsEquippedItemDragged = false;
    if (UEquippableItemData* EquippedItem = Cast<UEquippableItemData>(DraggedWidget->ItemData))
    {
        if (EquippedItem->bIsEquipped)
        {
            bIsEquippedItemDragged = true;
        }
    }

	// Если курсор сейчас над любым зарегистрированным гридом (включая внешние хранилища/EquipModStorage),
	// не перехватываем drop автоснятием — нужно дать отработать размещению в гриде.
	const int32 GridIdxUnderCursor = FindGridAtPoint(RootLocal);
	const bool bOverAnyGridArea = (GridIdxUnderCursor != INDEX_NONE);

	// Если точка дропа относится к окну трупа (corpse_* области), не даём логике игрока (слоты/карманы) перехватить дроп.
	const bool bCorpseDropArea = (GridIdxUnderCursor != INDEX_NONE && GridAreas.IsValidIndex(GridIdxUnderCursor) &&
		GridAreas[GridIdxUnderCursor].Name.StartsWith(TEXT("corpse_")));
    
    // Сначала проверяем, не дропаем ли на слоты экипировки (левая панель).
    // ВАЖНО: НЕ завязываемся на EquipmentPanelRef.IsUnderLocation(), т.к. после верстки слот может визуально находиться
    // вне геометрии панели и тогда экипировка никогда не сработает.
    if (!bCorpseDropArea && VestSlotRef && VestSlotRef->GetCachedGeometry().IsUnderLocation(ScreenPos))
    {
        // Дроп на слот жилета
        if (UEquippableItemData* VestItem = Cast<UEquippableItemData>(DraggedWidget->ItemData))
        {
            if (VestItem->EquipmentSlot == Vest)
            {
                if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
                {
                    PC->Server_DndEquipToSlot(VestItem);
                    DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));
                    return true;
                }
            }
        }
        return false;
    }

    if (!bCorpseDropArea && HelmetSlotRef && HelmetSlotRef->GetCachedGeometry().IsUnderLocation(ScreenPos))
    {
        if (UEquippableItemData* HelmetItem = Cast<UEquippableItemData>(DraggedWidget->ItemData))
        {
            if (HelmetItem->EquipmentSlot == Helmet)
            {
                if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
                {
                    PC->Server_DndEquipToSlot(HelmetItem);
                    DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));
                    return true;
                }
            }
        }
        return false;
    }

    if (!bCorpseDropArea && ArmorSlotRef && ArmorSlotRef->GetCachedGeometry().IsUnderLocation(ScreenPos))
    {
        if (UEquippableItemData* ArmorItem = Cast<UEquippableItemData>(DraggedWidget->ItemData))
        {
            if (ArmorItem->EquipmentSlot == Armor)
            {
                if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
                {
                    PC->Server_DndEquipToSlot(ArmorItem);
                    DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));
                    return true;
                }
            }
        }
        return false;
    }

    if (!bCorpseDropArea && BackpackSlotRef && BackpackSlotRef->GetCachedGeometry().IsUnderLocation(ScreenPos))
    {
        // Дроп на слот рюкзака
        if (UEquippableItemData* BackpackItem = Cast<UEquippableItemData>(DraggedWidget->ItemData))
        {
            if (BackpackItem->EquipmentSlot == Backpack)
            {
                if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
                {
                    PC->Server_DndEquipToSlot(BackpackItem);
                    DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));
                    return true;
                }
            }
        }
        return false;
    }

    if (!bCorpseDropArea && BeltSlotRef && BeltSlotRef->GetCachedGeometry().IsUnderLocation(ScreenPos))
    {
        if (UEquippableItemData* BeltItem = Cast<UEquippableItemData>(DraggedWidget->ItemData))
        {
            if (BeltItem->EquipmentSlot == Belt)
            {
                if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
                {
                    PC->Server_DndEquipToSlot(BeltItem);
                    DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));
                    return true;
                }
            }
        }
        return false;
    }

	// Dragging an equipped item off a slot into inventory area:
	// do not try to locally place it (causes duplicates). Ask server to unequip using standard priority logic,
	// and locally hide it from the slot until replication arrives.
	if (bIsEquippedItemDragged && !bOverAnyGridArea)
	{
		if (UEquippableItemData* EquippedItem = Cast<UEquippableItemData>(DraggedWidget->ItemData))
		{
			bool bEquippedOnOpenCorpse = false;
			if (ABTZBaseCharacter* LootCorpse = CorpseLootTarget.Get())
			{
				if (UInventoryComponent* CInv = LootCorpse->FindComponentByClass<UInventoryComponent>())
				{
					bEquippedOnOpenCorpse = CInv->ContainsItem(EquippedItem);
				}
			}
			if (!bEquippedOnOpenCorpse)
			{
				if (APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn()))
				{
					if (UInventoryComponent* InvComp = PlayerChar->InventoryComponent)
					{
						InvComp->UnequipItemToInventory(EquippedItem->EquipmentSlot, false);
						if (!PlayerChar->HasAuthority())
						{
							InvComp->EquipmentSlots.Remove(EquippedItem->EquipmentSlot);
							EquippedItem->bIsEquipped = false;
						}
						UpdateEquipmentSlots();
						RefreshInventoryUI();
						return true;
					}
				}
			}
		}
	}

	// Слоты экипировки трупа (окно лута) — проверяем до слотов игрока, т.к. окно может перекрывать левую панель.
	if (ABTZBaseCharacter* LootCorpse = CorpseLootTarget.Get())
	{
		if (UInventoryComponent* CInv = LootCorpse->FindComponentByClass<UInventoryComponent>())
		{
			if (ABTZPlayerController* CorpsePC = Cast<ABTZPlayerController>(GetOwningPlayer()))
			{
				if (TryDropWeaponOnCorpseSlot(this, CorpsePrimaryWeaponSlotRef, ScreenPos, DraggedWidget, CorpsePC, PrimaryWeapon))
				{
					return true;
				}
				if (TryDropWeaponOnCorpseSlot(this, CorpseWeaponBackSlotRef, ScreenPos, DraggedWidget, CorpsePC, WeaponBack))
				{
					return true;
				}
				if (TryDropWeaponOnCorpseSlot(this, CorpseHolsterSlotRef, ScreenPos, DraggedWidget, CorpsePC, Holster))
				{
					return true;
				}
				auto TryCorpseEquipBorder = [&](UBorder* SlotBr, EEquipmentSlotType SlotType) -> bool
				{
					if (!SlotBr || !SlotBr->GetCachedGeometry().IsUnderLocation(ScreenPos))
					{
						return false;
					}
					if (UEquippableItemData* EqItem = Cast<UEquippableItemData>(DraggedWidget->ItemData))
					{
						if (EqItem->EquipmentSlot == SlotType)
						{
							CorpsePC->Server_DndCorpseEquipToSlot(LootCorpse, EqItem);
							DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));
							return true;
						}
					}
					return false;
				};
				if (TryCorpseEquipBorder(CorpseVestSlotRef, Vest)) return true;
				if (TryCorpseEquipBorder(CorpseHelmetSlotRef, Helmet)) return true;
				if (TryCorpseEquipBorder(CorpseArmorSlotRef, Armor)) return true;
				if (TryCorpseEquipBorder(CorpseBackpackSlotRef, Backpack)) return true;
				if (TryCorpseEquipBorder(CorpseBeltSlotRef, Belt)) return true;
			}
		}
	}

    if (ABTZPlayerController* WeaponPC = Cast<ABTZPlayerController>(GetOwningPlayer()))
    {
        if (TryDropWeaponOnSlot(this, PrimaryWeaponSlotRef, ScreenPos, DraggedWidget, WeaponPC, PrimaryWeapon))
        {
            return true;
        }
        if (TryDropWeaponOnSlot(this, WeaponBackSlotRef, ScreenPos, DraggedWidget, WeaponPC, WeaponBack))
        {
            return true;
        }
        if (TryDropWeaponOnSlot(this, HolsterSlotRef, ScreenPos, DraggedWidget, WeaponPC, Holster))
        {
            return true;
        }
        if (TryDropWeaponOnSlot(this, MeleeWeaponSlotRef, ScreenPos, DraggedWidget, WeaponPC, Melee))
        {
            return true;
        }
    }
    
    int32 GridIdx = GridIdxUnderCursor;
    if (GridIdx == INDEX_NONE)
    {
        RecomputeUiScale();
        // Fallback: allow dropping on pockets (left) / vest (right) by geometry even if not registered
        auto ProcessGeometryDropChild = [&](UWidget* Child, bool bAllowPocket) -> bool
        {
            if (!Child) return false;
            const FName Nm = Child->GetFName();
            const bool bIsPocket = bAllowPocket && (Nm == TEXT("карман1") || Nm == TEXT("карман2") || Nm == TEXT("карман3") || Nm == TEXT("карман4"));
            const bool bIsVestGrid = Nm.ToString().StartsWith(TEXT("VestGrid_"));
            const bool bIsArmorModGrid = Nm.ToString().StartsWith(TEXT("ArmorModGrid_"));
            const bool bIsBeltModGrid = Nm.ToString().StartsWith(TEXT("BeltModGrid_"));
            const bool bIsBeltGrid = Nm.ToString().StartsWith(TEXT("BeltGrid_"));
            if (!(bIsPocket || bIsVestGrid || bIsArmorModGrid || bIsBeltModGrid || bIsBeltGrid) ||
                !Child->GetCachedGeometry().IsUnderLocation(ScreenPos))
            {
                return false;
            }
                        // Проверка по реальному размеру виджета-ячейки (геометрия)
                        const FGeometry ChildGeom = Child->GetCachedGeometry();
                        const FVector2D TargetSize = ChildGeom.GetLocalSize();
                        auto CanFitWithRotate = [&](bool& bOutRotate) -> bool
                        {
                            // Сначала проверяем текущую ориентацию
                            const int32 CurX = DraggedWidget->bRotated ? DraggedWidget->SizeY : DraggedWidget->SizeX;
                            const int32 CurY = DraggedWidget->bRotated ? DraggedWidget->SizeX : DraggedWidget->SizeY;
                            const FVector2D PixCur(ScaledGridCellPx * CurX, ScaledGridCellPx * CurY);
                            if (PixCur.X <= TargetSize.X && PixCur.Y <= TargetSize.Y)
                            { bOutRotate = false; return true; }
                            // Затем пробуем повернуть
                            const int32 RotX = DraggedWidget->bRotated ? DraggedWidget->SizeX : DraggedWidget->SizeY;
                            const int32 RotY = DraggedWidget->bRotated ? DraggedWidget->SizeY : DraggedWidget->SizeX;
                            const FVector2D PixRot(ScaledGridCellPx * RotX, ScaledGridCellPx * RotY);
                            if (PixRot.X <= TargetSize.X && PixRot.Y <= TargetSize.Y)
                            { bOutRotate = true; return true; }
                            return false;
                        };

                        bool bRotate = false;
                        if (!CanFitWithRotate(bRotate))
                        {
                            return false; // физически больше слота — отклоняем
                        }

                        if (APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn()))
                        {
                            if (UInventoryComponent* InvComp = PlayerChar->InventoryComponent)
                            {
                                if (bIsPocket)
                                {
                                    int32 PocketIndex = 1;
                                    if (Nm == TEXT("карман1")) PocketIndex = 1;
                                    else if (Nm == TEXT("карман2")) PocketIndex = 2;
                                    else if (Nm == TEXT("карман3")) PocketIndex = 3;
                                    else if (Nm == TEXT("карман4")) PocketIndex = 4;

                                    // Определяем локальную ячейку внутри мини‑грида кармана
                                    const float CellSizePx = ScaledGridCellPx;
                                    const FVector2D LocalInChild = ChildGeom.AbsoluteToLocal(ScreenPos);
                                    FIntPoint PocketCells(1, 1);
                                    if (PlayerChar->PocketMiniGridSizes.IsValidIndex(PocketIndex - 1))
                                    {
                                        const FIntPoint C = PlayerChar->PocketMiniGridSizes[PocketIndex - 1];
                                        PocketCells = FIntPoint(FMath::Max(1, C.X), FMath::Max(1, C.Y));
                                    }
                                    const int32 CellsX = PocketCells.X;
                                    const int32 CellsY = PocketCells.Y;
                                    const int32 LocalCellX = FMath::Clamp((int32)FMath::FloorToInt(LocalInChild.X / CellSizePx), 0, CellsX - 1);
                                    const int32 LocalCellY = FMath::Clamp((int32)FMath::FloorToInt(LocalInChild.Y / CellSizePx), 0, CellsY - 1);

                                    const int32 FitX = bRotate ? DraggedWidget->SizeY : DraggedWidget->SizeX;
                                    const int32 FitY = bRotate ? DraggedWidget->SizeX : DraggedWidget->SizeY;
                                    if (LocalCellX + FitX > CellsX || LocalCellY + FitY > CellsY)
                                    {
                                        return false;
                                    }
                                    if (!InvComp->IsRectFreeInPocket(PocketIndex, LocalCellX, LocalCellY, FitX, FitY, DraggedWidget->ItemData))
                                    {
                                        return false;
                                    }

                                    // Применяем автоповорот, если нужно (для карманов сейчас только 1x1, но логика единообразная)
                                    if (bRotate)
                                    {
                                        DraggedWidget->bRotated = !DraggedWidget->bRotated;
                                        DraggedWidget->UpdateVisualSize(FVector2D(CellSizePx, CellSizePx));
                                    }

                                    if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
                                    {
                                        // Ctrl+drop split for pockets
                                        if (InDragDropEvent.IsControlDown())
                                        {
                                            if (DraggedWidget->ItemData && BTZInventoryStackSplit::CanSplitStackItem(DraggedWidget->ItemData))
                                            {
                                                FPendingAmmoSplit Req;
                                                Req.SourceItem = DraggedWidget->ItemData;
                                                Req.Dest = FPendingAmmoSplit::EDest::Pocket;
                                                Req.PocketIndex = PocketIndex;
                                                Req.CellX = LocalCellX;
                                                Req.CellY = LocalCellY;
                                                Req.bRotated = DraggedWidget->bRotated;
                                                ShowAmmoSplitPopup(Req);
                                                return true;
                                            }
                                        }
                                        PC->Server_DndMovePocketAt(nullptr, PocketIndex, LocalCellX, LocalCellY, DraggedWidget->bRotated, DraggedWidget->ItemData);
                                    }
									// If an external storage window is open, remove the item from its client-side view to avoid visual duplicates.
									if (OpenedEquipMod)
									{
										RemoveItemFromAnyOpenedExternalOwner(OpenedEquipMod.Get(), EquipModGridOwners, DraggedWidget->ItemData);
										UpdateEquipModStorageGrid();
									}
                                    return true;
                                }
                                else if (bIsVestGrid)
                                {
                                    // Аналогичная логика дропа в жилет, как в основной ветке DropArea.Name.StartsWith("жилет"):
                                    // кладём предмет именно в ячейку под курсором или отменяем дроп.
                                    if (UEquippableItemData* EquippedVest = InvComp->GetEquippedItem(Vest))
                                    {
                                        // Определяем индекс мини‑грида жилета максимально надёжно:
                                        // 1) по реальному указателю в массиве VestGrids
                                        // 2) фолбэк: по имени "VestGrid_жилетN"
                                        int32 VestLocalIdx = INDEX_NONE;
                                        if (UCanvasPanel* AsCanvas = Cast<UCanvasPanel>(Child))
                                        {
                                            VestLocalIdx = VestGrids.Find(AsCanvas);
                                        }
                                        if (VestLocalIdx == INDEX_NONE)
                                        {
                                            VestLocalIdx = VestGridIndexFromVestGridWidgetName(Child->GetName());
                                        }
                                        if (VestLocalIdx == INDEX_NONE) VestLocalIdx = 0;

                                        // Локальная ячейка внутри мини‑грида (динамический размер)
                                        const FIntPoint MiniGridSize = VestMiniGridSizeByIndex(EquippedVest, VestLocalIdx);
                                        const int32 CellsX = FMath::Max(1, MiniGridSize.X);
                                        const int32 CellsY = FMath::Max(1, MiniGridSize.Y);
                                        const FVector2D CellSz(TargetSize.X / CellsX, TargetSize.Y / CellsY);
                                        const FVector2D LocalInChild = ChildGeom.AbsoluteToLocal(ScreenPos);
                                        const int32 LocalCellX = FMath::Clamp((int32)FMath::FloorToInt(LocalInChild.X / CellSz.X), 0, CellsX - 1);
                                        const int32 LocalCellY = FMath::Clamp((int32)FMath::FloorToInt(LocalInChild.Y / CellSz.Y), 0, CellsY - 1);

                                        // Применяем автоповорот для данных (если UI сказал, что нужно повернуть)
                                        if (bRotate)
                                        {
                                            DraggedWidget->bRotated = !DraggedWidget->bRotated;
                                            DraggedWidget->UpdateVisualSize(FVector2D(60.f, 60.f));
                                        }

                                        const FIntPoint GridSize = MiniGridSize;
                                        const int32 SizeX = DraggedWidget->bRotated ? DraggedWidget->SizeY : DraggedWidget->SizeX;
                                        const int32 SizeY = DraggedWidget->bRotated ? DraggedWidget->SizeX : DraggedWidget->SizeY;

                                        // Проверка границ для предмета внутри конкретного мини‑грида
                                        const int32 MaxGrids = (EquippedVest->AdditionalGrids.Num() > 0) ? EquippedVest->AdditionalGrids.Num() : 6;
                                        if (VestLocalIdx < 0 || VestLocalIdx >= MaxGrids) return false;
                                        if (LocalCellX + SizeX > GridSize.X || LocalCellY + SizeY > GridSize.Y)
                                        {
                                            return false;
                                        }

                                        if (!IsAreaFreeInVestMiniGrid(EquippedVest, VestLocalIdx, LocalCellX, LocalCellY, SizeX, SizeY, DraggedWidget->ItemData))
                                        {
                                            return false;
                                        }

                                        // Если область занята — отменяем дроп
                                        if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
                                        {
                                            // Ctrl+drop split for vest grids
                                            if (InDragDropEvent.IsControlDown())
                                            {
                                                if (DraggedWidget->ItemData && BTZInventoryStackSplit::CanSplitStackItem(DraggedWidget->ItemData))
                                                {
                                                    FPendingAmmoSplit Req;
                                                    Req.SourceItem = DraggedWidget->ItemData;
                                                    Req.Dest = FPendingAmmoSplit::EDest::Vest;
                                                    Req.VestLocalIdx = VestLocalIdx;
                                                    Req.CellX = LocalCellX;
                                                    Req.CellY = LocalCellY;
                                                    Req.bRotated = DraggedWidget->bRotated;
                                                    ShowAmmoSplitPopup(Req);
                                                    return true;
                                                }
                                            }
                                            PC->Server_DndApplyVestGridPlacement(nullptr, VestLocalIdx, LocalCellX, LocalCellY, DraggedWidget->bRotated, DraggedWidget->ItemData);
                                            if (GEngine)
                                            {
                                                GEngine->AddOnScreenDebugMessage(-1, 1.5f, FColor::Green,
                                                    TEXT("DnD: VestGrid RPC called (storage)"));
                                            }
                                        }
										// If an external storage window is open, remove the item from its client-side view to avoid visual duplicates.
										if (OpenedEquipMod)
										{
											RemoveItemFromAnyOpenedExternalOwner(OpenedEquipMod.Get(), EquipModGridOwners, DraggedWidget->ItemData);
											UpdateEquipModStorageGrid();
										}
                                        DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));
                                        return true;
                                    }
                                    return false;
                                }
                                else if (bIsArmorModGrid)
                                {
                                    // Дроп в конкретный мини‑грид хранилища мода брони
                                    int32 ModGridIdx = ArmorModGrids.Find(Cast<UCanvasPanel>(Child));
                                    if (!ArmorModGrids.IsValidIndex(ModGridIdx) ||
                                        !ArmorModGridModData.IsValidIndex(ModGridIdx) ||
                                        !ArmorModGridMiniIndices.IsValidIndex(ModGridIdx))
                                    {
                                        return false;
                                    }

                                    UEquipModBaseItemData* ModData = ArmorModGridModData[ModGridIdx];
                                    const int32 MiniIndex = ArmorModGridMiniIndices[ModGridIdx];
                                    if (!ModData || !ModData->bHasAdditionalStorage)
                                    {
                                        return false;
                                    }

                                    const FIntPoint GridSize = EquipModMiniGridSizeByIndex(ModData, MiniIndex);
                                    const int32 CellsX = FMath::Max(1, GridSize.X);
                                    const int32 CellsY = FMath::Max(1, GridSize.Y);
                                    const FVector2D CellSz(TargetSize.X / CellsX, TargetSize.Y / CellsY);
                                    const FVector2D LocalInChild = ChildGeom.AbsoluteToLocal(ScreenPos);
                                    const int32 LocalCellX = FMath::Clamp((int32)FMath::FloorToInt(LocalInChild.X / CellSz.X), 0, CellsX - 1);
                                    const int32 LocalCellY = FMath::Clamp((int32)FMath::FloorToInt(LocalInChild.Y / CellSz.Y), 0, CellsY - 1);

                                    if (bRotate)
                                    {
                                        DraggedWidget->bRotated = !DraggedWidget->bRotated;
                                        DraggedWidget->UpdateVisualSize(FVector2D(60.f, 60.f));
                                    }

                                    const int32 SizeX = DraggedWidget->bRotated ? DraggedWidget->SizeY : DraggedWidget->SizeX;
                                    const int32 SizeY = DraggedWidget->bRotated ? DraggedWidget->SizeX : DraggedWidget->SizeY;
                                    if (LocalCellX + SizeX > GridSize.X || LocalCellY + SizeY > GridSize.Y)
                                    {
                                        return false;
                                    }

                                    if (!IsAreaFreeInEquipModMiniGrid(ModData, MiniIndex, LocalCellX, LocalCellY, SizeX, SizeY, DraggedWidget->ItemData))
                                    {
                                        return false;
                                    }

                                    FInventoryNetDropLocation StorageFallback;
                                    const bool bHasStorageLoc = InvComp->TryBuildNetDropLocationFromItem(ModData, StorageFallback);
                                    FInventoryNetDropLocation ItemLoc;
                                    const bool bHasItemLoc = InvComp->TryBuildNetDropLocationFromItem(DraggedWidget->ItemData, ItemLoc);
                                    if (!bHasItemLoc)
                                    {
                                        ItemLoc = FInventoryNetDropLocation();
                                    }
                                    AActor* Ctx = Cast<AActor>(ModData->GetOuter());
                                    if (Ctx && !Cast<AContainerBase>(Ctx) && !Cast<APickupBase>(Ctx) && !Cast<AEquipmentBase>(Ctx) && !Cast<AEquipModBase>(Ctx)
                                        && !(Cast<ABTZBaseCharacter>(Ctx) && Cast<ABTZBaseCharacter>(Ctx)->IsDead()))
                                    {
                                        Ctx = nullptr;
                                    }
                                    if (!Ctx && !bHasStorageLoc)
                                    {
                                        return false;
                                    }
                                    ABTZPlayerController* ArmorModPC = Cast<ABTZPlayerController>(GetOwningPlayer());
                                    if (!ArmorModPC)
                                    {
                                        return false;
                                    }
                                    // Ctrl+drop split for armor mod storage grids / installed mod grids
                                    if (InDragDropEvent.IsControlDown())
                                    {
                                        if (DraggedWidget->ItemData && BTZInventoryStackSplit::CanSplitStackItem(DraggedWidget->ItemData))
                                        {
                                            FPendingAmmoSplit Req;
                                            Req.SourceItem = DraggedWidget->ItemData;
                                            Req.Dest = FPendingAmmoSplit::EDest::EquipModStorage;
                                            Req.StorageContextActor = Ctx;
                                            Req.StorageOwnerFallbackLoc = bHasStorageLoc ? StorageFallback : FInventoryNetDropLocation();
                                            Req.StorageMiniGridIdx = MiniIndex;
                                            Req.CellX = LocalCellX;
                                            Req.CellY = LocalCellY;
                                            Req.bRotated = DraggedWidget->bRotated;
                                            ShowAmmoSplitPopup(Req);
                                            return true;
                                        }
                                    }
                                    ArmorModPC->Server_DndApplyEquipModStoragePlacement(
                                        Ctx,
                                        bHasStorageLoc ? StorageFallback : FInventoryNetDropLocation(),
                                        MiniIndex,
                                        LocalCellX,
                                        LocalCellY,
                                        DraggedWidget->bRotated,
                                        DraggedWidget->ItemData,
                                        ItemLoc);

                                    DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));

                                    RefreshInventoryUI();
                                    UpdateArmorModGrids();
                                    return true;
                                }
                                else if (bIsBeltModGrid)
                                {
                                    int32 ModGridIdx = BeltModGrids.Find(Cast<UCanvasPanel>(Child));
                                    if (!BeltModGrids.IsValidIndex(ModGridIdx) ||
                                        !BeltModGridModData.IsValidIndex(ModGridIdx) ||
                                        !BeltModGridMiniIndices.IsValidIndex(ModGridIdx))
                                    {
                                        return false;
                                    }

                                    UEquipModBaseItemData* ModData = BeltModGridModData[ModGridIdx];
                                    const int32 MiniIndex = BeltModGridMiniIndices[ModGridIdx];
                                    if (!ModData || !ModData->bHasAdditionalStorage)
                                    {
                                        return false;
                                    }

                                    const FIntPoint GridSize = EquipModMiniGridSizeByIndex(ModData, MiniIndex);
                                    const int32 CellsX = FMath::Max(1, GridSize.X);
                                    const int32 CellsY = FMath::Max(1, GridSize.Y);
                                    const FVector2D CellSz(TargetSize.X / CellsX, TargetSize.Y / CellsY);
                                    const FVector2D LocalInChild = ChildGeom.AbsoluteToLocal(ScreenPos);
                                    const int32 LocalCellX = FMath::Clamp((int32)FMath::FloorToInt(LocalInChild.X / CellSz.X), 0, CellsX - 1);
                                    const int32 LocalCellY = FMath::Clamp((int32)FMath::FloorToInt(LocalInChild.Y / CellSz.Y), 0, CellsY - 1);

                                    if (bRotate)
                                    {
                                        DraggedWidget->bRotated = !DraggedWidget->bRotated;
                                        DraggedWidget->UpdateVisualSize(FVector2D(60.f, 60.f));
                                    }

                                    const int32 SizeX = DraggedWidget->bRotated ? DraggedWidget->SizeY : DraggedWidget->SizeX;
                                    const int32 SizeY = DraggedWidget->bRotated ? DraggedWidget->SizeX : DraggedWidget->SizeY;
                                    if (LocalCellX + SizeX > GridSize.X || LocalCellY + SizeY > GridSize.Y)
                                    {
                                        return false;
                                    }

                                    if (!IsAreaFreeInEquipModMiniGrid(ModData, MiniIndex, LocalCellX, LocalCellY, SizeX, SizeY, DraggedWidget->ItemData))
                                    {
                                        return false;
                                    }

                                    FInventoryNetDropLocation StorageFallback;
                                    const bool bHasStorageLoc = InvComp->TryBuildNetDropLocationFromItem(ModData, StorageFallback);
                                    FInventoryNetDropLocation ItemLoc;
                                    const bool bHasItemLoc = InvComp->TryBuildNetDropLocationFromItem(DraggedWidget->ItemData, ItemLoc);
                                    if (!bHasItemLoc)
                                    {
                                        ItemLoc = FInventoryNetDropLocation();
                                    }
                                    AActor* Ctx = Cast<AActor>(ModData->GetOuter());
                                    if (Ctx && !Cast<AContainerBase>(Ctx) && !Cast<APickupBase>(Ctx) && !Cast<AEquipmentBase>(Ctx) && !Cast<AEquipModBase>(Ctx)
                                        && !(Cast<ABTZBaseCharacter>(Ctx) && Cast<ABTZBaseCharacter>(Ctx)->IsDead()))
                                    {
                                        Ctx = nullptr;
                                    }
                                    if (!Ctx && !bHasStorageLoc)
                                    {
                                        return false;
                                    }
                                    ABTZPlayerController* BeltModPC = Cast<ABTZPlayerController>(GetOwningPlayer());
                                    if (!BeltModPC)
                                    {
                                        return false;
                                    }
                                    if (InDragDropEvent.IsControlDown())
                                    {
                                        if (DraggedWidget->ItemData && BTZInventoryStackSplit::CanSplitStackItem(DraggedWidget->ItemData))
                                        {
                                            FPendingAmmoSplit Req;
                                            Req.SourceItem = DraggedWidget->ItemData;
                                            Req.Dest = FPendingAmmoSplit::EDest::EquipModStorage;
                                            Req.StorageContextActor = Ctx;
                                            Req.StorageOwnerFallbackLoc = bHasStorageLoc ? StorageFallback : FInventoryNetDropLocation();
                                            Req.StorageMiniGridIdx = MiniIndex;
                                            Req.CellX = LocalCellX;
                                            Req.CellY = LocalCellY;
                                            Req.bRotated = DraggedWidget->bRotated;
                                            ShowAmmoSplitPopup(Req);
                                            return true;
                                        }
                                    }
                                    BeltModPC->Server_DndApplyEquipModStoragePlacement(
                                        Ctx,
                                        bHasStorageLoc ? StorageFallback : FInventoryNetDropLocation(),
                                        MiniIndex,
                                        LocalCellX,
                                        LocalCellY,
                                        DraggedWidget->bRotated,
                                        DraggedWidget->ItemData,
                                        ItemLoc);

                                    DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));
                                    RefreshInventoryUI();
                                    UpdateBeltModGrids();
                                    return true;
                                }

                                return false;
                            }
                        }
            return false;
        };

        if (LeftPanelRef)
        {
            const int32 LeftCount = LeftPanelRef->GetChildrenCount();
            for (int32 i = 0; i < LeftCount; ++i)
            {
                if (ProcessGeometryDropChild(LeftPanelRef->GetChildAt(i), true))
                {
                    return true;
                }
            }
        }
        if (RightPanelRef)
        {
            const int32 RightCount = RightPanelRef->GetChildrenCount();
            for (int32 i = 0; i < RightCount; ++i)
            {
                if (ProcessGeometryDropChild(RightPanelRef->GetChildAt(i), false))
                {
                    return true;
                }
            }
        }
        if (CorpseLootTarget.IsValid() && CorpseLootRightPanel)
        {
            ABTZBaseCharacter* Corpse = CorpseLootTarget.Get();
            UInventoryComponent* CorpseInv = GetCorpseLootInventory();
            ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer());
            if (CorpseInv && PC)
            {
                for (UWidget* Child : CorpseLootRightPanel->GetAllChildren())
                {
                    if (!Child || !Child->GetCachedGeometry().IsUnderLocation(ScreenPos))
                    {
                        continue;
                    }
                    const FString NmStr = Child->GetName();
                    if (NmStr.StartsWith(TEXT("corpse_карман")))
                    {
                        const int32 PocketIndex = FCString::Atoi(*NmStr.Right(1));
                        const FGeometry ChildGeom = Child->GetCachedGeometry();
                        const FVector2D TargetSize = ChildGeom.GetLocalSize();
                        const float CellSizePx = 60.f;
                        const FVector2D LocalInChild = ChildGeom.AbsoluteToLocal(ScreenPos);
                        const int32 CellsX = FMath::Max(1, FMath::RoundToInt(TargetSize.X / CellSizePx));
                        const int32 CellsY = FMath::Max(1, FMath::RoundToInt(TargetSize.Y / CellSizePx));
                        const int32 LocalCellX = FMath::Clamp((int32)FMath::FloorToInt(LocalInChild.X / CellSizePx), 0, CellsX - 1);
                        const int32 LocalCellY = FMath::Clamp((int32)FMath::FloorToInt(LocalInChild.Y / CellSizePx), 0, CellsY - 1);
                        PC->Server_DndMovePocketAt(Corpse, PocketIndex, LocalCellX, LocalCellY, DraggedWidget->bRotated, DraggedWidget->ItemData);
                        return true;
                    }
                    if (NmStr.StartsWith(TEXT("corpse_VestGrid_")))
                    {
                        UEquippableItemData* EquippedVest = Cast<UEquippableItemData>(CorpseInv->GetEquippedItem(Vest));
                        if (!EquippedVest)
                        {
                            return false;
                        }
                        int32 VestLocalIdx = CorpseVestGrids.Find(Cast<UCanvasPanel>(Child));
                        if (VestLocalIdx == INDEX_NONE)
                        {
                            VestLocalIdx = 0;
                        }
                        const FGeometry ChildGeom = Child->GetCachedGeometry();
                        const FVector2D TargetSize = ChildGeom.GetLocalSize();
                        const FIntPoint MiniGridSize = VestMiniGridSizeByIndex(EquippedVest, VestLocalIdx);
                        const int32 CellsX = FMath::Max(1, MiniGridSize.X);
                        const int32 CellsY = FMath::Max(1, MiniGridSize.Y);
                        const FVector2D CellSz(TargetSize.X / CellsX, TargetSize.Y / CellsY);
                        const FVector2D LocalInChild = ChildGeom.AbsoluteToLocal(ScreenPos);
                        const int32 LocalCellX = FMath::Clamp((int32)FMath::FloorToInt(LocalInChild.X / CellSz.X), 0, CellsX - 1);
                        const int32 LocalCellY = FMath::Clamp((int32)FMath::FloorToInt(LocalInChild.Y / CellSz.Y), 0, CellsY - 1);
                        PC->Server_DndApplyVestGridPlacement(Corpse, VestLocalIdx, LocalCellX, LocalCellY, DraggedWidget->bRotated, DraggedWidget->ItemData);
                        return true;
                    }
                }
                for (int32 BgIdx = 0; BgIdx < CorpseBackpackGrids.Num(); ++BgIdx)
                {
                    UCanvasPanel* Grid = CorpseBackpackGrids[BgIdx];
                    if (!Grid || !Grid->GetCachedGeometry().IsUnderLocation(ScreenPos))
                    {
                        continue;
                    }
                    UEquippableItemData* EquippedBackpack = CorpseInv->GetEquippedItem(Backpack);
                    if (!EquippedBackpack)
                    {
                        return false;
                    }
                    const FGeometry ChildGeom = Grid->GetCachedGeometry();
                    const FVector2D TargetSize = ChildGeom.GetLocalSize();
                    TArray<FIntPoint> GridSizes = EquippedBackpack->AdditionalGrids;
                    if (GridSizes.Num() == 0)
                    {
                        GridSizes.Add(FIntPoint(FMath::Max(1, EquippedBackpack->AdditionalGridSize.X), FMath::Max(1, EquippedBackpack->AdditionalGridSize.Y)));
                    }
                    const FIntPoint MiniGridSize = GridSizes.IsValidIndex(BgIdx) ? GridSizes[BgIdx] : FIntPoint(1, 1);
                    const int32 CellsX = FMath::Max(1, MiniGridSize.X);
                    const int32 CellsY = FMath::Max(1, MiniGridSize.Y);
                    const FVector2D CellSz(TargetSize.X / CellsX, TargetSize.Y / CellsY);
                    const FVector2D LocalInChild = ChildGeom.AbsoluteToLocal(ScreenPos);
                    const int32 LocalCellX = FMath::Clamp((int32)FMath::FloorToInt(LocalInChild.X / CellSz.X), 0, CellsX - 1);
                    const int32 LocalCellY = FMath::Clamp((int32)FMath::FloorToInt(LocalInChild.Y / CellSz.Y), 0, CellsY - 1);
                    PC->Server_DndApplyBackpackGridPlacement(Corpse, DraggedWidget->ItemData, BgIdx, LocalCellX, LocalCellY, DraggedWidget->bRotated);
                    return true;
                }
            }
        }
		// Fallback: allow dropping on external storage mini-grids ("модуль*") by geometry even if GridAreas aren't registered yet.
		// This is critical on first open after PIE start: UMG geometry/areas may not be initialized, but we still want DnD + Ctrl-split to work.
		if (OpenedEquipMod && EquipModWindowBorder && EquipModWindowBorder->GetVisibility() == ESlateVisibility::Visible && EquipModGrids.Num() > 0)
		{
			APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
			UInventoryComponent* InvComp = PlayerChar ? PlayerChar->InventoryComponent : nullptr;
			ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer());

			if (InvComp && PC)
			{
				for (int32 G = 0; G < EquipModGrids.Num(); ++G)
				{
					UCanvasPanel* Grid = EquipModGrids[G];
					if (!Grid) continue;
					const FGeometry GridGeom = Grid->GetCachedGeometry();
					if (!GridGeom.IsUnderLocation(ScreenPos)) continue;

					UInventoryItemData* StorageOwner = EquipModGridOwners.IsValidIndex(G) ? EquipModGridOwners[G].Get() : (OpenedEquipMod ? OpenedEquipMod.Get() : nullptr);
					const int32 OwnerMiniGridIdx = EquipModGridOwnerMiniIndices.IsValidIndex(G) ? EquipModGridOwnerMiniIndices[G] : G;
					if (!StorageOwner || !HasAdditionalStorage(StorageOwner))
					{
						return false;
					}

					// Grid size in cells.
					FIntPoint GridSize(0, 0);
					if (EquipModGridSizes.IsValidIndex(G))
					{
						const FVector2D Sz = EquipModGridSizes[G];
						GridSize = FIntPoint(FMath::RoundToInt(Sz.X), FMath::RoundToInt(Sz.Y));
					}
					if (GridSize.X <= 0 || GridSize.Y <= 0)
					{
						// Last-resort: infer from pixel size assuming 60px per cell.
						const FVector2D TargetSize = GridGeom.GetLocalSize();
						GridSize.X = FMath::Max(1, FMath::RoundToInt(TargetSize.X / 60.f));
						GridSize.Y = FMath::Max(1, FMath::RoundToInt(TargetSize.Y / 60.f));
					}

					// IMPORTANT: external storage grids are laid out in 60px cells.
					// On first open after PIE, cached geometry can be slightly off; computing by TargetSize/Cells can drift.
					// Use fixed 60px cell size to match visuals and avoid server fallback placement.
					const FVector2D CellSz(60.f, 60.f);
					const FVector2D LocalInGrid = GridGeom.AbsoluteToLocal(ScreenPos);
					const int32 LocalCellX = FMath::Clamp((int32)FMath::FloorToInt(LocalInGrid.X / CellSz.X), 0, FMath::Max(0, GridSize.X - 1));
					const int32 LocalCellY = FMath::Clamp((int32)FMath::FloorToInt(LocalInGrid.Y / CellSz.Y), 0, FMath::Max(0, GridSize.Y - 1));

					// Build fallback locations (server doesn't trust UObject pointers for external storages).
					UInventoryComponent* StorageInvForLoc = InvComp;
					if (OpenedEquipModContextActor)
					{
						if (ABTZBaseCharacter* CorpseCtx = Cast<ABTZBaseCharacter>(OpenedEquipModContextActor))
						{
							if (CorpseCtx->IsDead())
							{
								if (UInventoryComponent* CInv = CorpseCtx->FindComponentByClass<UInventoryComponent>())
								{
									StorageInvForLoc = CInv;
								}
							}
						}
					}
					FInventoryNetDropLocation StorageFallback;
					bool bHasStorageLoc = StorageInvForLoc->TryBuildNetDropLocationFromItem(StorageOwner, StorageFallback);
					if (!bHasStorageLoc)
					{
						if (ABTZBaseCharacter* CorpseCtx = Cast<ABTZBaseCharacter>(OpenedEquipModContextActor))
						{
							if (CorpseCtx->IsDead())
							{
								if (UEquippableItemData* Eq = Cast<UEquippableItemData>(StorageOwner))
								{
									if (Eq->bIsEquipped && Eq->EquipmentSlot != EEquipmentSlotType::None)
									{
										StorageFallback = FInventoryNetDropLocation();
										StorageFallback.Source = EInventoryNetDropSource::EquippedSlot;
										StorageFallback.EquippedSlot = Eq->EquipmentSlot;
										bHasStorageLoc = true;
									}
								}
							}
						}
					}
					FInventoryNetDropLocation ItemLoc;
					UInventoryComponent* ItemInvForLoc = InvComp;
					if (OpenedEquipModContextActor)
					{
						if (ABTZBaseCharacter* CorpseCtx = Cast<ABTZBaseCharacter>(OpenedEquipModContextActor))
						{
							if (CorpseCtx->IsDead())
							{
								if (UInventoryComponent* CInv = CorpseCtx->FindComponentByClass<UInventoryComponent>())
								{
									if (CInv->ContainsItem(DraggedWidget->ItemData))
									{
										ItemInvForLoc = CInv;
									}
								}
							}
						}
					}
					bool bHasItemLoc = ItemInvForLoc->TryBuildNetDropLocationFromItem(DraggedWidget->ItemData, ItemLoc);
					if (!bHasItemLoc)
					{
						if (ABTZBaseCharacter* CorpseCtx = Cast<ABTZBaseCharacter>(OpenedEquipModContextActor))
						{
							if (CorpseCtx->IsDead())
							{
								if (UEquippableItemData* Eq = Cast<UEquippableItemData>(DraggedWidget->ItemData))
								{
									if (Eq->bIsEquipped && Eq->EquipmentSlot != EEquipmentSlotType::None)
									{
										ItemLoc = FInventoryNetDropLocation();
										ItemLoc.Source = EInventoryNetDropSource::EquippedSlot;
										ItemLoc.EquippedSlot = Eq->EquipmentSlot;
										bHasItemLoc = true;
									}
								}
							}
						}
						if (!bHasItemLoc)
						{
							ItemLoc = FInventoryNetDropLocation();
						}
					}

					// Prefer the stored context actor (most reliable early after opening).
					AActor* Ctx = OpenedEquipModContextActor ? OpenedEquipModContextActor.Get() : nullptr;
					if (!Ctx)
					{
						// Try to find an actor in outer chain as fallback.
						for (UObject* W = StorageOwner; W && !Ctx; W = W->GetOuter())
						{
							if (AActor* A = Cast<AActor>(W))
							{
								if (Cast<APickupBase>(A) || Cast<AEquipmentBase>(A) || Cast<AEquipModBase>(A) || Cast<AContainerBase>(A)
									|| (Cast<ABTZBaseCharacter>(A) && Cast<ABTZBaseCharacter>(A)->IsDead()))
								{
									Ctx = A;
									break;
								}
							}
						}
					}

					// Ctrl+drop split for external storage grids.
					if (InDragDropEvent.IsControlDown())
					{
						if (DraggedWidget->ItemData && BTZInventoryStackSplit::CanSplitStackItem(DraggedWidget->ItemData))
						{
							UWidgetBlueprintLibrary::CancelDragDrop();
							DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));

							FPendingAmmoSplit Req;
							Req.SourceItem = DraggedWidget->ItemData;
							Req.Dest = FPendingAmmoSplit::EDest::EquipModStorage;
							Req.StorageContextActor = Ctx;
							Req.StorageOwnerFallbackLoc = bHasStorageLoc ? StorageFallback : FInventoryNetDropLocation();
							Req.StorageMiniGridIdx = OwnerMiniGridIdx;
							Req.CellX = LocalCellX;
							Req.CellY = LocalCellY;
							Req.bRotated = DraggedWidget->bRotated;
							Req.SourceIndexInStorageOwner = DraggedWidget->ExternalStorageOwner.Get() == StorageOwner
								? DraggedWidget->ExternalStorageSourceIndexInOwner
								: INDEX_NONE;
							ShowAmmoSplitPopup(Req);
							return true;
						}
					}

					// Normal placement into external storage grid.
					if (!Ctx && !bHasStorageLoc)
					{
						return false;
					}

					const int32 ExtSizeX = DraggedWidget->bRotated ? DraggedWidget->SizeY : DraggedWidget->SizeX;
					const int32 ExtSizeY = DraggedWidget->bRotated ? DraggedWidget->SizeX : DraggedWidget->SizeY;
					if (LocalCellX + ExtSizeX > GridSize.X || LocalCellY + ExtSizeY > GridSize.Y)
					{
						return false;
					}
					if (!IsAreaFreeInEquipModMiniGrid(StorageOwner, OwnerMiniGridIdx, LocalCellX, LocalCellY, ExtSizeX, ExtSizeY, DraggedWidget->ItemData))
					{
						return false;
					}

					PC->Server_DndApplyEquipModStoragePlacement(
						Ctx,
						bHasStorageLoc ? StorageFallback : FInventoryNetDropLocation(),
						OwnerMiniGridIdx,
						LocalCellX,
						LocalCellY,
						DraggedWidget->bRotated,
						DraggedWidget->ItemData,
						ItemLoc);
					if (TArray<TObjectPtr<UInventoryItemData>>* Items = GetPersistentStorageMutable(StorageOwner))
					{
						Items->AddUnique(DraggedWidget->ItemData);
						SetStoragePlacement(StorageOwner, DraggedWidget->ItemData, OwnerMiniGridIdx, FIntPoint(LocalCellX, LocalCellY), DraggedWidget->bRotated);
					}
					DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));
					RefreshInventoryUI();
					UpdateEquipModStorageGrid();
					return true;
				}
			}
		}
        return false;
    }
    const FGridArea& A = GridAreas[GridIdx];
    const FVector2D CellSize = FVector2D(A.Size.X / A.CellsX, A.Size.Y / A.CellsY);

    // Позиция курсора относительно выбранной области
    const FVector2D GridLocal = RootLocal - A.Position;
    int32 CellX = FMath::Clamp((int32)FMath::FloorToInt(GridLocal.X / CellSize.X), 0, A.CellsX - 1);
    int32 CellY = FMath::Clamp((int32)FMath::FloorToInt(GridLocal.Y / CellSize.Y), 0, A.CellsY - 1);

    const FVector2D Snapped(FMath::FloorToFloat(CellX * CellSize.X), FMath::FloorToFloat(CellY * CellSize.Y));

    // Определяем зону дропа
    const FGridArea& DropArea = GridAreas[GridIdx];
    if (DropArea.Name.StartsWith(TEXT("corpse_")))
    {
        ABTZBaseCharacter* Corpse = CorpseLootTarget.Get();
        UInventoryComponent* CorpseInv = Corpse ? Corpse->FindComponentByClass<UInventoryComponent>() : nullptr;
        ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer());
        if (!Corpse || !CorpseInv || !PC)
        {
            return false;
        }

        if (DropArea.Name.StartsWith(TEXT("corpse_карман")))
        {
            static const FString CorpsePocketPref = TEXT("corpse_карман");
            const int32 PocketIndex = FCString::Atoi(*DropArea.Name.Mid(CorpsePocketPref.Len()));
            if (PocketIndex < 1 || PocketIndex > 4)
            {
                return false;
            }
            PC->Server_DndMovePocketAt(Corpse, PocketIndex, CellX, CellY, DraggedWidget->bRotated, DraggedWidget->ItemData);
            if (OpenedEquipMod)
            {
                RemoveItemFromAnyOpenedExternalOwner(OpenedEquipMod.Get(), EquipModGridOwners, DraggedWidget->ItemData);
                UpdateEquipModStorageGrid();
            }
            DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));
            UpdateCorpseLootUI();
            RefreshInventoryUI();
            return true;
        }

        if (DropArea.Name.StartsWith(TEXT("corpse_рюкзак")))
        {
            static const FString CorpseBpPref = TEXT("corpse_рюкзак");
            const int32 BackpackGridIdx = FMath::Max(0, FCString::Atoi(*DropArea.Name.Mid(CorpseBpPref.Len())) - 1);
            PC->Server_DndApplyBackpackGridPlacement(Corpse, DraggedWidget->ItemData, BackpackGridIdx, CellX, CellY, DraggedWidget->bRotated);
            if (OpenedEquipMod)
            {
                RemoveItemFromAnyOpenedExternalOwner(OpenedEquipMod.Get(), EquipModGridOwners, DraggedWidget->ItemData);
                UpdateEquipModStorageGrid();
            }
            DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));
            UpdateCorpseLootUI();
            RefreshInventoryUI();
            return true;
        }

        if (DropArea.Name.StartsWith(TEXT("corpse_жилет")))
        {
            static const FString CorpseVestPref = TEXT("corpse_жилет");
            const int32 VestLocalIdx = FMath::Max(0, FCString::Atoi(*DropArea.Name.Mid(CorpseVestPref.Len())) - 1);
            PC->Server_DndApplyVestGridPlacement(Corpse, VestLocalIdx, CellX, CellY, DraggedWidget->bRotated, DraggedWidget->ItemData);
            if (OpenedEquipMod)
            {
                RemoveItemFromAnyOpenedExternalOwner(OpenedEquipMod.Get(), EquipModGridOwners, DraggedWidget->ItemData);
                UpdateEquipModStorageGrid();
            }
            DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));
            UpdateCorpseLootUI();
            RefreshInventoryUI();
            return true;
        }

        return false;
    }

    // Если дроп в рюкзак — репарентим в канву рюкзака, двигаем и сохраняем позицию
    if (DropArea.Name.Contains(TEXT("рюкзак")))
    {
        // Новый формат: дроп в конкретный мини‑грид "рюкзакN"
        const int32 BackpackGridIdx = BackpackGridIndexFromAreaName(DropArea.Name);
        UCanvasPanel* BackpackCanvas = BackpackGrids.IsValidIndex(BackpackGridIdx) ? BackpackGrids[BackpackGridIdx] : nullptr;
        if (!BackpackCanvas) return false;

        // Проверка доступности области и автоповорот
        APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
        UInventoryComponent* InvComp = PlayerChar ? PlayerChar->InventoryComponent : nullptr;
        UEquippableItemData* TargetBackpack = InvComp ? InvComp->GetEquippedItem(Backpack) : nullptr;
        if (!TargetBackpack || !TargetBackpack->bHasAdditionalStorage) return false;

        // Запрещаем класть рюкзак в самого себя
        if (DraggedWidget->ItemData == TargetBackpack)
        {
            return false;
        }

		// Ctrl+drop: split ammo stack into a new stack placed at the drop cell (popup appears immediately).
		if (InDragDropEvent.IsControlDown())
		{
			if (DraggedWidget->ItemData && BTZInventoryStackSplit::CanSplitStackItem(DraggedWidget->ItemData))
			{
				int32 DebugStack = 0;
				int32 DebugMax = 1;
				BTZInventoryStackSplit::GetStackCounts(DraggedWidget->ItemData, DebugStack, DebugMax);
                if (GEngine)
                {
                    GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Green,
                        FString::Printf(TEXT("STACK SPLIT POPUP (Backpack): stack=%d at %d,%d grid=%d"),
                            DebugStack, CellX, CellY, BackpackGridIdx));
                }
				FPendingAmmoSplit Req;
				Req.SourceItem = DraggedWidget->ItemData;
                Req.Dest = FPendingAmmoSplit::EDest::Backpack;
				Req.BackpackGridIdx = BackpackGridIdx;
				Req.CellX = CellX;
				Req.CellY = CellY;
				Req.bRotated = DraggedWidget->bRotated;
				ShowAmmoSplitPopup(Req);
				return true;
			}
		}

        auto TryPlace = [&](bool bRotate) -> bool
        {
            const int32 SX = bRotate ? DraggedWidget->SizeY : DraggedWidget->SizeX;
            const int32 SY = bRotate ? DraggedWidget->SizeX : DraggedWidget->SizeY;
            const FVector2D ItemPix(CellSize.X * SX, CellSize.Y * SY);
            const bool bFitsByPixels = (Snapped.X + ItemPix.X <= A.Size.X && Snapped.Y + ItemPix.Y <= A.Size.Y);
            if (!bFitsByPixels) return false;
            if (!IsAreaFreeInBackpackMiniGrid(TargetBackpack, BackpackGridIdx, CellX, CellY, SX, SY, DraggedWidget->ItemData))
            {
                return false;
            }
            DraggedWidget->bRotated = bRotate;
            DraggedWidget->UpdateVisualSize(FVector2D(ScaledGridCellPx, ScaledGridCellPx));
            ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer());
            if (!PC)
            {
                return false;
            }
            PC->Server_DndApplyBackpackGridPlacement(nullptr, DraggedWidget->ItemData, BackpackGridIdx, CellX, CellY, DraggedWidget->bRotated);

            if (GEngine)
            {
                GEngine->AddOnScreenDebugMessage(-1, 1.5f, FColor::Green,
                    TEXT("DnD: BackpackGrid RPC called"));
            }
            DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));

            // Оптимистичный апдейт локального состояния (для owning client):
            // UI рисует содержимое рюкзака/жилета из EquipmentStorage + Stored*/Persistent* карт внутри UEquippableItemData.
            // Эти структуры не реплицируются автоматически как "готовый факт",
            // поэтому без локального апдейта RefreshInventoryUI быстро очищает виджеты — и предмет "пропадает",
            // хотя сервер уже положил его в нужный слот.
            if (InvComp && TargetBackpack && DraggedWidget->ItemData)
            {
                const TObjectPtr<UInventoryItemData> Item = DraggedWidget->ItemData;

                // 1) убрать из карманов (чтобы не было дублей при раннем Refresh)
                InvComp->Pocket1Items.RemoveSingle(Item);
                InvComp->Pocket2Items.RemoveSingle(Item);
                InvComp->Pocket3Items.RemoveSingle(Item);
                InvComp->Pocket4Items.RemoveSingle(Item);
                InvComp->PocketIndexByItem.Remove(Item);
                InvComp->PocketCellByItem.Remove(Item);
                InvComp->PocketRotByItem.Remove(Item);

                // 2) добавить в оперативное EquipmentStorage на клиенте
                TArray<TObjectPtr<UInventoryItemData>>& DestStorage = InvComp->EquipmentStorage.FindOrAdd(TargetBackpack);
                DestStorage.AddUnique(Item);

                // 3) обновить placement-карты внутри самого ItemData рюкзака
                TargetBackpack->PersistentStorage.AddUnique(Item);
                TargetBackpack->StoredGridByItem.Add(Item, BackpackGridIdx);
                TargetBackpack->PersistentGridByItem.Add(Item, BackpackGridIdx);
                TargetBackpack->StoredCellByItem.Add(Item, FIntPoint(CellX, CellY));
                TargetBackpack->PersistentCellByItem.Add(Item, FIntPoint(CellX, CellY));
                TargetBackpack->StoredRotByItem.Add(Item, DraggedWidget->bRotated);
                TargetBackpack->PersistentRotByItem.Add(Item, DraggedWidget->bRotated);

                // Если сейчас открыт внешний world pickup (OpenedEquipMod) и именно из него тащим предмет в инвентарь,
                // то нужно убрать предмет из источника на клиенте, иначе он рисуется и там, и здесь до прихода репликации.
                if (OpenedEquipMod && OpenedEquipMod.Get() != TargetBackpack)
                {
                    RemoveItemFromAnyOpenedExternalOwner(OpenedEquipMod.Get(), EquipModGridOwners, Item);

                    // Внешнее окно может отрисовываться "кадром позже" после серверного ScheduleInventoryUIRefresh.
                    // Обновим окно ещё раз на следующий тик, чтобы гарантированно снять дубль даже при гонках OnRep.
                    if (UWorld* World = GetWorld())
                    {
                        World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
                        {
                            if (OpenedEquipMod && EquipModWindowBorder && EquipModWindowBorder->GetVisibility() == ESlateVisibility::Visible)
                            {
                                RefreshOpenedEquipModStorage();
                            }
                        }));
                    }
                }
            }

            // Клиентское мгновенное отображение: визуально перекидываем payload в нужный мини‑грид,
            // чтобы предмет не "пропадал", пока репликация/пересоздание UI ещё не догнала сервер.
            if (BackpackCanvas)
            {
                RemoveExistingItemWidget(DraggedWidget->ItemData);
                DraggedWidget->RemoveFromParent();

                if (UCanvasPanelSlot* NewSlot = Cast<UCanvasPanelSlot>(BackpackCanvas->AddChildToCanvas(DraggedWidget)))
                {
                    NewSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                    NewSlot->SetAlignment(FVector2D(0.f, 0.f));
                    const int32 vx = DraggedWidget->bRotated ? DraggedWidget->SizeY : DraggedWidget->SizeX;
                    const int32 vy = DraggedWidget->bRotated ? DraggedWidget->SizeX : DraggedWidget->SizeY;
                    NewSlot->SetPosition(FVector2D(CellX * ScaledGridCellPx, CellY * ScaledGridCellPx));
                    NewSlot->SetSize(FVector2D(ScaledGridCellPx * vx, ScaledGridCellPx * vy));
                    NewSlot->SetZOrder(2);
                }
            }
            return true;
        };

        if (!TryPlace(DraggedWidget->bRotated))
        {
            if (!TryPlace(!DraggedWidget->bRotated))
            {
                return false;
            }
        }
        return true;
    }

    // Если дроп в открытое хранилище модуля (EquipModBase)
    if (DropArea.Name.StartsWith(TEXT("модуль")))
    {
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(
                -1,
                1.5f,
                FColor::Green,
                FString::Printf(
                    TEXT("NativeOnDrop(module): Area=%s Opened=%s EquipModGrids=%d Owners=%d"),
                    *DropArea.Name,
                    OpenedEquipMod ? *OpenedEquipMod->GetName() : TEXT("null"),
                    EquipModGrids.Num(),
                    EquipModGridOwners.Num()));
        }
        if (!OpenedEquipMod)
        {
            if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 1.5f, FColor::Red, TEXT("NativeOnDrop(module): OpenedEquipMod null"));
            return false;
        }

        const int32 GlobalGridIdx = EquipModGridIndexFromAreaName(DropArea.Name);
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(
                -1,
                1.5f,
                FColor::Cyan,
                FString::Printf(TEXT("NativeOnDrop(module): GlobalGridIdx=%d"), GlobalGridIdx));
        }
        UCanvasPanel* ModCanvas = EquipModGrids.IsValidIndex(GlobalGridIdx) ? EquipModGrids[GlobalGridIdx] : nullptr;
        if (!ModCanvas)
        {
            if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 1.5f, FColor::Red, TEXT("NativeOnDrop(module): ModCanvas invalid"));
            return false;
        }
        UInventoryItemData* StorageOwner = EquipModGridOwners.IsValidIndex(GlobalGridIdx) ? EquipModGridOwners[GlobalGridIdx] : OpenedEquipMod;
        const int32 OwnerMiniGridIdx = EquipModGridOwnerMiniIndices.IsValidIndex(GlobalGridIdx) ? EquipModGridOwnerMiniIndices[GlobalGridIdx] : GlobalGridIdx;
        if (!StorageOwner || !HasAdditionalStorage(StorageOwner))
        {
            if (GEngine)
            {
                GEngine->AddOnScreenDebugMessage(
                    -1,
                    1.5f,
                    FColor::Red,
                    FString::Printf(
                        TEXT("NativeOnDrop(module): StorageOwner invalid/no storage (Owner=%s)"),
                        StorageOwner ? *StorageOwner->GetName() : TEXT("null")));
            }
            UE_LOG(LogTemp, Warning, TEXT("NativeOnDrop(module) reject: StorageOwner invalid/no storage. Owner=%s class=%s outer=%s"),
                StorageOwner ? *StorageOwner->GetName() : TEXT("null"),
                StorageOwner ? *StorageOwner->GetClass()->GetName() : TEXT("null"),
                (StorageOwner && StorageOwner->GetOuter()) ? *StorageOwner->GetOuter()->GetName() : TEXT("null"));
            return false;
        }

		// Ctrl+drop split should be available even on the very first open, when UMG geometry can still be settling.
		// So we handle it early (before pixel-fit checks), otherwise the popup may not appear on the first open.
		if (InDragDropEvent.IsControlDown())
		{
			if (DraggedWidget->ItemData && BTZInventoryStackSplit::CanSplitStackItem(DraggedWidget->ItemData))
			{
				UWidgetBlueprintLibrary::CancelDragDrop();
				DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));

				APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
				UInventoryComponent* InvComp = PlayerChar ? PlayerChar->InventoryComponent : nullptr;
				FInventoryNetDropLocation StorageFallback;
				const bool bHasStorageLoc = InvComp ? InvComp->TryBuildNetDropLocationFromItem(StorageOwner, StorageFallback) : false;

				AActor* Ctx = nullptr;
				if (OpenedEquipModContextActor)
				{
					Ctx = OpenedEquipModContextActor;
				}
				auto TryFindCtxEarly = [&](UObject* Start)
				{
					if (!Start || Ctx) return;
					for (UObject* W = Start; W; W = W->GetOuter())
					{
						if (AEquipModBase* M = Cast<AEquipModBase>(W)) { Ctx = M; return; }
						if (AEquipmentBase* E = Cast<AEquipmentBase>(W)) { Ctx = E; return; }
						if (APickupBase* P = Cast<APickupBase>(W)) { Ctx = P; return; }
						if (AContainerBase* C = Cast<AContainerBase>(W)) { Ctx = C; return; }
						if (ABTZBaseCharacter* Ch = Cast<ABTZBaseCharacter>(W))
						{
							if (Ch->IsDead()) { Ctx = Ch; return; }
						}
					}
				};
				TryFindCtxEarly(StorageOwner);
				if (!Ctx && OpenedEquipMod) TryFindCtxEarly(OpenedEquipMod.Get());

				FPendingAmmoSplit Req;
				Req.SourceItem = DraggedWidget->ItemData;
				Req.Dest = FPendingAmmoSplit::EDest::EquipModStorage;
				Req.StorageContextActor = Ctx;
				Req.StorageOwnerFallbackLoc = bHasStorageLoc ? StorageFallback : FInventoryNetDropLocation();
				Req.StorageMiniGridIdx = OwnerMiniGridIdx;
				Req.CellX = CellX;
				Req.CellY = CellY;
				Req.bRotated = DraggedWidget->bRotated;
				Req.SourceIndexInStorageOwner = DraggedWidget->ExternalStorageOwner.Get() == StorageOwner
					? DraggedWidget->ExternalStorageSourceIndexInOwner
					: INDEX_NONE;

				ShowAmmoSplitPopup(Req);
				return true;
			}
		}

        auto TryPlace = [&](bool bRotate) -> bool
        {
            const int32 SX = bRotate ? DraggedWidget->SizeY : DraggedWidget->SizeX;
            const int32 SY = bRotate ? DraggedWidget->SizeX : DraggedWidget->SizeY;
            const FVector2D ItemPix(CellSize.X * SX, CellSize.Y * SY);
            const bool bFitsByPixels = (Snapped.X + ItemPix.X <= A.Size.X && Snapped.Y + ItemPix.Y <= A.Size.Y);
            if (!bFitsByPixels)
            {
                UE_LOG(LogTemp, Warning, TEXT("NativeOnDrop(module) reject: fitsByPixels=false Area=%s size=%0.1fx%0.1f snapped=%0.1f,%0.1f itemPix=%0.1f,%0.1f"),
                    *A.Name, A.Size.X, A.Size.Y, Snapped.X, Snapped.Y, ItemPix.X, ItemPix.Y);
                return false;
            }

            if (!IsAreaFreeInEquipModMiniGrid(StorageOwner, OwnerMiniGridIdx, CellX, CellY, SX, SY, DraggedWidget->ItemData))
            {
                return false;
            }

            DraggedWidget->bRotated = bRotate;
            DraggedWidget->UpdateVisualSize(FVector2D(ScaledGridCellPx, ScaledGridCellPx));

            APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
            if (!PlayerChar || !PlayerChar->InventoryComponent) return false;
            UInventoryComponent* InvComp = PlayerChar->InventoryComponent;
			UInventoryComponent* StorageInvForLoc = InvComp;
			if (OpenedEquipModContextActor)
			{
				if (ABTZBaseCharacter* CorpseCtx = Cast<ABTZBaseCharacter>(OpenedEquipModContextActor))
				{
					if (CorpseCtx->IsDead())
					{
						if (UInventoryComponent* CInv = CorpseCtx->FindComponentByClass<UInventoryComponent>())
						{
							StorageInvForLoc = CInv;
						}
					}
				}
			}
			else if (ABTZBaseCharacter* LootCorpse = CorpseLootTarget.Get())
			{
				if (UInventoryComponent* CInv = LootCorpse->FindComponentByClass<UInventoryComponent>())
				{
					if (CInv->ContainsItem(StorageOwner))
					{
						StorageInvForLoc = CInv;
					}
				}
			}
            FInventoryNetDropLocation StorageFallback;
            const bool bHasStorageLoc = StorageInvForLoc->TryBuildNetDropLocationFromItem(StorageOwner, StorageFallback);
            FInventoryNetDropLocation ItemLoc;
			UInventoryComponent* ItemInvForLoc = InvComp;
			if (OpenedEquipModContextActor)
			{
				if (ABTZBaseCharacter* CorpseCtx = Cast<ABTZBaseCharacter>(OpenedEquipModContextActor))
				{
					if (CorpseCtx->IsDead())
					{
						if (UInventoryComponent* CInv = CorpseCtx->FindComponentByClass<UInventoryComponent>())
						{
							if (CInv->ContainsItem(DraggedWidget->ItemData))
							{
								ItemInvForLoc = CInv;
							}
						}
					}
				}
			}
            const bool bHasItemLoc = ItemInvForLoc->TryBuildNetDropLocationFromItem(DraggedWidget->ItemData, ItemLoc);
            if (!bHasItemLoc)
            {
                ItemLoc = FInventoryNetDropLocation();
            }

            // Для world pickup'ов (выброшенная экипировка) outer-цепочка у ItemData часто не сразу приводит к AActor,
            // поэтому ищем актор в глубину outer'ов.
            AActor* Ctx = nullptr;
            auto TryFindCtx = [&](UObject* Start) -> void
            {
                if (!Start || Ctx) return;
                for (UObject* W = Start; W; W = W->GetOuter())
                {
                    if (AEquipModBase* M = Cast<AEquipModBase>(W))
                    {
                        Ctx = M;
                        return;
                    }
                    if (AEquipmentBase* E = Cast<AEquipmentBase>(W))
                    {
                        Ctx = E;
                        return;
                    }
                    if (APickupBase* P = Cast<APickupBase>(W))
                    {
                        Ctx = P;
                        return;
                    }
                    if (AContainerBase* C = Cast<AContainerBase>(W))
                    {
                        Ctx = C;
                        return;
                    }
                    if (ABTZBaseCharacter* Ch = Cast<ABTZBaseCharacter>(W))
                    {
                        if (Ch->IsDead())
                        {
                            Ctx = Ch;
                            return;
                        }
                    }
                }
            };
            // 1) пробуем по реальному StorageOwner
            TryFindCtx(StorageOwner);
            // 2) если StorageOwner не даёт actor в outer-цепочке (часто бывает у "data asset" или stub'ов),
            //    пробуем по открытому предмету (OpenedEquipMod) — это уже точно относится к world pickup.
            if (!Ctx)
            {
                TryFindCtx(OpenedEquipMod.Get());
            }
            // 3) если и это не помогло — используем заранее сохранённый контекст-актор окна
            if (!Ctx && OpenedEquipModContextActor)
            {
                Ctx = OpenedEquipModContextActor;
            }
            if (!Ctx && !bHasStorageLoc)
            {
                if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 1.5f, FColor::Red, TEXT("NativeOnDrop(module): no Ctx and no StorageLoc"));
                UE_LOG(LogTemp, Warning, TEXT("NativeOnDrop(module) reject: no Ctx and no StorageLoc. StorageOwner=%s Outer=%s"),
                    StorageOwner ? *StorageOwner->GetName() : TEXT("null"),
                    (StorageOwner && StorageOwner->GetOuter()) ? *StorageOwner->GetOuter()->GetName() : TEXT("null"));
                return false;
            }

            ABTZPlayerController* ModPC = Cast<ABTZPlayerController>(GetOwningPlayer());
            if (!ModPC)
            {
                return false;
            }
            if (GEngine)
            {
                GEngine->AddOnScreenDebugMessage(-1, 1.5f, FColor::Green,
                    TEXT("DnD: EquipModStorage RPC called"));
            }
            ModPC->Server_DndApplyEquipModStoragePlacement(
                Ctx,
                bHasStorageLoc ? StorageFallback : FInventoryNetDropLocation(),
                OwnerMiniGridIdx,
                CellX,
                CellY,
                DraggedWidget->bRotated,
                DraggedWidget->ItemData,
                ItemLoc);

			if (TArray<TObjectPtr<UInventoryItemData>>* Items = GetPersistentStorageMutable(StorageOwner))
			{
				Items->AddUnique(DraggedWidget->ItemData);
				SetStoragePlacement(StorageOwner, DraggedWidget->ItemData, OwnerMiniGridIdx, FIntPoint(CellX, CellY), DraggedWidget->bRotated);
			}
            DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));
            RefreshInventoryUI();
            return true;
        };

        if (!TryPlace(DraggedWidget->bRotated))
        {
            if (!TryPlace(!DraggedWidget->bRotated))
            {
                return false;
            }
        }

        // Обновляем окно хранилища мода и гриды модов на броне.
        UpdateEquipModStorageGrid();
        UpdateArmorModGrids();
        return true;
    }
    
    if (APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn()))
    {
        if (UInventoryComponent* InvComp = PlayerChar->InventoryComponent)
        {
            if (DropArea.Name.StartsWith(TEXT("жилет")))
            {
                // Автоповорот по аналогии с рюкзаком
                auto ComputeDims = [&](bool bRot)
                {
                    return FVector2D(
                        bRot ? DraggedWidget->SizeY : DraggedWidget->SizeX,
                        bRot ? DraggedWidget->SizeX : DraggedWidget->SizeY
                    );
                };

                FVector2D Dims = ComputeDims(DraggedWidget->bRotated);
                bool bFitsBySection = (Dims.X <= A.CellsX && Dims.Y <= A.CellsY);
                if (!bFitsBySection)
                {
                    // Пробуем автоповорот
                    FVector2D RotDims = ComputeDims(!DraggedWidget->bRotated);
                    if (RotDims.X <= A.CellsX && RotDims.Y <= A.CellsY)
                    {
                        DraggedWidget->bRotated = !DraggedWidget->bRotated;
                        DraggedWidget->UpdateVisualSize(FVector2D(60.f, 60.f));
                        Dims = RotDims;
                        bFitsBySection = true;
                    }
                }
                if (!bFitsBySection)
                {
                    // Предмет физически не влезает в выбранный мини‑грид
                    return false;
                }

                // Внешнее открытое хранилище (выброшенная экипировка) может НЕ быть экипировано игроком,
                // поэтому для drop'а нельзя опираться только на InvComp->GetEquippedItem(Vest).
                UEquippableItemData* TargetVest = nullptr;
                bool bUseExternalOpenedStorage = false;
                if (UEquippableItemData* OpenedEq = Cast<UEquippableItemData>(OpenedEquipMod.Get()))
                {
                    if (OpenedEq->EquipmentSlot == Vest && OpenedEq->bHasAdditionalStorage)
                    {
                        TargetVest = OpenedEq;
                        bUseExternalOpenedStorage = true;
                    }
                }
                if (!TargetVest)
                {
                    TargetVest = InvComp ? InvComp->GetEquippedItem(Vest) : nullptr;
                }

                if (TargetVest)
                {
                    UEquippableItemData* EquippedVest = TargetVest;
                    const int32 SizeX = (int32)Dims.X;
                    const int32 SizeY = (int32)Dims.Y;

                    // 1) Вычисляем индекс мини‑грида и локальную ячейку под курсором
                    int32 VestLocalIdx = INDEX_NONE;
                    {
                        FString AreaName = A.Name; // "жилет3"
                        if (AreaName.RemoveFromStart(TEXT("жилет")))
                        {
                            const int32 Parsed = FCString::Atoi(*AreaName);
                            if (Parsed > 0) { VestLocalIdx = Parsed - 1; }
                        }
                    }
                    if (VestLocalIdx == INDEX_NONE)
                    {
                        VestLocalIdx = 0;
                    }

                    const FIntPoint GridSize = VestMiniGridSizeByIndex(EquippedVest, VestLocalIdx);
                    const int32 LocalX = FMath::Clamp(CellX, 0, FMath::Max(0, GridSize.X - 1));
                    const int32 LocalY = FMath::Clamp(CellY, 0, FMath::Max(0, GridSize.Y - 1));

                    // Шаг 1: проверяем, влезает ли предмет, начиная с ячейки под курсором (в рамках мини‑грида)
                    const int32 MaxGrids = (EquippedVest->AdditionalGrids.Num() > 0) ? EquippedVest->AdditionalGrids.Num() : 6;
                    if (VestLocalIdx < 0 || VestLocalIdx >= MaxGrids) return false;
                    if (LocalX + SizeX > GridSize.X || LocalY + SizeY > GridSize.Y)
                    {
                        return false;
                    }

                    // Шаг 2: если область занята — дроп отменяем
                    if (!IsAreaFreeInVestMiniGrid(EquippedVest, VestLocalIdx, LocalX, LocalY, SizeX, SizeY, DraggedWidget->ItemData))
                    {
                        return false;
                    }

                    if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
                    {
                        if (bUseExternalOpenedStorage)
                        {
                            // Для world-pickup'ов используем универсальный RPC с контекст-актором.
                            AActor* Ctx = OpenedEquipModContextActor;
                            if (!Ctx)
                            {
                                for (UObject* W = OpenedEquipMod.Get(); W; W = W->GetOuter())
                                {
                                    if (!W) continue;
                                    if (APickupBase* P = Cast<APickupBase>(W)) { Ctx = P; break; }
                                    if (AContainerBase* C = Cast<AContainerBase>(W)) { Ctx = C; break; }
                                    if (AEquipModBase* M = Cast<AEquipModBase>(W)) { Ctx = M; break; }
                                    if (AEquipmentBase* E = Cast<AEquipmentBase>(W)) { Ctx = E; /* fallback */ }
                                }
                            }

                            FInventoryNetDropLocation StorageFallback;
                            const bool bHasStorageLoc = (InvComp && EquippedVest) ? InvComp->TryBuildNetDropLocationFromItem(EquippedVest, StorageFallback) : false;

                            FInventoryNetDropLocation ItemLoc;
                            const bool bHasItemLoc = (InvComp && DraggedWidget->ItemData) ? InvComp->TryBuildNetDropLocationFromItem(DraggedWidget->ItemData, ItemLoc) : false;
                            if (!bHasItemLoc) { ItemLoc = FInventoryNetDropLocation(); }

                            if (!Ctx && !bHasStorageLoc)
                            {
                                return false;
                            }

                            PC->Server_DndApplyEquipModStoragePlacement(
                                Ctx,
                                bHasStorageLoc ? StorageFallback : FInventoryNetDropLocation(),
                                VestLocalIdx,
                                LocalX,
                                LocalY,
                                DraggedWidget->bRotated,
                                DraggedWidget->ItemData,
                                ItemLoc);

                            // Для внешнего хранилища не делаем "оптимистичный" re-parent payload'а в грид:
                            // иначе UI может нарисовать второй виджет по данным инвентаря до прихода репликации.
                            RemoveExistingItemWidget(DraggedWidget->ItemData);
                            DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));
                            RefreshInventoryUI();
                            UpdateEquipModStorageGrid();
                            return true;
                        }
                        else
                        {
                            PC->Server_DndApplyVestGridPlacement(nullptr, VestLocalIdx, LocalX, LocalY, DraggedWidget->bRotated, DraggedWidget->ItemData);
                        }

                        if (GEngine)
                        {
                            GEngine->AddOnScreenDebugMessage(-1, 1.5f, FColor::Green,
                                TEXT("DnD: VestGrid placement RPC called"));
                        }
                    }

                    // Оптимистичный апдейт локального состояния (для owning client):
                    // UI жилета рисуется из InvComp->EquipmentStorage + EquippedVest->Stored*/Persistent*,
                    // а эти структуры не реплицируются как "автоматический факт" для клиента.
                    // Поэтому обновляем их здесь, иначе предмет исчезает после RefreshInventoryUI.
                    if (!bUseExternalOpenedStorage && InvComp && EquippedVest && DraggedWidget->ItemData)
                    {
                        const TObjectPtr<UInventoryItemData> Item = DraggedWidget->ItemData;

                        // убрать из карманов (чтобы не было дублей при раннем Refresh)
                        InvComp->Pocket1Items.RemoveSingle(Item);
                        InvComp->Pocket2Items.RemoveSingle(Item);
                        InvComp->Pocket3Items.RemoveSingle(Item);
                        InvComp->Pocket4Items.RemoveSingle(Item);
                        InvComp->PocketIndexByItem.Remove(Item);
                        InvComp->PocketCellByItem.Remove(Item);
                        InvComp->PocketRotByItem.Remove(Item);

                        // добавить в оперативный EquipmentStorage на клиенте
                        TArray<TObjectPtr<UInventoryItemData>>& DestStorage = InvComp->EquipmentStorage.FindOrAdd(EquippedVest);
                        DestStorage.AddUnique(Item);

                        // обновить placement-карты в ItemData жилета
                        EquippedVest->PersistentStorage.AddUnique(Item);
                        EquippedVest->StoredGridByItem.Add(Item, VestLocalIdx);
                        EquippedVest->PersistentGridByItem.Add(Item, VestLocalIdx);
                        EquippedVest->StoredCellByItem.Add(Item, FIntPoint(LocalX, LocalY));
                        EquippedVest->PersistentCellByItem.Add(Item, FIntPoint(LocalX, LocalY));
                        EquippedVest->StoredRotByItem.Add(Item, DraggedWidget->bRotated);
                        EquippedVest->PersistentRotByItem.Add(Item, DraggedWidget->bRotated);

                        // Если предмет пришёл из открытого внешнего хранилища (OpenedEquipMod),
                        // то на client-side нужно убрать его из source, иначе он продолжит
                        // рисоваться в старом окне (дубль).
                        if (OpenedEquipMod && OpenedEquipMod.Get() != EquippedVest)
                        {
                            RemoveItemFromAnyOpenedExternalOwner(OpenedEquipMod.Get(), EquipModGridOwners, Item);
                            if (EquipModWindowBorder && EquipModWindowBorder->GetVisibility() == ESlateVisibility::Visible)
                            {
                                UpdateEquipModStorageGrid();
                            }
                        }
                    }

                    // Мгновенный визуальный апдейт: кладём payload в конкретный мини‑грид жилета.
                    if (VestGrids.IsValidIndex(VestLocalIdx))
                    {
                        if (UCanvasPanel* TargetVestGrid = VestGrids[ VestLocalIdx ])
                        {
                            RemoveExistingItemWidget(DraggedWidget->ItemData);
                            DraggedWidget->RemoveFromParent();
                            if (UCanvasPanelSlot* NewSlot = Cast<UCanvasPanelSlot>(TargetVestGrid->AddChildToCanvas(DraggedWidget)))
                            {
                                NewSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                                NewSlot->SetAlignment(FVector2D(0.f, 0.f));
                                const int32 vx = DraggedWidget->bRotated ? DraggedWidget->SizeY : DraggedWidget->SizeX;
                                const int32 vy = DraggedWidget->bRotated ? DraggedWidget->SizeX : DraggedWidget->SizeY;
                                NewSlot->SetPosition(FVector2D(LocalX * 60.f, LocalY * 60.f));
                                NewSlot->SetSize(FVector2D(60.f * vx, 60.f * vy));
                                NewSlot->SetZOrder(2);
                            }
                        }
                    }
                    return true;
                }
            }
            else if (DropArea.Name.StartsWith(TEXT("карман")))
            {
                int32 PocketIndex = 1;
                if (DropArea.Name == TEXT("карман1")) PocketIndex = 1;
                else if (DropArea.Name == TEXT("карман2")) PocketIndex = 2;
                else if (DropArea.Name == TEXT("карман3")) PocketIndex = 3;
                else if (DropArea.Name == TEXT("карман4")) PocketIndex = 4;

                // Проверка на размер 1x1 и автоповорот для укладки в 1x1
                int32 FitX = DraggedWidget->bRotated ? DraggedWidget->SizeY : DraggedWidget->SizeX;
                int32 FitY = DraggedWidget->bRotated ? DraggedWidget->SizeX : DraggedWidget->SizeY;
                bool bFits = (FitX <= 1 && FitY <= 1);
                if (!bFits)
                {
                    const bool bCanRotateToFit = (DraggedWidget->SizeY <= 1 && DraggedWidget->SizeX <= 1);
                    if (bCanRotateToFit)
                    {
                        DraggedWidget->bRotated = !DraggedWidget->bRotated;
                        DraggedWidget->UpdateVisualSize(FVector2D(60.f, 60.f));
                        bFits = true;
                    }
                }
                if (!bFits)
                {
                    return false; // предмет больше 1x1 — не кладём в карман
                }

                APlayerCharacter* PocketPlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
                UInventoryComponent* PocketInvComp = PocketPlayerChar ? PocketPlayerChar->InventoryComponent : nullptr;
                if (PocketInvComp)
                {
                    const int32 PocketFitX = DraggedWidget->bRotated ? DraggedWidget->SizeY : DraggedWidget->SizeX;
                    const int32 PocketFitY = DraggedWidget->bRotated ? DraggedWidget->SizeX : DraggedWidget->SizeY;
                    if (!PocketInvComp->IsRectFreeInPocket(PocketIndex, CellX, CellY, PocketFitX, PocketFitY, DraggedWidget->ItemData))
                    {
                        return false;
                    }
                }

                if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
                {
                    PC->Server_DndMovePocketAt(nullptr, PocketIndex, CellX, CellY, DraggedWidget->bRotated, DraggedWidget->ItemData);
                }
                DraggedWidget->SetTint(FLinearColor(1.f, 1.f, 1.f, 1.f));

                // Если дроп сделан из открытого внешнего хранилища, убираем предмет из source на клиенте,
                // чтобы не было дубля (source продолжает рисовать предмет до OnRep).
                if (OpenedEquipMod && DraggedWidget->ItemData)
                {
                    RemoveItemFromAnyOpenedExternalOwner(OpenedEquipMod.Get(), EquipModGridOwners, DraggedWidget->ItemData);
                    if (EquipModWindowBorder && EquipModWindowBorder->GetVisibility() == ESlateVisibility::Visible)
                    {
                        UpdateEquipModStorageGrid();
                    }
                }
                return true;
            }
        }
    }
    
    // Если перетащили экипированный предмет не в слот экипировки, очищаем соответствующие гриды
    if (bIsEquippedItemDragged)
    {
        if (UEquippableItemData* EquippedItem = Cast<UEquippableItemData>(DraggedWidget->ItemData))
        {
            if (EquippedItem->EquipmentSlot == Vest)
            {
                // Принудительно очищаем все виджеты предметов
                if (RightPanelRef)
                {
                    TArray<UWidget*> ChildrenToRemove;
                    const int32 Count = RightPanelRef->GetChildrenCount();
                    for (int32 i = 0; i < Count; ++i)
                    {
                        if (UWidget* Child = RightPanelRef->GetChildAt(i))
                        {
                            if (UInventoryItemWidget* ItemWidget = Cast<UInventoryItemWidget>(Child))
                            {
                                if (ItemWidget->ItemData == DraggedWidget->ItemData)
                                {
                                    ChildrenToRemove.Add(Child);
                                }
                            }
                        }
                    }
                    
                    for (UWidget* Child : ChildrenToRemove)
                    {
                        Child->RemoveFromParent();
                    }
                }
                
                ForceClearVestGrids();
                UpdateEquipmentSlots();
                UpdateBackpackStorageGrid();
                RefreshInventoryUI();
            }
            else if (EquippedItem->EquipmentSlot == Backpack)
            {
                UpdateEquipmentSlots();
                UpdateBackpackStorageGrid();
                RefreshInventoryUI();
            }
            else if (EquippedItem->EquipmentSlot == Armor)
            {
                // Бронежилет не имеет гридов — просто обновляем слоты/интерфейс
                UpdateEquipmentSlots();
                RefreshInventoryUI();
            }
            else if (EquippedItem->EquipmentSlot == Helmet)
            {
                // Шлем не имеет гридов — просто обновляем слоты/интерфейс
                UpdateEquipmentSlots();
                RefreshInventoryUI();
            }
            else if (EquippedItem->EquipmentSlot == Belt)
            {
                // Пояс: обновляем слоты/интерфейс.
                UpdateEquipmentSlots();
                RefreshInventoryUI();
            }
        }
    }
    
    return false;
}
    
bool UInventoryWidget::NativeOnDragOver(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
    const FVector2D ScreenPos = InDragDropEvent.GetScreenSpacePosition();
    UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr);
    if (!RootCanvas) return false;

    // Перетаскивание мода над превью брони — подсветка области под мод (зелёная при валидной установке).
    if (ArmorModWindowBorder && ArmorModWindowBorder->GetVisibility() == ESlateVisibility::Visible &&
        OpenedArmorForMods && ArmorModPreviewActor && InOperation)
    {
        UInventoryItemWidget* DraggedWidget = Cast<UInventoryItemWidget>(InOperation->Payload);
        UEquipModBaseItemData* ModData = DraggedWidget && DraggedWidget->ItemData ? Cast<UEquipModBaseItemData>(DraggedWidget->ItemData) : nullptr;
        if (ModData)
        {
            UWidget* ArmorPreviewSurface = ArmorModViewport ? Cast<UWidget>(ArmorModViewport) : Cast<UWidget>(ArmorModImage);
            if (ArmorPreviewSurface && ArmorPreviewSurface->GetCachedGeometry().IsUnderLocation(ScreenPos))
            {
                const FGeometry& ImgGeo = ArmorPreviewSurface->GetCachedGeometry();
                FVector2D LocalPos = ImgGeo.AbsoluteToLocal(ScreenPos);
                FVector2D WidgetSize = ImgGeo.GetLocalSize();
                int32 Side = 0, CellX = 0, CellY = 0;
                if (ArmorModPreviewActor->HitTestGridFromWidgetPosition(LocalPos, WidgetSize, Side, CellX, CellY))
                {
                    FIntPoint Foot = UEquippableItemData::GetModFootprint(ModData);
                        bool bValid = OpenedArmorForMods->CanInstallModAt(Side, CellX, CellY, Foot);
                        if (bValid && ArmorModPreviewActor)
                            bValid = !ArmorModPreviewActor->WouldCandidateModOverlapExistingMods(ModData, Side, CellX, CellY);
                    TArray<AArmorModPreviewActor::FHighlightCell> Cells;
                    for (int32 dy = 0; dy < Foot.Y; ++dy)
                        for (int32 dx = 0; dx < Foot.X; ++dx)
                            Cells.Add(AArmorModPreviewActor::FHighlightCell{ Side, CellX + dx, CellY + dy, bValid });
                    ArmorModPreviewActor->SetHighlightCells(Cells);
                }
                else
                    ClearArmorModHighlight();
            }
            else
                ClearArmorModHighlight();
            return true;
        }
    }

    // DnD мода оружия над превью — зелёный/красный сокет
    if (WeaponModWindowBorder && WeaponModWindowBorder->GetVisibility() == ESlateVisibility::Visible &&
        OpenedWeaponForMods && WeaponModPreviewActor && InOperation)
    {
        UInventoryItemWidget* DraggedWidgetW = Cast<UInventoryItemWidget>(InOperation->Payload);
        UWpnModBaseItemData* WpnModData =
            DraggedWidgetW && DraggedWidgetW->ItemData ? Cast<UWpnModBaseItemData>(DraggedWidgetW->ItemData) : nullptr;
        if (WpnModData)
        {
            UWidget* WpSurf = WeaponModViewport ? Cast<UWidget>(WeaponModViewport) : Cast<UWidget>(WeaponModImage);
            if (WpSurf && WpSurf->GetCachedGeometry().IsUnderLocation(ScreenPos))
            {
                const FGeometry& ImgGeo = WpSurf->GetCachedGeometry();
                FVector2D LocalPos = ImgGeo.AbsoluteToLocal(ScreenPos);
                FVector2D WidgetSize = ImgGeo.GetLocalSize();
                int32 SockIdx = INDEX_NONE;
                if (WeaponModPreviewActor->HitTestSocketFromWidgetPosition(LocalPos, WidgetSize, SockIdx))
                {
                    WeaponModPreviewActor->SetWeaponSocketDragFeedback(OpenedWeaponForMods, WpnModData, SockIdx);
                }
                else
                {
                    WeaponModPreviewActor->ClearWeaponSocketDragFeedback();
                }
            }
            else
            {
                WeaponModPreviewActor->ClearWeaponSocketDragFeedback();
            }
            return true;
        }
        WeaponModPreviewActor->ClearWeaponSocketDragFeedback();
    }

    const FVector2D RootLocal = RootCanvas->GetCachedGeometry().AbsoluteToLocal(ScreenPos);
    SyncBackpackGridAreasFromWidgets();
    const int32 GridIdx = FindGridAtPoint(RootLocal);
    if (GridIdx != INDEX_NONE) return true;
    
    // Проверяем, не наводимся ли на слоты экипировки (левая панель).
    // Аналогично NativeOnDrop: не завязываемся на EquipmentPanelRef.IsUnderLocation().
    if (VestSlotRef && VestSlotRef->GetCachedGeometry().IsUnderLocation(ScreenPos))
    {
        if (UInventoryItemWidget* DraggedWidget = Cast<UInventoryItemWidget>(InOperation ? InOperation->Payload : nullptr))
        {
            if (UEquippableItemData* VestItem = Cast<UEquippableItemData>(DraggedWidget->ItemData))
            {
                if (VestItem->EquipmentSlot == Vest)
                {
                    return true;
                }
            }
        }
    }

    if (HelmetSlotRef && HelmetSlotRef->GetCachedGeometry().IsUnderLocation(ScreenPos))
    {
        if (UInventoryItemWidget* DraggedWidget = Cast<UInventoryItemWidget>(InOperation ? InOperation->Payload : nullptr))
        {
            if (UEquippableItemData* HelmetItem = Cast<UEquippableItemData>(DraggedWidget->ItemData))
            {
                if (HelmetItem->EquipmentSlot == Helmet)
                {
                    return true;
                }
            }
        }
    }

    if (ArmorSlotRef && ArmorSlotRef->GetCachedGeometry().IsUnderLocation(ScreenPos))
    {
        if (UInventoryItemWidget* DraggedWidget = Cast<UInventoryItemWidget>(InOperation ? InOperation->Payload : nullptr))
        {
            if (UEquippableItemData* ArmorItem = Cast<UEquippableItemData>(DraggedWidget->ItemData))
            {
                if (ArmorItem->EquipmentSlot == Armor)
                {
                    return true;
                }
            }
        }
    }

    if (BackpackSlotRef && BackpackSlotRef->GetCachedGeometry().IsUnderLocation(ScreenPos))
    {
        if (UInventoryItemWidget* DraggedWidget = Cast<UInventoryItemWidget>(InOperation ? InOperation->Payload : nullptr))
        {
            if (UEquippableItemData* BackpackItem = Cast<UEquippableItemData>(DraggedWidget->ItemData))
            {
                if (BackpackItem->EquipmentSlot == Backpack)
                {
                    return true;
                }
            }
        }
    }
    if (BeltSlotRef && BeltSlotRef->GetCachedGeometry().IsUnderLocation(ScreenPos))
    {
        if (UInventoryItemWidget* DraggedWidget = Cast<UInventoryItemWidget>(InOperation ? InOperation->Payload : nullptr))
        {
            if (UEquippableItemData* BeltItem = Cast<UEquippableItemData>(DraggedWidget->ItemData))
            {
                if (BeltItem->EquipmentSlot == Belt)
                {
                    return true;
                }
            }
        }
    }
    if (UInventoryItemWidget* WpnDragWidget = Cast<UInventoryItemWidget>(InOperation ? InOperation->Payload : nullptr))
    {
        const FVector2D ScreenPosWeapon = InDragDropEvent.GetScreenSpacePosition();
        if (TryDragOverWeaponSlot(this, PrimaryWeaponSlotRef, ScreenPosWeapon, WpnDragWidget, PrimaryWeapon))
        {
            return true;
        }
        if (TryDragOverWeaponSlot(this, WeaponBackSlotRef, ScreenPosWeapon, WpnDragWidget, WeaponBack))
        {
            return true;
        }
        if (TryDragOverWeaponSlot(this, HolsterSlotRef, ScreenPosWeapon, WpnDragWidget, Holster))
        {
            return true;
        }
        if (TryDragOverWeaponSlot(this, MeleeWeaponSlotRef, ScreenPosWeapon, WpnDragWidget, Melee))
        {
            return true;
        }
        if (CorpseLootTarget.IsValid())
        {
            if (TryDragOverCorpseWeaponSlot(this, CorpsePrimaryWeaponSlotRef, ScreenPosWeapon, WpnDragWidget, PrimaryWeapon))
            {
                return true;
            }
            if (TryDragOverCorpseWeaponSlot(this, CorpseWeaponBackSlotRef, ScreenPosWeapon, WpnDragWidget, WeaponBack))
            {
                return true;
            }
            if (TryDragOverCorpseWeaponSlot(this, CorpseHolsterSlotRef, ScreenPosWeapon, WpnDragWidget, Holster))
            {
                return true;
            }
        }
    }
    // Фолбэк: если зона не найдена среди зарегистрированных — принимаем, если курсор над карманом/жилетом визуально
    if (LeftPanelRef)
    {
        const int32 LeftCount = LeftPanelRef->GetChildrenCount();
        for (int32 i = 0; i < LeftCount; ++i)
        {
            if (UWidget* Child = LeftPanelRef->GetChildAt(i))
            {
                const FName Nm = Child->GetFName();
                const bool bIsPocket = (Nm == TEXT("карман1") || Nm == TEXT("карман2") || Nm == TEXT("карман3") || Nm == TEXT("карман4"));
                if (bIsPocket && Child->GetCachedGeometry().IsUnderLocation(InDragDropEvent.GetScreenSpacePosition()))
                {
                    return true;
                }
            }
        }
    }
    if (RightPanelRef)
    {
        const int32 Count = RightPanelRef->GetChildrenCount();
        for (int32 i = 0; i < Count; ++i)
        {
            if (UWidget* Child = RightPanelRef->GetChildAt(i))
            {
                const FName Nm = Child->GetFName();
                const FString NmStr = Nm.ToString();
                const bool bIsVestGrid = NmStr.StartsWith(TEXT("VestGrid_"));
                const bool bIsBeltGrid = NmStr.StartsWith(TEXT("BeltGrid_"));
                const bool bIsBeltModGrid = NmStr.StartsWith(TEXT("BeltModGrid_"));
                if ((bIsVestGrid || bIsBeltGrid || bIsBeltModGrid) &&
                    Child->GetCachedGeometry().IsUnderLocation(InDragDropEvent.GetScreenSpacePosition()))
                {
                    return true;
                }
            }
        }
    }
    if (CorpseLootTarget.IsValid() && CorpseLootRightPanel)
    {
        const int32 CorpseCount = CorpseLootRightPanel->GetChildrenCount();
        for (int32 i = 0; i < CorpseCount; ++i)
        {
            if (UWidget* Child = CorpseLootRightPanel->GetChildAt(i))
            {
                const FString NmStr = Child->GetName();
                const bool bIsPocket = NmStr.StartsWith(TEXT("corpse_карман"));
                const bool bIsVestGrid = NmStr.StartsWith(TEXT("corpse_VestGrid_"));
                if ((bIsPocket || bIsVestGrid) &&
                    Child->GetCachedGeometry().IsUnderLocation(InDragDropEvent.GetScreenSpacePosition()))
                {
                    return true;
                }
            }
        }
        for (UCanvasPanel* Grid : CorpseBackpackGrids)
        {
            if (Grid && Grid->GetCachedGeometry().IsUnderLocation(InDragDropEvent.GetScreenSpacePosition()))
            {
                return true;
            }
        }
    }
    return false;
}

FReply UInventoryWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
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

    return FReply::Unhandled();
}

FReply UInventoryWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    if (InKeyEvent.GetKey() == EKeys::Escape)
    {
        if (CorpseLootOverlayBorder && CorpseLootOverlayBorder->GetVisibility() == ESlateVisibility::Visible && CorpseLootTarget.IsValid())
        {
            CloseCorpseLootView();
            return FReply::Handled();
        }
        // Закрываем окно модификации броника, если открыто
        if (OpenedArmorForMods && ArmorModWindowBorder && ArmorModWindowBorder->GetVisibility() == ESlateVisibility::Visible)
        {
            CloseArmorModWindow();
            return FReply::Handled();
        }
        if (OpenedWeaponForMods && WeaponModWindowBorder && WeaponModWindowBorder->GetVisibility() == ESlateVisibility::Visible)
        {
            CloseWeaponModWindow();
            return FReply::Handled();
        }

        // Если открыто окно модуля — закрываем только его
        if (OpenedEquipMod && EquipModWindowBorder && EquipModWindowBorder->GetVisibility() == ESlateVisibility::Visible)
        {
            CloseEquipModStorage();
            return FReply::Handled();
        }

        // Закрываем инвентарь при нажатии Escape
        SetVisible(false);
        
        // Возвращаем управление в игровой режим
        if (APlayerController* PC = Cast<APlayerController>(GetOwningPlayer()))
        {
            UWidgetBlueprintLibrary::SetInputMode_GameOnly(PC);
            PC->SetIgnoreLookInput(false);
            PC->SetShowMouseCursor(false);
        }
        
        return FReply::Handled();
    }

    // Обработка вращения предмета
    if (HandleItemRotation(InGeometry, InKeyEvent).IsEventHandled())
    {
        return FReply::Handled();
    }
    return FReply::Unhandled();
}

FReply UInventoryWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// Close "Подробно" overlay on any LMB click anywhere.
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		if (ItemDetailsOverlayBorder && ItemDetailsOverlayBorder->GetVisibility() != ESlateVisibility::Collapsed)
		{
			ItemDetailsOverlayBorder->SetVisibility(ESlateVisibility::Collapsed);
			ItemDetailsOverlayBorder->SetContent(nullptr);
			if (ItemDetailsWindow)
			{
				ItemDetailsWindow->SetVisibility(ESlateVisibility::Collapsed);
			}
			ItemDetailsWindowItem.Reset();
			return FReply::Handled();
		}
	}

    // Закрываем контекстное меню при клике вне его
    if (UCanvasPanel* RootLocal = Cast<UCanvasPanel>(WidgetTree->RootWidget))
    {
        TArray<UWidget*> Children2 = RootLocal->GetAllChildren();
        for (UWidget* W2 : Children2)
        {
            if (W2 && W2->GetFName() == TEXT("ContextMenu"))
            {
                RootLocal->RemoveChild(W2);
                break;
            }
        }
    }

    if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        const FVector2D ScreenPos = InMouseEvent.GetScreenSpacePosition();

        if (CorpseLootOverlayBorder && CorpseLootOverlayBorder->GetVisibility() == ESlateVisibility::Visible)
        {
            const FGeometry& WinGeoC = CorpseLootOverlayBorder->GetCachedGeometry();
            if (WinGeoC.IsUnderLocation(ScreenPos))
            {
                const FVector2D WinSizeC = WinGeoC.GetLocalSize();
                const FVector2D LocalPosC = WinGeoC.AbsoluteToLocal(ScreenPos);
                const bool bEdgeR = WinSizeC.X > CorpseLootResizeEdgePx && LocalPosC.X >= WinSizeC.X - CorpseLootResizeEdgePx;
                const bool bEdgeB = WinSizeC.Y > CorpseLootResizeEdgePx && LocalPosC.Y >= WinSizeC.Y - CorpseLootResizeEdgePx;
                if (bEdgeR || bEdgeB)
                {
                    if (UCanvasPanelSlot* CSz = Cast<UCanvasPanelSlot>(CorpseLootOverlayBorder->Slot))
                    {
                        bResizingCorpseLootWindow = true;
                        CorpseLootResizeStartMouseScreen = ScreenPos;
                        CorpseLootResizeStartSize = CSz->GetSize();
                        CorpseLootResizeStartPosition = CSz->GetPosition();
                        bCorpseLootResizeRight = bEdgeR;
                        bCorpseLootResizeBottom = bEdgeB;
                        return FReply::Handled().CaptureMouse(TakeWidget());
                    }
                }
                if (CorpseLootDragBar && CorpseLootDragBar->GetCachedGeometry().IsUnderLocation(ScreenPos))
                {
                    if (UCanvasPanelSlot* CSz = Cast<UCanvasPanelSlot>(CorpseLootOverlayBorder->Slot))
                    {
                        bDraggingCorpseLootWindow = true;
                        CorpseLootDragStartMouseScreen = ScreenPos;
                        CorpseLootDragStartWindowPos = CSz->GetPosition();
                        return FReply::Handled().CaptureMouse(TakeWidget());
                    }
                }
            }
        }

        // Перетаскивание окна хранилища модуля (EquipModBase)
        if (EquipModWindowBorder && EquipModWindowBorder->GetVisibility() == ESlateVisibility::Visible &&
            EquipModWindowBorder->GetCachedGeometry().IsUnderLocation(ScreenPos))
        {
            if (UCanvasPanelSlot* WS = Cast<UCanvasPanelSlot>(EquipModWindowBorder->Slot))
            {
                bDraggingEquipModWindow = true;
                EquipModDragStartMouseScreen = ScreenPos;
                EquipModDragStartWindowPos = WS->GetPosition();
                return FReply::Handled().CaptureMouse(TakeWidget());
            }
        }

        UWidget* WeaponPreviewSurface = WeaponModViewport ? Cast<UWidget>(WeaponModViewport) : Cast<UWidget>(WeaponModImage);
        if (WeaponModWindowBorder && WeaponModWindowBorder->GetVisibility() == ESlateVisibility::Visible &&
            WeaponModWindowBorder->GetCachedGeometry().IsUnderLocation(ScreenPos))
        {
            const FGeometry& WinGeoW = WeaponModWindowBorder->GetCachedGeometry();
            const FVector2D WinSizeW = WinGeoW.GetLocalSize();
            const FVector2D LocalPosW = WinGeoW.AbsoluteToLocal(ScreenPos);
            const bool bOnRightEdgeW = (WinSizeW.X > WeaponModResizeEdgePx && LocalPosW.X >= WinSizeW.X - WeaponModResizeEdgePx);
            const bool bOnBottomEdgeW = (WinSizeW.Y > WeaponModResizeEdgePx && LocalPosW.Y >= WinSizeW.Y - WeaponModResizeEdgePx);
            if (bOnRightEdgeW || bOnBottomEdgeW)
            {
                if (UCanvasPanelSlot* ResizeSlotW = Cast<UCanvasPanelSlot>(WeaponModWindowBorder->Slot))
                {
                    bResizingWeaponModWindow = true;
                    WeaponModResizeStartMouseScreen = ScreenPos;
                    WeaponModResizeStartSize = ResizeSlotW->GetSize();
                    WeaponModResizeStartPosition = ResizeSlotW->GetPosition();
                    bWeaponModResizeRight = bOnRightEdgeW;
                    bWeaponModResizeBottom = bOnBottomEdgeW;
                    return FReply::Handled().CaptureMouse(TakeWidget());
                }
            }
            if (WeaponPreviewSurface && WeaponPreviewSurface->GetCachedGeometry().IsUnderLocation(ScreenPos))
            {
                bRotatingWeaponPreview = true;
                WeaponPreviewLastMouse = ScreenPos;
                return FReply::Handled().CaptureMouse(TakeWidget());
            }
            if (UCanvasPanelSlot* WSW = Cast<UCanvasPanelSlot>(WeaponModWindowBorder->Slot))
            {
                bDraggingWeaponModWindow = true;
                WeaponModDragStartMouseScreen = ScreenPos;
                WeaponModDragStartWindowPos = WSW->GetPosition();
                return FReply::Handled().CaptureMouse(TakeWidget());
            }
        }

        // Окно модификации броника: зона ресайза (правый/нижний край) -> ресайз; по превью — вращение; иначе — перетаскивание
        UWidget* ArmorPreviewSurface = ArmorModViewport ? Cast<UWidget>(ArmorModViewport) : Cast<UWidget>(ArmorModImage);
        if (ArmorModWindowBorder && ArmorModWindowBorder->GetVisibility() == ESlateVisibility::Visible &&
            ArmorModWindowBorder->GetCachedGeometry().IsUnderLocation(ScreenPos))
        {
            const FGeometry& WinGeo = ArmorModWindowBorder->GetCachedGeometry();
            const FVector2D WinSize = WinGeo.GetLocalSize();
            const FVector2D LocalPos = WinGeo.AbsoluteToLocal(ScreenPos);
            const bool bOnRightEdge = (WinSize.X > ArmorModResizeEdgePx && LocalPos.X >= WinSize.X - ArmorModResizeEdgePx);
            const bool bOnBottomEdge = (WinSize.Y > ArmorModResizeEdgePx && LocalPos.Y >= WinSize.Y - ArmorModResizeEdgePx);

            if (bOnRightEdge || bOnBottomEdge)
            {
                if (UCanvasPanelSlot* ResizeSlot = Cast<UCanvasPanelSlot>(ArmorModWindowBorder->Slot))
                {
                    bResizingArmorModWindow = true;
                    ArmorModResizeStartMouseScreen = ScreenPos;
                    ArmorModResizeStartSize = ResizeSlot->GetSize();
                    ArmorModResizeStartPosition = ResizeSlot->GetPosition();
                    bArmorModResizeRight = bOnRightEdge;
                    bArmorModResizeBottom = bOnBottomEdge;
                    return FReply::Handled().CaptureMouse(TakeWidget());
                }
            }
            // Вращение превью по области картинки
            if (ArmorPreviewSurface && ArmorPreviewSurface->GetCachedGeometry().IsUnderLocation(ScreenPos))
            {
                bRotatingArmorPreview = true;
                ArmorPreviewLastMouse = ScreenPos;
                return FReply::Handled().CaptureMouse(TakeWidget());
            }
            // Перетаскивание окна (клик по рамке/заголовку, не по картинке и не по зоне ресайза)
            if (UCanvasPanelSlot* WS = Cast<UCanvasPanelSlot>(ArmorModWindowBorder->Slot))
            {
                bDraggingArmorModWindow = true;
                ArmorModDragStartMouseScreen = ScreenPos;
                ArmorModDragStartWindowPos = WS->GetPosition();
                return FReply::Handled().CaptureMouse(TakeWidget());
            }
        }

    }

    if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton &&
        WeaponModWindowBorder && WeaponModWindowBorder->GetVisibility() == ESlateVisibility::Visible &&
        WeaponModWindowBorder->GetCachedGeometry().IsUnderLocation(InMouseEvent.GetScreenSpacePosition()))
    {
        UCanvasPanel* RootCanvasW = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr);
        UWidget* WeaponPreviewSurfaceCtx = WeaponModViewport ? Cast<UWidget>(WeaponModViewport) : Cast<UWidget>(WeaponModImage);
        if (RootCanvasW && OpenedWeaponForMods && WeaponModPreviewActor && WeaponPreviewSurfaceCtx &&
            WeaponPreviewSurfaceCtx->GetVisibility() != ESlateVisibility::Hidden)
        {
            const FVector2D ScreenPosW = InMouseEvent.GetScreenSpacePosition();
            const FGeometry& ImgGeoW = WeaponPreviewSurfaceCtx->GetCachedGeometry();
            const FVector2D LocalPosW = ImgGeoW.AbsoluteToLocal(ScreenPosW);
            const FVector2D WidgetSizeW = ImgGeoW.GetLocalSize();
            int32 SockIdx = INDEX_NONE;
            if (WeaponModPreviewActor->HitTestSocketFromWidgetPosition(LocalPosW, WidgetSizeW, SockIdx))
            {
                WeaponModContextSocketIndex = SockIdx;
                const FName SockNm = WeaponModPreviewActor->GetSocketNameByIndex(SockIdx);
                WeaponModContextMenuInstalledIndex = OpenedWeaponForMods->FindInstalledWeaponModIndexBySocket(SockNm);

                UBorder* MenuW = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ContextMenu"));
                MenuW->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
                MenuW->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.9f));
                MenuW->SetPadding(FMargin(8.f));
                UVerticalBox* VBoxW = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ContextMenuVBoxWeapon"));
                MenuW->SetContent(VBoxW);

                if (WeaponModContextMenuInstalledIndex < 0)
                {
                    const bool bCanInstall = AnyWeaponModCanInstallOnSocket(SockNm);
                    UButton* InstallBtnW = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("WeaponModContextInstallBtn"));
                    UTextBlock* InstallTxtW = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("WeaponModContextInstallTxt"));
                    InstallTxtW->SetText(FText::FromString(TEXT("Установить")));
                    InstallBtnW->AddChild(InstallTxtW);
                    InstallBtnW->SetIsEnabled(bCanInstall);
                    if (!bCanInstall)
                    {
                        InstallBtnW->SetRenderOpacity(0.5f);
                        InstallTxtW->SetColorAndOpacity(FLinearColor(0.6f, 0.6f, 0.6f, 0.7f));
                    }
                    InstallBtnW->OnClicked.Clear();
                    InstallBtnW->OnClicked.AddDynamic(this, &UInventoryWidget::OnWeaponModContextInstallClicked);
                    VBoxW->AddChildToVerticalBox(InstallBtnW);
                }
                else
                {
                    UButton* UninstallBtnW = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("WeaponModContextUninstallBtn"));
                    UTextBlock* UninstallTxtW = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("WeaponModContextUninstallTxt"));
                    UninstallTxtW->SetText(FText::FromString(TEXT("Снять")));
                    UninstallBtnW->AddChild(UninstallTxtW);
                    UninstallBtnW->OnClicked.Clear();
                    UninstallBtnW->OnClicked.AddDynamic(this, &UInventoryWidget::OnWeaponModContextUninstallClicked);
                    VBoxW->AddChildToVerticalBox(UninstallBtnW);
                }

                if (UCanvasPanelSlot* MenuSlotW = Cast<UCanvasPanelSlot>(RootCanvasW->AddChildToCanvas(MenuW)))
                {
                    const FVector2D RootLocalW = RootCanvasW->GetCachedGeometry().AbsoluteToLocal(ScreenPosW);
                    const FVector2D MenuSizeW = BTZContextMenuPositioning::MeasureWidgetSize(MenuW);
                    MenuSlotW->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                    MenuSlotW->SetAlignment(FVector2D(0.f, 0.f));
                    MenuSlotW->SetPosition(BTZContextMenuPositioning::ComputeCanvasPosition(ScreenPosW, RootLocalW, MenuSizeW, this));
                    MenuSlotW->SetSize(MenuSizeW.X > 0.f && MenuSizeW.Y > 0.f ? MenuSizeW : FVector2D(220.f, 80.f));
                    MenuSlotW->SetZOrder(10000);
                }
                return FReply::Handled();
            }
        }
    }

    // ПКМ в окне модификации: открываем контекстное меню установки/снятия мода.
    // Панораму по ПКМ намеренно НЕ включаем.
    if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton &&
        ArmorModWindowBorder && ArmorModWindowBorder->GetVisibility() == ESlateVisibility::Visible &&
        ArmorModWindowBorder->GetCachedGeometry().IsUnderLocation(InMouseEvent.GetScreenSpacePosition()))
    {
        UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr);
        if (RootCanvas && OpenedArmorForMods && ArmorModPreviewActor)
        {
            UWidget* ArmorPreviewSurface = ArmorModViewport ? Cast<UWidget>(ArmorModViewport) : Cast<UWidget>(ArmorModImage);
            if (ArmorPreviewSurface && ArmorPreviewSurface->GetVisibility() != ESlateVisibility::Hidden)
            {
                const FVector2D ScreenPos = InMouseEvent.GetScreenSpacePosition();
                const FGeometry& ImgGeo = ArmorPreviewSurface->GetCachedGeometry();
                const FVector2D LocalPos = ImgGeo.AbsoluteToLocal(ScreenPos);
                const FVector2D WidgetSize = ImgGeo.GetLocalSize();

                int32 Side = 0, CellX = 0, CellY = 0;
                if (ArmorModPreviewActor->HitTestGridFromWidgetPosition(LocalPos, WidgetSize, Side, CellX, CellY))
                {
                    ArmorModInstallSide = Side;
                    ArmorModInstallCellX = CellX;
                    ArmorModInstallCellY = CellY;

                    ArmorModContextMenuModIndex = OpenedArmorForMods->GetInstalledModIndexAt(Side, CellX, CellY);

                    UBorder* Menu = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ContextMenu"));
                    // Меню должно ловить клики только по кнопкам, а не перекрывать весь инвентарь.
                    Menu->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
                    Menu->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.9f));
                    Menu->SetPadding(FMargin(8.f));

                    UVerticalBox* VBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ContextMenuVBox"));
                    Menu->SetContent(VBox);

                    // Установить (когда под курсором нет установленного мода)
                    if (ArmorModContextMenuModIndex < 0)
                    {
                        const bool bCanInstall = AnyModCanInstallAtArmorCell(Side, CellX, CellY);
                        UButton* InstallBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ArmorModContextInstallBtn"));
                        UTextBlock* InstallTxt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ArmorModContextInstallTxt"));
                        InstallTxt->SetText(FText::FromString(TEXT("Установить")));
                        InstallBtn->AddChild(InstallTxt);
                        InstallBtn->SetIsEnabled(bCanInstall);
                        if (!bCanInstall)
                        {
                            InstallBtn->SetRenderOpacity(0.5f);
                            InstallTxt->SetColorAndOpacity(FLinearColor(0.6f, 0.6f, 0.6f, 0.7f));
                        }
                        InstallBtn->OnClicked.Clear();
                        InstallBtn->OnClicked.AddDynamic(this, &UInventoryWidget::OnArmorModContextInstallClicked);
                        VBox->AddChildToVerticalBox(InstallBtn);
                    }

                    // Снять (когда мод уже установлен)
                    if (ArmorModContextMenuModIndex >= 0)
                    {
                        UButton* UninstallBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ArmorModContextUninstallBtn"));
                        UTextBlock* UninstallTxt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ArmorModContextUninstallTxt"));
                        UninstallTxt->SetText(FText::FromString(TEXT("Снять")));
                        UninstallBtn->AddChild(UninstallTxt);
                        UninstallBtn->OnClicked.Clear();
                        UninstallBtn->OnClicked.AddDynamic(this, &UInventoryWidget::OnArmorModContextUninstallClicked);
                        VBox->AddChildToVerticalBox(UninstallBtn);
                    }

                    if (UCanvasPanelSlot* MenuSlot = Cast<UCanvasPanelSlot>(RootCanvas->AddChildToCanvas(Menu)))
                    {
                        const FVector2D RootLocal = RootCanvas->GetCachedGeometry().AbsoluteToLocal(ScreenPos);
                        const FVector2D MenuSize = BTZContextMenuPositioning::MeasureWidgetSize(Menu);
                        MenuSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                        MenuSlot->SetAlignment(FVector2D(0.f, 0.f));
                        MenuSlot->SetPosition(BTZContextMenuPositioning::ComputeCanvasPosition(ScreenPos, RootLocal, MenuSize, this));
                        MenuSlot->SetSize(MenuSize.X > 0.f && MenuSize.Y > 0.f ? MenuSize : FVector2D(220.f, 140.f));
                        MenuSlot->SetZOrder(9999);
                    }
                    return FReply::Handled();
                }
            }
        }
    }

    return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UInventoryWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        if (bRotatingWeaponPreview)
        {
            bRotatingWeaponPreview = false;
            return FReply::Handled().ReleaseMouseCapture();
        }
        if (bResizingWeaponModWindow)
        {
            bResizingWeaponModWindow = false;
            return FReply::Handled().ReleaseMouseCapture();
        }
        if (bDraggingWeaponModWindow)
        {
            bDraggingWeaponModWindow = false;
            return FReply::Handled().ReleaseMouseCapture();
        }
        if (bRotatingArmorPreview)
        {
            bRotatingArmorPreview = false;
            return FReply::Handled().ReleaseMouseCapture();
        }
        if (bResizingArmorModWindow)
        {
            bResizingArmorModWindow = false;
            return FReply::Handled().ReleaseMouseCapture();
        }
        if (bDraggingCorpseLootWindow || bResizingCorpseLootWindow)
        {
            bDraggingCorpseLootWindow = false;
            bResizingCorpseLootWindow = false;
            return FReply::Handled().ReleaseMouseCapture();
        }
        bool bHadDrag = false;
        if (bDraggingEquipModWindow)
        {
            bDraggingEquipModWindow = false;
            bHadDrag = true;
        }
        if (bDraggingArmorModWindow)
        {
            bDraggingArmorModWindow = false;
            bHadDrag = true;
        }
        if (bHadDrag)
        {
            return FReply::Handled().ReleaseMouseCapture();
        }
    }
    return Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
}

void UInventoryWidget::NativeOnDragCancelled(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
    if (GEngine && InOperation && InOperation->Payload)
    {
        const UObject* PayloadObj = InOperation->Payload;
        const UInventoryItemWidget* PayloadWidget = Cast<UInventoryItemWidget>(PayloadObj);
        const FString ItemName = PayloadWidget && PayloadWidget->ItemData ? PayloadWidget->ItemData->DisplayName.ToString() : TEXT("UnknownPayload");
        GEngine->AddOnScreenDebugMessage(-1, 1.5f, FColor::Red,
            FString::Printf(TEXT("DnD cancelled: %s | op=%s"), *ItemName, *InOperation->GetClass()->GetName()));
    }
    ClearArmorModHighlight();
    if (WeaponModPreviewActor)
    {
        WeaponModPreviewActor->ClearWeaponSocketDragFeedback();
    }
}

FReply UInventoryWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (bDraggingEquipModWindow && EquipModWindowBorder && EquipModWindowBorder->GetVisibility() == ESlateVisibility::Visible)
    {
        UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr);
        if (RootCanvas)
        {
            const FVector2D MouseNowLocal = RootCanvas->GetCachedGeometry().AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition());
            const FVector2D MouseStartLocal = RootCanvas->GetCachedGeometry().AbsoluteToLocal(EquipModDragStartMouseScreen);
            const FVector2D DeltaLocal = MouseNowLocal - MouseStartLocal;

            if (UCanvasPanelSlot* WS = Cast<UCanvasPanelSlot>(EquipModWindowBorder->Slot))
            {
                WS->SetPosition(EquipModDragStartWindowPos + DeltaLocal);
            }

            // ВАЖНО: обновляем зарегистрированные зоны "модуль*" (они в координатах RootCanvas),
            // иначе дроп/снап будет работать по старым координатам.
            for (FGridArea& A : GridAreas)
            {
                if (A.Name.StartsWith(TEXT("модуль")))
                {
                    A.Position += DeltaLocal;
                }
            }
        }
        return FReply::Handled();
    }

    if (bDraggingCorpseLootWindow && CorpseLootOverlayBorder && CorpseLootOverlayBorder->GetVisibility() == ESlateVisibility::Visible)
    {
        UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr);
        if (RootCanvas)
        {
            const FVector2D MouseNowLocal = RootCanvas->GetCachedGeometry().AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition());
            const FVector2D MouseStartLocal = RootCanvas->GetCachedGeometry().AbsoluteToLocal(CorpseLootDragStartMouseScreen);
            const FVector2D DeltaLocal = MouseNowLocal - MouseStartLocal;
            if (UCanvasPanelSlot* WS = Cast<UCanvasPanelSlot>(CorpseLootOverlayBorder->Slot))
            {
                WS->SetPosition(CorpseLootDragStartWindowPos + DeltaLocal);
            }
            for (FGridArea& A : GridAreas)
            {
                if (A.Name.StartsWith(TEXT("corpse_")))
                {
                    A.Position += DeltaLocal;
                }
            }
        }
        return FReply::Handled();
    }

    if (bResizingCorpseLootWindow && CorpseLootOverlayBorder && CorpseLootOverlayBorder->GetVisibility() == ESlateVisibility::Visible)
    {
        UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr);
        if (RootCanvas)
        {
            const FVector2D ScreenPos = InMouseEvent.GetScreenSpacePosition();
            const FVector2D MouseNowLocal = RootCanvas->GetCachedGeometry().AbsoluteToLocal(ScreenPos);
            const FVector2D MouseStartLocal = RootCanvas->GetCachedGeometry().AbsoluteToLocal(CorpseLootResizeStartMouseScreen);
            const FVector2D Delta = MouseNowLocal - MouseStartLocal;
            FVector2D NewSize = CorpseLootResizeStartSize;
            if (bCorpseLootResizeRight)
            {
                NewSize.X = FMath::Max(CorpseLootMinWidth, CorpseLootResizeStartSize.X + Delta.X);
            }
            if (bCorpseLootResizeBottom)
            {
                NewSize.Y = FMath::Max(CorpseLootMinHeight, CorpseLootResizeStartSize.Y + Delta.Y);
            }
            if (UCanvasPanelSlot* WS = Cast<UCanvasPanelSlot>(CorpseLootOverlayBorder->Slot))
            {
                WS->SetSize(NewSize);
                WS->SetPosition(CorpseLootResizeStartPosition);
            }
        }
        return FReply::Handled();
    }

    if ((bResizingWeaponModWindow || bDraggingWeaponModWindow || bRotatingWeaponPreview) && WeaponModWindowBorder &&
        WeaponModWindowBorder->GetVisibility() == ESlateVisibility::Visible)
    {
        UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr);
        if (RootCanvas)
        {
            const FVector2D ScreenPos = InMouseEvent.GetScreenSpacePosition();

            if (bResizingWeaponModWindow)
            {
                const FVector2D MouseNowLocal = RootCanvas->GetCachedGeometry().AbsoluteToLocal(ScreenPos);
                const FVector2D MouseStartLocal = RootCanvas->GetCachedGeometry().AbsoluteToLocal(WeaponModResizeStartMouseScreen);
                const FVector2D Delta = MouseNowLocal - MouseStartLocal;
                FVector2D NewSize = WeaponModResizeStartSize;
                if (bWeaponModResizeRight)
                {
                    NewSize.X = FMath::Max(WeaponModMinWidth, WeaponModResizeStartSize.X + Delta.X);
                }
                if (bWeaponModResizeBottom)
                {
                    NewSize.Y = FMath::Max(WeaponModMinHeight, WeaponModResizeStartSize.Y + Delta.Y);
                }
                if (UCanvasPanelSlot* WS = Cast<UCanvasPanelSlot>(WeaponModWindowBorder->Slot))
                {
                    WS->SetSize(NewSize);
                    WS->SetPosition(WeaponModResizeStartPosition);
                }
            }
            else if (bDraggingWeaponModWindow)
            {
                const FVector2D MouseNowLocal = RootCanvas->GetCachedGeometry().AbsoluteToLocal(ScreenPos);
                const FVector2D MouseStartLocal = RootCanvas->GetCachedGeometry().AbsoluteToLocal(WeaponModDragStartMouseScreen);
                const FVector2D DeltaLocal = MouseNowLocal - MouseStartLocal;
                if (UCanvasPanelSlot* WS = Cast<UCanvasPanelSlot>(WeaponModWindowBorder->Slot))
                {
                    WS->SetPosition(WeaponModDragStartWindowPos + DeltaLocal);
                }
            }

            if (bRotatingWeaponPreview)
            {
                const FVector2D Delta = ScreenPos - WeaponPreviewLastMouse;
                WeaponPreviewLastMouse = ScreenPos;
                const float Sens = 0.8f;
                if (WeaponModPreviewActor)
                {
                    WeaponModPreviewActor->PreviewYawDegrees += Delta.X * Sens;
                    WeaponModPreviewActor->PreviewPitchDegrees -= Delta.Y * Sens;
                    WeaponModPreviewActor->ApplyRotation();
                    if (WeaponModViewport)
                    {
                        const FVector BaseLoc = WeaponModPreviewActor->GetActorLocation();
                        const FVector CamLoc = BaseLoc + FVector(
                            WeaponModPreviewActor->CameraDistance + WeaponModPreviewActor->CameraPanOffset.X,
                            WeaponModPreviewActor->CameraPanOffset.Y,
                            WeaponModPreviewActor->CameraPanOffset.Z);
                        WeaponModViewport->SetViewLocation(CamLoc);
                        WeaponModViewport->SetViewRotation((BaseLoc - CamLoc).Rotation());
                    }
                }
            }
        }
        return FReply::Handled();
    }

    if ((bResizingArmorModWindow || bDraggingArmorModWindow || bRotatingArmorPreview || bPanningArmorPreview) && ArmorModWindowBorder && ArmorModWindowBorder->GetVisibility() == ESlateVisibility::Visible)
    {
        UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr);
        if (RootCanvas)
        {
            const FVector2D ScreenPos = InMouseEvent.GetScreenSpacePosition();

            if (bResizingArmorModWindow)
            {
                const FVector2D MouseNowLocal = RootCanvas->GetCachedGeometry().AbsoluteToLocal(ScreenPos);
                const FVector2D MouseStartLocal = RootCanvas->GetCachedGeometry().AbsoluteToLocal(ArmorModResizeStartMouseScreen);
                FVector2D Delta = MouseNowLocal - MouseStartLocal;
                FVector2D NewSize = ArmorModResizeStartSize;
                if (bArmorModResizeRight)  NewSize.X = FMath::Max(ArmorModMinWidth, ArmorModResizeStartSize.X + Delta.X);
                if (bArmorModResizeBottom) NewSize.Y = FMath::Max(ArmorModMinHeight, ArmorModResizeStartSize.Y + Delta.Y);
                if (UCanvasPanelSlot* WS = Cast<UCanvasPanelSlot>(ArmorModWindowBorder->Slot))
                {
                    WS->SetSize(NewSize);
                    WS->SetPosition(ArmorModResizeStartPosition);
                }
            }
            else if (bDraggingArmorModWindow)
            {
                const FVector2D MouseNowLocal = RootCanvas->GetCachedGeometry().AbsoluteToLocal(ScreenPos);
                const FVector2D MouseStartLocal = RootCanvas->GetCachedGeometry().AbsoluteToLocal(ArmorModDragStartMouseScreen);
                const FVector2D DeltaLocal = MouseNowLocal - MouseStartLocal;

                if (UCanvasPanelSlot* WS = Cast<UCanvasPanelSlot>(ArmorModWindowBorder->Slot))
                {
                    WS->SetPosition(ArmorModDragStartWindowPos + DeltaLocal);
                }
            }

            if (bRotatingArmorPreview || bPanningArmorPreview)
            {
                const FVector2D Delta = ScreenPos - ArmorPreviewLastMouse;
                ArmorPreviewLastMouse = ScreenPos;
                const float Sens = 0.8f;
                const float PanSens = 0.5f;
                if (bPanningArmorPreview && bArmorPreviewRmbClickCandidate)
                {
                    if ((ScreenPos - ArmorPreviewRmbStartMouse).Size() > 4.0f)
                    {
                        bArmorPreviewRmbClickCandidate = false;
                    }
                }

                if (ArmorModPreviewActor)
                {
                    if (bPanningArmorPreview)
                    {
                        ArmorModPreviewActor->AddPanDelta(Delta.X * PanSens, -Delta.Y * PanSens, 0.f);
                        if (ArmorModViewport)
                        {
                            const FVector BaseLoc = ArmorModPreviewActor->GetActorLocation();
                            const FVector CamLoc = BaseLoc + FVector(
                                ArmorModPreviewActor->CameraDistance + ArmorModPreviewActor->CameraPanOffset.X,
                                ArmorModPreviewActor->CameraPanOffset.Y,
                                ArmorModPreviewActor->CameraPanOffset.Z);
                            ArmorModViewport->SetViewLocation(CamLoc);
                            ArmorModViewport->SetViewRotation((BaseLoc - CamLoc).Rotation());
                        }
                    }
                    else if (bRotatingArmorPreview)
                    {
                        ArmorModPreviewActor->PreviewYawDegrees += Delta.X * Sens;
                        ArmorModPreviewActor->PreviewPitchDegrees -= Delta.Y * Sens;
                        ArmorModPreviewActor->ApplyRotation();
                    }
                }
                else if (ArmorModImage)
                {
                    const float AngleDelta = Delta.X * Sens;
                    FWidgetTransform T = ArmorModImage->GetRenderTransform();
                    T.Angle += AngleDelta;
                    T.Scale = FVector2D(ArmorModPreviewScale, ArmorModPreviewScale);
                    ArmorModImage->SetRenderTransform(T);
                }
            }
        }
        return FReply::Handled();
    }

    UWidget* WeaponPreviewSurfaceHover = WeaponModViewport ? Cast<UWidget>(WeaponModViewport) : Cast<UWidget>(WeaponModImage);
    bool bWeaponModDnDActive = false;
    if (UDragDropOperation* DndOp = UWidgetBlueprintLibrary::GetDragDroppingContent())
    {
        if (UInventoryItemWidget* DndW = Cast<UInventoryItemWidget>(DndOp->Payload))
        {
            bWeaponModDnDActive = DndW->ItemData && DndW->ItemData->IsA(UWpnModBaseItemData::StaticClass());
        }
    }
    if (WeaponModWindowBorder && WeaponModWindowBorder->GetVisibility() == ESlateVisibility::Visible && WeaponModPreviewActor &&
        WeaponPreviewSurfaceHover && !bRotatingWeaponPreview && !bDraggingWeaponModWindow && !bResizingWeaponModWindow &&
        !bWeaponModDnDActive)
    {
        const FVector2D ScreenPos = InMouseEvent.GetScreenSpacePosition();
        if (WeaponPreviewSurfaceHover->GetCachedGeometry().IsUnderLocation(ScreenPos))
        {
            const FGeometry& ImgGeo = WeaponPreviewSurfaceHover->GetCachedGeometry();
            const FVector2D LocalPos = ImgGeo.AbsoluteToLocal(ScreenPos);
            const FVector2D WidgetSize = ImgGeo.GetLocalSize();
            int32 SockIdx = INDEX_NONE;
            if (WeaponModPreviewActor->HitTestSocketFromWidgetPosition(LocalPos, WidgetSize, SockIdx))
            {
                WeaponModPreviewActor->SetHoveredSocketIndex(SockIdx);
            }
            else
            {
                WeaponModPreviewActor->SetHoveredSocketIndex(INDEX_NONE);
            }
        }
        else
        {
            WeaponModPreviewActor->SetHoveredSocketIndex(INDEX_NONE);
        }
    }

    if (bShowInventoryLayoutMouseCoords && bShown && LeftPanelRef && GEngine)
    {
        FVector2D PanelLocal = FVector2D::ZeroVector;
        FVector2D Design = FVector2D::ZeroVector;
        if (SampleLayoutMouseCoords(PanelLocal, Design))
        {
            GEngine->AddOnScreenDebugMessage(
                92007, 0.f, FColor::Cyan,
                FString::Printf(TEXT("[InvLayout] panel %.0f, %.0f  |  design %.0f, %.0f"),
                    PanelLocal.X, PanelLocal.Y, Design.X, Design.Y));
        }
        else
        {
            GEngine->AddOnScreenDebugMessage(92007, 0.f, FColor::Silver, TEXT("[InvLayout] (вне LeftPanel)"));
        }
    }

    return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

FReply UInventoryWidget::NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    const FVector2D ScreenPos = InMouseEvent.GetScreenSpacePosition();
    if (WeaponModWindowBorder && WeaponModWindowBorder->GetVisibility() == ESlateVisibility::Visible &&
        WeaponModWindowBorder->GetCachedGeometry().IsUnderLocation(ScreenPos))
    {
        const float Delta = InMouseEvent.GetWheelDelta();
        if (WeaponModPreviewActor)
        {
            const float ZoomSpeed = 18.f;
            WeaponModPreviewActor->AddZoomDelta(Delta * ZoomSpeed);
            if (WeaponModViewport)
            {
                const FVector BaseLoc = WeaponModPreviewActor->GetActorLocation();
                const FVector CamLoc = BaseLoc + FVector(
                    WeaponModPreviewActor->CameraDistance + WeaponModPreviewActor->CameraPanOffset.X,
                    WeaponModPreviewActor->CameraPanOffset.Y,
                    WeaponModPreviewActor->CameraPanOffset.Z);
                WeaponModViewport->SetViewLocation(CamLoc);
                WeaponModViewport->SetViewRotation((BaseLoc - CamLoc).Rotation());
            }
        }
        else if (WeaponModImage)
        {
            WeaponModPreviewScale = FMath::Clamp(WeaponModPreviewScale + Delta * 0.12f, 0.3f, 3.f);
            FWidgetTransform T = WeaponModImage->GetRenderTransform();
            T.Scale = FVector2D(WeaponModPreviewScale, WeaponModPreviewScale);
            WeaponModImage->SetRenderTransform(T);
        }
        return FReply::Handled();
    }
    if (ArmorModWindowBorder && ArmorModWindowBorder->GetVisibility() == ESlateVisibility::Visible &&
        ArmorModWindowBorder->GetCachedGeometry().IsUnderLocation(ScreenPos))
    {
        const float Delta = InMouseEvent.GetWheelDelta();
        if (ArmorModPreviewActor)
        {
            // Приближение/удаление камеры от модели (положительный Delta — колесо вверх — приближение)
            const float ZoomSpeed = 18.f;
            ArmorModPreviewActor->AddZoomDelta(Delta * ZoomSpeed);
            if (ArmorModViewport)
            {
                const FVector BaseLoc = ArmorModPreviewActor->GetActorLocation();
                const FVector CamLoc = BaseLoc + FVector(
                    ArmorModPreviewActor->CameraDistance + ArmorModPreviewActor->CameraPanOffset.X,
                    ArmorModPreviewActor->CameraPanOffset.Y,
                    ArmorModPreviewActor->CameraPanOffset.Z);
                ArmorModViewport->SetViewLocation(CamLoc);
                ArmorModViewport->SetViewRotation((BaseLoc - CamLoc).Rotation());
            }
        }
        else
        {
            // Заглушка: масштаб 2D-картинки, если превью-актора нет
            ArmorModPreviewScale = FMath::Clamp(ArmorModPreviewScale + Delta * 0.12f, 0.3f, 3.f);
            FWidgetTransform T = ArmorModImage->GetRenderTransform();
            T.Scale = FVector2D(ArmorModPreviewScale, ArmorModPreviewScale);
            ArmorModImage->SetRenderTransform(T);
        }
        return FReply::Handled();
    }
    return Super::NativeOnMouseWheel(InGeometry, InMouseEvent);
}

void UInventoryWidget::MarkCellsAsOccupied(int32 X, int32 Y, int32 SizeX, int32 SizeY)
{
    const int32 MaxCols = OccupiedCells.Num() > 0 ? OccupiedCells[0].Num() : 0;
    const int32 MaxRows = OccupiedCells.Num();
    
    for (int32 dy = 0; dy < SizeY && Y + dy < MaxRows; ++dy)
    {
        for (int32 dx = 0; dx < SizeX && X + dx < MaxCols; ++dx)
        {
            if (Y + dy >= 0 && X + dx >= 0)
            {
                OccupiedCells[Y + dy][X + dx] = true;
            }
        }
    }
}

void UInventoryWidget::MarkCellsAsFree(int32 X, int32 Y, int32 SizeX, int32 SizeY)
{
    const int32 MaxCols = OccupiedCells.Num() > 0 ? OccupiedCells[0].Num() : 0;
    const int32 MaxRows = OccupiedCells.Num();
    
    for (int32 dy = 0; dy < SizeY && Y + dy < MaxRows; ++dy)
    {
        for (int32 dx = 0; dx < SizeX && X + dx < MaxCols; ++dx)
        {
            if (Y + dy >= 0 && X + dx >= 0)
            {
                OccupiedCells[Y + dy][X + dx] = false;
            }
        }
    }
}

bool UInventoryWidget::AreCellsFree(int32 X, int32 Y, int32 SizeX, int32 SizeY) const
{
    const int32 MaxCols = OccupiedCells.Num() > 0 ? OccupiedCells[0].Num() : 0;
    const int32 MaxRows = OccupiedCells.Num();
    
    // Проверяем границы
    if (X < 0 || Y < 0 || X + SizeX > MaxCols || Y + SizeY > MaxRows)
    {
        return false;
    }
    
    // Проверяем занятость ячеек
    for (int32 dy = 0; dy < SizeY; ++dy)
    {
        for (int32 dx = 0; dx < SizeX; ++dx)
        {
            if (OccupiedCells[Y + dy][X + dx])
            {
                    return false;
            }
        }
    }
    
            return true;
        }

void UInventoryWidget::RegisterGrid(const FString& Name, const FVector2D& Pos, const FVector2D& Size, int32 CellsX, int32 CellsY)
{
    FGridArea Area;
    Area.Name = Name;
    Area.Position = Pos;
    Area.Size = Size;
    Area.CellsX = CellsX;
    Area.CellsY = CellsY;
    GridAreas.Add(Area);
}

int32 UInventoryWidget::FindGridAtPoint(const FVector2D& LocalPoint) const
{
	// Corpse loot panel can overlap the player's inventory. When it's open, always give
	// priority to corpse_* areas to avoid drops being routed into the player's pockets.
	if (CorpseLootTarget.IsValid())
	{
		for (int32 i = GridAreas.Num() - 1; i >= 0; --i)
		{
			const FGridArea& Area = GridAreas[i];
			if (!Area.Name.StartsWith(TEXT("corpse_")))
			{
				continue;
			}
			if (LocalPoint.X >= Area.Position.X && LocalPoint.Y >= Area.Position.Y &&
				LocalPoint.X < Area.Position.X + Area.Size.X && LocalPoint.Y < Area.Position.Y + Area.Size.Y)
			{
				return i;
			}
		}
	}

    // Идём с конца, чтобы отдавать приоритет последним зарегистрированным (поверх лежащим) грид‑областям
    for (int32 i = GridAreas.Num() - 1; i >= 0; --i)
    {
        const FGridArea& Area = GridAreas[i];
        if (LocalPoint.X >= Area.Position.X && LocalPoint.Y >= Area.Position.Y &&
            LocalPoint.X < Area.Position.X + Area.Size.X && LocalPoint.Y < Area.Position.Y + Area.Size.Y)
        {
            return i;
        }
    }
    return INDEX_NONE;
}

FVector2D UInventoryWidget::SnapToCellInGrid(int32 GridIndex, const FVector2D& LocalPoint) const
{
    if (!GridAreas.IsValidIndex(GridIndex)) return LocalPoint;
    
    const FGridArea& A = GridAreas[GridIndex];
    const FVector2D CellSize = FVector2D(A.Size.X / A.CellsX, A.Size.Y / A.CellsY);
    const int32 X = FMath::Clamp((int32)FMath::FloorToInt((LocalPoint.X - A.Position.X) / CellSize.X), 0, A.CellsX-1);
    const int32 Y = FMath::Clamp((int32)FMath::FloorToInt((LocalPoint.Y - A.Position.Y) / CellSize.Y), 0, A.CellsY-1);
    return A.Position + FVector2D(X * CellSize.X, Y * CellSize.Y);
}

bool UInventoryWidget::TryAutoPlaceInGrid(int32 GridIndex, int32 SizeX, int32 SizeY, int32& OutCellX, int32& OutCellY) const
{
    if (!GridAreas.IsValidIndex(GridIndex)) return false;
    
    const FGridArea& A = GridAreas[GridIndex];
    for (int32 Y = 0; Y <= A.CellsY - SizeY; ++Y)
    {
        for (int32 X = 0; X <= A.CellsX - SizeX; ++X)
        {
            if (IsAreaFree(GridIndex, X, Y, SizeX, SizeY, nullptr))
            {
                OutCellX = X;
                OutCellY = Y;
                return true;
            }
        }
    }
    return false;
}

bool UInventoryWidget::IsAreaFree(int32 GridIndex, int32 CellX, int32 CellY, int32 SizeX, int32 SizeY, UInventoryItemWidget* Ignore) const
{
    if (!GridAreas.IsValidIndex(GridIndex)) return false;
    const FGridArea& A = GridAreas[GridIndex];
    // Для гридов жилета пока не ведём учёт занятости — разрешаем дроп при попадании в границы
    if (A.Name.StartsWith(TEXT("жилет")))
    {
        return (CellX >= 0 && CellY >= 0 && CellX + SizeX <= A.CellsX && CellY + SizeY <= A.CellsY);
    }
    
    if (CellX < 0 || CellY < 0 || CellX + SizeX > A.CellsX || CellY + SizeY > A.CellsY) return false;
    for (const FPlacedItem& P : Placed)
    {
        if (P.Widget == Ignore) continue;
        if (P.GridIndex != GridIndex) continue;
        const int32 Ax0 = CellX, Ay0 = CellY, Ax1 = CellX + SizeX - 1, Ay1 = CellY + SizeY - 1;
        const int32 Bx0 = P.CellX, By0 = P.CellY, Bx1 = P.CellX + P.SizeX - 1, By1 = P.CellY + P.SizeY - 1;
        const bool bOverlap = !(Ax1 < Bx0 || Bx1 < Ax0 || Ay1 < By0 || By1 < Ay0);
        if (bOverlap) return false;
    }
    return true;
}

void UInventoryWidget::UpsertPlacement(UInventoryItemWidget* Widget, int32 GridIndex, int32 CellX, int32 CellY)
{
    if (!Widget) return;
    int32 SX = Widget->bRotated ? Widget->SizeY : Widget->SizeX;
    int32 SY = Widget->bRotated ? Widget->SizeX : Widget->SizeY;
    for (FPlacedItem& P : Placed)
    {
        if (P.Widget == Widget)
        {
            P.GridIndex = GridIndex; P.CellX = CellX; P.CellY = CellY; P.SizeX = SX; P.SizeY = SY; P.bRotated = Widget->bRotated;
            return;
        }
    }
    FPlacedItem NewP; NewP.Widget=Widget; NewP.GridIndex=GridIndex; NewP.CellX=CellX; NewP.CellY=CellY; NewP.SizeX=SX; NewP.SizeY=SY; NewP.bRotated=Widget->bRotated; Placed.Add(NewP);
}



void UInventoryWidget::CreateVestGrid()
{
    if (VestGrids.Num() > 0)
    {
        DestroyVestGrid();
    }

    // На всякий случай очищаем старые абстрактные области жилета (если они были зарегистрированы ранее),
    // иначе FindGridAtPoint может продолжать возвращать "жилет1" и перехватывать дроп.
    GridAreas.RemoveAll([](const FGridArea& A)
    {
        return A.Name.StartsWith(TEXT("жилет"));
    });
    
    // Размещаем гриды жилета внутри RightPanelRef, чтобы координаты совпадали с hit-test
    UCanvasPanel* RightPanel = RightPanelRef;
    if (!RightPanel)
    {
        return;
    }

    RecomputeUiScale();
    if (!VestStorageHeaderRef && WidgetTree)
    {
        VestStorageHeaderRef = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("VestStorageHeader"));
        VestStorageHeaderRef->SetText(FText::FromString(TEXT("РАЗГРУЗКА")));
        VestStorageHeaderRef->SetColorAndOpacity(FSlateColor(FLinearColor(0.72f, 0.72f, 0.72f, 1.f)));
        RightPanel->AddChildToCanvas(VestStorageHeaderRef);
    }
    if (VestStorageHeaderRef)
    {
        if (UCanvasPanelSlot* HS = Cast<UCanvasPanelSlot>(VestStorageHeaderRef->Slot))
        {
            HS->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
            HS->SetAlignment(FVector2D(0.f, 0.f));
            HS->SetPosition(FVector2D(0.f, ScalePx(BTZInvUILayout::VestBlockTopY)));
            HS->SetSize(FVector2D(ScalePx(420.f), ScalePx(BTZInvUILayout::StorageSubHeaderH)));
            HS->SetZOrder(11);
        }
        VestStorageHeaderRef->SetVisibility(ESlateVisibility::HitTestInvisible);
    }
    
    // Создаем грид жилета в стиле остальных гридов
            auto AddVestLabeledGrid = [&](const TCHAR* Label, float XPos, float YPos, FVector2D GridSize, int32 GridWidth, int32 GridHeight, const TCHAR* SlotLabel = nullptr, bool bShowLabel = true)
    {
        // Слот слева от надписи
        if (SlotLabel)
        {
            UBorder* Slot = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
            Slot->SetBrushColor(FLinearColor(1.f,1.f,1.f,0.05f));
            if (UCanvasPanelSlot* SS = RightPanel->AddChildToCanvas(Slot))
            {
                SS->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                SS->SetAlignment(FVector2D(0.f, 0.f));
                SS->SetPosition(FVector2D(XPos, YPos));
                SS->SetSize(FVector2D(60.f, 60.f));
            }
            
            UTextBlock* SlotText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
            SlotText->SetText(FText::FromString(SlotLabel));
            SlotText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
            SlotText->SetJustification(ETextJustify::Center);
            if (UCanvasPanelSlot* ST = RightPanel->AddChildToCanvas(SlotText))
            {
                ST->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                ST->SetAlignment(FVector2D(0.f, 0.f));
                ST->SetPosition(FVector2D(XPos, YPos));
                ST->SetSize(FVector2D(60.f, 60.f));
            }
        }
        
        // Создаем грид
        const FName GridName(*FString::Printf(TEXT("VestGrid_%s"), Label));
        UCanvasPanel* Grid = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), GridName);
        if (Grid)
        {
            VestGrids.Add(Grid); // Сохраняем ссылку в массив
            VestGridSizes.Add(GridSize); // Сохраняем размер
            
            FVector2D Pos = FVector2D(XPos, YPos);
            if (UCanvasPanelSlot* GS = RightPanel->AddChildToCanvas(Grid))
            {
                GS->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                GS->SetAlignment(FVector2D(0.f, 0.f));
                GS->SetPosition(Pos);
                GS->SetSize(GridSize);
                GS->SetAutoSize(false);
                // Инвертируем порядок отрисовки по вертикали:
                // гриды, расположенные выше (меньший YPos), должны рисоваться поверх нижних.
                // Используем базовое смещение, чтобы гарантировать ZOrder > 0 и не лезть в экстремальные значения.
                const int32 BaseZ = 100;
                const int32 InvertedY = 10000 - static_cast<int32>(YPos);
                GS->SetZOrder(BaseZ + InvertedY);
                // ВАЖНО: для жилета больше НЕ регистрируем эти гриды в GridAreas.
                // Hit-test и дроп для жилета обрабатываются только через геометрию VestGrid_* (bIsVestGrid),
                // чтобы каждый мини‑грид был независимым и не перехватывался абстрактным гридом 6x2.
            }
            
            // Добавляем фон грида (видимый)
            UBorder* GridBackground = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
            if (GridBackground)
            {
                // Единый стиль как у пояса
                GridBackground->SetBrushColor(FLinearColor(1.f,1.f,1.f,0.05f));
                UCanvasPanelSlot* BgSlot = Grid->AddChildToCanvas(GridBackground);
                if (BgSlot)
                {
                    BgSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
                    BgSlot->SetOffsets(FMargin(0.0f));
                }
            }
            
            // Добавляем сетку ячеек
            const int32 CellSize = 60;
            for (int32 Row = 0; Row < GridHeight; ++Row)
            {
                for (int32 Col = 0; Col < GridWidth; ++Col)
                {
                    // Создаем контейнер для ячейки
                    const FName CellName(*FString::Printf(TEXT("VestCell_%s_r%d_c%d"), Label, Row, Col));
                    UCanvasPanel* CellContainer = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), CellName);
                    if (CellContainer)
                    {
                        // Добавляем фон ячейки
                        const FName CellBgName(*FString::Printf(TEXT("VestCellBg_%s_r%d_c%d"), Label, Row, Col));
                        UBorder* CellBackground = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), CellBgName);
                        if (CellBackground)
                        {
                            // Унифицированный стиль как у пояса/рюкзака/карманов
                            CellBackground->SetBrushColor(FLinearColor(1.f,1.f,1.f,0.05f));
                            UCanvasPanelSlot* BgSlot = CellContainer->AddChildToCanvas(CellBackground);
                            if (BgSlot)
                            {
                                BgSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
                                BgSlot->SetOffsets(FMargin(1.0f)); // Отступы для границ
                            }
                        }
                        
                        // Добавляем контейнер в грид
                        UCanvasPanelSlot* CellSlot = Grid->AddChildToCanvas(CellContainer);
                        if (CellSlot)
                        {
                            CellSlot->SetPosition(FVector2D(Col * CellSize, Row * CellSize));
                            CellSlot->SetSize(FVector2D(CellSize, CellSize));
                        }
                    }
                }
            }
            
        }
    };
    
    // Создаем N отдельных гридов жилета. Размеры и смещения (в клетках) берём из экипированного жилета, если заданы.
    const float VestY = ScalePx(BTZInvUILayout::VestGridTopY);
    const float VestXStart = 0.f;
    const int32 GridGapPx = FMath::Max(1, FMath::RoundToInt(ScaledGridGapPx));
    const float Gap = 10.f; // legacy (используется только в старой раскладке/логах, не критично)
    const int32 CellSize = FMath::Max(1, FMath::RoundToInt(ScaledGridCellPx));

    // Пытаемся взять конфигурацию из экипированного жилета (AdditionalGrids + AdditionalGridOffsets).
    // Если пусто — фолбэк на старые 6 мини‑гридов и раскладку "в линию".
    TArray<FIntPoint> GridSizes;
    TArray<FIntPoint> GridOffsetsCells;
    if (APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn()))
    {
        if (UInventoryComponent* Inv = PlayerChar->InventoryComponent)
        {
            if (UEquippableItemData* EquippedVest = Inv->GetEquippedItem(Vest))
            {
                if (EquippedVest->AdditionalGrids.Num() > 0)
                {
                    GridSizes = EquippedVest->AdditionalGrids;
                    GridOffsetsCells = EquippedVest->AdditionalGridOffsets;
                }
            }
        }
    }
    if (GridSizes.Num() == 0)
    {
        GridSizes = {
            FIntPoint(1, 1),
            FIntPoint(1, 1),
            FIntPoint(1, 2),
            FIntPoint(1, 2),
            FIntPoint(1, 1),
            FIntPoint(1, 1)
        };
    }

    // Если оффсеты не заданы или длина не совпадает — раскладываем по умолчанию слева направо
    if (GridOffsetsCells.Num() != GridSizes.Num())
    {
        GridOffsetsCells.SetNum(GridSizes.Num());
        float XCells = 0.f;
        for (int32 i = 0; i < GridSizes.Num(); ++i)
        {
            GridOffsetsCells[i] = FIntPoint(FMath::RoundToInt(XCells), 0);
            const float W = (float)FMath::Max(1, GridSizes[i].X);
            XCells += W; // впритык; реальный зазор добавляется на уровне пикселей (GridGapPx)
        }
    }

    {
        TMap<int32, float> ColStartPx;
        TMap<int32, float> RowStartPx;
        BuildTableLayoutPx(GridSizes, GridOffsetsCells, CellSize, GridGapPx, ColStartPx, RowStartPx);

        // Инвертируем вертикальное расположение мини‑гридов жилета:
        // рассчитываем минимальный и максимальный старт по Y, чтобы затем отзеркалить координаты.
        float MinRowStart = 0.f;
        float MaxRowStart = 0.f;
        bool bHasRowStart = false;
        for (const TPair<int32, float>& Pair : RowStartPx)
        {
            const float V = Pair.Value;
            if (!bHasRowStart)
            {
                MinRowStart = MaxRowStart = V;
                bHasRowStart = true;
            }
            else
            {
                MinRowStart = FMath::Min(MinRowStart, V);
                MaxRowStart = FMath::Max(MaxRowStart, V);
            }
        }
        if (!bHasRowStart)
        {
            MinRowStart = MaxRowStart = 0.f;
        }

        for (int32 i = 0; i < GridSizes.Num(); ++i)
        {
            const FIntPoint G = FIntPoint(FMath::Max(1, GridSizes[i].X), FMath::Max(1, GridSizes[i].Y));
            const FIntPoint Off = GridOffsetsCells.IsValidIndex(i) ? GridOffsetsCells[i] : FIntPoint(0, 0);
            const float X0 = ColStartPx.Contains(Off.X) ? ColStartPx[Off.X] : 0.f;
            const float Y0Raw = RowStartPx.Contains(Off.Y) ? RowStartPx[Off.Y] : 0.f;
            // Зеркалим Y: самый нижний мини‑грид жилета становится верхним и наоборот.
            const float Y0 = (MinRowStart + MaxRowStart) - Y0Raw;
            const float XPos = VestXStart + X0;
            const float YPos = VestY + Y0;
            const FVector2D GridSizePx = FVector2D((float)(G.X * CellSize), (float)(G.Y * CellSize));
            const int32 LabelIdx = i + 1;
            const FString LabelStr = FString::Printf(TEXT("жилет%d"), LabelIdx);
            AddVestLabeledGrid(*LabelStr, XPos, YPos, GridSizePx, G.X, G.Y, nullptr, false);
        }
    }

    // Инициализируем VestOccupiedCells под созданные гриды (динамически)
    VestOccupiedCells.SetNum(GridSizes.Num());
    for (int32 i = 0; i < GridSizes.Num(); ++i)
    {
        const int32 W = FMath::Max(1, GridSizes[i].X);
        const int32 H = FMath::Max(1, GridSizes[i].Y);
        VestOccupiedCells[i].SetNum(H);
        for (int32 r = 0; r < H; ++r)
        {
            VestOccupiedCells[i][r].SetNum(W);
            for (int32 c = 0; c < W; ++c)
            {
                VestOccupiedCells[i][r][c] = false;
            }
        }
    }
    
    // Проверяем, что гриды создались
}


void UInventoryWidget::DestroyVestGrid()
{
    // Удаляем все гриды жилета
    for (int32 GridIdx = 0; GridIdx < VestGrids.Num(); ++GridIdx)
    {
        UCanvasPanel* Grid = VestGrids[GridIdx];
        if (Grid)
        {
            // Сначала очищаем всех детей грида
            Grid->ClearChildren();
            // Очищаем все виджеты предметов из этого грида
            for (auto& Pair : ItemToWidget)
            {
                if (Pair.Value && Pair.Value->bIsStaticEquipmentSlot == false)
                {
                    UCanvasPanel* ParentPanel = Cast<UCanvasPanel>(Pair.Value->GetParent());
                    if (ParentPanel == Grid)
                    {
                        Pair.Value->RemoveFromParent();
                    }
                }
            }
            
            // Принудительно удаляем грид
            Grid->RemoveFromParent();
        }
    }
    
    VestGrids.Empty();
    VestGridSizes.Empty();
    
    // Очищаем занятые ячейки гридов жилета
    VestOccupiedCells.Empty();
    
    // Дополнительно: проходим по RightPanelRef и удаляем любые оставшиеся VestGrid*
    if (RightPanelRef)
    {
        if (VestStorageHeaderRef)
        {
            RightPanelRef->RemoveChild(VestStorageHeaderRef);
            VestStorageHeaderRef = nullptr;
        }
        TArray<UWidget*> ToRemove;
        const int32 Count = RightPanelRef->GetChildrenCount();
        for (int32 i = 0; i < Count; ++i)
        {
            if (UWidget* Child = RightPanelRef->GetChildAt(i))
            {
                if (Child->GetName().StartsWith(TEXT("VestGrid_")))
                {
                    ToRemove.Add(Child);
                }
            }
        }
        for (UWidget* W : ToRemove)
        {
            RightPanelRef->RemoveChild(W);
        }
    }
    
}

void UInventoryWidget::DestroyArmorModGrids()
{
    for (UCanvasPanel* Grid : ArmorModGrids)
    {
        if (Grid)
        {
            Grid->ClearChildren();
            for (auto& Pair : ItemToWidget)
            {
                if (Pair.Value && !Pair.Value->bIsStaticEquipmentSlot)
                {
                    if (Cast<UCanvasPanel>(Pair.Value->GetParent()) == Grid)
                    {
                        Pair.Value->RemoveFromParent();
                    }
                }
            }
            Grid->RemoveFromParent();
        }
    }
    ArmorModGrids.Empty();
    ArmorModGridSizes.Empty();
    ArmorModGridModData.Empty();
    ArmorModGridMiniIndices.Empty();
    if (RightPanelRef)
    {
        TArray<UWidget*> ToRemove;
        for (int32 i = 0; i < RightPanelRef->GetChildrenCount(); ++i)
        {
            if (UWidget* W = RightPanelRef->GetChildAt(i))
            {
                if (W->GetName().StartsWith(TEXT("ArmorModGrid_")))
                    ToRemove.Add(W);
            }
        }
        for (UWidget* W : ToRemove)
            RightPanelRef->RemoveChild(W);
    }
}

void UInventoryWidget::CreateArmorModGrids()
{
    if (ArmorModGrids.Num() > 0)
        DestroyArmorModGrids();

    APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
    if (!PlayerChar || !PlayerChar->InventoryComponent || !RightPanelRef)
        return;

    UEquippableItemData* EquippedArmor = Cast<UEquippableItemData>(PlayerChar->InventoryComponent->GetEquippedItem(Armor));
    if (!EquippedArmor)
        return;

    RecomputeUiScale();
    const float VestY = ScalePx(BTZInvUILayout::VestGridTopY);
    const float VestXStart = 0.f;
    const int32 CellSize = FMath::Max(1, FMath::RoundToInt(ScaledGridCellPx));
    const int32 GridGapPx = FMath::Max(1, FMath::RoundToInt(ScaledGridGapPx));

    float XPos = VestXStart;
    if (VestGrids.Num() > 0 && VestGridSizes.Num() > 0)
    {
        for (const FVector2D& Sz : VestGridSizes)
            XPos += Sz.X + GridGapPx;
    }
    const float ArmorModsBaseX = XPos;

    // Собираем список модов с хранилищем и их позицией на сетке, чтобы разместить мини‑гриды в порядке, зависящем от CellY/CellX
    struct FArmorModForGrid
    {
        UEquipModBaseItemData* ModData = nullptr;
        int32 CellX = 0;
        int32 CellY = 0;
    };

    TArray<FArmorModForGrid> ModsForGrids;
    ModsForGrids.Reserve(EquippedArmor->InstalledMods.Num());

    for (const FInstalledArmorMod& Inst : EquippedArmor->InstalledMods)
    {
        UEquipModBaseItemData* ModData = Inst.ModItemData ? Cast<UEquipModBaseItemData>(Inst.ModItemData) : nullptr;
        if (!ModData || !ModData->bHasAdditionalStorage)
            continue;

        FArmorModForGrid Entry;
        Entry.ModData = ModData;
        Entry.CellX = Inst.CellX;
        Entry.CellY = Inst.CellY;
        ModsForGrids.Add(Entry);
    }

    // Сортируем по строке, затем по столбцу сетки модов:
    // если один мод стоит выше другого на сетке (меньший CellY), он идёт раньше.
    ModsForGrids.Sort([](const FArmorModForGrid& A, const FArmorModForGrid& B)
    {
        if (A.CellY != B.CellY)
        {
            return A.CellY < B.CellY;
        }
        return A.CellX < B.CellX;
    });

    // Строим сжатые ранги по CellY для модов: порядок "выше/ниже" берём из CellY,
    // но затем используем только ранги 0..N-1, чтобы рисовать моды плотной вертикальной колонкой
    // без дыр, независимо от конкретных значений CellY.
    TArray<int32> DistinctCellYs;
    DistinctCellYs.Reserve(ModsForGrids.Num());
    for (const FArmorModForGrid& Entry : ModsForGrids)
    {
        DistinctCellYs.AddUnique(Entry.CellY);
    }
    DistinctCellYs.Sort();

    TMap<int32, int32> CellYToRank;
    for (int32 Index = 0; Index < DistinctCellYs.Num(); ++Index)
    {
        // Инвертируем порядок: больший CellY (ниже на броне) получает меньший ранг,
        // чтобы визуально располагаться выше в 2D‑представлении.
        const int32 CellY = DistinctCellYs[Index];
        const int32 InvertedRank = (DistinctCellYs.Num() - 1) - Index;
        CellYToRank.Add(CellY, InvertedRank);
    }

    // Для отображения используем "сжатые" визуальные строки модов по CellY:
    // моды с меньшим CellY идут в более верхних строках (ранг 0,1,2,...),
    // при этом расстояние между строками фиксированное и не зависит от разницы в CellY.
    TMap<int32, float> ModRowToNextX;
    for (int32 RankIdx = 0; RankIdx < DistinctCellYs.Num(); ++RankIdx)
    {
        ModRowToNextX.Add(RankIdx, ArmorModsBaseX);
    }

    // Прямоугольники уже размещённых мини‑гридов для проверки наложения (в координатах канваса).
    TArray<FBox2D> PlacedMiniGridRects;
    const float StepY = (float)(CellSize + GridGapPx);

    // Для каждого мода из отсортированного списка создаём его мини‑гриды
    for (const FArmorModForGrid& ModEntry : ModsForGrids)
    {
        UEquipModBaseItemData* ModData = ModEntry.ModData;
        if (!ModData)
        {
            continue;
        }

        TArray<FIntPoint> GridSizes = ModData->AdditionalGrids;
        TArray<FIntPoint> GridOffsetsCells = ModData->AdditionalGridOffsets;
        if (GridSizes.Num() == 0)
        {
            GridSizes.Add(FIntPoint(1, 1));
        }
        if (GridOffsetsCells.Num() != GridSizes.Num())
        {
            GridOffsetsCells.SetNum(GridSizes.Num());
            float XCells = 0.f;
            for (int32 i = 0; i < GridSizes.Num(); ++i)
            {
                GridOffsetsCells[i] = FIntPoint(FMath::RoundToInt(XCells), 0);
                XCells += (float)FMath::Max(1, GridSizes[i].X);
            }
        }

        TMap<int32, float> ColStartPx;
        TMap<int32, float> RowStartPx;
        BuildTableLayoutPx(GridSizes, GridOffsetsCells, CellSize, GridGapPx, ColStartPx, RowStartPx);

        // Вертикальное положение мини‑гридов внутри одного мода берём напрямую из Off.Y
        // (индекса строки в сетке модов), но "сжимаем" эти значения в ранги 0..N-1
        // и рисуем строки друг над другом с фиксированным интервалом, без дыр.
        TSet<int32> DistinctRowIndicesSet;
        for (const FIntPoint& Off : GridOffsetsCells)
        {
            DistinctRowIndicesSet.Add(Off.Y);
        }
        TArray<int32> DistinctRowIndices = DistinctRowIndicesSet.Array();
        DistinctRowIndices.Sort(); // меньший Off.Y = "выше" на сетке

        // Карта: исходный Off.Y -> сжатый ранг 0..N-1
        TMap<int32, int32> RowIndexToRank;
        for (int32 RankIdx = 0; RankIdx < DistinctRowIndices.Num(); ++RankIdx)
        {
            // Инвертируем порядок строк внутри мода: больший Off.Y (ниже на сетке)
            // получает меньший ранг, чтобы визуально быть выше.
            const int32 RowIndex = DistinctRowIndices[RankIdx];
            const int32 InvertedRank = (DistinctRowIndices.Num() - 1) - RankIdx;
            RowIndexToRank.Add(RowIndex, InvertedRank);
        }
        // Для каждого ранга (строки) храним текущий X‑оффсет,
        // чтобы новые мини‑гриды в этой строке шли от начала строки подряд.
        TMap<int32, float> RowRankToNextX;
        for (const int32 RowIndex : DistinctRowIndices)
        {
            const int32 CompactRank = RowIndexToRank.Contains(RowIndex) ? RowIndexToRank[RowIndex] : 0;
            RowRankToNextX.FindOrAdd(CompactRank) = 0.f;
        }

        // Дополнительно вычисляем "реальную" высоту каждой строки в клетках,
        // чтобы строки с высокими (2‑клеточными по вертикали) мини‑гридами
        // подталкивали нижние строки ниже и не было наложения.
        TArray<int32> RowMaxHeightCells;
        RowMaxHeightCells.SetNumZeroed(DistinctRowIndices.Num());
        for (int32 GridIdx = 0; GridIdx < GridSizes.Num(); ++GridIdx)
        {
            const FIntPoint Off = GridOffsetsCells.IsValidIndex(GridIdx) ? GridOffsetsCells[GridIdx] : FIntPoint(0, 0);
            const int32* RankPtr = RowIndexToRank.Find(Off.Y);
            const int32 RowRank = RankPtr ? *RankPtr : 0;
            if (!RowMaxHeightCells.IsValidIndex(RowRank))
            {
                continue;
            }
            const FIntPoint GSize = FIntPoint(FMath::Max(1, GridSizes[GridIdx].X), FMath::Max(1, GridSizes[GridIdx].Y));
            RowMaxHeightCells[RowRank] = FMath::Max(RowMaxHeightCells[RowRank], GSize.Y);
        }

        // Строим базовый Y для каждой строки как накопленную сумму высот
        // предыдущих строк плюс стандартный отступ между строками.
        TArray<float> RowBaseY;
        RowBaseY.SetNumZeroed(DistinctRowIndices.Num());
        const float RowGapPx = (float)GridGapPx;
        for (int32 Rank = 1; Rank < RowBaseY.Num(); ++Rank)
        {
            const int32 PrevHeightCells = FMath::Max(1, RowMaxHeightCells[Rank - 1]);
            const float PrevHeightPx = (float)PrevHeightCells * (float)CellSize;
            RowBaseY[Rank] = RowBaseY[Rank - 1] + PrevHeightPx + RowGapPx;
        }

        // Вычисляем общую ширину модуля, чтобы сдвинуть X‑оффсет для соответствующей строки.
        // Вертикальное расположение модов берём из CellY, но через сжатый ранг:
        // моды идут один над другим с одинаковым интервалом, без дыр по CellY.
        float MaxLocalX = 0.f;
        const int32* BaseRankPtr = CellYToRank.Find(ModEntry.CellY);
        const int32 BaseRank = BaseRankPtr ? *BaseRankPtr : 0;
        // Ранг по CellY напрямую задаёт визуальную строку (0,1,2,...):
        // чем выше мод на сетке (меньший CellY), тем меньше VisualRow.
        const int32 VisualRow = FMath::Max(0, BaseRank);
        const float ModYOffsetPx = (float)VisualRow * (CellSize + GridGapPx);
        float* RowNextXPtr = ModRowToNextX.Find(VisualRow);
        float ModBaseX = RowNextXPtr ? *RowNextXPtr : ArmorModsBaseX;
        const float StandardStepY = (float)CellSize + (float)GridGapPx; // используется для локального Y внутри строки

        // Строим порядок обхода мини‑гридов внутри мода: сначала по "строке" (RowRank),
        // затем по их исходному Off.X, чтобы после сжатия слева направо верхние
        // одноклеточные гриды действительно оказывались слева.
        TArray<int32> GridOrder;
        GridOrder.SetNum(GridSizes.Num());
        for (int32 i = 0; i < GridSizes.Num(); ++i)
        {
            GridOrder[i] = i;
        }
        GridOrder.Sort([&](int32 A, int32 B)
        {
            const FIntPoint OffA = GridOffsetsCells.IsValidIndex(A) ? GridOffsetsCells[A] : FIntPoint(0, 0);
            const FIntPoint OffB = GridOffsetsCells.IsValidIndex(B) ? GridOffsetsCells[B] : FIntPoint(0, 0);
            const int32 RowRankA = RowIndexToRank.Contains(OffA.Y) ? RowIndexToRank[OffA.Y] : 0;
            const int32 RowRankB = RowIndexToRank.Contains(OffB.Y) ? RowIndexToRank[OffB.Y] : 0;
            if (RowRankA != RowRankB)
            {
                // Сначала обрабатываем более нижние (больший RowRank),
                // чтобы при проверке наложения сдвигался именно верхний грид.
                return RowRankA > RowRankB;
            }

            // Внутри строки идём по Off.X справа налево:
            // чем больше Off.X в исходной сетке, тем раньше мини‑грид
            // будет отрендерен и тем левее он окажется после упаковки.
            return OffA.X > OffB.X;
        });

        // Сначала считаем все мини‑гриды мода и их позиции. Если есть наложение,
        // будем смещать вверх ВЕСЬ мод целиком (все его мини‑гриды вместе).
        struct FPendingMiniGrid
        {
            int32 MiniIndex = 0;
            FIntPoint Cells = FIntPoint(1, 1);
            FVector2D SizePx = FVector2D(0.f, 0.f);
            FVector2D Pos = FVector2D(0.f, 0.f);
        };

        TArray<FPendingMiniGrid> PendingMiniGrids;
        PendingMiniGrids.Reserve(GridSizes.Num());

        for (int32 OrderIdx = 0; OrderIdx < GridOrder.Num(); ++OrderIdx)
        {
            const int32 GridIdx = GridOrder[OrderIdx];
            const FIntPoint G = FIntPoint(FMath::Max(1, GridSizes[GridIdx].X), FMath::Max(1, GridSizes[GridIdx].Y));
            const FIntPoint Off = GridOffsetsCells.IsValidIndex(GridIdx) ? GridOffsetsCells[GridIdx] : FIntPoint(0, 0);

            // Берём "сжатый" ранг ряда для вертикали
            const int32 RowRank = RowIndexToRank.Contains(Off.Y) ? RowIndexToRank[Off.Y] : 0;
            const float Y0 = RowBaseY.IsValidIndex(RowRank) ? RowBaseY[RowRank] : 0.f;

            // Горизонтально внутри строки начинаем от X=0 и сдвигаем каждый
            // следующий мини‑грид в этой строке на ширину предыдущих + стандартный интервал.
            float* NextXPtr = RowRankToNextX.Find(RowRank);
            float X0 = NextXPtr ? *NextXPtr : 0.f;
            const FVector2D GridSizePx((float)(G.X * CellSize), (float)(G.Y * CellSize));

            // Обновляем "хвост" строки и общую ширину модуля
            const float NewNextX = X0 + GridSizePx.X + (float)GridGapPx;
            if (NextXPtr)
            {
                *NextXPtr = NewNextX;
            }
            else
            {
                RowRankToNextX.Add(RowRank, NewNextX);
            }
            MaxLocalX = FMath::Max(MaxLocalX, NewNextX);

            // Запоминаем размещение мини‑грида (без финального ModShiftY)
            FPendingMiniGrid P;
            P.MiniIndex = GridIdx;
            P.Cells = G;
            P.SizePx = GridSizePx;
            P.Pos = FVector2D(ModBaseX + X0, VestY + ModYOffsetPx + Y0);
            PendingMiniGrids.Add(P);
        }

        // Разрешаем наложение: смещаем ВЕРХНИЙ мод вверх на 1 шаг (StepY) всем блоком.
        float ModShiftY = 0.f;
        int32 OverlapSafetyIters = 0;
        for (;;)
        {
            bool bAnyOverlap = false;
            float MaxRequiredUp = 0.f; // сколько пикселей надо поднять (положительное число)

            for (const FPendingMiniGrid& P : PendingMiniGrids)
            {
                const float PosX = P.Pos.X;
                const float PosY = P.Pos.Y + ModShiftY;
                const float CurMaxX = PosX + P.SizePx.X;
                const float CurMaxY = PosY + P.SizePx.Y;

                for (const FBox2D& R : PlacedMiniGridRects)
                {
                    if (CurMaxX > R.Min.X && PosX < R.Max.X && CurMaxY > R.Min.Y && PosY < R.Max.Y)
                    {
                        bAnyOverlap = true;

                        // Чтобы уйти вверх, нам нужно, чтобы CurMaxY <= R.Min.Y
                        // => (PosY + SizeY) <= R.Min.Y
                        const float DeltaUpPx = (CurMaxY - R.Min.Y);
                        MaxRequiredUp = FMath::Max(MaxRequiredUp, DeltaUpPx);
                    }
                }
            }

            if (!bAnyOverlap)
            {
                break;
            }

            const int32 Steps = FMath::Max(1, FMath::FloorToInt(MaxRequiredUp / StepY) + 1);
            ModShiftY -= (float)Steps * StepY;

            if (++OverlapSafetyIters > 2000)
            {
                break;
            }
        }

        // После финального ModShiftY создаём виджеты и добавляем прямоугольники в общий список
        for (const FPendingMiniGrid& P : PendingMiniGrids)
        {
            const FVector2D FinalPos(P.Pos.X, P.Pos.Y + ModShiftY);

            const FName GridName(*FString::Printf(TEXT("ArmorModGrid_%d_%d"), ArmorModGrids.Num(), P.MiniIndex));
            UCanvasPanel* Grid = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), GridName);
            if (!Grid)
            {
                continue;
            }

            ArmorModGrids.Add(Grid);
            ArmorModGridSizes.Add(P.SizePx);
            ArmorModGridModData.Add(ModData);
            ArmorModGridMiniIndices.Add(P.MiniIndex);

            PlacedMiniGridRects.Add(FBox2D(FinalPos, FinalPos + P.SizePx));

            if (UCanvasPanelSlot* GS = RightPanelRef->AddChildToCanvas(Grid))
            {
                GS->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                GS->SetAlignment(FVector2D(0.f, 0.f));
                GS->SetPosition(FinalPos);
                GS->SetSize(P.SizePx);
                GS->SetZOrder(5);
            }

            if (UBorder* GridBackground = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass()))
            {
                GridBackground->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.05f));
                if (UCanvasPanelSlot* BgSlot = Grid->AddChildToCanvas(GridBackground))
                {
                    BgSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
                    BgSlot->SetOffsets(FMargin(0.f));
                }
            }

            for (int32 Row = 0; Row < P.Cells.Y; ++Row)
            {
                for (int32 Col = 0; Col < P.Cells.X; ++Col)
                {
                    UCanvasPanel* CellContainer = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
                    if (CellContainer)
                    {
                        UBorder* CellBg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
                        if (CellBg)
                        {
                            CellBg->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.05f));
                            if (UCanvasPanelSlot* BgSlot = CellContainer->AddChildToCanvas(CellBg))
                            {
                                BgSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
                                BgSlot->SetOffsets(FMargin(1.f));
                            }
                        }
                        if (UCanvasPanelSlot* CellSlot = Grid->AddChildToCanvas(CellContainer))
                        {
                            CellSlot->SetPosition(FVector2D(Col * CellSize, Row * CellSize));
                            CellSlot->SetSize(FVector2D((float)CellSize, (float)CellSize));
                        }
                    }
                }
            }
        }

        // Обновляем X‑оффсет выбранной строки для следующего мода в этой строке.
        const float NewRowNextX = ModBaseX + MaxLocalX;
        if (RowNextXPtr)
        {
            *RowNextXPtr = NewRowNextX;
        }
        else
        {
            ModRowToNextX.Add(VisualRow, NewRowNextX);
        }
    }
}

void UInventoryWidget::UpdateArmorModGrids()
{
    static bool bInsideArmorModUpdate = false;
    if (bInsideArmorModUpdate)
    {
        return;
    }

    if (ArmorModGrids.Num() == 0 || ArmorModGridModData.Num() != ArmorModGrids.Num() || ArmorModGridMiniIndices.Num() != ArmorModGrids.Num())
        return;

    APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
    if (!PlayerChar)
        return;

    RecomputeUiScale();
    const float CellSize = ScaledGridCellPx;

    bInsideArmorModUpdate = true;

    for (int32 GridIdx = 0; GridIdx < ArmorModGrids.Num(); ++GridIdx)
    {
        UEquipModBaseItemData* ModData = ArmorModGridModData[GridIdx];
        UCanvasPanel* Grid = ArmorModGrids[GridIdx];
        if (!ModData || !Grid)
            continue;

        for (UWidget* W : Grid->GetAllChildren())
        {
            if (UInventoryItemWidget* IW = Cast<UInventoryItemWidget>(W))
            {
                if (IW->ItemData)
                    ItemToWidget.Remove(IW->ItemData);
                W->RemoveFromParent();
            }
        }
    }

    for (int32 GridIdx = 0; GridIdx < ArmorModGrids.Num(); ++GridIdx)
    {
        UEquipModBaseItemData* ModData = ArmorModGridModData[GridIdx];
        UCanvasPanel* Grid = ArmorModGrids[GridIdx];
        const int32 MiniIndex = ArmorModGridMiniIndices.IsValidIndex(GridIdx) ? ArmorModGridMiniIndices[GridIdx] : 0;
        if (!ModData || !Grid)
            continue;

        for (UInventoryItemData* Data : ModData->PersistentStorage)
        {
            if (!Data) continue;
            int32 ItemGridIdx = INDEX_NONE;
            FIntPoint LocalCell(0, 0);
            if (!GetEquipModPlacement(ModData, Data, ItemGridIdx, LocalCell))
                continue;
            if (ItemGridIdx != MiniIndex)
                continue;
            const FIntPoint GridSize = EquipModMiniGridSizeByIndex(ModData, MiniIndex);
            bool bRot = false;
            GetEquipModRotation(ModData, Data, bRot);
            const int32 SX = bRot ? FMath::Max(1, Data->SizeInCellsY) : FMath::Max(1, Data->SizeInCellsX);
            const int32 SY = bRot ? FMath::Max(1, Data->SizeInCellsX) : FMath::Max(1, Data->SizeInCellsY);

            UInventoryItemWidget* ItemWidget = WidgetTree->ConstructWidget<UInventoryItemWidget>(UInventoryItemWidget::StaticClass());
            if (ItemWidget)
            {
                ItemWidget->bRotated = bRot;
                ItemWidget->Init(Data, Data->Icon, FVector2D(CellSize, CellSize));
                if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Grid->AddChildToCanvas(ItemWidget)))
                {
                    CanvasSlot->SetAnchors(FAnchors(0, 0, 0, 0));
                    CanvasSlot->SetAlignment(FVector2D(0, 0));
                    CanvasSlot->SetPosition(FVector2D(LocalCell.X * CellSize, LocalCell.Y * CellSize));
                    CanvasSlot->SetSize(FVector2D(SX * CellSize, SY * CellSize));
                }
                ItemToWidget.Add(Data, ItemWidget);
            }
        }
    }

    bInsideArmorModUpdate = false;
}

void UInventoryWidget::DestroyBeltGrid()
{
    for (UCanvasPanel* Grid : BeltGrids)
    {
        if (!Grid) continue;
        Grid->ClearChildren();
        for (auto& Pair : ItemToWidget)
        {
            if (Pair.Value && !Pair.Value->bIsStaticEquipmentSlot)
            {
                if (Cast<UCanvasPanel>(Pair.Value->GetParent()) == Grid)
                {
                    Pair.Value->RemoveFromParent();
                }
            }
        }
        Grid->RemoveFromParent();
    }
    BeltGrids.Empty();
    BeltGridSizes.Empty();
    CachedBeltLayoutHash = 0;
    CachedBeltSectionTopY = -1.f;

    if (RightPanelRef)
    {
        TArray<UWidget*> ToRemove;
        for (int32 i = 0; i < RightPanelRef->GetChildrenCount(); ++i)
        {
            if (UWidget* Child = RightPanelRef->GetChildAt(i))
            {
                if (Child->GetName().StartsWith(TEXT("BeltGrid_")))
                {
                    ToRemove.Add(Child);
                }
            }
        }
        for (UWidget* W : ToRemove)
        {
            RightPanelRef->RemoveChild(W);
        }
    }
}

void UInventoryWidget::CreateBeltGrid()
{
    if (BeltGrids.Num() > 0)
    {
        DestroyBeltGrid();
    }

    UCanvasPanel* RightPanel = RightPanelRef;
    if (!RightPanel || !WidgetTree)
    {
        return;
    }

    RecomputeUiScale();
    const FVector2D BeltLayout = ComputeRightPanelBeltLayoutY();
    const float BeltY = BeltLayout.Y;
    const float BeltXStart = 0.f;
    const int32 GridGapPx = FMath::Max(1, FMath::RoundToInt(ScaledGridGapPx));
    const int32 CellSize = FMath::Max(1, FMath::RoundToInt(ScaledGridCellPx));

    TArray<FIntPoint> GridSizes;
    TArray<FIntPoint> GridOffsetsCells;
    if (APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn()))
    {
        if (UInventoryComponent* Inv = PlayerChar->InventoryComponent)
        {
            if (UEquippableItemData* EquippedBelt = Inv->GetEquippedItem(Belt))
            {
                if (EquippedBelt->AdditionalGrids.Num() > 0)
                {
                    GridSizes = EquippedBelt->AdditionalGrids;
                    GridOffsetsCells = EquippedBelt->AdditionalGridOffsets;
                }
                else if (EquippedBelt->bHasAdditionalStorage)
                {
                    const int32 GX = FMath::Max(1, EquippedBelt->AdditionalGridSize.X);
                    const int32 GY = FMath::Max(1, EquippedBelt->AdditionalGridSize.Y);
                    GridSizes = { FIntPoint(GX, GY) };
                    GridOffsetsCells = { FIntPoint(0, 0) };
                }
            }
        }
    }
    if (GridSizes.Num() == 0)
    {
        return;
    }
    if (GridOffsetsCells.Num() != GridSizes.Num())
    {
        GridOffsetsCells.SetNum(GridSizes.Num());
        float XCells = 0.f;
        for (int32 i = 0; i < GridSizes.Num(); ++i)
        {
            GridOffsetsCells[i] = FIntPoint(FMath::RoundToInt(XCells), 0);
            XCells += (float)FMath::Max(1, GridSizes[i].X);
        }
    }

    TMap<int32, float> ColStartPx;
    TMap<int32, float> RowStartPx;
    BuildTableLayoutPx(GridSizes, GridOffsetsCells, (float)CellSize, (float)GridGapPx, ColStartPx, RowStartPx);

    for (int32 i = 0; i < GridSizes.Num(); ++i)
    {
        const FIntPoint G(FMath::Max(1, GridSizes[i].X), FMath::Max(1, GridSizes[i].Y));
        const FIntPoint Off = GridOffsetsCells.IsValidIndex(i) ? GridOffsetsCells[i] : FIntPoint(0, 0);
        const float X0 = ColStartPx.Contains(Off.X) ? ColStartPx[Off.X] : 0.f;
        const float Y0 = RowStartPx.Contains(Off.Y) ? RowStartPx[Off.Y] : 0.f;
        const float XPos = BeltXStart + X0;
        const float YPos = BeltY + Y0;
        const FVector2D GridSizePx((float)(G.X * CellSize), (float)(G.Y * CellSize));

        const FString LabelStr = FString::Printf(TEXT("пояс%d"), i + 1);
        const FName GridName(*FString::Printf(TEXT("BeltGrid_%s"), *LabelStr));
        UCanvasPanel* Grid = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), GridName);
        if (!Grid) continue;

        BeltGrids.Add(Grid);
        BeltGridSizes.Add(GridSizePx);

        if (UCanvasPanelSlot* GS = RightPanel->AddChildToCanvas(Grid))
        {
            GS->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
            GS->SetAlignment(FVector2D(0.f, 0.f));
            GS->SetPosition(FVector2D(XPos, YPos));
            GS->SetSize(GridSizePx);
            GS->SetAutoSize(false);
            GS->SetZOrder(8);
        }

        if (UBorder* GridBackground = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass()))
        {
            GridBackground->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.05f));
            if (UCanvasPanelSlot* BgSlot = Grid->AddChildToCanvas(GridBackground))
            {
                BgSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
                BgSlot->SetOffsets(FMargin(0.f));
            }
        }

        for (int32 Row = 0; Row < G.Y; ++Row)
        {
            for (int32 Col = 0; Col < G.X; ++Col)
            {
                UCanvasPanel* CellContainer = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
                if (!CellContainer) continue;
                if (UBorder* CellBg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass()))
                {
                    CellBg->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.05f));
                    if (UCanvasPanelSlot* BgSlot = CellContainer->AddChildToCanvas(CellBg))
                    {
                        BgSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
                        BgSlot->SetOffsets(FMargin(1.f));
                    }
                }
                if (UCanvasPanelSlot* CellSlot = Grid->AddChildToCanvas(CellContainer))
                {
                    CellSlot->SetPosition(FVector2D(Col * CellSize, Row * CellSize));
                    CellSlot->SetSize(FVector2D((float)CellSize, (float)CellSize));
                }
            }
        }
    }
}

void UInventoryWidget::DestroyBeltModGrids()
{
    for (UCanvasPanel* Grid : BeltModGrids)
    {
        if (!Grid) continue;
        Grid->ClearChildren();
        for (auto& Pair : ItemToWidget)
        {
            if (Pair.Value && !Pair.Value->bIsStaticEquipmentSlot)
            {
                if (Cast<UCanvasPanel>(Pair.Value->GetParent()) == Grid)
                {
                    Pair.Value->RemoveFromParent();
                }
            }
        }
        Grid->RemoveFromParent();
    }
    BeltModGrids.Empty();
    BeltModGridSizes.Empty();
    BeltModGridModData.Empty();
    BeltModGridMiniIndices.Empty();

    if (RightPanelRef)
    {
        TArray<UWidget*> ToRemove;
        for (int32 i = 0; i < RightPanelRef->GetChildrenCount(); ++i)
        {
            if (UWidget* W = RightPanelRef->GetChildAt(i))
            {
                if (W->GetName().StartsWith(TEXT("BeltModGrid_")))
                {
                    ToRemove.Add(W);
                }
            }
        }
        for (UWidget* W : ToRemove)
        {
            RightPanelRef->RemoveChild(W);
        }
    }
}

void UInventoryWidget::CreateBeltModGrids()
{
    if (BeltModGrids.Num() > 0)
    {
        DestroyBeltModGrids();
    }

    APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
    if (!PlayerChar || !PlayerChar->InventoryComponent || !RightPanelRef)
    {
        return;
    }

    UEquippableItemData* EquippedBelt = Cast<UEquippableItemData>(PlayerChar->InventoryComponent->GetEquippedItem(Belt));
    if (!EquippedBelt)
    {
        return;
    }

    RecomputeUiScale();
    const FVector2D BeltLayout = ComputeRightPanelBeltLayoutY();
    const float BeltY = BeltLayout.Y;
    const int32 CellSize = FMath::Max(1, FMath::RoundToInt(ScaledGridCellPx));
    const int32 GridGapPx = FMath::Max(1, FMath::RoundToInt(ScaledGridGapPx));

    float ModsBaseX = 0.f;
    for (const FVector2D& Sz : BeltGridSizes)
    {
        ModsBaseX += Sz.X + GridGapPx;
    }

    float ModBlockY = BeltY;
    for (const FInstalledArmorMod& Inst : EquippedBelt->InstalledMods)
    {
        UEquipModBaseItemData* ModData = Inst.ModItemData ? Cast<UEquipModBaseItemData>(Inst.ModItemData) : nullptr;
        if (!ModData || !ModData->bHasAdditionalStorage)
        {
            continue;
        }

        TArray<FIntPoint> GridSizes = ModData->AdditionalGrids;
        TArray<FIntPoint> GridOffsetsCells = ModData->AdditionalGridOffsets;
        if (GridSizes.Num() == 0)
        {
            GridSizes.Add(FIntPoint(1, 1));
        }
        if (GridOffsetsCells.Num() != GridSizes.Num())
        {
            GridOffsetsCells.SetNum(GridSizes.Num());
            float XCells = 0.f;
            for (int32 i = 0; i < GridSizes.Num(); ++i)
            {
                GridOffsetsCells[i] = FIntPoint(FMath::RoundToInt(XCells), 0);
                XCells += (float)FMath::Max(1, GridSizes[i].X);
            }
        }

        TMap<int32, float> ColStartPx;
        TMap<int32, float> RowStartPx;
        BuildTableLayoutPx(GridSizes, GridOffsetsCells, (float)CellSize, (float)GridGapPx, ColStartPx, RowStartPx);

        float LocalBottom = 0.f;
        for (int32 i = 0; i < GridSizes.Num(); ++i)
        {
            const FIntPoint G(FMath::Max(1, GridSizes[i].X), FMath::Max(1, GridSizes[i].Y));
            const FIntPoint Off = GridOffsetsCells.IsValidIndex(i) ? GridOffsetsCells[i] : FIntPoint(0, 0);
            const float X0 = ColStartPx.Contains(Off.X) ? ColStartPx[Off.X] : 0.f;
            const float Y0 = RowStartPx.Contains(Off.Y) ? RowStartPx[Off.Y] : 0.f;
            const FVector2D GridSizePx((float)(G.X * CellSize), (float)(G.Y * CellSize));
            const FVector2D Pos(ModsBaseX + X0, ModBlockY + Y0);
            LocalBottom = FMath::Max(LocalBottom, Y0 + GridSizePx.Y);

            const FName GridName(*FString::Printf(TEXT("BeltModGrid_%d_%d"), BeltModGrids.Num(), i));
            UCanvasPanel* Grid = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), GridName);
            if (!Grid) continue;

            BeltModGrids.Add(Grid);
            BeltModGridSizes.Add(GridSizePx);
            BeltModGridModData.Add(ModData);
            BeltModGridMiniIndices.Add(i);

            if (UCanvasPanelSlot* GS = RightPanelRef->AddChildToCanvas(Grid))
            {
                GS->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                GS->SetAlignment(FVector2D(0.f, 0.f));
                GS->SetPosition(Pos);
                GS->SetSize(GridSizePx);
                GS->SetZOrder(9);
            }

            if (UBorder* GridBackground = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass()))
            {
                GridBackground->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.05f));
                if (UCanvasPanelSlot* BgSlot = Grid->AddChildToCanvas(GridBackground))
                {
                    BgSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
                    BgSlot->SetOffsets(FMargin(0.f));
                }
            }

            for (int32 Row = 0; Row < G.Y; ++Row)
            {
                for (int32 Col = 0; Col < G.X; ++Col)
                {
                    UCanvasPanel* CellContainer = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
                    if (!CellContainer) continue;
                    if (UBorder* CellBg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass()))
                    {
                        CellBg->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.05f));
                        if (UCanvasPanelSlot* BgSlot = CellContainer->AddChildToCanvas(CellBg))
                        {
                            BgSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
                            BgSlot->SetOffsets(FMargin(1.f));
                        }
                    }
                    if (UCanvasPanelSlot* CellSlot = Grid->AddChildToCanvas(CellContainer))
                    {
                        CellSlot->SetPosition(FVector2D(Col * CellSize, Row * CellSize));
                        CellSlot->SetSize(FVector2D((float)CellSize, (float)CellSize));
                    }
                }
            }
        }

        ModBlockY += LocalBottom + GridGapPx;
    }
}

void UInventoryWidget::UpdateBeltModGrids()
{
    if (BeltModGrids.Num() == 0 || BeltModGridModData.Num() != BeltModGrids.Num() || BeltModGridMiniIndices.Num() != BeltModGrids.Num())
    {
        return;
    }

    RecomputeUiScale();
    const float CellSize = ScaledGridCellPx;

    for (int32 GridIdx = 0; GridIdx < BeltModGrids.Num(); ++GridIdx)
    {
        UEquipModBaseItemData* ModData = BeltModGridModData[GridIdx];
        UCanvasPanel* Grid = BeltModGrids[GridIdx];
        if (!ModData || !Grid) continue;

        for (UWidget* W : Grid->GetAllChildren())
        {
            if (UInventoryItemWidget* IW = Cast<UInventoryItemWidget>(W))
            {
                if (IW->ItemData) ItemToWidget.Remove(IW->ItemData);
                W->RemoveFromParent();
            }
        }
    }

    for (int32 GridIdx = 0; GridIdx < BeltModGrids.Num(); ++GridIdx)
    {
        UEquipModBaseItemData* ModData = BeltModGridModData[GridIdx];
        UCanvasPanel* Grid = BeltModGrids[GridIdx];
        const int32 MiniIndex = BeltModGridMiniIndices.IsValidIndex(GridIdx) ? BeltModGridMiniIndices[GridIdx] : 0;
        if (!ModData || !Grid) continue;

        for (UInventoryItemData* Data : ModData->PersistentStorage)
        {
            if (!Data) continue;
            int32 ItemGridIdx = INDEX_NONE;
            FIntPoint LocalCell(0, 0);
            if (!GetEquipModPlacement(ModData, Data, ItemGridIdx, LocalCell)) continue;
            if (ItemGridIdx != MiniIndex) continue;

            bool bRot = false;
            GetEquipModRotation(ModData, Data, bRot);
            const int32 SX = bRot ? FMath::Max(1, Data->SizeInCellsY) : FMath::Max(1, Data->SizeInCellsX);
            const int32 SY = bRot ? FMath::Max(1, Data->SizeInCellsX) : FMath::Max(1, Data->SizeInCellsY);

            UInventoryItemWidget* ItemWidget = WidgetTree->ConstructWidget<UInventoryItemWidget>(UInventoryItemWidget::StaticClass());
            if (!ItemWidget) continue;

            ItemWidget->bRotated = bRot;
            ItemWidget->Init(Data, Data->Icon, FVector2D(CellSize, CellSize));
            if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Grid->AddChildToCanvas(ItemWidget)))
            {
                CanvasSlot->SetAnchors(FAnchors(0, 0, 0, 0));
                CanvasSlot->SetAlignment(FVector2D(0, 0));
                CanvasSlot->SetPosition(FVector2D(LocalCell.X * CellSize, LocalCell.Y * CellSize));
                CanvasSlot->SetSize(FVector2D(SX * CellSize, SY * CellSize));
            }
            ItemToWidget.Add(Data, ItemWidget);
        }
    }
}

void UInventoryWidget::UpdateBeltStorageGrid()
{
    if (!RightPanelRef) return;
    RecomputeUiScale();

    APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
    UInventoryComponent* InvComp = PlayerChar ? PlayerChar->InventoryComponent : nullptr;
    UEquippableItemData* EquippedBelt = InvComp ? InvComp->GetEquippedItem(Belt) : nullptr;

    const auto ClearAllBeltUi = [&]()
    {
        DestroyBeltGrid();
        DestroyBeltModGrids();
        if (BeltStorageHeaderRef && RightPanelRef)
        {
            RightPanelRef->RemoveChild(BeltStorageHeaderRef);
            BeltStorageHeaderRef = nullptr;
        }
    };

    if (!EquippedBelt)
    {
        ClearAllBeltUi();
        return;
    }

    int32 ExpectedBeltModPanels = 0;
    for (const FInstalledArmorMod& Inst : EquippedBelt->InstalledMods)
    {
        UEquipModBaseItemData* ModData = Inst.ModItemData ? Cast<UEquipModBaseItemData>(Inst.ModItemData) : nullptr;
        if (!ModData || !ModData->bHasAdditionalStorage) continue;
        ExpectedBeltModPanels += (ModData->AdditionalGrids.Num() > 0) ? ModData->AdditionalGrids.Num() : 1;
    }

    const bool bHasBeltStorage = EquippedBelt->bHasAdditionalStorage;
    const bool bHasBeltMods = ExpectedBeltModPanels > 0;
    if (!bHasBeltStorage && !bHasBeltMods)
    {
        ClearAllBeltUi();
        return;
    }

    const FVector2D BeltLayout = ComputeRightPanelBeltLayoutY();
    EnsureBeltStorageHeader(BeltLayout.X);

    if (bHasBeltStorage)
    {
        TArray<FIntPoint> GridSizes = EquippedBelt->AdditionalGrids;
        TArray<FIntPoint> GridOffsets = EquippedBelt->AdditionalGridOffsets;
        if (GridSizes.Num() == 0)
        {
            const int32 GX = FMath::Max(1, EquippedBelt->AdditionalGridSize.X);
            const int32 GY = FMath::Max(1, EquippedBelt->AdditionalGridSize.Y);
            GridSizes = { FIntPoint(GX, GY) };
            GridOffsets = { FIntPoint(0, 0) };
        }
        if (GridOffsets.Num() != GridSizes.Num())
        {
            GridOffsets.SetNum(GridSizes.Num());
            for (int32 i = 0; i < GridOffsets.Num(); ++i) GridOffsets[i] = FIntPoint(i, 0);
        }

        const uint32 LayoutHash = HashGridLayout(GridSizes, GridOffsets);
        const bool bNeedRebuild = (BeltGrids.Num() != GridSizes.Num()) || (CachedBeltLayoutHash != LayoutHash)
            || !FMath::IsNearlyEqual(CachedBeltSectionTopY, BeltLayout.Y, 0.5f);
        if (bNeedRebuild)
        {
            DestroyBeltGrid();
            CreateBeltGrid();
            CachedBeltLayoutHash = LayoutHash;
            CachedBeltSectionTopY = BeltLayout.Y;
        }
        else
        {
            for (UCanvasPanel* G : BeltGrids)
            {
                if (!G) continue;
                for (UWidget* W : G->GetAllChildren())
                {
                    if (Cast<UInventoryItemWidget>(W)) W->RemoveFromParent();
                }
            }
        }

        const float CellSize = ScaledGridCellPx;
        TArray<UInventoryItemData*> BeltItems = InvComp->GetEquipmentStorageItems(EquippedBelt);
        for (UInventoryItemData* Data : BeltItems)
        {
            if (!Data) continue;

            int32 GridIdx = INDEX_NONE;
            FIntPoint LocalCell(0, 0);
            if (!GetVestPlacement(EquippedBelt, Data, GridIdx, LocalCell)) continue;
            if (!BeltGrids.IsValidIndex(GridIdx)) continue;

            const FIntPoint GridSize = VestMiniGridSizeByIndex(EquippedBelt, GridIdx);
            bool bRot = false;
            GetVestRotation(EquippedBelt, Data, bRot);
            const int32 SX = bRot ? FMath::Max(1, Data->SizeInCellsY) : FMath::Max(1, Data->SizeInCellsX);
            const int32 SY = bRot ? FMath::Max(1, Data->SizeInCellsX) : FMath::Max(1, Data->SizeInCellsY);
            if (LocalCell.X + SX > GridSize.X || LocalCell.Y + SY > GridSize.Y) continue;
            if (!IsAreaFreeInVestMiniGrid(EquippedBelt, GridIdx, LocalCell.X, LocalCell.Y, SX, SY, Data)) continue;

            UInventoryItemWidget* ItemWidget = WidgetTree->ConstructWidget<UInventoryItemWidget>(UInventoryItemWidget::StaticClass());
            if (!ItemWidget) continue;
            ItemWidget->bRotated = bRot;
            ItemWidget->Init(Data, Data->Icon, FVector2D(CellSize, CellSize));
            if (UCanvasPanel* TargetGrid = BeltGrids[GridIdx])
            {
                if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(TargetGrid->AddChildToCanvas(ItemWidget)))
                {
                    CanvasSlot->SetAnchors(FAnchors(0, 0, 0, 0));
                    CanvasSlot->SetAlignment(FVector2D(0, 0));
                    CanvasSlot->SetPosition(FVector2D(LocalCell.X * CellSize, LocalCell.Y * CellSize));
                    CanvasSlot->SetSize(FVector2D(SX * CellSize, SY * CellSize));
                }
                ItemToWidget.Add(Data, ItemWidget);
            }
        }
    }
    else
    {
        DestroyBeltGrid();
    }

    if (bHasBeltMods)
    {
        const bool bBeltModsNeedRebuild = (BeltModGrids.Num() != ExpectedBeltModPanels)
            || !FMath::IsNearlyEqual(CachedBeltSectionTopY, BeltLayout.Y, 0.5f);
        if (bBeltModsNeedRebuild)
        {
            DestroyBeltModGrids();
            CreateBeltModGrids();
            CachedBeltSectionTopY = BeltLayout.Y;
        }
        UpdateBeltModGrids();
    }
    else
    {
        DestroyBeltModGrids();
    }
}

void UInventoryWidget::UpdateVestGrid()
{
    // ВАЖНО: не спамим debug и не пересоздаём гриды каждый апдейт — это сильно лагало при экипировке предметов с хранилищами.
    
    // Не выходим, если VestGridRef == nullptr — ниже создадим грид при необходимости
    
    // Получаем персонажа и экипированный жилет
    APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
    if (!PlayerChar || !PlayerChar->InventoryComponent)
    {
        return;
    }
    
    UEquippableItemData* EquippedVest = Cast<UEquippableItemData>(PlayerChar->InventoryComponent->GetEquippedItem(Vest));
    
    // (debug вывод убран)
    
    // Управляем гридом жилета
    if (EquippedVest && EquippedVest->bHasAdditionalStorage)
    {
        // Создаём гриды только если их ещё нет. Не пересоздаём, чтобы не удалять содержимое
        if (VestGrids.Num() == 0)
        {
            CreateVestGrid();
        }
    }
    else
    {
        if (VestGrids.Num() > 0)
        {
            DestroyVestGrid();
        }
        // Гриды модов брони: при отсутствии жилета показываем гриды модов брони в зоне жилета
        UEquippableItemData* EquippedArmorNoVest = Cast<UEquippableItemData>(PlayerChar->InventoryComponent->GetEquippedItem(Armor));
        int32 ExpectedArmorModPanelCount = 0;
        if (EquippedArmorNoVest)
        {
            for (const FInstalledArmorMod& Inst : EquippedArmorNoVest->InstalledMods)
            {
                UEquipModBaseItemData* ModData = Inst.ModItemData ? Cast<UEquipModBaseItemData>(Inst.ModItemData) : nullptr;
                if (!ModData || !ModData->bHasAdditionalStorage) continue;
                ExpectedArmorModPanelCount += (ModData->AdditionalGrids.Num() > 0) ? ModData->AdditionalGrids.Num() : 1;
            }
        }
        if (ExpectedArmorModPanelCount > 0)
        {
            if (ArmorModGrids.Num() != ExpectedArmorModPanelCount)
            {
                DestroyArmorModGrids();
                CreateArmorModGrids();
            }
            UpdateArmorModGrids();
        }
        else
        {
            DestroyArmorModGrids();
        }
        return; // Если жилет не экипирован, выходим
    }
    
    // Получаем предметы из хранилища жилета
    TArray<UInventoryItemData*> VestItems = PlayerChar->InventoryComponent->GetEquipmentStorageItems(EquippedVest);

    // Определяем текущий лэйаут и пересоздаём гриды ТОЛЬКО если он изменился
    TArray<FIntPoint> GridSizes = EquippedVest->AdditionalGrids;
    TArray<FIntPoint> GridOffsets = EquippedVest->AdditionalGridOffsets;
    if (GridSizes.Num() == 0)
    {
        GridSizes = {
            FIntPoint(1, 1),
            FIntPoint(1, 1),
            FIntPoint(1, 2),
            FIntPoint(1, 2),
            FIntPoint(1, 1),
            FIntPoint(1, 1)
        };
    }
    if (GridOffsets.Num() != GridSizes.Num())
    {
        GridOffsets.SetNum(GridSizes.Num());
        float XCells = 0.f;
        for (int32 i = 0; i < GridSizes.Num(); ++i)
        {
            GridOffsets[i] = FIntPoint(FMath::RoundToInt(XCells), 0);
            XCells += (float)FMath::Max(1, GridSizes[i].X);
        }
    }
    const uint32 LayoutHash = HashGridLayout(GridSizes, GridOffsets);
    const bool bNeedRebuild = (VestGrids.Num() != GridSizes.Num()) || (CachedVestLayoutHash != LayoutHash);
    if (bNeedRebuild)
    {
        DestroyVestGrid();
        CreateVestGrid();
        CachedVestLayoutHash = LayoutHash;
    }
    else
    {
        // Лэйаут тот же — чистим только предметы, не фон/ячейки
        for (UCanvasPanel* G : VestGrids)
        {
            if (!G) continue;
            TArray<UWidget*> Children = G->GetAllChildren();
            for (UWidget* W : Children)
            {
                if (Cast<UInventoryItemWidget>(W))
                {
                    W->RemoveFromParent();
                }
            }
        }
    }
    ItemToWidget.Empty();

    // Размещаем предметы в независимые мини‑гриды жилета.
    // Источник правды: StoredGridByItem + StoredCellByItem (локальные координаты внутри мини‑грида).
        for (UInventoryItemData* Data : VestItems)
        {
            if (!Data) continue;
            if (!Data) continue;
        RemoveExistingItemWidget(Data);
        bool bPlaced = false;
        if (EquippedVest)
        {
            int32 GridIdx = INDEX_NONE;
            FIntPoint LocalCell(0, 0);
            if (!GetVestPlacement(EquippedVest, Data, GridIdx, LocalCell))
            {
                continue;
            }
            const int32 MaxGrids = (EquippedVest->AdditionalGrids.Num() > 0) ? EquippedVest->AdditionalGrids.Num() : 6;
            if (GridIdx < 0 || GridIdx >= MaxGrids) continue;

            const FIntPoint GridSize = VestMiniGridSizeByIndex(EquippedVest, GridIdx);

            bool bRot = false;
            GetVestRotation(EquippedVest, Data, bRot);

            const int32 SX = bRot ? FMath::Max(1, Data->SizeInCellsY) : FMath::Max(1, Data->SizeInCellsX);
            const int32 SY = bRot ? FMath::Max(1, Data->SizeInCellsX) : FMath::Max(1, Data->SizeInCellsY);

            // Проверка, что предмет влезает в конкретный мини‑грид
            if (LocalCell.X < 0 || LocalCell.Y < 0) continue;
            if (LocalCell.X + SX > GridSize.X || LocalCell.Y + SY > GridSize.Y) continue;

            // Проверка занятости/наложений (с учётом поворотов и размеров)
            if (!IsAreaFreeInVestMiniGrid(EquippedVest, GridIdx, LocalCell.X, LocalCell.Y, SX, SY, Data))
            {
                continue;
            }

            const int32 VestLocalIdx = FMath::Clamp(GridIdx, 0, VestGrids.Num()-1);
            UInventoryItemWidget* ItemWidget = WidgetTree->ConstructWidget<UInventoryItemWidget>(UInventoryItemWidget::StaticClass());
            if (ItemWidget)
            {
                ItemWidget->bRotated = bRot;
                ItemWidget->Init(Data, Data->Icon, FVector2D(60.f, 60.f));
                if (UCanvasPanel* TargetGrid = VestGrids[VestLocalIdx])
                {
                    if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(TargetGrid->AddChildToCanvas(ItemWidget)))
                    {
                        CanvasSlot->SetAnchors(FAnchors(0,0,0,0));
                        CanvasSlot->SetAlignment(FVector2D(0,0));
                        const FVector2D CellSize(60.f, 60.f);
                        CanvasSlot->SetPosition(FVector2D(LocalCell.X * CellSize.X, LocalCell.Y * CellSize.Y));
                        CanvasSlot->SetSize(FVector2D(CellSize.X * SX, CellSize.Y * SY));
                    }

                    // Нормализуем сохранение в новый формат (grid+local cell), чтобы убрать старые "глобальные" значения
                    EquippedVest->StoredGridByItem.Add(Data, GridIdx);
                    EquippedVest->PersistentGridByItem.Add(Data, GridIdx);
                    EquippedVest->StoredCellByItem.Add(Data, LocalCell);
                    EquippedVest->PersistentCellByItem.Add(Data, LocalCell);
                    EquippedVest->StoredRotByItem.Add(Data, bRot);
                    EquippedVest->PersistentRotByItem.Add(Data, bRot);

                    ItemToWidget.Add(Data, ItemWidget);
                    bPlaced = true;
                }
            }
        }
        if (!bPlaced)
        {
            // Нет сохранённой позиции — вообще не раскладываем автоматически, чтобы не портить порядок.
            // Игрок сам положит предмет; UI не создаёт лишних виджетов.
        }
    }

    // Гриды модов брони (в зоне жилета): создаём/обновляем или удаляем
    UEquippableItemData* EquippedArmor = Cast<UEquippableItemData>(PlayerChar->InventoryComponent->GetEquippedItem(Armor));
    int32 ExpectedArmorModPanelCountWithVest = 0;
    if (EquippedArmor)
    {
        for (const FInstalledArmorMod& Inst : EquippedArmor->InstalledMods)
        {
            UEquipModBaseItemData* ModData = Inst.ModItemData ? Cast<UEquipModBaseItemData>(Inst.ModItemData) : nullptr;
            if (!ModData || !ModData->bHasAdditionalStorage) continue;
            ExpectedArmorModPanelCountWithVest += (ModData->AdditionalGrids.Num() > 0) ? ModData->AdditionalGrids.Num() : 1;
        }
    }
    if (ExpectedArmorModPanelCountWithVest > 0)
    {
        if (ArmorModGrids.Num() != ExpectedArmorModPanelCountWithVest)
        {
            DestroyArmorModGrids();
            CreateArmorModGrids();
        }
        UpdateArmorModGrids();
    }
    else
    {
        DestroyArmorModGrids();
    }
}


void UInventoryWidget::ForceClearVestGrids()
{
    // Принудительно удаляем все гриды жилета
    DestroyVestGrid();
    
    // Принудительно обновляем UI после удаления гридов
    if (RightPanelRef)
    {
        RightPanelRef->InvalidateLayoutAndVolatility();
    }
    
    // Также обновляем весь виджет
    InvalidateLayoutAndVolatility();
    
}

void UInventoryWidget::AddVestGridItemIcon(UInventoryItemData* ItemData, int32 Index)
{
    if (!ItemData || VestGrids.Num() == 0) return;
    
    UInventoryItemWidget* ItemWidget = WidgetTree->ConstructWidget<UInventoryItemWidget>(UInventoryItemWidget::StaticClass());
    if (!ItemWidget) return;
    ItemWidget->Init(ItemData, ItemData->Icon, FVector2D(60.f, 60.f));
    
    // Do not place visually here to avoid duplicate/override; actual placement happens in UpdateVestGrid
    ItemToWidget.Add(ItemData, ItemWidget);
}

bool UInventoryWidget::CanDropOnVestGrid(const FGeometry& Geometry, const FVector2D& ScreenPosition) const
{
    // Функция временно отключена для работы с 6 отдельными гридами.
    // В UE 5.7 недостижимый код ниже превращается в ошибку (C4702),
    // поэтому оставляем только явный возврат.
    return false;
}

bool UInventoryWidget::HandleVestGridDrop(UInventoryItemData* ItemData, const FVector2D& Position)
{
    // Функция временно отключена для работы с 6 отдельными гридами.
    // Дальше оставлять код после unconditional return нельзя в UE 5.7:
    // компилятор выдаёт C4702 как error с текущими build settings.
    return false;
}

bool UInventoryWidget::HandleVestGridItemDrag(UInventoryItemData* ItemData)
{
    if (!ItemData) return false;
    
    // Получаем экипированный жилет
    APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
    if (!PlayerChar || !PlayerChar->InventoryComponent) return false;
    
    UEquippableItemData* EquippedVest = Cast<UEquippableItemData>(PlayerChar->InventoryComponent->GetEquippedItem(Vest));
    if (!EquippedVest || !EquippedVest->bHasAdditionalStorage) return false;
    
    // Удаляем предмет из хранилища жилета
    bool bSuccess = PlayerChar->InventoryComponent->RemoveFromEquipmentStorage(EquippedVest, ItemData);
    
    if (bSuccess)
    {
        // Добавляем предмет обратно в рюкзак
        PlayerChar->InventoryComponent->AddToBackpack(ItemData);
        
        // Обновляем UI
        SyncBackpack(PlayerChar->InventoryComponent->BackpackItems);
        
    }
    
    return bSuccess;
}

FVector2D UInventoryWidget::GetVestGridCellPosition(int32 CellX, int32 CellY) const
{
    FVector2D VestGridPosition = FVector2D(70.f, 200.f); // Новая позиция над поясом
    const int32 CellSize = 60;
    
    return VestGridPosition + FVector2D(CellX * CellSize, CellY * CellSize);
}

void UInventoryWidget::OpenEquipModStorage(UInventoryItemData* ModItem)
{
    if (!ModItem) return;
	// Если окно внешнего хранилища открывается в контексте трупа — нельзя ремапить ModItem через инвентарь игрока.
	// Иначе получаем stub/не тот UObject и DnD в хранилище начинает "съедать" предметы.
	const bool bCorpseContext =
		(OpenedEquipModContextActor && Cast<ABTZBaseCharacter>(OpenedEquipModContextActor) && Cast<ABTZBaseCharacter>(OpenedEquipModContextActor)->IsDead());
	if (bCorpseContext)
	{
		if (ABTZBaseCharacter* CorpseCtx = Cast<ABTZBaseCharacter>(OpenedEquipModContextActor))
		{
			if (UInventoryComponent* CInv = CorpseCtx->FindComponentByClass<UInventoryComponent>())
			{
				if (UEquippableItemData* EqStub = Cast<UEquippableItemData>(ModItem))
				{
					if (EqStub->bIsClientVisualStub && EqStub->EquipmentSlot != EEquipmentSlotType::None)
					{
						if (UEquippableItemData* RealEq = CInv->GetEquippedItem(EqStub->EquipmentSlot))
						{
							ModItem = RealEq;
						}
					}
				}
				if (!CInv->ContainsItem(ModItem))
				{
					if (UInventoryItemData* Found = CInv->ResolveItemFromNetDropLocation([&]()
					{
						FInventoryNetDropLocation Loc;
						CInv->TryBuildNetDropLocationFromItem(ModItem, Loc);
						return Loc;
					}()))
					{
						ModItem = Found;
					}
				}
			}
		}
	}
    else
    {
        if (APlayerCharacter* PC = Cast<APlayerCharacter>(GetOwningPlayerPawn()))
        {
            ModItem = ResolveCurrentOpenStorageItem(ModItem, PC);
        }
    }
    if (!ModItem) return;
    bool bCanOpen = HasAdditionalStorage(ModItem);
    if (!bCanOpen)
    {
        if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(ModItem))
        {
            TArray<FIntPoint> TmpSizes;
            TArray<UInventoryItemData*> TmpMods;
            Eq->GetModStorageGrids(TmpSizes, TmpMods);
            bCanOpen = TmpSizes.Num() > 0;
        }
    }
    if (!bCanOpen)
    {
        bCanOpen = PickupOuterChainHasReplicatedStorageGrids(ModItem);
    }
    if (!bCanOpen) return;

    OpenedEquipMod = ModItem;
    // Если контекст уже задан извне (контроллером) — не затираем.
    if (!OpenedEquipModContextActor)
    {
        // Запоминаем контекст-актор (пикап/экипировка/контейнер) для последующих DnD операций в этом окне.
        for (UObject* W = ModItem ? ModItem->GetOuter() : nullptr; W; W = W->GetOuter())
        {
            if (AActor* A = Cast<AActor>(W))
            {
                if (Cast<APickupBase>(A) || Cast<AEquipmentBase>(A) || Cast<AEquipModBase>(A) || Cast<AContainerBase>(A)
                    || (Cast<ABTZBaseCharacter>(A) && Cast<ABTZBaseCharacter>(A)->IsDead()))
                {
                    OpenedEquipModContextActor = A;
                    break;
                }
            }
        }
		// Fallback: some replicated storages don't have a useful outer chain on first open.
		// Try to locate the container actor by matching its StorageData pointer.
		if (!OpenedEquipModContextActor)
		{
			if (UWorld* Wld = GetWorld())
			{
				for (TActorIterator<AContainerBase> It(Wld); It; ++It)
				{
					AContainerBase* C = *It;
					if (C && C->GetStorageData() == ModItem)
					{
						OpenedEquipModContextActor = C;
						break;
					}
				}
			}
		}
    }

    UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr);
    if (!RootCanvas)
    {
        RootCanvas = RightPanelRef;
    }
    if (!RootCanvas)
    {
        RootCanvas = EquipmentPanelRef;
    }
    if (!RootCanvas) return;

    // ВАЖНО: окно хранилища появляется поверх инвентаря БЕЗ затемнения фона.
    if (EquipModBackdrop)
    {
        EquipModBackdrop->SetVisibility(ESlateVisibility::Collapsed);
    }

    // Window
    if (!EquipModWindowBorder)
    {
        EquipModWindowBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("EquipModWindow"));
        EquipModWindowBorder->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.02f, 1.f));
        if (UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(EquipModWindowBorder))
        {
            S->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
            S->SetAlignment(FVector2D(0.f, 0.f));
            S->SetPosition(FVector2D(0.f, 0.f));
            S->SetSize(FVector2D(200.f, 200.f)); // будет пересчитано в Update
            S->SetZOrder(9001);
        }

        EquipModWindowCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("EquipModWindowCanvas"));
        EquipModWindowBorder->SetContent(EquipModWindowCanvas);

        // Close button (X)
        UButton* CloseBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("EquipModCloseBtn"));
        UTextBlock* CloseTxt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("EquipModCloseTxt"));
        CloseTxt->SetText(FText::FromString(TEXT("X")));
        CloseTxt->SetColorAndOpacity(FLinearColor::White);
        CloseBtn->AddChild(CloseTxt);
        CloseBtn->OnClicked.Clear();
        CloseBtn->OnClicked.AddDynamic(this, &UInventoryWidget::HandleEquipModCloseClicked);

        if (UCanvasPanelSlot* CS = Cast<UCanvasPanelSlot>(EquipModWindowCanvas->AddChildToCanvas(CloseBtn)))
        {
            CS->SetAnchors(FAnchors(1.f, 0.f, 1.f, 0.f));
            CS->SetAlignment(FVector2D(1.f, 0.f));
            CS->SetPosition(FVector2D(-8.f, 8.f));
            CS->SetSize(FVector2D(24.f, 24.f));
            CS->SetZOrder(100);
        }

		if (!EquipModLootSearchProgressText)
		{
			EquipModLootSearchProgressText = WidgetTree->ConstructWidget<UTextBlock>(
				UTextBlock::StaticClass(),
				TEXT("EquipModLootSearchProgress"));
			EquipModLootSearchProgressText->SetColorAndOpacity(FLinearColor(0.85f, 0.9f, 1.f, 1.f));
			if (UCanvasPanelSlot* PS = Cast<UCanvasPanelSlot>(EquipModWindowCanvas->AddChildToCanvas(EquipModLootSearchProgressText)))
			{
				PS->SetAnchors(FAnchors(0.f, 0.f, 1.f, 0.f));
				PS->SetAlignment(FVector2D(0.f, 0.f));
				PS->SetPosition(FVector2D(12.f, 10.f));
				PS->SetSize(FVector2D(220.f, 20.f));
				PS->SetZOrder(90);
			}
			EquipModLootSearchProgressText->SetVisibility(ESlateVisibility::Collapsed);
		}
    }
    else
    {
        EquipModWindowBorder->SetVisibility(ESlateVisibility::Visible);
    }

    UpdateEquipModStorageGrid();
	// First open can happen before UMG has valid geometry; schedule one more update next tick
	// so GridAreas/geometry-based hit tests work immediately (DnD on first open).
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (OpenedEquipMod && EquipModWindowBorder && EquipModWindowBorder->GetVisibility() == ESlateVisibility::Visible)
			{
				UpdateEquipModStorageGrid();
			}
		}));
	}

	if (OpenedEquipMod && OpenedEquipModContextActor)
	{
		if (ABTZPlayerController* BTZPC = Cast<ABTZPlayerController>(GetOwningPlayer()))
		{
			BTZPC->PrepareLootSearchForStorageOpen(OpenedEquipModContextActor.Get(), OpenedEquipMod.Get());
		}
	}
}

void UInventoryWidget::OpenEquipModStorageWithContext(UInventoryItemData* ModItem, AActor* ContextActor)
{
    OpenedEquipModContextActor = nullptr;
    if (IsValid(ContextActor))
    {
        OpenedEquipModContextActor = ContextActor;
    }
    OpenEquipModStorage(ModItem);
}

void UInventoryWidget::HandleEquipModCloseClicked()
{
    CloseEquipModStorage();
}

void UInventoryWidget::CloseEquipModStorage()
{
	if (ABTZPlayerController* BTZPC = Cast<ABTZPlayerController>(GetOwningPlayer()))
	{
		if (UBTZLootSearchSubsystem* LootSearch = UBTZLootSearchSubsystem::Get(GetWorld()))
		{
			const EBTZLootSearchScope Scope = BTZLootSearchQueueBuilder::ResolveStorageOpenScope(
				OpenedEquipModContextActor.Get());
			const FBTZLootSearchTargetKey Key = BTZLootSearchQueueBuilder::MakeKey(
				OpenedEquipModContextActor.Get(),
				OpenedEquipMod.Get(),
				Scope);
			if (BTZPC->HasAuthority())
			{
				LootSearch->AuthorityNotifyStorageUIClosed(BTZPC, Key);
			}
			else
			{
				BTZPC->Server_NotifyLootSearchUIClosed(Key);
			}
		}
	}

    // Убираем grid areas, чтобы не перехватывать дроп/hover после закрытия
    GridAreas.RemoveAll([](const FGridArea& A) { return A.Name.StartsWith(TEXT("модуль")); });

    OpenedEquipMod = nullptr;
    OpenedEquipModContextActor = nullptr;
    CachedEquipModLayoutHash = 0;

    // Удаляем мини‑гриды
    for (UCanvasPanel* G : EquipModGrids)
    {
        if (G) G->RemoveFromParent();
    }
    EquipModGrids.Empty();
    EquipModGridSizes.Empty();
    EquipModGridOwners.Empty();
    EquipModGridOwnerMiniIndices.Empty();

    // Скрываем окно и фон (не уничтожаем, чтобы открытие было быстрым)
    if (EquipModWindowBorder) EquipModWindowBorder->SetVisibility(ESlateVisibility::Collapsed);
    if (EquipModBackdrop) EquipModBackdrop->SetVisibility(ESlateVisibility::Collapsed);
}

void UInventoryWidget::RefreshOpenedEquipModStorage()
{
    if (OpenedEquipMod && EquipModWindowBorder && EquipModWindowBorder->GetVisibility() == ESlateVisibility::Visible)
    {
        if (APlayerCharacter* PC = Cast<APlayerCharacter>(GetOwningPlayerPawn()))
        {
            if (UInventoryItemData* Remapped = ResolveCurrentOpenStorageItem(OpenedEquipMod.Get(), PC))
            {
                OpenedEquipMod = Remapped;
            }
        }
        UpdateEquipModStorageGrid();
        // Обновим контекст-актор на случай ремаппинга stub -> актуальный объект.
        // ВАЖНО: не затираем существующий контекст, если новый не находится.
        // Иначе после первого же Refresh (OpenedEquipMod ремапится на объект без actor-outer) drop начинает
        // "работать один раз" до переоткрытия окна.
        AActor* NewCtx = nullptr;
        for (UObject* W = OpenedEquipMod ? OpenedEquipMod->GetOuter() : nullptr; W; W = W->GetOuter())
        {
            if (AActor* A = Cast<AActor>(W))
            {
                if (Cast<APickupBase>(A) || Cast<AEquipmentBase>(A) || Cast<AEquipModBase>(A) || Cast<AContainerBase>(A)
                    || Cast<ABTZBaseCharacter>(A))
                {
                    NewCtx = A;
                    break;
                }
            }
        }
        if (IsValid(NewCtx))
        {
            OpenedEquipModContextActor = NewCtx;
        }
    }
}

void UInventoryWidget::UpdateEquipModStorageGrid()
{
    if (!OpenedEquipMod) return;
    if (!EquipModWindowCanvas || !EquipModWindowBorder) return;

    if (APlayerCharacter* PC = Cast<APlayerCharacter>(GetOwningPlayerPawn()))
    {
        if (UInventoryItemData* Remapped = ResolveCurrentOpenStorageItem(OpenedEquipMod.Get(), PC))
        {
            OpenedEquipMod = Remapped;
        }
    }

    static bool bInsideUpdate = false;
    if (bInsideUpdate) return;
    bInsideUpdate = true;

    UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr);
    if (!RootCanvas)
    {
        bInsideUpdate = false;
        return;
    }

    const int32 CellSizePx = 60;
    const int32 GridGapPx = 6;
    const float WindowPaddingPx = 12.f;
    const float HeaderH = 36.f; // место под крестик/рамку

    // Поддержка агрегированного внешнего хранилища:
    // - собственные мини‑гриды открытого предмета (если есть),
    // - мини‑гриды установленных модов (если открытый предмет — экипировка с InstalledMods).
    const int32 MaxModGrids = 12;
    const int32 MaxCellsPerDim = 8;
    TArray<FIntPoint> GridSizes;
    TArray<FIntPoint> GridOffsets;
    TArray<UInventoryItemData*> GridOwners;
    TArray<int32> GridOwnerMiniIndices;

    auto AppendOwnerGrids = [&](UInventoryItemData* OwnerData)
    {
        if (!OwnerData || !HasAdditionalStorageOrWorldPickup(OwnerData)) return;

        TArray<FIntPoint> OwnerSizes;
        TArray<FIntPoint> OwnerOffsets;

        if (IsWorldStoragePickupActor(OwnerData))
        {
            // ВАЖНО: для world pickup outer часто не прямой ABackpackBase/AVestBase.
            // Проходим всю цепочку, иначе хранилище "оживает" только после других окон/ремапов.
            for (UObject* Outer = OwnerData->GetOuter(); Outer; Outer = Outer->GetOuter())
            {
                if (AVestBase* Vest = Cast<AVestBase>(Outer))
                {
                    if (Vest->StorageGridSizes.Num() > 0)
                    {
                        OwnerSizes = Vest->StorageGridSizes;
                        OwnerOffsets = Vest->StorageGridOffsets;
                        break;
                    }
                }
                if (ABackpackBase* Bp = Cast<ABackpackBase>(Outer))
                {
                    if (Bp->StorageGridSizes.Num() > 0)
                    {
                        OwnerSizes = Bp->StorageGridSizes;
                        OwnerOffsets = Bp->StorageGridOffsets;
                        break;
                    }
                }
                if (ABeltBase* Belt = Cast<ABeltBase>(Outer))
                {
                    if (Belt->bHasStorage && Belt->StorageGridSizes.Num() > 0)
                    {
                        OwnerSizes = Belt->StorageGridSizes;
                        OwnerOffsets = Belt->StorageGridOffsets;
                        break;
                    }
                }
                if (AEquipModBase* ModActor = Cast<AEquipModBase>(Outer))
                {
                    if (ModActor->bIsHasGrid && ModActor->StorageGridSizes.Num() > 0)
                    {
                        OwnerSizes = ModActor->StorageGridSizes;
                        OwnerOffsets = ModActor->StorageGridOffsets;
                        break;
                    }
                }
            }
        }

        if (OwnerSizes.Num() == 0)
        {
            if (const UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(OwnerData))
            {
                OwnerSizes = Mod->AdditionalGrids;
                OwnerOffsets = Mod->AdditionalGridOffsets;
                if (OwnerSizes.Num() == 0)
                {
                    OwnerSizes.Add(FIntPoint(FMath::Max(1, Mod->AdditionalGridSize.X), FMath::Max(1, Mod->AdditionalGridSize.Y)));
                    OwnerOffsets.Add(FIntPoint(0, 0));
                }
            }
            else if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(OwnerData))
            {
                OwnerSizes = Eq->AdditionalGrids;
                OwnerOffsets = Eq->AdditionalGridOffsets;
                if (OwnerSizes.Num() == 0)
                {
                    OwnerSizes.Add(FIntPoint(FMath::Max(1, Eq->AdditionalGridSize.X), FMath::Max(1, Eq->AdditionalGridSize.Y)));
                    OwnerOffsets.Add(FIntPoint(0, 0));
                }
            }
        }
        if (OwnerOffsets.Num() != OwnerSizes.Num())
        {
            OwnerOffsets.SetNum(OwnerSizes.Num());
            for (int32 i = 0; i < OwnerSizes.Num(); ++i) OwnerOffsets[i] = FIntPoint(i, 0);
        }
        for (int32 i = 0; i < OwnerSizes.Num(); ++i)
        {
            GridSizes.Add(OwnerSizes[i]);
            GridOffsets.Add(OwnerOffsets[i]);
            GridOwners.Add(OwnerData);
            GridOwnerMiniIndices.Add(i);
        }
    };

    const bool bOpenedHasOwnStorage = HasAdditionalStorageOrWorldPickup(OpenedEquipMod);
    bool bOpenedHasModStorage = false;

    AppendOwnerGrids(OpenedEquipMod);
    if (const UEquippableItemData* EqOpened = Cast<UEquippableItemData>(OpenedEquipMod))
    {
        TArray<FIntPoint> ModStorageGridSizes;
        TArray<UInventoryItemData*> ModStorageOwners;
        EqOpened->GetModStorageGrids(ModStorageGridSizes, ModStorageOwners);
        bOpenedHasModStorage = ModStorageGridSizes.Num() > 0;
        for (UInventoryItemData* ModOwner : ModStorageOwners)
        {
            AppendOwnerGrids(ModOwner);
        }
    }

    // Если у предмета нет ни собственного хранилища, ни хранилища у модов — нечего рисовать.
    if (!bOpenedHasOwnStorage && !bOpenedHasModStorage)
    {
        bInsideUpdate = false;
        return;
    }

    if (GridSizes.Num() == 0)
    {
        GridSizes.Add(FIntPoint(1, 1));
        GridOffsets.Add(FIntPoint(0, 0));
        GridOwners.Add(OpenedEquipMod);
        GridOwnerMiniIndices.Add(0);
    }
    if (GridOffsets.Num() != GridSizes.Num())
    {
        GridOffsets.SetNum(GridSizes.Num());
        for (int32 i = 0; i < GridSizes.Num(); ++i)
            GridOffsets[i] = FIntPoint(i, 0);
    }
    if (GridSizes.Num() > MaxModGrids)
    {
        GridSizes.SetNum(MaxModGrids);
        GridOffsets.SetNum(MaxModGrids);
        GridOwners.SetNum(MaxModGrids);
        GridOwnerMiniIndices.SetNum(MaxModGrids);
    }
    for (FIntPoint& Sz : GridSizes)
    {
        Sz.X = FMath::Clamp(FMath::Max(1, Sz.X), 1, MaxCellsPerDim);
        Sz.Y = FMath::Clamp(FMath::Max(1, Sz.Y), 1, MaxCellsPerDim);
    }

    const uint32 LayoutHash = HashGridLayout(GridSizes, GridOffsets);

    const bool bNeedRebuild = (EquipModGrids.Num() != GridSizes.Num()) || (LayoutHash != CachedEquipModLayoutHash);
    if (bNeedRebuild)
    {
        // удаляем старые гриды
        for (UCanvasPanel* G : EquipModGrids)
        {
            if (G) G->RemoveFromParent();
        }
        EquipModGrids.Empty();
        EquipModGridSizes.Empty();
        EquipModGridOwners.Empty();
        EquipModGridOwnerMiniIndices.Empty();
        GridAreas.RemoveAll([](const FGridArea& A) { return A.Name.StartsWith(TEXT("модуль")); });
    }
    else
    {
        // лэйаут тот же — чистим только предметы
        for (UCanvasPanel* G : EquipModGrids)
        {
            if (!G) continue;
            TArray<UWidget*> Children = G->GetAllChildren();
            for (UWidget* W : Children)
            {
                if (Cast<UInventoryItemWidget>(W))
                {
                    W->RemoveFromParent();
                }
            }
        }
    }

    // Табличная раскладка для мини‑гридов
    TMap<int32, float> ColStartPx;
    TMap<int32, float> RowStartPx;
    BuildTableLayoutPx(GridSizes, GridOffsets, CellSizePx, GridGapPx, ColStartPx, RowStartPx);

    // Считаем экстенты окна по пикселям
    float MaxX = 0.f;
    float MaxY = 0.f;
    for (int32 i = 0; i < GridSizes.Num(); ++i)
    {
        const FIntPoint Sz(FMath::Max(1, GridSizes[i].X), FMath::Max(1, GridSizes[i].Y));
        const FIntPoint Off = GridOffsets.IsValidIndex(i) ? GridOffsets[i] : FIntPoint(0, 0);
        const float X0 = ColStartPx.Contains(Off.X) ? ColStartPx[Off.X] : 0.f;
        const float Y0 = RowStartPx.Contains(Off.Y) ? RowStartPx[Off.Y] : 0.f;
        MaxX = FMath::Max(MaxX, X0 + (float)(Sz.X * CellSizePx));
        MaxY = FMath::Max(MaxY, Y0 + (float)(Sz.Y * CellSizePx));
    }

    const FVector2D WindowSize(WindowPaddingPx * 2.f + MaxX, WindowPaddingPx * 2.f + HeaderH + MaxY);
    const FVector2D ScreenSize = RootCanvas->GetCachedGeometry().GetLocalSize();
    const FVector2D WindowPos = FVector2D(
        FMath::Max(0.f, (ScreenSize.X - WindowSize.X) * 0.5f),
        FMath::Max(0.f, (ScreenSize.Y - WindowSize.Y) * 0.5f)
    );

    if (UCanvasPanelSlot* WS = Cast<UCanvasPanelSlot>(EquipModWindowBorder->Slot))
    {
        WS->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
        WS->SetAlignment(FVector2D(0.f, 0.f));
        WS->SetPosition(WindowPos);
        WS->SetSize(WindowSize);
    }

    auto AddModMiniGrid = [&](int32 GridIdx, const FVector2D& LocalPos, const FIntPoint& Cells)
    {
        const FString Label = FString::Printf(TEXT("модуль%d"), GridIdx + 1);
        const FName GridName(*FString::Printf(TEXT("EquipModGrid_%s"), *Label));
        UCanvasPanel* Grid = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), GridName);
        if (!Grid) return;

        const FVector2D SizePx((float)(Cells.X * CellSizePx), (float)(Cells.Y * CellSizePx));
        EquipModGrids.Add(Grid);
        EquipModGridSizes.Add(SizePx);

        if (UCanvasPanelSlot* GS = Cast<UCanvasPanelSlot>(EquipModWindowCanvas->AddChildToCanvas(Grid)))
        {
            GS->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
            GS->SetAlignment(FVector2D(0.f, 0.f));
            GS->SetPosition(LocalPos);
            GS->SetSize(SizePx);
            GS->SetZOrder(10);
        }

        if (UBorder* GridBackground = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass()))
        {
            GridBackground->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.05f));
            GridBackground->SetVisibility(ESlateVisibility::HitTestInvisible);
            if (UCanvasPanelSlot* BgSlot = Grid->AddChildToCanvas(GridBackground))
            {
                BgSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
                BgSlot->SetOffsets(FMargin(0.0f));
                BgSlot->SetZOrder(0);
            }
        }

        // Регистрируем область мини‑грида для dnd/снаппинга в координатах корня
        const FVector2D RootPos = WindowPos + LocalPos;
        RegisterGrid(Label, RootPos, SizePx, Cells.X, Cells.Y);

        // Рисуем сетку
        for (int32 yCell = 0; yCell < Cells.Y; ++yCell)
        {
            for (int32 xCell = 0; xCell < Cells.X; ++xCell)
            {
                UBorder* Cell = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
                if (!Cell) continue;
                Cell->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.06f));
                Cell->SetVisibility(ESlateVisibility::HitTestInvisible);
                if (UCanvasPanelSlot* CellSlot = Grid->AddChildToCanvas(Cell))
                {
                    CellSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                    CellSlot->SetAlignment(FVector2D(0.f, 0.f));
                    CellSlot->SetPosition(FVector2D(xCell * 60.f + 1.f, yCell * 60.f + 1.f));
                    CellSlot->SetSize(FVector2D(58.f, 58.f));
                    CellSlot->SetZOrder(1);
                }
            }
        }
    };

    if (bNeedRebuild)
    {
        for (int32 i = 0; i < GridSizes.Num(); ++i)
        {
            const FIntPoint Sz(FMath::Max(1, GridSizes[i].X), FMath::Max(1, GridSizes[i].Y));
            const FIntPoint Off = GridOffsets.IsValidIndex(i) ? GridOffsets[i] : FIntPoint(0, 0);
            const float X0 = ColStartPx.Contains(Off.X) ? ColStartPx[Off.X] : 0.f;
            const float Y0 = RowStartPx.Contains(Off.Y) ? RowStartPx[Off.Y] : 0.f;
            const FVector2D LocalPos = FVector2D(WindowPaddingPx + X0, WindowPaddingPx + HeaderH + Y0);
            AddModMiniGrid(i, LocalPos, Sz);
            UInventoryItemData* OwnerForGrid = GridOwners.IsValidIndex(i) ? GridOwners[i] : OpenedEquipMod.Get();
            EquipModGridOwners.Add(OwnerForGrid);
            EquipModGridOwnerMiniIndices.Add(GridOwnerMiniIndices.IsValidIndex(i) ? GridOwnerMiniIndices[i] : i);
        }
        CachedEquipModLayoutHash = LayoutHash;
    }
    else
    {
        EquipModGridOwners = GridOwners;
        EquipModGridOwnerMiniIndices = GridOwnerMiniIndices;
    }

	// Clear previously drawn item widgets to avoid duplicates/stale visuals.
	// External storages can be viewed by multiple clients; we always rebuild from replicated rows.
	auto ClearItemsFromGrid = [&](UCanvasPanel* Grid)
	{
		if (!Grid) return;
		TArray<UWidget*> Children = Grid->GetAllChildren();
		for (UWidget* Child : Children)
		{
			if (UInventoryItemWidget* ItemW = Cast<UInventoryItemWidget>(Child))
			{
				if (ItemW->ItemData)
				{
					ItemToWidget.Remove(ItemW->ItemData);
				}
				ItemW->RemoveFromParent();
			}
		}
	};
	for (UCanvasPanel* Grid : EquipModGrids)
	{
		ClearItemsFromGrid(Grid);
	}

    // Отрисовываем предметы всех владельцев агрегированного внешнего окна.
    const FVector2D CellSize(60.f, 60.f);
    TArray<UInventoryItemData*> UniqueOwners;
    for (UInventoryItemData* Owner : EquipModGridOwners)
    {
        if (Owner) UniqueOwners.AddUnique(Owner);
    }
    if (UniqueOwners.Num() == 0 && OpenedEquipMod) UniqueOwners.Add(OpenedEquipMod);

    for (UInventoryItemData* Owner : UniqueOwners)
    {
        // На клиенте порядок репликации может быть таким, что placement-строки уже приехали,
        // а PersistentStorage ещё пуст/старый. Для UI окна внешнего хранилища используем
        // RepPersistentStorageRows как резервный источник списка предметов.
        TArray<UInventoryItemData*> ItemsToDraw;
		TMap<TObjectPtr<UInventoryItemData>, int32> ItemIndexInUiOrder;
        if (UEquipModBaseItemData* ModOwner = Cast<UEquipModBaseItemData>(Owner))
        {
                // В world-pickup'ах PersistentStorage на клиенте может содержать устаревшие/stub-экземпляры,
                // из-за чего DnD payload уходит "не тем" ItemData и сервер не может переместить предмет.
                // Поэтому при наличии RepPersistentStorageRows используем их ПРЕИМУЩЕСТВЕННО.
                if (ModOwner->RepPersistentStorageRows.Num() > 0)
                {
                    for (int32 RowIndex = 0; RowIndex < ModOwner->RepPersistentStorageRows.Num(); ++RowIndex)
                    {
						const FRepPersistentStorageRow& Row = ModOwner->RepPersistentStorageRows[RowIndex];
                        if (Row.Item) ItemsToDraw.AddUnique(Row.Item);
						if (Row.Item) ItemIndexInUiOrder.Add(Row.Item, RowIndex);
                    }
					// Union: RepPersistentStorageRows can be incomplete (older items or partial updates).
					// Add missing items from PersistentStorage to prevent "vanishing" items on refresh.
					for (int32 i = 0; i < ModOwner->PersistentStorage.Num(); ++i)
					{
						UInventoryItemData* It = ModOwner->PersistentStorage[i];
						if (!It) continue;
						if (!ItemsToDraw.Contains(It))
						{
							ItemsToDraw.Add(It);
							ItemIndexInUiOrder.Add(It, 100000 + i);
						}
					}
                }
                else if (ModOwner->PersistentStorage.Num() > 0)
                {
                    for (int32 i = 0; i < ModOwner->PersistentStorage.Num(); ++i)
                    {
						UInventoryItemData* It = ModOwner->PersistentStorage[i];
                        if (It) ItemsToDraw.AddUnique(It);
						if (It) ItemIndexInUiOrder.Add(It, i);
                    }
                }
        }
        else if (UEquippableItemData* EqOwner = Cast<UEquippableItemData>(Owner))
        {
                if (EqOwner->RepPersistentStorageRows.Num() > 0)
                {
                    for (int32 RowIndex = 0; RowIndex < EqOwner->RepPersistentStorageRows.Num(); ++RowIndex)
                    {
						const FRepPersistentStorageRow& Row = EqOwner->RepPersistentStorageRows[RowIndex];
                        if (Row.Item) ItemsToDraw.AddUnique(Row.Item);
						if (Row.Item) ItemIndexInUiOrder.Add(Row.Item, RowIndex);
                    }
					for (int32 i = 0; i < EqOwner->PersistentStorage.Num(); ++i)
					{
						UInventoryItemData* It = EqOwner->PersistentStorage[i];
						if (!It) continue;
						if (!ItemsToDraw.Contains(It))
						{
							ItemsToDraw.Add(It);
							ItemIndexInUiOrder.Add(It, 100000 + i);
						}
					}
                }
                else if (EqOwner->PersistentStorage.Num() > 0)
                {
                    for (int32 i = 0; i < EqOwner->PersistentStorage.Num(); ++i)
                    {
						UInventoryItemData* It = EqOwner->PersistentStorage[i];
                        if (It) ItemsToDraw.AddUnique(It);
						if (It) ItemIndexInUiOrder.Add(It, i);
                    }
                }
        }
        else
        {
            const TArray<TObjectPtr<UInventoryItemData>>* PersistentItems = GetPersistentStorage(Owner);
            if (PersistentItems)
            {
                for (int32 i = 0; i < PersistentItems->Num(); ++i)
                {
					UInventoryItemData* It = (*PersistentItems)[i];
                    if (It) ItemsToDraw.AddUnique(It);
					if (It) ItemIndexInUiOrder.Add(It, i);
                }
            }
        }

        if (ItemsToDraw.Num() == 0)
        {
            continue;
        }

        for (UInventoryItemData* It : ItemsToDraw)
        {
            if (!It) continue;
            UInventoryItemWidget* W = WidgetTree->ConstructWidget<UInventoryItemWidget>(UInventoryItemWidget::StaticClass());
            W->Init(It, It->Icon, CellSize);
            W->SetVisibility(ESlateVisibility::Visible);
            W->SetIsEnabled(true);
			if (ABTZPlayerController* BTZPC = Cast<ABTZPlayerController>(GetOwningPlayer()))
			{
				if (!BTZPC->IsLootItemRevealedForOpenStorage(OpenedEquipModContextActor.Get(), OpenedEquipMod.Get(), It))
				{
					W->SetLootSearchUnrevealed(true);
				}
			}
			W->ExternalStorageOwner = Owner;
			if (const int32* IdxPtr = ItemIndexInUiOrder.Find(It))
			{
				W->ExternalStorageSourceIndexInOwner = *IdxPtr;
			}
			else
			{
				W->ExternalStorageSourceIndexInOwner = INDEX_NONE;
			}

            int32 OwnerLocalGridIdx = 0;
            FIntPoint LocalCell(0, 0);
            bool bRot = false;

            bool bHasPlacement = GetEquipModPlacement(Owner, It, OwnerLocalGridIdx, LocalCell);
            bool bHasRot = GetEquipModRotation(Owner, It, bRot);

            // Если runtime карты ещё не приехали/не заполнены, пробуем взять placement напрямую из RepPersistentStorageRows.
            if (!bHasPlacement || !bHasRot)
            {
                if (UEquipModBaseItemData* ModOwner = Cast<UEquipModBaseItemData>(Owner))
                {
                    for (const FRepPersistentStorageRow& Row : ModOwner->RepPersistentStorageRows)
                    {
                        if (Row.Item != It) continue;
                        OwnerLocalGridIdx = Row.GridIdx;
                        LocalCell = FIntPoint(Row.CellX, Row.CellY);
                        bRot = Row.bRot;
                        bHasPlacement = true;
                        bHasRot = true;
                        break;
                    }
                }
                else if (UEquippableItemData* EqOwner = Cast<UEquippableItemData>(Owner))
                {
                    for (const FRepPersistentStorageRow& Row : EqOwner->RepPersistentStorageRows)
                    {
                        if (Row.Item != It) continue;
                        OwnerLocalGridIdx = Row.GridIdx;
                        LocalCell = FIntPoint(Row.CellX, Row.CellY);
                        bRot = Row.bRot;
                        bHasPlacement = true;
                        bHasRot = true;
                        break;
                    }
                }
            }

            // Если placement до сих пор неизвестен — не рисуем и, главное, не затираем карты значениями по умолчанию.
            if (!bHasPlacement)
            {
                W->RemoveFromParent();
                continue;
            }

            int32 GlobalGridIdx = INDEX_NONE;
            for (int32 i = 0; i < EquipModGridOwners.Num(); ++i)
            {
                if (EquipModGridOwners[i] == Owner && EquipModGridOwnerMiniIndices.IsValidIndex(i) && EquipModGridOwnerMiniIndices[i] == OwnerLocalGridIdx)
                {
                    GlobalGridIdx = i;
                    break;
                }
            }
            if (GlobalGridIdx == INDEX_NONE && EquipModGridOwners.Num() > 0)
            {
                for (int32 i = 0; i < EquipModGridOwners.Num(); ++i)
                {
                    if (EquipModGridOwners[i] == Owner) { GlobalGridIdx = i; break; }
                }
            }

            UCanvasPanel* TargetGrid = EquipModGrids.IsValidIndex(GlobalGridIdx) ? EquipModGrids[GlobalGridIdx] : (EquipModGrids.Num() > 0 ? EquipModGrids[0] : nullptr);
            if (TargetGrid)
            {
                if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(TargetGrid->AddChildToCanvas(W)))
                {
                    S->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                    S->SetAlignment(FVector2D(0.f, 0.f));
                    S->SetPosition(FVector2D(LocalCell.X * CellSize.X, LocalCell.Y * CellSize.Y));
                    const int32 SX = bRot ? FMath::Max(1, It->SizeInCellsY) : FMath::Max(1, It->SizeInCellsX);
                    const int32 SY = bRot ? FMath::Max(1, It->SizeInCellsX) : FMath::Max(1, It->SizeInCellsY);
                    W->bRotated = bRot;
                    S->SetSize(FVector2D(CellSize.X * SX, CellSize.Y * SY));
                    S->SetZOrder(2);
                }
            }

            // Нормализуем только если реально знаем placement.
            SetStoragePlacement(Owner, It, OwnerLocalGridIdx, LocalCell, bRot);
        }
    }

	UpdateEquipModLootSearchProgress();
    bInsideUpdate = false;
}

void UInventoryWidget::UpdateEquipModLootSearchProgress()
{
	if (!EquipModLootSearchProgressText || !OpenedEquipMod)
	{
		return;
	}

	const UBTZLootSearchSettings* Settings = UBTZLootSearchSettings::Get();
	if (!Settings || !Settings->bEnableLootSearch)
	{
		EquipModLootSearchProgressText->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	ABTZPlayerController* BTZPC = Cast<ABTZPlayerController>(GetOwningPlayer());
	if (!BTZPC)
	{
		EquipModLootSearchProgressText->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	const EBTZLootSearchScope Scope = BTZLootSearchQueueBuilder::ResolveStorageOpenScope(
		OpenedEquipModContextActor.Get());
	const FBTZLootSearchTargetKey Key = BTZLootSearchQueueBuilder::MakeKey(
		OpenedEquipModContextActor.Get(),
		OpenedEquipMod.Get(),
		Scope);
	const FBTZLootSearchClientState& State = BTZPC->GetLootSearchClientState();
	if (!Key.IsValid() || !State.MatchesKey(Key) || State.bFullySearched || State.TotalItems <= 0)
	{
		EquipModLootSearchProgressText->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	const int32 RevealedCount = State.RevealedItemIds.Num();
	EquipModLootSearchProgressText->SetText(FText::Format(
		NSLOCTEXT("BTZLootSearch", "Progress", "Осмотр... {0}/{1}"),
		FText::AsNumber(RevealedCount),
		FText::AsNumber(State.TotalItems)));
	EquipModLootSearchProgressText->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UInventoryWidget::ApplyHalfScreenModWindowLayout(UBorder* WindowBorder, const float MinWidth, const float MinHeight) const
{
	if (!WindowBorder)
	{
		return;
	}

	UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(WindowBorder->Slot);
	if (!CanvasSlot)
	{
		return;
	}

	FVector2D ViewportLocal = GetCachedGeometry().GetLocalSize();
	if (ViewportLocal.X < 1.f || ViewportLocal.Y < 1.f)
	{
		const float DpiScale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), 0.001f);
		ViewportLocal = UWidgetLayoutLibrary::GetViewportSize(this) / DpiScale;
	}
	if (ViewportLocal.X < 1.f || ViewportLocal.Y < 1.f)
	{
		ViewportLocal = FVector2D(1920.f, 1080.f);
	}

	const FVector2D HalfSize(
		FMath::Max(MinWidth, ViewportLocal.X * 0.5f),
		FMath::Max(MinHeight, ViewportLocal.Y * 0.5f));
	const FVector2D CenteredPos(
		FMath::Max(0.f, (ViewportLocal.X - HalfSize.X) * 0.5f),
		FMath::Max(0.f, (ViewportLocal.Y - HalfSize.Y) * 0.5f));

	CanvasSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
	CanvasSlot->SetAlignment(FVector2D(0.f, 0.f));
	CanvasSlot->SetSize(HalfSize);
	CanvasSlot->SetPosition(CenteredPos);
}

void UInventoryWidget::OpenArmorModWindow(UEquippableItemData* ArmorItem)
{
    if (!ArmorItem) return;
    CloseWeaponModWindow();
    OpenedArmorForMods = ArmorItem;

    UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr);
    if (!RootCanvas) return;

    // Создаём окно, если ещё не создано
    if (!ArmorModWindowBorder)
    {
        ArmorModWindowBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ArmorModWindow"));
        ArmorModWindowBorder->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.02f, 0.95f));
        if (UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(ArmorModWindowBorder))
        {
            S->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
            S->SetAlignment(FVector2D(0.f, 0.f));
            S->SetPosition(FVector2D(200.f, 120.f));
            S->SetSize(FVector2D(500.f, 400.f));
            S->SetZOrder(9500);
        }

        ArmorModWindowCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ArmorModWindowCanvas"));
        ArmorModWindowBorder->SetContent(ArmorModWindowCanvas);

        // Кнопка закрытия (X)
        UButton* CloseBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ArmorModCloseBtn"));
        UTextBlock* CloseTxt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ArmorModCloseTxt"));
        CloseTxt->SetText(FText::FromString(TEXT("X")));
        CloseTxt->SetColorAndOpacity(FLinearColor::White);
        CloseBtn->AddChild(CloseTxt);
        CloseBtn->OnClicked.Clear();
        CloseBtn->OnClicked.AddDynamic(this, &UInventoryWidget::CloseArmorModWindow);

        if (UCanvasPanelSlot* CS = Cast<UCanvasPanelSlot>(ArmorModWindowCanvas->AddChildToCanvas(CloseBtn)))
        {
            CS->SetAnchors(FAnchors(1.f, 0.f, 1.f, 0.f));
            CS->SetAlignment(FVector2D(1.f, 0.f));
            CS->SetPosition(FVector2D(-8.f, 8.f));
            CS->SetSize(FVector2D(24.f, 24.f));
            CS->SetZOrder(100);
        }

        // Область превью (новый путь: UViewport)
        ArmorModViewport = WidgetTree->ConstructWidget<UViewport>(UViewport::StaticClass(), TEXT("ArmorModViewport"));
        // Важно: управление превью (ЛКМ/ПКМ/колесо) реализовано в InventoryWidget.
        // SelfHitTestInvisible пропускает хит-тест только "самого" виджета, но дети UViewport всё ещё могут перехватывать колесо.
        // Поэтому делаем полностью прозрачным для ввода.
        ArmorModViewport->SetVisibility(ESlateVisibility::HitTestInvisible);
        if (UCanvasPanelSlot* VS = Cast<UCanvasPanelSlot>(ArmorModWindowCanvas->AddChildToCanvas(ArmorModViewport)))
        {
            VS->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
            VS->SetAlignment(FVector2D(0.f, 0.f));
            VS->SetOffsets(FMargin(12.f, 36.f, 12.f, 40.f));
            VS->SetZOrder(1);
        }

        // Legacy/fallback preview path (RenderTarget->Image)
        ArmorModImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ArmorModImage"));
        if (UCanvasPanelSlot* IS = Cast<UCanvasPanelSlot>(ArmorModWindowCanvas->AddChildToCanvas(ArmorModImage)))
        {
            IS->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
            IS->SetAlignment(FVector2D(0.f, 0.f));
            // UE57 migration note: stretch-слот в Canvas ожидает margins через offsets.
            // Отрицательные размеры здесь могут давать пустую/чёрную область превью.
            IS->SetOffsets(FMargin(12.f, 36.f, 12.f, 40.f));
            IS->SetZOrder(0);
        }
        ArmorModImage->SetVisibility(ESlateVisibility::Collapsed);

        // Подсказка: вращение по трём осям
        UTextBlock* RotateHint = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ArmorModRotateHint"));
        RotateHint->SetText(FText::FromString(TEXT("Превью: ЛКМ — поворот; Колесо — зум. Тяните край окна — размер.")));
        RotateHint->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.85f, 0.9f)));
        if (UCanvasPanelSlot* HS = Cast<UCanvasPanelSlot>(ArmorModWindowCanvas->AddChildToCanvas(RotateHint)))
        {
            HS->SetAnchors(FAnchors(0.5f, 1.f, 0.5f, 1.f));
            HS->SetAlignment(FVector2D(0.5f, 1.f));
            HS->SetPosition(FVector2D(-180.f, -28.f));
            HS->SetSize(FVector2D(360.f, 22.f));
            HS->SetZOrder(10);
        }
    }

    ArmorModWindowBorder->SetVisibility(ESlateVisibility::Visible);
	ApplyHalfScreenModWindowLayout(ArmorModWindowBorder, ArmorModMinWidth, ArmorModMinHeight);
    ArmorModPreviewScale = 1.f;
    if (ArmorModViewport)
    {
        ArmorModViewport->SetVisibility(ESlateVisibility::HitTestInvisible);
    }
    if (ArmorModImage)
    {
        ArmorModImage->SetRenderTransform(FWidgetTransform());
    }

    // Уничтожаем предыдущий превью-актор, если был
    if (ArmorModPreviewActor)
    {
        ArmorModPreviewActor->Destroy();
        ArmorModPreviewActor = nullptr;
    }
    ArmorModRenderTarget = nullptr;

    // Гарантируем, что в данных есть EquippedMesh, иначе превью будет пустым.
    if (!ArmorItem->EquippedMesh || !ArmorItem->EquippedMesh->IsValidLowLevel())
    {
        // Пытаемся подхватить дефолтный меш бронежилета
        const FString FallbackPath = TEXT("/Game/BackToZaraysk/Core/Items/Equipment/SK_Bulletproof_Bege.SK_Bulletproof_Bege");
        if (USkeletalMesh* FallbackSk = LoadObject<USkeletalMesh>(nullptr, *FallbackPath))
        {
            ArmorItem->EquippedMesh = FallbackSk;
        }
        else
        {
            // Последний шанс — куб из Engine
            const FString CubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
            if (UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, *CubePath))
            {
                ArmorItem->EquippedMesh = CubeMesh;
            }
        }
    }

    UWorld* SpawnWorld = nullptr;
    if (ArmorModViewport && ArmorModViewport->GetViewportWorld())
    {
        SpawnWorld = ArmorModViewport->GetViewportWorld();
    }
    else
    {
        SpawnWorld = GetWorld();
    }
    if (SpawnWorld)
    {
        auto ApplyArmorPreviewBrush = [this](UTextureRenderTarget2D* InRT)
        {
            if (!ArmorModImage || !InRT)
            {
                return;
            }

            // UE57 migration note: полностью переписанный вывод RT через MID с принудительно непрозрачной альфой.
            if (!ArmorModPreviewMID)
            {
                UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(
                    nullptr,
                    TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Translucent.Widget3DPassThrough_Translucent"));
                if (BaseMat)
                {
                    ArmorModPreviewMID = UMaterialInstanceDynamic::Create(BaseMat, this);
                }
            }

            if (ArmorModPreviewMID)
            {
                ArmorModPreviewMID->SetTextureParameterValue(TEXT("SlateUI"), InRT);
                ArmorModPreviewMID->SetVectorParameterValue(TEXT("TintColorAndOpacity"), FLinearColor::White);
                ArmorModPreviewMID->SetVectorParameterValue(TEXT("BackColor"), FLinearColor::White);
                ArmorModPreviewMID->SetScalarParameterValue(TEXT("OpacityFromTexture"), 0.0f);
                ArmorModImage->SetBrushFromMaterial(ArmorModPreviewMID);
            }
            else
            {
                FSlateBrush Brush;
                Brush.SetResourceObject(InRT);
                Brush.ImageSize = FVector2D(1024.f, 1024.f);
                Brush.DrawAs = ESlateBrushDrawType::Image;
                ArmorModImage->SetBrush(Brush);
            }

            ArmorModImage->SetColorAndOpacity(FLinearColor::White);
            ArmorModImage->SetRenderOpacity(1.0f);
            ArmorModImage->SetRenderTransform(FWidgetTransform());
            ArmorModImage->InvalidateLayoutAndVolatility();
        };

        // Создаём RenderTarget (владелец — виджет)
        ArmorModRenderTarget = NewObject<UTextureRenderTarget2D>(this, UTextureRenderTarget2D::StaticClass(), NAME_None, RF_Transient);
        if (ArmorModRenderTarget)
        {
            ArmorModRenderTarget->RenderTargetFormat = RTF_RGBA16f;
            ArmorModRenderTarget->InitAutoFormat(1024, 1024);
            ArmorModRenderTarget->ClearColor = FLinearColor(0.08f, 0.08f, 0.08f, 1.0f);
            ArmorModRenderTarget->UpdateResource();
        }

        FActorSpawnParameters SpawnParams;
        SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        // Размещаем актор далеко от игрового мира, чтобы не мешать
        FVector SpawnLoc(10000.f, 10000.f, 0.f);
        AArmorModPreviewActor* Preview = SpawnWorld->SpawnActor<AArmorModPreviewActor>(SpawnLoc, FRotator::ZeroRotator, SpawnParams);
        if (Preview && ArmorModRenderTarget)
        {
            ArmorModPreviewActor = Preview;
            
            // Отображаем визуал объекта (меш бронежилета из EquippedMesh)
            Preview->SetMeshFromEquipped(ArmorItem->EquippedMesh);
            if (ArmorModViewport)
            {
                // Стартовый fit-to-frame: используем авто-подобранную дистанцию из PreviewActor.
                const FVector BaseLoc = Preview->GetActorLocation();
                const FVector CamLoc = BaseLoc + FVector(
                    Preview->CameraDistance + Preview->CameraPanOffset.X,
                    Preview->CameraPanOffset.Y,
                    Preview->CameraPanOffset.Z);
                ArmorModViewport->SetViewLocation(CamLoc);
                ArmorModViewport->SetViewRotation((BaseLoc - CamLoc).Rotation());
            }
            // Визуальная сетка для установки модулей (из броника или по умолчанию из bounds)
            Preview->SetModGrids(ArmorItem->ModSideGrids);
            Preview->SetInstalledMods(ArmorItem);
            // Сохраняем указатель на RT в локальную переменную для захвата в лямбде
            UTextureRenderTarget2D* LocalRT = ArmorModRenderTarget;
            
            // Устанавливаем RT сразу
            Preview->SetRenderTarget(LocalRT);
            ApplyArmorPreviewBrush(LocalRT);
            
            // Небольшая задержка перед обновлением UI, чтобы RT успел захватить сцену
            SpawnWorld->GetTimerManager().SetTimerForNextTick([this, Preview, LocalRT]()
            {
                if (Preview && LocalRT && ArmorModImage)
                {
                    if (ArmorModPreviewMID)
                    {
                        ArmorModPreviewMID->SetTextureParameterValue(TEXT("SlateUI"), LocalRT);
                    }
                    
                    // Еще одно обновление через кадр для гарантии
                    if (UWorld* World = GetWorld())
                    {
                        World->GetTimerManager().SetTimerForNextTick([this, LocalRT]()
                        {
                            if (ArmorModImage && LocalRT && ArmorModPreviewMID)
                            {
                                ArmorModPreviewMID->SetTextureParameterValue(TEXT("SlateUI"), LocalRT);
                                ArmorModImage->InvalidateLayoutAndVolatility();
                            }
                        });
                    }
                }
            });
        }
        else
        {
            if (Preview) Preview->Destroy();
            ArmorModPreviewActor = nullptr;
            ArmorModPreviewMID = nullptr;
            if (ArmorModImage)
            {
                ArmorModImage->SetVisibility(ESlateVisibility::Visible);
                UTexture2D* Icon = ArmorItem->Icon
                    ? ArmorItem->Icon
                    : LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
                FSlateBrush Brush;
                Brush.SetResourceObject(Icon);
                Brush.ImageSize = FVector2D(256.f, 256.f);
                ArmorModImage->SetBrush(Brush);
            }
        }
    }
}

void UInventoryWidget::CloseArmorModWindow()
{
    bArmorModInstallWaitingClick = false;
    ArmorModContextMenuModIndex = -1;
    ClearArmorModHighlight();
    OpenedArmorForMods = nullptr;
    bDraggingArmorModWindow = false;
    bResizingArmorModWindow = false;
    bRotatingArmorPreview = false;
    bPanningArmorPreview = false;
    bArmorPreviewRmbClickCandidate = false;

    if (ArmorModPreviewActor)
    {
        ArmorModPreviewActor->Destroy();
        ArmorModPreviewActor = nullptr;
    }
    ArmorModRenderTarget = nullptr;
    ArmorModPreviewMID = nullptr;

    if (ArmorModWindowBorder)
    {
        ArmorModWindowBorder->SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UInventoryWidget::OpenWeaponModWindow(UWeaponBaseItemData* WeaponItem)
{
    if (!WeaponItem)
    {
        return;
    }
    CloseArmorModWindow();
    OpenedWeaponForMods = WeaponItem;

    UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr);
    if (!RootCanvas)
    {
        return;
    }

    if (!WeaponModWindowBorder)
    {
        WeaponModWindowBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("WeaponModWindow"));
        WeaponModWindowBorder->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.02f, 0.95f));
        if (UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(WeaponModWindowBorder))
        {
            S->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
            S->SetAlignment(FVector2D(0.f, 0.f));
            S->SetPosition(FVector2D(220.f, 140.f));
            S->SetSize(FVector2D(520.f, 420.f));
            S->SetZOrder(9501);
        }

        WeaponModWindowCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("WeaponModWindowCanvas"));
        WeaponModWindowBorder->SetContent(WeaponModWindowCanvas);

        UButton* CloseBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("WeaponModCloseBtn"));
        UTextBlock* CloseTxt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("WeaponModCloseTxt"));
        CloseTxt->SetText(FText::FromString(TEXT("X")));
        CloseTxt->SetColorAndOpacity(FLinearColor::White);
        CloseBtn->AddChild(CloseTxt);
        CloseBtn->OnClicked.Clear();
        CloseBtn->OnClicked.AddDynamic(this, &UInventoryWidget::CloseWeaponModWindow);

        if (UCanvasPanelSlot* CS = Cast<UCanvasPanelSlot>(WeaponModWindowCanvas->AddChildToCanvas(CloseBtn)))
        {
            CS->SetAnchors(FAnchors(1.f, 0.f, 1.f, 0.f));
            CS->SetAlignment(FVector2D(1.f, 0.f));
            CS->SetPosition(FVector2D(-8.f, 8.f));
            CS->SetSize(FVector2D(24.f, 24.f));
            CS->SetZOrder(100);
        }

        WeaponModViewport = WidgetTree->ConstructWidget<UViewport>(UViewport::StaticClass(), TEXT("WeaponModViewport"));
        WeaponModViewport->SetVisibility(ESlateVisibility::HitTestInvisible);
        if (UCanvasPanelSlot* VS = Cast<UCanvasPanelSlot>(WeaponModWindowCanvas->AddChildToCanvas(WeaponModViewport)))
        {
            VS->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
            VS->SetAlignment(FVector2D(0.f, 0.f));
            VS->SetOffsets(FMargin(12.f, 36.f, 12.f, 40.f));
            VS->SetZOrder(1);
        }

        WeaponModImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("WeaponModImage"));
        if (UCanvasPanelSlot* IS = Cast<UCanvasPanelSlot>(WeaponModWindowCanvas->AddChildToCanvas(WeaponModImage)))
        {
            IS->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
            IS->SetAlignment(FVector2D(0.f, 0.f));
            IS->SetOffsets(FMargin(12.f, 36.f, 12.f, 40.f));
            IS->SetZOrder(0);
        }
        WeaponModImage->SetVisibility(ESlateVisibility::Collapsed);

        UTextBlock* RotateHint = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("WeaponModRotateHint"));
        RotateHint->SetText(FText::FromString(TEXT("Оружие: ЛКМ — поворот; колесо — зум. Белые маркеры — сокеты; ПКМ по маркеру — тест.")));
        RotateHint->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.85f, 0.9f)));
        if (UCanvasPanelSlot* HS = Cast<UCanvasPanelSlot>(WeaponModWindowCanvas->AddChildToCanvas(RotateHint)))
        {
            HS->SetAnchors(FAnchors(0.5f, 1.f, 0.5f, 1.f));
            HS->SetAlignment(FVector2D(0.5f, 1.f));
            HS->SetPosition(FVector2D(-200.f, -28.f));
            HS->SetSize(FVector2D(400.f, 22.f));
            HS->SetZOrder(10);
        }
    }

    WeaponModWindowBorder->SetVisibility(ESlateVisibility::Visible);
	ApplyHalfScreenModWindowLayout(WeaponModWindowBorder, WeaponModMinWidth, WeaponModMinHeight);
    WeaponModPreviewScale = 1.f;
    if (WeaponModViewport)
    {
        WeaponModViewport->SetVisibility(ESlateVisibility::HitTestInvisible);
    }
    if (WeaponModImage)
    {
        WeaponModImage->SetRenderTransform(FWidgetTransform());
    }

    if (WeaponModPreviewActor)
    {
        WeaponModPreviewActor->Destroy();
        WeaponModPreviewActor = nullptr;
    }
    WeaponModRenderTarget = nullptr;

    if (!WeaponItem->EquippedMesh || !WeaponItem->EquippedMesh->IsValidLowLevel())
    {
        const FString CubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
        if (UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, *CubePath))
        {
            WeaponItem->EquippedMesh = CubeMesh;
        }
    }

    UWorld* SpawnWorld = nullptr;
    if (WeaponModViewport && WeaponModViewport->GetViewportWorld())
    {
        SpawnWorld = WeaponModViewport->GetViewportWorld();
    }
    else
    {
        SpawnWorld = GetWorld();
    }
    if (SpawnWorld)
    {
        auto ApplyWeaponPreviewBrush = [this](UTextureRenderTarget2D* InRT)
        {
            if (!WeaponModImage || !InRT)
            {
                return;
            }
            if (!WeaponModPreviewMID)
            {
                UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(
                    nullptr,
                    TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Translucent.Widget3DPassThrough_Translucent"));
                if (BaseMat)
                {
                    WeaponModPreviewMID = UMaterialInstanceDynamic::Create(BaseMat, this);
                }
            }
            if (WeaponModPreviewMID)
            {
                WeaponModPreviewMID->SetTextureParameterValue(TEXT("SlateUI"), InRT);
                WeaponModPreviewMID->SetVectorParameterValue(TEXT("TintColorAndOpacity"), FLinearColor::White);
                WeaponModPreviewMID->SetVectorParameterValue(TEXT("BackColor"), FLinearColor::White);
                WeaponModPreviewMID->SetScalarParameterValue(TEXT("OpacityFromTexture"), 0.0f);
                WeaponModImage->SetBrushFromMaterial(WeaponModPreviewMID);
            }
            else
            {
                FSlateBrush Brush;
                Brush.SetResourceObject(InRT);
                Brush.ImageSize = FVector2D(1024.f, 1024.f);
                Brush.DrawAs = ESlateBrushDrawType::Image;
                WeaponModImage->SetBrush(Brush);
            }
            WeaponModImage->SetColorAndOpacity(FLinearColor::White);
            WeaponModImage->SetRenderOpacity(1.0f);
            WeaponModImage->SetRenderTransform(FWidgetTransform());
            WeaponModImage->InvalidateLayoutAndVolatility();
        };

        WeaponModRenderTarget = NewObject<UTextureRenderTarget2D>(this, UTextureRenderTarget2D::StaticClass(), NAME_None, RF_Transient);
        if (WeaponModRenderTarget)
        {
            WeaponModRenderTarget->RenderTargetFormat = RTF_RGBA16f;
            WeaponModRenderTarget->InitAutoFormat(1024, 1024);
            WeaponModRenderTarget->ClearColor = FLinearColor(0.08f, 0.08f, 0.08f, 1.0f);
            WeaponModRenderTarget->UpdateResource();
        }

        FActorSpawnParameters SpawnParams;
        SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        FVector SpawnLoc(10000.f, 12000.f, 0.f);
        AWeaponModPreviewActor* WPreview = SpawnWorld->SpawnActor<AWeaponModPreviewActor>(SpawnLoc, FRotator::ZeroRotator, SpawnParams);
        if (WPreview && WeaponModRenderTarget)
        {
            WeaponModPreviewActor = WPreview;
            WPreview->SetMeshFromEquipped(WeaponItem->EquippedMesh);
            WPreview->SetModSocketsHiddenFromWeaponModWindow(WeaponItem->ModSocketsHiddenFromModWindow);
            WPreview->RebuildSocketMarkers();
            WPreview->SetInstalledWeaponMods(WeaponItem);
            if (WeaponModViewport)
            {
                const FVector BaseLoc = WPreview->GetActorLocation();
                const FVector CamLoc = BaseLoc + FVector(
                    WPreview->CameraDistance + WPreview->CameraPanOffset.X,
                    WPreview->CameraPanOffset.Y,
                    WPreview->CameraPanOffset.Z);
                WeaponModViewport->SetViewLocation(CamLoc);
                WeaponModViewport->SetViewRotation((BaseLoc - CamLoc).Rotation());
            }
            UTextureRenderTarget2D* LocalRT = WeaponModRenderTarget;
            WPreview->SetRenderTarget(LocalRT);
            ApplyWeaponPreviewBrush(LocalRT);
            SpawnWorld->GetTimerManager().SetTimerForNextTick([this, WPreview, LocalRT]()
            {
                if (WPreview && LocalRT && WeaponModImage)
                {
                    if (WeaponModPreviewMID)
                    {
                        WeaponModPreviewMID->SetTextureParameterValue(TEXT("SlateUI"), LocalRT);
                    }
                    if (UWorld* World = GetWorld())
                    {
                        World->GetTimerManager().SetTimerForNextTick([this, LocalRT]()
                        {
                            if (WeaponModImage && LocalRT && WeaponModPreviewMID)
                            {
                                WeaponModPreviewMID->SetTextureParameterValue(TEXT("SlateUI"), LocalRT);
                                WeaponModImage->InvalidateLayoutAndVolatility();
                            }
                        });
                    }
                }
            });
        }
        else
        {
            if (WPreview)
            {
                WPreview->Destroy();
            }
            WeaponModPreviewActor = nullptr;
            WeaponModPreviewMID = nullptr;
            if (WeaponModImage)
            {
                WeaponModImage->SetVisibility(ESlateVisibility::Visible);
                UTexture2D* Icon = WeaponItem->Icon
                    ? WeaponItem->Icon
                    : LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
                FSlateBrush Brush;
                Brush.SetResourceObject(Icon);
                Brush.ImageSize = FVector2D(256.f, 256.f);
                WeaponModImage->SetBrush(Brush);
            }
        }
    }
}

void UInventoryWidget::CloseWeaponModWindow()
{
    WeaponModContextSocketIndex = INDEX_NONE;
    WeaponModContextMenuInstalledIndex = INDEX_NONE;
    bWeaponModInstallWaitingClick = false;
    WeaponModPendingInstallSocketName = NAME_None;
    OpenedWeaponForMods = nullptr;
    bDraggingWeaponModWindow = false;
    bResizingWeaponModWindow = false;
    bRotatingWeaponPreview = false;
    if (WeaponModPreviewActor)
    {
        WeaponModPreviewActor->Destroy();
        WeaponModPreviewActor = nullptr;
    }
    WeaponModRenderTarget = nullptr;
    WeaponModPreviewMID = nullptr;
    if (WeaponModWindowBorder)
    {
        WeaponModWindowBorder->SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UInventoryWidget::OnWeaponModContextInstallClicked()
{
    bWeaponModInstallWaitingClick = true;
    if (WeaponModPreviewActor && WeaponModContextSocketIndex != INDEX_NONE)
    {
        WeaponModPendingInstallSocketName = WeaponModPreviewActor->GetSocketNameByIndex(WeaponModContextSocketIndex);
    }
    else
    {
        WeaponModPendingInstallSocketName = NAME_None;
    }
    WeaponModContextSocketIndex = INDEX_NONE;
    if (UCanvasPanel* RootLocal = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr))
    {
        TArray<UWidget*> Children2 = RootLocal->GetAllChildren();
        for (UWidget* W2 : Children2)
        {
            if (W2 && W2->GetFName() == TEXT("ContextMenu"))
            {
                RootLocal->RemoveChild(W2);
                break;
            }
        }
    }
}

void UInventoryWidget::OnWeaponModContextUninstallClicked()
{
    if (!OpenedWeaponForMods || WeaponModContextMenuInstalledIndex < 0)
    {
        return;
    }
    APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
    if (!PlayerChar || !PlayerChar->InventoryComponent)
    {
        return;
    }
    FInventoryNetDropLocation WLoc;
    if (!PlayerChar->InventoryComponent->TryBuildNetDropLocationFromItem(OpenedWeaponForMods, WLoc))
    {
        return;
    }
    if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
    {
        PC->Server_UninstallWeaponMod(WLoc, WeaponModContextMenuInstalledIndex);
    }
    WeaponModContextMenuInstalledIndex = INDEX_NONE;
    WeaponModContextSocketIndex = INDEX_NONE;
    if (UWorld* W = GetWorld())
    {
        W->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            if (!IsValid(this))
            {
                return;
            }
            RefreshInventoryUI();
        }));
        FTimerHandle TmpHandle;
        W->GetTimerManager().SetTimer(TmpHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            if (!IsValid(this))
            {
                return;
            }
            RefreshInventoryUI();
        }), 0.2f, false);

        const int32 MaxAttempts = 10;
        const float AttemptStepSeconds = 0.016f;
        for (int32 Attempt = 0; Attempt < MaxAttempts; ++Attempt)
        {
            const float Delay = AttemptStepSeconds * Attempt;
            FTimerHandle PreviewHandle;
            W->GetTimerManager().SetTimer(
                PreviewHandle,
                FTimerDelegate::CreateWeakLambda(this, [this, Attempt]()
                {
                    if (!IsValid(this))
                    {
                        return;
                    }
                    const bool bDragActive = (UWidgetBlueprintLibrary::GetDragDroppingContent() != nullptr);
                    if (bDragActive && Attempt + 1 < 10)
                    {
                        return;
                    }
                    APlayerCharacter* PC = Cast<APlayerCharacter>(GetOwningPlayerPawn());
                    if (!PC || !PC->InventoryComponent)
                    {
                        return;
                    }
                    if (OpenedWeaponForMods)
                    {
                        if (UInventoryItemData* Remapped = ResolveCurrentOpenStorageItem(OpenedWeaponForMods.Get(), PC))
                        {
                            OpenedWeaponForMods = Cast<UWeaponBaseItemData>(Remapped);
                        }
                    }
                    if (WeaponModPreviewActor && OpenedWeaponForMods)
                    {
                        WeaponModPreviewActor->SetInstalledWeaponMods(OpenedWeaponForMods);
                    }
                }),
                Delay,
                false);
        }
    }
    if (UCanvasPanel* Root = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr))
    {
        if (Root)
        {
            for (UWidget* Wdg : Root->GetAllChildren())
            {
                if (Wdg && Wdg->GetFName() == TEXT("ContextMenu"))
                {
                    Root->RemoveChild(Wdg);
                    break;
                }
            }
        }
    }
}

void UInventoryWidget::TryInstallWeaponModOnWeapon(UInventoryItemData* ModItem, FName SocketName)
{
    if (!ModItem || !OpenedWeaponForMods)
    {
        return;
    }
    UWpnModBaseItemData* WM = Cast<UWpnModBaseItemData>(ModItem);
    if (!WM || !OpenedWeaponForMods->CanInstallWeaponMod(SocketName, WM))
    {
        return;
    }
    APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
    if (!PlayerChar || !PlayerChar->InventoryComponent)
    {
        return;
    }
    UInventoryComponent* Inv = PlayerChar->InventoryComponent;
    FInventoryNetDropLocation WeaponLoc;
    FInventoryNetDropLocation ModLoc;
    if (!Inv->TryBuildNetDropLocationFromItem(OpenedWeaponForMods, WeaponLoc))
    {
        return;
    }
    if (!Inv->TryBuildNetDropLocationFromItem(ModItem, ModLoc))
    {
        return;
    }
    if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
    {
        PC->Server_InstallWeaponMod(WeaponLoc, ModLoc, SocketName);
    }

    if (UWorld* W = GetWorld())
    {
        const int32 MaxAttempts = 10;
        const float AttemptStepSeconds = 0.016f;
        for (int32 Attempt = 0; Attempt < MaxAttempts; ++Attempt)
        {
            const float Delay = AttemptStepSeconds * Attempt;
            FTimerHandle TmpHandle;
            W->GetTimerManager().SetTimer(
                TmpHandle,
                FTimerDelegate::CreateWeakLambda(this, [this, Attempt]()
                {
                    if (!IsValid(this))
                    {
                        return;
                    }
                    const bool bDragActive = (UWidgetBlueprintLibrary::GetDragDroppingContent() != nullptr);
                    if (bDragActive && Attempt + 1 < MaxAttempts)
                    {
                        return;
                    }
                    APlayerCharacter* PC = Cast<APlayerCharacter>(GetOwningPlayerPawn());
                    if (!PC || !PC->InventoryComponent)
                    {
                        return;
                    }
                    if (OpenedWeaponForMods)
                    {
                        if (UInventoryItemData* Remapped = ResolveCurrentOpenStorageItem(OpenedWeaponForMods.Get(), PC))
                        {
                            OpenedWeaponForMods = Cast<UWeaponBaseItemData>(Remapped);
                        }
                    }
                    if (WeaponModPreviewActor && OpenedWeaponForMods)
                    {
                        WeaponModPreviewActor->SetInstalledWeaponMods(OpenedWeaponForMods);
                    }
                }),
                Delay,
                false);
        }
    }
}

bool UInventoryWidget::TryInstallWeaponModFromWaiting(UInventoryItemData* ModItem)
{
    if (!bWeaponModInstallWaitingClick || !ModItem || !OpenedWeaponForMods || WeaponModPendingInstallSocketName.IsNone())
    {
        return false;
    }
    UWpnModBaseItemData* WM = Cast<UWpnModBaseItemData>(ModItem);
    if (!WM)
    {
        return false;
    }
    if (!OpenedWeaponForMods->CanInstallWeaponMod(WeaponModPendingInstallSocketName, WM))
    {
        return false;
    }
    TryInstallWeaponModOnWeapon(ModItem, WeaponModPendingInstallSocketName);
    bWeaponModInstallWaitingClick = false;
    WeaponModPendingInstallSocketName = NAME_None;
    return true;
}

bool UInventoryWidget::TryLoadMagazineFromWaiting(UInventoryItemData* AmmoItem)
{
	if (!bMagazineLoadWaitingClick || !PendingMagazineForLoad || !AmmoItem)
	{
		return false;
	}
	UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(AmmoItem);
	UWpnModMagBaseItemData* Mag = PendingMagazineForLoad;
	if (!Ammo || !Mag)
	{
		return false;
	}
	if (Mag->CurrentCapacity >= Mag->AmmoCapacity)
	{
		return false;
	}
	if (Mag->Caliber == EFirearmCaliber::None || Ammo->Caliber != Mag->Caliber)
	{
		return false;
	}
	APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
	if (!PlayerChar || !PlayerChar->InventoryComponent)
	{
		return false;
	}
	UInventoryComponent* Inv = PlayerChar->InventoryComponent;
	FInventoryNetDropLocation MagLoc;
	FInventoryNetDropLocation AmmoLoc;
	if (!Inv->TryBuildNetDropLocationFromItem(Mag, MagLoc))
	{
		return false;
	}
	if (!Inv->TryBuildNetDropLocationFromItem(Ammo, AmmoLoc))
	{
		return false;
	}
	if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
	{
		PC->Server_StartLoadMagazine(Mag, MagLoc, Ammo, AmmoLoc);
	}
	bMagazineLoadWaitingClick = false;
	PendingMagazineForLoad = nullptr;
	RefreshInventoryUI();
	RefreshOpenedEquipModStorage();
	return true;
}

void UInventoryWidget::CancelMagazineLoadWaitingClick()
{
	bMagazineLoadWaitingClick = false;
	PendingMagazineForLoad = nullptr;
}

void UInventoryWidget::BeginMagazineLoadWaiting(UWpnModMagBaseItemData* Magazine)
{
	bMagazineLoadWaitingClick = (Magazine != nullptr);
	PendingMagazineForLoad = Magazine;
}

void UInventoryWidget::CancelWeaponModInstallWaitingClick()
{
    bWeaponModInstallWaitingClick = false;
    WeaponModPendingInstallSocketName = NAME_None;
}

void UInventoryWidget::ClearArmorModHighlight()
{
    if (ArmorModPreviewActor)
    {
        TArray<AArmorModPreviewActor::FHighlightCell> Empty;
        ArmorModPreviewActor->SetHighlightCells(Empty);
    }
}

void UInventoryWidget::CancelArmorModInstallWaitingClick()
{
    bArmorModInstallWaitingClick = false;
    ClearArmorModHighlight();
}

bool UInventoryWidget::AnyModCanInstallAtArmorCell(int32 Side, int32 CellX, int32 CellY) const
{
    if (!OpenedArmorForMods || !OpenedArmorForMods->bIsModdable) return false;
    APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
    if (!PlayerChar || !PlayerChar->InventoryComponent) return false;
    UInventoryComponent* Inv = PlayerChar->InventoryComponent;
    return AnyItemMatchesInstallSources(Inv, [this, Side, CellX, CellY](UInventoryItemData* Item) -> bool
    {
        if (!Item) return false;
        UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(Item);
        if (!Mod) return false;
        FIntPoint Foot = UEquippableItemData::GetModFootprint(Item);
        return OpenedArmorForMods->CanInstallModAt(Side, CellX, CellY, Foot);
    });
}

bool UInventoryWidget::AnyWeaponModCanInstallOnSocket(FName SocketName) const
{
    if (!OpenedWeaponForMods || SocketName.IsNone())
    {
        return false;
    }
    APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
    if (!PlayerChar || !PlayerChar->InventoryComponent)
    {
        return false;
    }
    UInventoryComponent* Inv = PlayerChar->InventoryComponent;
    return AnyItemMatchesInstallSources(Inv, [this, SocketName](UInventoryItemData* Item) -> bool
    {
        if (!Item)
        {
            return false;
        }
        UWpnModBaseItemData* Mod = Cast<UWpnModBaseItemData>(Item);
        if (!Mod)
        {
            return false;
        }
        return OpenedWeaponForMods->CanInstallWeaponMod(SocketName, Mod);
    });
}

void UInventoryWidget::TryInstallModOnArmor(UInventoryItemData* ModItem, int32 Side, int32 CellX, int32 CellY)
{
    if (!ModItem || !OpenedArmorForMods || !OpenedArmorForMods->bIsModdable) return;
    FIntPoint Foot = UEquippableItemData::GetModFootprint(ModItem);
    if (!OpenedArmorForMods->CanInstallModAt(Side, CellX, CellY, Foot)) return;
    if (ArmorModPreviewActor && ArmorModPreviewActor->WouldCandidateModOverlapExistingMods(ModItem, Side, CellX, CellY)) return;
    APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
    if (!PlayerChar || !PlayerChar->InventoryComponent) return;
    UInventoryComponent* Inv = PlayerChar->InventoryComponent;
    FInventoryNetDropLocation ArmorLoc;
    FInventoryNetDropLocation ModLoc;
    if (!Inv->TryBuildNetDropLocationFromItem(OpenedArmorForMods, ArmorLoc)) return;
    if (!Inv->TryBuildNetDropLocationFromItem(ModItem, ModLoc)) return;
    if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
    {
        PC->Server_InstallArmorMod(ArmorLoc, ModLoc, Side, CellX, CellY);
    }
    ClearArmorModHighlight();

    // Клиент: InstalledMods реплицируется с сервера и может приехать после этого вызова.
    // Чтобы мод гарантированно появился в окне модификации (а не только после переоткрытия),
    // делаем локальную синхронизацию окна несколькими попытками после установки.
    //
    // Важно: пересобирать UMG-гриды делаем только когда drag-drop уже завершён,
    // чтобы не сломать DnD-пейлоад.
    if (UWorld* W = GetWorld())
    {
        const int32 MaxAttempts = 10;
        const float AttemptStepSeconds = 0.016f;

        for (int32 Attempt = 0; Attempt < MaxAttempts; ++Attempt)
        {
            const float Delay = AttemptStepSeconds * Attempt;
            FTimerHandle TmpHandle;
            W->GetTimerManager().SetTimer(
                TmpHandle,
                FTimerDelegate::CreateWeakLambda(this, [this, Attempt]()
                {
                    if (!IsValid(this))
                    {
                        return;
                    }

                    const bool bDragActive = (UWidgetBlueprintLibrary::GetDragDroppingContent() != nullptr);
                    if (bDragActive && Attempt + 1 < MaxAttempts)
                    {
                        return;
                    }

                    APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
                    if (!PlayerChar || !PlayerChar->InventoryComponent) return;

                    if (OpenedArmorForMods)
                    {
                        if (UEquippableItemData* LatestEq = PlayerChar->InventoryComponent->GetEquippedItem(
                                OpenedArmorForMods->EquipmentSlot))
                        {
                            OpenedArmorForMods = LatestEq;
                        }
                    }

                    // 1) 3D превью: не зависит от UMG-payload.
                    if (ArmorModPreviewActor && OpenedArmorForMods)
                    {
                        ArmorModPreviewActor->SetInstalledMods(OpenedArmorForMods);
                    }

                    // 2) UI-гриды окна модификации.
                    if (ArmorModWindowBorder && ArmorModWindowBorder->GetVisibility() == ESlateVisibility::Visible && RightPanelRef)
                    {
                        if (ArmorModGrids.Num() > 0)
                        {
                            DestroyArmorModGrids();
                        }
                        CreateArmorModGrids();
                        UpdateArmorModGrids();
                    }
                }),
                Delay,
                false);
        }
    }
}

bool UInventoryWidget::TryInstallModOnArmorFromWaiting(UInventoryItemData* ModItem)
{
    if (!bArmorModInstallWaitingClick || !ModItem || !OpenedArmorForMods) return false;
    UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(ModItem);
    if (!Mod) return false;
    FIntPoint Foot = UEquippableItemData::GetModFootprint(ModItem);
    if (!OpenedArmorForMods->CanInstallModAt(ArmorModInstallSide, ArmorModInstallCellX, ArmorModInstallCellY, Foot)) return false;
    TryInstallModOnArmor(ModItem, ArmorModInstallSide, ArmorModInstallCellX, ArmorModInstallCellY);
    bArmorModInstallWaitingClick = false;
    return true;
}

void UInventoryWidget::OnArmorModContextInstallClicked()
{
    bArmorModInstallWaitingClick = true;
    UCanvasPanel* Root = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr);
    if (Root) for (UWidget* W : Root->GetAllChildren()) if (W && W->GetFName() == TEXT("ContextMenu")) { Root->RemoveChild(W); break; }
}

void UInventoryWidget::OnArmorModContextUninstallClicked()
{
    if (!OpenedArmorForMods || ArmorModContextMenuModIndex < 0) return;
    APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
    if (!PlayerChar || !PlayerChar->InventoryComponent) return;
    FInventoryNetDropLocation ArmorLoc;
    if (!PlayerChar->InventoryComponent->TryBuildNetDropLocationFromItem(OpenedArmorForMods, ArmorLoc)) return;
    if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(GetOwningPlayer()))
    {
        PC->Server_UninstallArmorMod(ArmorLoc, ArmorModContextMenuModIndex);
    }
    ArmorModContextMenuModIndex = -1;
    ClearArmorModHighlight();
    if (UWorld* W = GetWorld())
    {
        W->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            if (!IsValid(this)) return;
            RefreshInventoryUI();
        }));

        FTimerHandle TmpHandle;
        W->GetTimerManager().SetTimer(TmpHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            if (!IsValid(this)) return;
            RefreshInventoryUI();
        }), 0.2f, false);

        const int32 ArmorUninstallMaxAttempts = 10;
        const float ArmorUninstallStep = 0.016f;
        for (int32 Attempt = 0; Attempt < ArmorUninstallMaxAttempts; ++Attempt)
        {
            const float Delay = ArmorUninstallStep * Attempt;
            FTimerHandle ArmorPreviewHandle;
            W->GetTimerManager().SetTimer(
                ArmorPreviewHandle,
                FTimerDelegate::CreateWeakLambda(this, [this, Attempt]()
                {
                    if (!IsValid(this))
                    {
                        return;
                    }
                    const bool bDragActive = (UWidgetBlueprintLibrary::GetDragDroppingContent() != nullptr);
                    if (bDragActive && Attempt + 1 < 10)
                    {
                        return;
                    }
                    APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(GetOwningPlayerPawn());
                    if (!PlayerChar || !PlayerChar->InventoryComponent)
                    {
                        return;
                    }
                    if (OpenedArmorForMods)
                    {
                        if (UEquippableItemData* LatestEq = PlayerChar->InventoryComponent->GetEquippedItem(
                                OpenedArmorForMods->EquipmentSlot))
                        {
                            OpenedArmorForMods = LatestEq;
                        }
                    }
                    if (ArmorModPreviewActor && OpenedArmorForMods)
                    {
                        ArmorModPreviewActor->SetInstalledMods(OpenedArmorForMods);
                    }
                    if (ArmorModWindowBorder && ArmorModWindowBorder->GetVisibility() == ESlateVisibility::Visible && RightPanelRef)
                    {
                        if (ArmorModGrids.Num() > 0)
                        {
                            DestroyArmorModGrids();
                        }
                        CreateArmorModGrids();
                        UpdateArmorModGrids();
                    }
                }),
                Delay,
                false);
        }
    }
    UCanvasPanel* Root = Cast<UCanvasPanel>(WidgetTree ? WidgetTree->RootWidget : nullptr);
    if (Root) for (UWidget* W : Root->GetAllChildren()) if (W && W->GetFName() == TEXT("ContextMenu")) { Root->RemoveChild(W); break; }
}

// Функции для работы с рюкзаком


