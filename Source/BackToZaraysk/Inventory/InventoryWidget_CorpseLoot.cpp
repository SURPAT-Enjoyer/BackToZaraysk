// Corpse loot overlay UI (included from InventoryWidget build — merged at link time).

#include "InventoryWidget.h"
#include "InventoryItemWidget.h"
#include "EquippableItemData.h"
#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Characters/PlayerCharacter.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Characters/Controllers/BTZPlayerController.h"
#include "BackToZaraysk/Inventory/LootSearch/BTZLootSearchQueueBuilder.h"
#include "BackToZaraysk/Inventory/LootSearch/BTZLootSearchSubsystem.h"
#include "BackToZaraysk/Inventory/LootSearch/BTZLootSearchSettings.h"
#include "BackToZaraysk/GameData/Items/WeaponBase.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Blueprint/WidgetTree.h"

namespace
{
	static constexpr float CorpseLootHeaderH = 36.f;
}

UInventoryComponent* UInventoryWidget::GetCorpseLootInventory() const
{
	if (ABTZBaseCharacter* Corpse = CorpseLootTarget.Get())
	{
		return Corpse->FindComponentByClass<UInventoryComponent>();
	}
	return nullptr;
}

ABTZBaseCharacter* UInventoryWidget::ResolveLootCorpseForGridName(const FString& GridName) const
{
	if (GridName.StartsWith(TEXT("corpse_")))
	{
		return CorpseLootTarget.Get();
	}
	return nullptr;
}

void UInventoryWidget::OpenCorpseLootView(ABTZBaseCharacter* Corpse)
{
	if (!IsValid(Corpse) || !Corpse->IsDead())
	{
		return;
	}
	CorpseLootTarget = Corpse;
	if (UInventoryComponent* Inv = GetCorpseLootInventory())
	{
		Inv->ApplyCorpseLootViewerState();
	}
	EnsureCorpseLootPanelBuilt();
	if (CorpseLootOverlayBorder)
	{
		CorpseLootOverlayBorder->SetVisibility(ESlateVisibility::Visible);
	}
	UpdateCorpseLootUI();
}

void UInventoryWidget::CloseCorpseLootView()
{
	ABTZBaseCharacter* ClosingCorpse = CorpseLootTarget.Get();
	if (ABTZPlayerController* BTZPC = Cast<ABTZPlayerController>(GetOwningPlayer()))
	{
		if (UBTZLootSearchSubsystem* LootSearch = UBTZLootSearchSubsystem::Get(GetWorld()))
		{
			const FBTZLootSearchTargetKey Key = BTZLootSearchQueueBuilder::MakeCorpseSurfaceKey(ClosingCorpse);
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

	if (OpenedEquipModContextActor && ClosingCorpse && OpenedEquipModContextActor.Get() == ClosingCorpse)
	{
		CloseEquipModStorage();
	}
	CorpseLootTarget = nullptr;
	bDraggingCorpseLootWindow = false;
	bResizingCorpseLootWindow = false;
	if (CorpseLootOverlayBorder)
	{
		CorpseLootOverlayBorder->SetVisibility(ESlateVisibility::Collapsed);
	}
	GridAreas.RemoveAll([](const FGridArea& A) { return A.Name.StartsWith(TEXT("corpse_")); });
}

void UInventoryWidget::HandleCorpseLootCloseClicked()
{
	CloseCorpseLootView();
}

void UInventoryWidget::EnsureCorpseLootPanelBuilt()
{
	if (!WidgetTree)
	{
		return;
	}
	if (CorpseLootOverlayBorder && !CorpseLootCloseButton)
	{
		if (UCanvasPanel* R = Cast<UCanvasPanel>(WidgetTree->RootWidget))
		{
			R->RemoveChild(CorpseLootOverlayBorder);
		}
		CorpseLootOverlayBorder = nullptr;
		CorpseLootCanvas = nullptr;
		CorpseLootRightPanel = nullptr;
		CorpseLootDragBar = nullptr;
		CorpseLootCloseButton = nullptr;
		CorpseLootSearchProgressText = nullptr;
		CorpseHelmetSlotRef = nullptr;
		CorpseArmorSlotRef = nullptr;
		CorpseVestSlotRef = nullptr;
		CorpseBackpackSlotRef = nullptr;
		CorpseBeltSlotRef = nullptr;
		CorpsePrimaryWeaponSlotRef = nullptr;
		CorpseWeaponBackSlotRef = nullptr;
		CorpseHolsterSlotRef = nullptr;
		CorpseVestGrids.Empty();
		CorpseVestGridSizes.Empty();
		CorpseBackpackGrids.Empty();
		CorpseBackpackGridSizes.Empty();
		CachedCorpseVestLayoutHash = 0;
		CachedCorpseBackpackLayoutHash = 0;
		bCorpseLootPanelBuilt = false;
		GridAreas.RemoveAll([](const FGridArea& A) { return A.Name.StartsWith(TEXT("corpse_")); });
	}
	if (bCorpseLootPanelBuilt)
	{
		return;
	}
	UCanvasPanel* Root = Cast<UCanvasPanel>(WidgetTree->RootWidget);
	if (!Root)
	{
		return;
	}

	CorpseLootOverlayBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CorpseLootOverlay"));
	CorpseLootOverlayBorder->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.02f, 0.92f));
	if (UCanvasPanelSlot* OverlaySlot = Root->AddChildToCanvas(CorpseLootOverlayBorder))
	{
		OverlaySlot->SetAnchors(FAnchors(0.f, 0.5f, 0.f, 0.5f));
		OverlaySlot->SetAlignment(FVector2D(0.f, 0.5f));
		OverlaySlot->SetPosition(FVector2D(40.f, 0.f));
		OverlaySlot->SetSize(FVector2D(620.f, 820.f));
		OverlaySlot->SetZOrder(200);
	}

	CorpseLootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CorpseLootCanvas"));
	CorpseLootOverlayBorder->SetContent(CorpseLootCanvas);

	CorpseLootDragBar = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CorpseLootDragBar"));
	CorpseLootDragBar->SetBrushColor(FLinearColor(0.08f, 0.08f, 0.1f, 1.f));
	UHorizontalBox* TitleRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CorpseLootTitle"));
	Title->SetText(FText::FromString(TEXT("Лут")));
	Title->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	if (UHorizontalBoxSlot* TSlot = TitleRow->AddChildToHorizontalBox(Title))
	{
		TSlot->SetVerticalAlignment(VAlign_Center);
	}
	UBorder* TitleFlex = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	TitleFlex->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.f));
	if (UHorizontalBoxSlot* SpSlot = TitleRow->AddChildToHorizontalBox(TitleFlex))
	{
		SpSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	CorpseLootCloseButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("CorpseLootCloseBtn"));
	UTextBlock* CloseTxt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CorpseLootCloseTxt"));
	CloseTxt->SetText(FText::FromString(TEXT("X")));
	CloseTxt->SetColorAndOpacity(FLinearColor::White);
	CorpseLootCloseButton->AddChild(CloseTxt);
	CorpseLootCloseButton->OnClicked.AddDynamic(this, &UInventoryWidget::HandleCorpseLootCloseClicked);
	if (UHorizontalBoxSlot* CBSlot = TitleRow->AddChildToHorizontalBox(CorpseLootCloseButton))
	{
		CBSlot->SetHorizontalAlignment(HAlign_Right);
		CBSlot->SetVerticalAlignment(VAlign_Center);
	}
	CorpseLootSearchProgressText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CorpseLootSearchProgress"));
	CorpseLootSearchProgressText->SetColorAndOpacity(FLinearColor(0.85f, 0.9f, 1.f, 1.f));
	CorpseLootSearchProgressText->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* PS = TitleRow->AddChildToHorizontalBox(CorpseLootSearchProgressText))
	{
		PS->SetHorizontalAlignment(HAlign_Center);
		PS->SetVerticalAlignment(VAlign_Center);
		PS->SetPadding(FMargin(12.f, 0.f, 12.f, 0.f));
	}
	CorpseLootDragBar->SetContent(TitleRow);
	if (UCanvasPanelSlot* DragSlot = CorpseLootCanvas->AddChildToCanvas(CorpseLootDragBar))
	{
		DragSlot->SetPosition(FVector2D(0.f, 0.f));
		DragSlot->SetSize(FVector2D(620.f, CorpseLootHeaderH));
		DragSlot->SetZOrder(500);
	}

	auto AddCorpseEquipSlot = [&](const TCHAR* Label, float X, float Y, TObjectPtr<UBorder>& OutBorder)
	{
		UTextBlock* L = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		L->SetText(FText::FromString(Label));
		L->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		UBorder* Slot = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Slot->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.08f));
		if (UCanvasPanelSlot* LS = CorpseLootCanvas->AddChildToCanvas(L))
		{
			LS->SetPosition(FVector2D(X, Y));
			LS->SetSize(FVector2D(80.f, 18.f));
		}
		if (UCanvasPanelSlot* SS = CorpseLootCanvas->AddChildToCanvas(Slot))
		{
			SS->SetPosition(FVector2D(X, Y + 18.f));
			SS->SetSize(EquipmentSlotSize);
		}
		OutBorder = Slot;
	};

	float SlotY = 40.f + CorpseLootHeaderH;
	AddCorpseEquipSlot(TEXT("шлем"), 10.f, SlotY, CorpseHelmetSlotRef);
	AddCorpseEquipSlot(TEXT("броня"), 110.f, SlotY, CorpseArmorSlotRef);
	AddCorpseEquipSlot(TEXT("жилет"), 210.f, SlotY, CorpseVestSlotRef);
	AddCorpseEquipSlot(TEXT("рюкзак"), 310.f, SlotY, CorpseBackpackSlotRef);
	SlotY += 110.f;
	AddCorpseEquipSlot(TEXT("пояс"), 10.f, SlotY, CorpseBeltSlotRef);
	AddCorpseEquipSlot(TEXT("оружие"), 110.f, SlotY, CorpsePrimaryWeaponSlotRef);
	AddCorpseEquipSlot(TEXT("спина"), 210.f, SlotY, CorpseWeaponBackSlotRef);
	AddCorpseEquipSlot(TEXT("кобура"), 310.f, SlotY, CorpseHolsterSlotRef);

	CorpseLootRightPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CorpseLootRightPanel"));
	if (UCanvasPanelSlot* RP = CorpseLootCanvas->AddChildToCanvas(CorpseLootRightPanel))
	{
		RP->SetPosition(FVector2D(10.f, 260.f + CorpseLootHeaderH));
		RP->SetSize(FVector2D(580.f, 540.f));
	}

	const float PocketsTop = 0.f;
	const float CellSize = 60.f;
	const int32 GridGapPx = 6;
	const float StartX = 70.f;
	APlayerCharacter* PocketSource = nullptr;
	if (ABTZBaseCharacter* Corpse = CorpseLootTarget.Get())
	{
		PocketSource = Cast<APlayerCharacter>(Corpse);
	}
	const int32 MaxPockets = 4;
	const int32 PocketCount = PocketSource ? FMath::Clamp(PocketSource->PocketMiniGridCount, 0, MaxPockets) : MaxPockets;

	auto GetPocketCells = [&](int32 Index) -> FIntPoint
	{
		if (PocketSource && PocketSource->PocketMiniGridSizes.IsValidIndex(Index))
		{
			const FIntPoint C = PocketSource->PocketMiniGridSizes[Index];
			return FIntPoint(FMath::Max(1, C.X), FMath::Max(1, C.Y));
		}
		return FIntPoint(1, 1);
	};

	auto AddCorpsePocket = [&](const TCHAR* Name, float XPos, int32 CellsX, int32 CellsY)
	{
		const FVector2D PocketSize(CellSize * CellsX, CellSize * CellsY);
		UCanvasPanel* Grid = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), FName(Name));
		Grid->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		if (UCanvasPanelSlot* GS = CorpseLootRightPanel->AddChildToCanvas(Grid))
		{
			GS->SetPosition(FVector2D(XPos, PocketsTop));
			GS->SetSize(PocketSize);
		}
		if (UBorder* Bg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass()))
		{
			Bg->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.05f));
			Bg->SetVisibility(ESlateVisibility::HitTestInvisible);
			if (UCanvasPanelSlot* BGS = Grid->AddChildToCanvas(Bg))
			{
				BGS->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
				BGS->SetOffsets(FMargin(0.f));
			}
		}
		if (UCanvasPanelSlot* RightBase = Cast<UCanvasPanelSlot>(CorpseLootRightPanel->Slot))
		{
			FVector2D RootPos = RightBase->GetPosition() + FVector2D(XPos, PocketsTop);
			if (UCanvasPanelSlot* OverlayBase = Cast<UCanvasPanelSlot>(CorpseLootCanvas->Slot))
			{
				RootPos += OverlayBase->GetPosition();
			}
			if (UCanvasPanelSlot* WindowSlot = Cast<UCanvasPanelSlot>(CorpseLootOverlayBorder->Slot))
			{
				RootPos += WindowSlot->GetPosition();
			}
			RegisterGrid(Name, RootPos, PocketSize, CellsX, CellsY);
		}
	};

	float XPos = StartX;
	const int32 ActualPockets = FMath::Min(PocketCount, MaxPockets);
	for (int32 i = 0; i < ActualPockets; ++i)
	{
		const FIntPoint Cells = GetPocketCells(i);
		const FString PocketName = FString::Printf(TEXT("corpse_карман%d"), i + 1);
		AddCorpsePocket(*PocketName, XPos, Cells.X, Cells.Y);
		XPos += CellSize * Cells.X + GridGapPx;
	}

	bCorpseLootPanelBuilt = true;
	CorpseLootOverlayBorder->SetVisibility(ESlateVisibility::Collapsed);
}

void UInventoryWidget::UpdateCorpseLootUI()
{
	if (!CorpseLootTarget.IsValid())
	{
		return;
	}
	if (UInventoryComponent* Inv = GetCorpseLootInventory())
	{
		Inv->ApplyCorpseLootViewerState();
	}
	UpdateCorpseEquipmentSlots();
	UpdateCorpsePocketsGrid();
	// UX: в окне лута трупа рисуем только слоты и карманы.
	// Содержимое жилета/рюкзака/пояса открывается отдельно через "Открыть"/двойной клик (EquipModStorage).
	for (UCanvasPanel* G : CorpseVestGrids)
	{
		if (G) G->RemoveFromParent();
	}
	CorpseVestGrids.Empty();
	CorpseVestGridSizes.Empty();
	for (UCanvasPanel* G : CorpseBackpackGrids)
	{
		if (G) G->RemoveFromParent();
	}
	CorpseBackpackGrids.Empty();
	CorpseBackpackGridSizes.Empty();
	GridAreas.RemoveAll([](const FGridArea& A)
	{
		return A.Name.StartsWith(TEXT("corpse_жилет")) || A.Name.StartsWith(TEXT("corpse_рюкзак")) || A.Name.StartsWith(TEXT("corpse_VestGrid_"));
	});

	UpdateCorpseLootSearchProgress();
}

bool UInventoryWidget::ShouldRevealCorpseLootItem(UInventoryItemData* Item) const
{
	if (!Item)
	{
		return true;
	}

	ABTZBaseCharacter* Corpse = CorpseLootTarget.Get();
	const ABTZPlayerController* BTZPC = Cast<ABTZPlayerController>(GetOwningPlayer());
	if (!Corpse || !BTZPC)
	{
		return true;
	}

	return BTZPC->IsLootItemRevealedForCorpse(Corpse, Item);
}

void UInventoryWidget::RefreshCorpseLootSearchUI()
{
	if (!CorpseLootTarget.IsValid() || !CorpseLootOverlayBorder
		|| CorpseLootOverlayBorder->GetVisibility() != ESlateVisibility::Visible)
	{
		return;
	}
	UpdateCorpseLootUI();
}

void UInventoryWidget::UpdateCorpseLootSearchProgress()
{
	if (!CorpseLootSearchProgressText || !CorpseLootTarget.IsValid())
	{
		return;
	}

	const UBTZLootSearchSettings* Settings = UBTZLootSearchSettings::Get();
	if (!Settings || !Settings->bEnableLootSearch || !Settings->bSearchCorpseLoot)
	{
		CorpseLootSearchProgressText->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	ABTZBaseCharacter* Corpse = CorpseLootTarget.Get();
	ABTZPlayerController* BTZPC = Cast<ABTZPlayerController>(GetOwningPlayer());
	if (!Corpse || !BTZPC)
	{
		CorpseLootSearchProgressText->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	const FBTZLootSearchTargetKey Key = BTZLootSearchQueueBuilder::MakeCorpseSurfaceKey(Corpse);
	const FBTZLootSearchClientState& State = BTZPC->GetLootSearchClientState();
	if (!Key.IsValid() || !State.MatchesKey(Key) || State.bFullySearched || State.TotalItems <= 0)
	{
		CorpseLootSearchProgressText->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	CorpseLootSearchProgressText->SetText(FText::Format(
		NSLOCTEXT("BTZLootSearch", "CorpseProgress", "Осмотр... {0}/{1}"),
		FText::AsNumber(State.RevealedItemIds.Num()),
		FText::AsNumber(State.TotalItems)));
	CorpseLootSearchProgressText->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UInventoryWidget::UpdateCorpseEquipmentSlots()
{
	auto ClearSlot = [](UBorder* Border) { if (Border) Border->ClearChildren(); };
	ClearSlot(CorpseHelmetSlotRef);
	ClearSlot(CorpseArmorSlotRef);
	ClearSlot(CorpseVestSlotRef);
	ClearSlot(CorpseBackpackSlotRef);
	ClearSlot(CorpseBeltSlotRef);
	ClearSlot(CorpsePrimaryWeaponSlotRef);
	ClearSlot(CorpseWeaponBackSlotRef);
	ClearSlot(CorpseHolsterSlotRef);

	UInventoryComponent* Inv = GetCorpseLootInventory();
	if (!Inv)
	{
		return;
	}

	auto PutInSlot = [&](UBorder* Border, EEquipmentSlotType EquipSlot)
	{
		if (UEquippableItemData* Eq = Inv->GetEquippedItem(EquipSlot))
		{
			if (Border)
			{
				UInventoryItemWidget* ItemW = WidgetTree->ConstructWidget<UInventoryItemWidget>(UInventoryItemWidget::StaticClass());
				ItemW->bIsStaticEquipmentSlot = true;
				ItemW->Init(Eq, Eq->Icon, EquipmentSlotSize);
				if (!ShouldRevealCorpseLootItem(Eq))
				{
					ItemW->SetLootSearchUnrevealed(true);
				}
				Border->SetContent(ItemW);
			}
		}
	};

	PutInSlot(CorpseHelmetSlotRef, Helmet);
	PutInSlot(CorpseArmorSlotRef, Armor);
	PutInSlot(CorpseVestSlotRef, Vest);
	PutInSlot(CorpseBackpackSlotRef, EEquipmentSlotType::Backpack);
	PutInSlot(CorpseBeltSlotRef, Belt);
	PutInSlot(CorpsePrimaryWeaponSlotRef, PrimaryWeapon);
	PutInSlot(CorpseWeaponBackSlotRef, WeaponBack);
	PutInSlot(CorpseHolsterSlotRef, Holster);
}

void UInventoryWidget::UpdateCorpsePocketsGrid()
{
	if (!CorpseLootRightPanel)
	{
		return;
	}
	UInventoryComponent* Inv = GetCorpseLootInventory();
	if (!Inv)
	{
		return;
	}

	const TArray<TArray<TObjectPtr<UInventoryItemData>>*> PocketArrays = {
		&Inv->Pocket1Items, &Inv->Pocket2Items, &Inv->Pocket3Items, &Inv->Pocket4Items
	};

	APlayerCharacter* PocketSource = Cast<APlayerCharacter>(CorpseLootTarget.Get());
	const int32 CellSize = 60;

	for (int32 PocketIndex = 0; PocketIndex < 4; ++PocketIndex)
	{
		const FString PocketName = FString::Printf(TEXT("corpse_карман%d"), PocketIndex + 1);
		UCanvasPanel* PocketGrid = nullptr;
		for (UWidget* Child : CorpseLootRightPanel->GetAllChildren())
		{
			if (Child && Child->GetFName() == FName(*PocketName))
			{
				PocketGrid = Cast<UCanvasPanel>(Child);
				break;
			}
		}
		if (!PocketGrid)
		{
			continue;
		}

		PocketGrid->ClearChildren();
		FIntPoint Cells(1, 1);
		if (PocketSource && PocketSource->PocketMiniGridSizes.IsValidIndex(PocketIndex))
		{
			const FIntPoint C = PocketSource->PocketMiniGridSizes[PocketIndex];
			Cells = FIntPoint(FMath::Max(1, C.X), FMath::Max(1, C.Y));
		}
		for (int32 Row = 0; Row < Cells.Y; ++Row)
		{
			for (int32 Col = 0; Col < Cells.X; ++Col)
			{
				UBorder* Cell = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
				Cell->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.04f));
				if (UCanvasPanelSlot* CS = PocketGrid->AddChildToCanvas(Cell))
				{
					CS->SetPosition(FVector2D(Col * CellSize, Row * CellSize));
					CS->SetSize(FVector2D(CellSize, CellSize));
				}
			}
		}

		if (!PocketArrays[PocketIndex])
		{
			continue;
		}
		for (UInventoryItemData* Item : *PocketArrays[PocketIndex])
		{
			if (!Item)
			{
				continue;
			}
			int32 CellX = 0, CellY = 0;
			bool bRot = false;
			if (const FIntPoint* Cell = Inv->PocketCellByItem.Find(Item))
			{
				CellX = Cell->X;
				CellY = Cell->Y;
			}
			if (const bool* Rot = Inv->PocketRotByItem.Find(Item))
			{
				bRot = *Rot;
			}
			const int32 SX = bRot ? FMath::Max(1, Item->SizeInCellsY) : FMath::Max(1, Item->SizeInCellsX);
			const int32 SY = bRot ? FMath::Max(1, Item->SizeInCellsX) : FMath::Max(1, Item->SizeInCellsY);
			UInventoryItemWidget* ItemW = WidgetTree->ConstructWidget<UInventoryItemWidget>(UInventoryItemWidget::StaticClass());
			ItemW->Init(Item, Item->Icon, FVector2D(CellSize * SX, CellSize * SY));
			ItemW->bRotated = bRot;
			if (!ShouldRevealCorpseLootItem(Item))
			{
				ItemW->SetLootSearchUnrevealed(true);
			}
			if (UCanvasPanelSlot* IS = PocketGrid->AddChildToCanvas(ItemW))
			{
				IS->SetPosition(FVector2D(CellX * CellSize, CellY * CellSize));
				IS->SetSize(FVector2D(CellSize * SX, CellSize * SY));
			}
			ItemToWidget.Add(Item, ItemW);
		}
	}
}

void UInventoryWidget::UpdateCorpseVestGrid()
{
	UInventoryComponent* Inv = GetCorpseLootInventory();
	if (!Inv || !CorpseLootRightPanel)
	{
		return;
	}
	UEquippableItemData* EquippedVest = Cast<UEquippableItemData>(Inv->GetEquippedItem(Vest));
	if (!EquippedVest || !EquippedVest->bHasAdditionalStorage)
	{
		for (UCanvasPanel* G : CorpseVestGrids)
		{
			if (G) G->RemoveFromParent();
		}
		CorpseVestGrids.Empty();
		CorpseVestGridSizes.Empty();
		GridAreas.RemoveAll([](const FGridArea& A) { return A.Name.StartsWith(TEXT("corpse_жилет")); });
		return;
	}

	TArray<FIntPoint> GridSizes = EquippedVest->AdditionalGrids;
	if (GridSizes.Num() == 0)
	{
		GridSizes = { FIntPoint(1,1), FIntPoint(1,1), FIntPoint(1,2), FIntPoint(1,2), FIntPoint(1,1), FIntPoint(1,1) };
	}
	uint32 LayoutHash = 0;
	for (const FIntPoint& G : GridSizes) { LayoutHash = HashCombine(LayoutHash, GetTypeHash(G)); }
	if (CorpseVestGrids.Num() != GridSizes.Num() || CachedCorpseVestLayoutHash != LayoutHash)
	{
		GridAreas.RemoveAll([](const FGridArea& A) { return A.Name.StartsWith(TEXT("corpse_жилет")); });
		for (UCanvasPanel* G : CorpseVestGrids) { if (G) G->RemoveFromParent(); }
		CorpseVestGrids.Empty();
		CorpseVestGridSizes.Empty();
		const float BaseY = 80.f;
		float XPos = 0.f;
		const int32 CellSize = 60;
		for (int32 i = 0; i < GridSizes.Num(); ++i)
		{
			const FIntPoint GS = GridSizes[i];
			const FVector2D GridSize(CellSize * GS.X, CellSize * GS.Y);
			const FString Label = FString::Printf(TEXT("жилет%d"), i + 1);
			const FName GridName(*FString::Printf(TEXT("corpse_VestGrid_%s"), *Label));
			UCanvasPanel* Grid = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), GridName);
			CorpseVestGrids.Add(Grid);
			CorpseVestGridSizes.Add(GridSize);
			if (UCanvasPanelSlot* GridSlot = CorpseLootRightPanel->AddChildToCanvas(Grid))
			{
				GridSlot->SetPosition(FVector2D(XPos, BaseY));
				GridSlot->SetSize(GridSize);
			}
			FVector2D RegPos = FVector2D(XPos, BaseY);
			if (UCanvasPanelSlot* RP = Cast<UCanvasPanelSlot>(CorpseLootRightPanel->Slot))
			{
				RegPos += RP->GetPosition();
			}
			if (UCanvasPanelSlot* CP = Cast<UCanvasPanelSlot>(CorpseLootCanvas->Slot))
			{
				RegPos += CP->GetPosition();
			}
			if (UCanvasPanelSlot* OB = Cast<UCanvasPanelSlot>(CorpseLootOverlayBorder->Slot))
			{
				RegPos += OB->GetPosition();
			}
			const FString AreaName = FString::Printf(TEXT("corpse_жилет%d"), i + 1);
			RegisterGrid(AreaName, RegPos, GridSize, GS.X, GS.Y);
			XPos += GridSize.X + 6.f;
		}
		CachedCorpseVestLayoutHash = LayoutHash;
	}

	TArray<UInventoryItemData*> VestItems = Inv->GetEquipmentStorageItems(EquippedVest);
	for (UCanvasPanel* G : CorpseVestGrids)
	{
		if (!G) continue;
		TArray<UWidget*> Children = G->GetAllChildren();
		for (UWidget* W : Children)
		{
			if (Cast<UInventoryItemWidget>(W)) W->RemoveFromParent();
		}
	}

	for (UInventoryItemData* Item : VestItems)
	{
		if (!Item) continue;
		int32 GridIdx = EquippedVest->PersistentGridByItem.Contains(Item) ? EquippedVest->PersistentGridByItem[Item]
			: (EquippedVest->StoredGridByItem.Contains(Item) ? EquippedVest->StoredGridByItem[Item] : 0);
		if (!CorpseVestGrids.IsValidIndex(GridIdx)) continue;
		UCanvasPanel* Grid = CorpseVestGrids[GridIdx];
		FIntPoint Cell = EquippedVest->PersistentCellByItem.Contains(Item) ? EquippedVest->PersistentCellByItem[Item]
			: (EquippedVest->StoredCellByItem.Contains(Item) ? EquippedVest->StoredCellByItem[Item] : FIntPoint::ZeroValue);
		bool bRot = false;
		if (EquippedVest->PersistentRotByItem.Contains(Item))
		{
			bRot = EquippedVest->PersistentRotByItem[Item];
		}
		else if (EquippedVest->StoredRotByItem.Contains(Item))
		{
			bRot = EquippedVest->StoredRotByItem[Item];
		}
		const int32 CellSize = 60;
		const int32 SX = bRot ? FMath::Max(1, Item->SizeInCellsY) : FMath::Max(1, Item->SizeInCellsX);
		const int32 SY = bRot ? FMath::Max(1, Item->SizeInCellsX) : FMath::Max(1, Item->SizeInCellsY);
		UInventoryItemWidget* ItemW = WidgetTree->ConstructWidget<UInventoryItemWidget>(UInventoryItemWidget::StaticClass());
		ItemW->Init(Item, Item->Icon, FVector2D(CellSize * SX, CellSize * SY));
		ItemW->bRotated = bRot;
		if (UCanvasPanelSlot* IS = Grid->AddChildToCanvas(ItemW))
		{
			IS->SetPosition(FVector2D(Cell.X * CellSize, Cell.Y * CellSize));
			IS->SetSize(FVector2D(CellSize * SX, CellSize * SY));
		}
		ItemToWidget.Add(Item, ItemW);
	}
}

void UInventoryWidget::UpdateCorpseBackpackStorageGrid()
{
	UInventoryComponent* Inv = GetCorpseLootInventory();
	if (!Inv || !CorpseLootCanvas)
	{
		return;
	}
	UEquippableItemData* EquippedBackpack = Inv->GetEquippedItem(EEquipmentSlotType::Backpack);
	if (!EquippedBackpack || !EquippedBackpack->bHasAdditionalStorage)
	{
		for (UCanvasPanel* G : CorpseBackpackGrids) { if (G) G->RemoveFromParent(); }
		CorpseBackpackGrids.Empty();
		return;
	}

	TArray<FIntPoint> GridSizes = EquippedBackpack->AdditionalGrids;
	if (GridSizes.Num() == 0)
	{
		const int32 GX = FMath::Max(1, EquippedBackpack->AdditionalGridSize.X);
		const int32 GY = FMath::Max(1, EquippedBackpack->AdditionalGridSize.Y);
		GridSizes.Add(FIntPoint(GX, GY));
	}
	uint32 LayoutHash = 0;
	for (const FIntPoint& G : GridSizes) { LayoutHash = HashCombine(LayoutHash, GetTypeHash(G)); }
	if (CorpseBackpackGrids.Num() != GridSizes.Num() || CachedCorpseBackpackLayoutHash != LayoutHash)
	{
		GridAreas.RemoveAll([](const FGridArea& A) { return A.Name.StartsWith(TEXT("corpse_рюкзак")); });
		for (UCanvasPanel* G : CorpseBackpackGrids) { if (G) G->RemoveFromParent(); }
		CorpseBackpackGrids.Empty();
		CorpseBackpackGridSizes.Empty();
		const int32 CellSize = 60;
		float XPos = 0.f;
		const float BaseY = 320.f + CorpseLootHeaderH;
		for (int32 i = 0; i < GridSizes.Num(); ++i)
		{
			const FIntPoint GS = GridSizes[i];
			const FVector2D GridSize(CellSize * GS.X, CellSize * GS.Y);
			const FName GridName(*FString::Printf(TEXT("corpse_BackpackGrid_%d"), i));
			UCanvasPanel* Grid = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), GridName);
			CorpseBackpackGrids.Add(Grid);
			CorpseBackpackGridSizes.Add(GridSize);
			if (UCanvasPanelSlot* GridSlot = CorpseLootCanvas->AddChildToCanvas(Grid))
			{
				GridSlot->SetPosition(FVector2D(10.f + XPos, BaseY));
				GridSlot->SetSize(GridSize);
			}
			FVector2D RegPos = FVector2D(10.f + XPos, BaseY);
			if (UCanvasPanelSlot* CP = Cast<UCanvasPanelSlot>(CorpseLootCanvas->Slot))
			{
				RegPos += CP->GetPosition();
			}
			if (UCanvasPanelSlot* OB = Cast<UCanvasPanelSlot>(CorpseLootOverlayBorder->Slot))
			{
				RegPos += OB->GetPosition();
			}
			const FString AreaName = FString::Printf(TEXT("corpse_рюкзак%d"), i + 1);
			RegisterGrid(*AreaName, RegPos, GridSize, GS.X, GS.Y);
			XPos += GridSize.X + 6.f;
		}
		CachedCorpseBackpackLayoutHash = LayoutHash;
	}

	TArray<UInventoryItemData*> Items = Inv->GetEquipmentStorageItems(EquippedBackpack);
	for (UCanvasPanel* G : CorpseBackpackGrids)
	{
		if (!G) continue;
		for (UWidget* W : G->GetAllChildren())
		{
			if (Cast<UInventoryItemWidget>(W)) W->RemoveFromParent();
		}
	}
	const int32 CellSize = 60;
	for (UInventoryItemData* Item : Items)
	{
		if (!Item) continue;
		int32 GridIdx = EquippedBackpack->PersistentGridByItem.Contains(Item) ? EquippedBackpack->PersistentGridByItem[Item]
			: (EquippedBackpack->StoredGridByItem.Contains(Item) ? EquippedBackpack->StoredGridByItem[Item] : 0);
		if (!CorpseBackpackGrids.IsValidIndex(GridIdx)) continue;
		FIntPoint Cell = EquippedBackpack->PersistentCellByItem.Contains(Item) ? EquippedBackpack->PersistentCellByItem[Item]
			: (EquippedBackpack->StoredCellByItem.Contains(Item) ? EquippedBackpack->StoredCellByItem[Item] : FIntPoint::ZeroValue);
		bool bRot = false;
		if (EquippedBackpack->PersistentRotByItem.Contains(Item))
		{
			bRot = EquippedBackpack->PersistentRotByItem[Item];
		}
		else if (EquippedBackpack->StoredRotByItem.Contains(Item))
		{
			bRot = EquippedBackpack->StoredRotByItem[Item];
		}
		const int32 SX = bRot ? FMath::Max(1, Item->SizeInCellsY) : FMath::Max(1, Item->SizeInCellsX);
		const int32 SY = bRot ? FMath::Max(1, Item->SizeInCellsX) : FMath::Max(1, Item->SizeInCellsY);
		UInventoryItemWidget* ItemW = WidgetTree->ConstructWidget<UInventoryItemWidget>(UInventoryItemWidget::StaticClass());
		ItemW->Init(Item, Item->Icon, FVector2D(CellSize * SX, CellSize * SY));
		ItemW->bRotated = bRot;
		if (UCanvasPanelSlot* IS = CorpseBackpackGrids[GridIdx]->AddChildToCanvas(ItemW))
		{
			IS->SetPosition(FVector2D(Cell.X * CellSize, Cell.Y * CellSize));
			IS->SetSize(FVector2D(CellSize * SX, CellSize * SY));
		}
		ItemToWidget.Add(Item, ItemW);
	}
}
