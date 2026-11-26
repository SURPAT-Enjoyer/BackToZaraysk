#include "InventoryItemWidget.h"
#include "BackToZaraysk/Inventory/InventoryStackSplit.h"
#include "BackToZaraysk/Characters/Controllers/BTZPlayerController.h"
#include "Components/Image.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/DragDropOperation.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "InventoryWidget.h"
#include "InventoryComponent.h"
#include "InventoryBlueprintLibrary.h"
#include "Components/RadialSlider.h"
#include "Engine/Texture.h"
#include "Engine/TextureRenderTarget2D.h"
#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/SizeBox.h"
#include "BackToZaraysk/GameData/Items/Test/PickupCube.h"
#include "BackToZaraysk/GameData/Items/Test/PickupParallelepiped.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"
#include "BackToZaraysk/GameData/Items/EquipmentBase.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/GameData/Items/WeaponBase.h"
#include "BackToZaraysk/Inventory/EquipmentSlotType.h"
#include "BackToZaraysk/Inventory/InventoryBlueprintLibrary.h"
#include "BackToZaraysk/Components/EquipmentComponent.h"
#include "BackToZaraysk/Characters/PlayerCharacter.h"
#include "BackToZaraysk/Characters/Controllers/BTZPlayerController.h"
#include "BackToZaraysk/Inventory/InventoryNetTypes.h"
#include "BackToZaraysk/GameData/Items/TacticalVest.h"
#include "BackToZaraysk/GameData/Items/EquipModBase.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "Components/SkeletalMeshComponent.h"
#include "BackToZaraysk/Health/BTZHealthComponent.h"
#include "BackToZaraysk/Inventory/BTZMedicalContextActionProxy.h"
#include "BackToZaraysk/UI/BTZContextMenuPositioning.h"
#include "Blueprint/WidgetLayoutLibrary.h"

/** AddDynamic — макрос UE: второй аргумент должен быть литералом &UClass::Method, нельзя передавать указатель через переменную/параметр лямбды. */
#define INVENTORY_ADD_WEAPON_EQUIP_BTN(LabelLiteral, EquipSlotEnum, MemberName) \
	do \
	{ \
		UButton* Btn##MemberName = Parent->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass()); \
		UTextBlock* Txt##MemberName = Parent->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass()); \
		Txt##MemberName->SetText(FText::FromString(LabelLiteral)); \
		Btn##MemberName->AddChild(Txt##MemberName); \
		VBox->AddChildToVerticalBox(Btn##MemberName); \
		const bool bSlotFree##MemberName = InvComp ? (InvComp->GetEquippedItem(EquipSlotEnum) == nullptr) : false; \
		Btn##MemberName->SetIsEnabled(bSlotFree##MemberName); \
		if (!bSlotFree##MemberName) \
		{ \
			Btn##MemberName->SetRenderOpacity(0.5f); \
			Txt##MemberName->SetColorAndOpacity(FLinearColor(0.6f, 0.6f, 0.6f, 0.7f)); \
		} \
		Btn##MemberName->OnClicked.Clear(); \
		Btn##MemberName->OnClicked.AddDynamic(this, &UInventoryItemWidget::MemberName); \
	} while (0)

namespace
{
    /** Клиент: флаг/гриды ItemInstance могут отставать от сервера; Outer-пикап или CDO класса подсказывают UI. */
    static bool EquipModItemShowsOpenStorageInUI(const UEquipModBaseItemData* Mod)
    {
        if (!Mod)
        {
            return false;
        }
        if (Mod->bHasAdditionalStorage)
        {
            return true;
        }
        if (const AEquipModBase* A = Cast<AEquipModBase>(Mod->GetOuter()))
        {
            return A->bIsHasGrid && A->StorageGridSizes.Num() > 0;
        }
        if (const UEquipModBaseItemData* CDO = Cast<UEquipModBaseItemData>(Mod->GetClass()->GetDefaultObject()))
        {
            return CDO->bHasAdditionalStorage;
        }
        return false;
    }

    static bool EquippableItemShowsOpenStorageInUI(const UEquippableItemData* Eq)
    {
        if (!Eq)
        {
            return false;
        }
        if (Eq->bHasAdditionalStorage)
        {
            return true;
        }
        if (const UEquippableItemData* CDO = Cast<UEquippableItemData>(Eq->GetClass()->GetDefaultObject()))
        {
            return CDO->bHasAdditionalStorage;
        }
        return false;
    }

    static void EnsureDroppedActorHasPhysics(AActor* SpawnedActor)
    {
        if (!SpawnedActor) return;
        if (AEquipmentBase* Equip = Cast<AEquipmentBase>(SpawnedActor))
        {
            Equip->SetActorHiddenInGame(false);

            // ВАЖНО: даже если визуал — SkeletalMesh, оставляем коллизию/физику на статическом Mesh (может быть скрыт),
            // иначе предметы с SkeletalMesh без PhysicsAsset могут проваливаться/исчезать.
            if (Equip->Mesh)
            {
                Equip->Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
                Equip->Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
                Equip->Mesh->SetSimulatePhysics(true);
                Equip->Mesh->SetEnableGravity(true);
                Equip->Mesh->SetUseCCD(true);
                Equip->Mesh->AddImpulse(FVector(0.f, 0.f, 150.f), NAME_None, true);
            }
            if (Equip->SkeletalMesh)
            {
                Equip->SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
                Equip->SkeletalMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
                Equip->SkeletalMesh->SetUseCCD(true);
                // SimulatePhysics для SkeletalMesh включаем только если есть PhysicsAsset
                if (Equip->SkeletalMesh->GetPhysicsAsset())
                {
                    Equip->SkeletalMesh->SetSimulatePhysics(true);
                    Equip->SkeletalMesh->SetEnableGravity(true);
                }
            }
            return;
        }
        if (APickupBase* PB = Cast<APickupBase>(SpawnedActor))
        {
            if (PB->Mesh)
            {
                PB->Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
                PB->Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
                PB->Mesh->SetSimulatePhysics(true);
                PB->Mesh->SetEnableGravity(true);
                PB->Mesh->SetUseCCD(true);
                PB->Mesh->AddImpulse(FVector(0.f, 0.f, 150.f), NAME_None, true);
            }
        }
    }

    static void ForceApplyWorldVisualsForDroppedItem(UInventoryComponent* Inv, AActor* SpawnedActor, UInventoryItemData* ItemData)
    {
        if (!SpawnedActor || !ItemData) return;

        if (AEquipmentBase* Equip = Cast<AEquipmentBase>(SpawnedActor))
        {
            if (Inv)
            {
                Inv->DetachInventoryItemForWorldActor(ItemData, Equip);
            }
            UEquipmentComponent::SetupDroppedEquipmentVisual(Equip, ItemData);
            return;
        }

        if (APickupBase* Pickup = Cast<APickupBase>(SpawnedActor))
        {
            if (Inv)
            {
                Inv->DetachInventoryItemForWorldActor(ItemData, Pickup);
            }
            Pickup->ItemClass = ItemData->GetClass();
            Pickup->ItemInstance = ItemData;
            Pickup->ApplyItemInstanceVisuals();
            EnsureDroppedActorHasPhysics(SpawnedActor);
            return;
        }
    }
}

static void SumWeaponModGridExtensions(const UWeaponBaseItemData* Wpn, int32& OutL, int32& OutR, int32& OutT, int32& OutB)
{
    OutL = OutR = OutT = OutB = 0;
    if (!Wpn)
    {
        return;
    }
    for (const FInstalledWeaponMod& I : Wpn->InstalledWeaponMods)
    {
        const UWpnModBaseItemData* M = Cast<UWpnModBaseItemData>(I.ModItemData);
        if (!M)
        {
            continue;
        }
        OutL += FMath::Max(0, M->AdditionalGridsLeft);
        OutR += FMath::Max(0, M->AdditionalGridsRight);
        OutT += FMath::Max(0, M->AdditionalGridsTop);
        OutB += FMath::Max(0, M->AdditionalGridsBottom);
    }
}

namespace
{
    static void EnsureBottomRightNumberOverlay(UInventoryItemWidget* W, const FVector2D& CellSize)
    {
        if (!W || !W->WidgetTree || !W->ItemData)
        {
            return;
        }

        int32 ValueToShow = 0;
        if (const UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(W->ItemData))
        {
            // For ammo stacks, show only if > 1.
            ValueToShow = (Ammo->CurrentStack > 1) ? Ammo->CurrentStack : 0;
        }
        else if (const UMoneyItemData* Money = Cast<UMoneyItemData>(W->ItemData))
        {
            ValueToShow = Money->CurrentStack;
        }
        else if (const UWpnModMagBaseItemData* Mag = Cast<UWpnModMagBaseItemData>(W->ItemData))
        {
            // For magazines, show loaded ammo count (if any).
            ValueToShow = (Mag->CurrentCapacity > 0) ? Mag->CurrentCapacity : 0;
        }

        if (ValueToShow <= 0)
        {
            // Hide overlay if exists
            if (W->StackText)
            {
                W->StackText->SetVisibility(ESlateVisibility::Collapsed);
            }
            return;
        }

        // Root must be a canvas so we can overlay text on top of image.
        UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(W->WidgetTree->RootWidget);
        if (!RootCanvas)
        {
            // Wrap existing root into a canvas
            UWidget* OldRoot = W->WidgetTree->RootWidget;
            RootCanvas = W->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("InvItemRootCanvas"));
            W->WidgetTree->RootWidget = RootCanvas;
            if (OldRoot)
            {
                if (UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(OldRoot))
                {
                    S->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                    S->SetAlignment(FVector2D(0.f, 0.f));
                    S->SetPosition(FVector2D(0.f, 0.f));
                    S->SetSize(FVector2D(CellSize.X * W->SizeX, CellSize.Y * W->SizeY));
                    S->SetZOrder(0);
                }
            }
        }

        if (!W->StackText)
        {
            W->StackText = W->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StackText"));
            W->StackText->SetJustification(ETextJustify::Right);
            W->StackText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
            W->StackText->SetShadowOffset(FVector2D(1.f, 1.f));
            W->StackText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
            if (UCanvasPanelSlot* Ts = RootCanvas->AddChildToCanvas(W->StackText))
            {
                Ts->SetAnchors(FAnchors(1.f, 1.f, 1.f, 1.f));
                Ts->SetAlignment(FVector2D(1.f, 1.f));
                Ts->SetPosition(FVector2D(-4.f, -2.f));
                Ts->SetAutoSize(true);
                Ts->SetZOrder(50);
            }
        }

        W->StackText->SetText(FText::AsNumber(ValueToShow));
        W->StackText->SetVisibility(ESlateVisibility::HitTestInvisible);
    }

	static void EnsureMagazineWheelOverlay(UInventoryItemWidget* W, const FVector2D& CellSize)
	{
		if (!W || !W->WidgetTree || !W->ItemData)
		{
			return;
		}
		const UWpnModMagBaseItemData* Mag = Cast<UWpnModMagBaseItemData>(W->ItemData);
		if (!Mag || Mag->AmmoCapacity <= 0)
		{
			if (W->MagazineWheel)
			{
				W->MagazineWheel->SetVisibility(ESlateVisibility::Collapsed);
			}
			return;
		}

		const bool bIsFull = (Mag->CurrentCapacity >= Mag->AmmoCapacity);
		const bool bShouldShow = bIsFull || Mag->bCycleActive;
		if (!bShouldShow)
		{
			if (W->MagazineWheel)
			{
				W->MagazineWheel->SetVisibility(ESlateVisibility::Collapsed);
			}
			return;
		}

		UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(W->WidgetTree->RootWidget);
		if (!RootCanvas)
		{
			UWidget* OldRoot = W->WidgetTree->RootWidget;
			RootCanvas = W->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("InvItemRootCanvas"));
			W->WidgetTree->RootWidget = RootCanvas;
			if (OldRoot)
			{
				if (UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(OldRoot))
				{
					S->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
					S->SetAlignment(FVector2D(0.f, 0.f));
					S->SetPosition(FVector2D(0.f, 0.f));
					S->SetSize(FVector2D(CellSize.X * W->SizeX, CellSize.Y * W->SizeY));
					S->SetZOrder(0);
				}
			}
		}

		if (!W->MagazineWheel)
		{
			W->MagazineWheel = W->WidgetTree->ConstructWidget<URadialSlider>(URadialSlider::StaticClass(), TEXT("MagazineWheel"));
			W->MagazineWheel->SetVisibility(ESlateVisibility::HitTestInvisible);
			W->MagazineWheel->SetIsEnabled(false);
			W->MagazineWheel->SetLocked(true);
			W->MagazineWheel->bUseCustomDefaultValue = true;
			W->MagazineWheel->SetCustomDefaultValue(0.f);
			W->MagazineWheel->SetSliderBarColor(FLinearColor(0.f, 0.f, 0.f, 0.35f));
			W->MagazineWheel->SetSliderProgressColor(FLinearColor::White);
			W->MagazineWheel->SetCenterBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.f));
			W->MagazineWheel->SetAngularOffset(90.f); // start from top-ish
			W->MagazineWheel->SetStepSize(0.0f);
			W->MagazineWheel->SetValue(0.f);

			if (UCanvasPanelSlot* Ws = RootCanvas->AddChildToCanvas(W->MagazineWheel))
			{
				Ws->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
				Ws->SetAlignment(FVector2D(0.f, 0.f));
				Ws->SetPosition(FVector2D(0.f, 0.f));
				Ws->SetSize(FVector2D(CellSize.X * W->SizeX, CellSize.Y * W->SizeY));
				Ws->SetZOrder(40);
			}
		}

		const float Alpha = bIsFull ? 1.f : FMath::Clamp((float)Mag->CurrentCapacity / (float)FMath::Max(1, Mag->AmmoCapacity), 0.f, 1.f);
		W->MagazineWheel->SetValue(Alpha);
		W->MagazineWheel->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void UInventoryItemWidget::Init(UInventoryItemData* InData, UTexture* InIcon, const FVector2D& CellSize)
{
    ItemData = InData;
    SizeX = InData ? FMath::Max(1, InData->SizeInCellsX) : 1;
    SizeY = InData ? FMath::Max(1, InData->SizeInCellsY) : 1;
    bWeaponInventoryCompositeIcon = false;

	// Resolve once: authored Icon OR SceneCapture bake from mesh (settings-controlled).
	UTexture* ResolvedIcon = UInventoryBlueprintLibrary::ResolveInventoryItemIcon(this, InData);
	if (!ResolvedIcon)
	{
		ResolvedIcon = InIcon ? InIcon : (InData ? InData->Icon : nullptr);
	}

    if (UWeaponBaseItemData* Wpn = Cast<UWeaponBaseItemData>(InData))
    {
        int32 GL = 0, GR = 0, GT = 0, GB = 0;
        SumWeaponModGridExtensions(Wpn, GL, GR, GT, GB);
        const bool bComposite = Wpn->InstalledWeaponMods.Num() > 0 || (GL + GR + GT + GB) > 0;
        // Меш-bake уже содержит установленные моды — не рисуем уголковые бейджи поверх.
        const bool bResolvedIsMeshBake = ResolvedIcon && ResolvedIcon->IsA<UTextureRenderTarget2D>();
        if (bComposite && WidgetTree && !bResolvedIsMeshBake)
        {
            bWeaponInventoryCompositeIcon = true;
            const int32 BX = FMath::Max(1, Wpn->WeaponInventoryBaseCellsX);
            const int32 BY = FMath::Max(1, Wpn->WeaponInventoryBaseCellsY);

            UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("WeaponInvCompositeRoot"));
            SetClipping(EWidgetClipping::ClipToBounds);
            WidgetTree->RootWidget = Canvas;

            UTexture* WeaponIcon = ResolvedIcon;
            if (!WeaponIcon)
            {
                WeaponIcon = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
            }

            UImage* BaseImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Icon"));
            Image = BaseImg;
            FSlateBrush B;
            B.SetResourceObject(WeaponIcon);
            B.ImageSize = FVector2D(CellSize.X * BX, CellSize.Y * BY);
            B.DrawAs = ESlateBrushDrawType::Image;
            BaseImg->SetBrush(B);
            if (UCanvasPanelSlot* S = Canvas->AddChildToCanvas(BaseImg))
            {
                S->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                S->SetAlignment(FVector2D(0.f, 0.f));
                S->SetPosition(FVector2D(GL * CellSize.X, GT * CellSize.Y));
                S->SetSize(FVector2D(BX * CellSize.X, BY * CellSize.Y));
            }

            int32 Stack = 0;
            for (const FInstalledWeaponMod& Iw : Wpn->InstalledWeaponMods)
            {
                if (!Iw.ModItemData)
                {
                    continue;
                }
                UTexture* ModIcon = UInventoryBlueprintLibrary::ResolveInventoryItemIcon(this, Iw.ModItemData);
                if (!ModIcon)
                {
                    ModIcon = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
                }
                UImage* ModImg = WidgetTree->ConstructWidget<UImage>(
                    UImage::StaticClass(),
                    *FString::Printf(TEXT("WpnModIcon_%d"), Stack));
                const float Ow = static_cast<float>(BX) * CellSize.X;
                const float Oh = static_cast<float>(BY) * CellSize.Y;
                const float Side = FMath::Min(Ow, Oh) * 0.3f;
                FSlateBrush Mb;
                Mb.SetResourceObject(ModIcon);
                Mb.ImageSize = FVector2D(Side, Side);
                Mb.DrawAs = ESlateBrushDrawType::Image;
                ModImg->SetBrush(Mb);
                if (UCanvasPanelSlot* Ms = Canvas->AddChildToCanvas(ModImg))
                {
                    Ms->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
                    Ms->SetAlignment(FVector2D(0.f, 0.f));
                    const float Px = GL * CellSize.X + Ow - Side - 4.f - Stack * 6.f;
                    const float Py = GT * CellSize.Y + Oh - Side - 4.f - Stack * 6.f;
                    Ms->SetPosition(FVector2D(Px, Py));
                    Ms->SetSize(FVector2D(Side, Side));
                    Ms->SetZOrder(10 + Stack);
                }
                ++Stack;
            }
            return;
        }
    }

    if (!Image && WidgetTree)
    {
        Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Icon"));
        this->SetClipping(EWidgetClipping::ClipToBounds);
        this->WidgetTree->RootWidget = Image;
    }
    if (Image)
    {
        UTexture* IconToUse = ResolvedIcon;
        if (!IconToUse)
        {
            if (Cast<UEquipModBaseItemData>(InData))
            {
                IconToUse = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/T_RedSquare.T_RedSquare"));
            }
            else
            {
                IconToUse = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/T_BlueSquare.T_BlueSquare"));
            }
        }

        if (!IconToUse)
        {
            IconToUse = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
        }

        FSlateBrush Brush;
        Brush.SetResourceObject(IconToUse);
        Brush.ImageSize = FVector2D(CellSize.X * SizeX, CellSize.Y * SizeY);
        Image->SetBrush(Brush);
    }

    // Bottom-right number on icon:
    // - ammo stacks: CurrentStack
    // - magazines: CurrentCapacity
    EnsureBottomRightNumberOverlay(this, CellSize);

	// Magazine wheel overlay
	EnsureMagazineWheelOverlay(this, CellSize);
}

void UInventoryItemWidget::NativeConstruct()
{
    Super::NativeConstruct();
    SetIsFocusable(true); // позволяем ловить R на виджете предмета
    SetVisibility(ESlateVisibility::Visible);
    SetIsEnabled(true);
}

FReply UInventoryItemWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    const FKey Button = InMouseEvent.GetEffectingButton();
    if (Button == EKeys::RightMouseButton)
    {
        if (UInventoryWidget* Parent = GetTypedOuter<UInventoryWidget>())
        {
            if (UCanvasPanel* Root = Cast<UCanvasPanel>(Parent->WidgetTree->RootWidget))
            {
                // Удаляем предыдущее меню
                TArray<UWidget*> Children = Root->GetAllChildren();
                for (UWidget* W : Children)
                {
                    if (W && W->GetFName() == TEXT("ContextMenu"))
                    {
                        Root->RemoveChild(W);
                        break;
                    }
                }
                UBorder* Menu = Parent->WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ContextMenu"));
                // Важно: сама рамка меню не должна блокировать клики по предметам под ней,
                // иначе drag ощущается "через раз". Клики должны ловить только кнопки внутри.
                Menu->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
                Menu->SetBrushColor(FLinearColor(0.f,0.f,0.f,0.9f));
                Menu->SetPadding(FMargin(8.f));
                
                if (GEngine)
                {
                    GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow, 
                        FString::Printf(TEXT("🔍 Creating context menu for item: %s"), 
                            ItemData ? *ItemData->DisplayName.ToString() : TEXT("null")));
                }
                
                // Контейнер для вертикального стека кнопок
                UVerticalBox* VBox = Parent->WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ContextMenuVBox"));
                Menu->SetContent(VBox);

                        // Кнопки для экипируемых предметов
                UEquippableItemData* EquippableItem = Cast<UEquippableItemData>(ItemData);
                if (ItemData && EquippableItem)
                {
                    // Проверяем, экипирован ли предмет
                    if (EquippableItem->bIsEquipped)
                    {
                        // Снять
                        UButton* UnequipBtn = Parent->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
                        UTextBlock* UnequipTxt = Parent->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
                        UnequipTxt->SetText(FText::FromString(TEXT("Снять")));
                        UnequipBtn->AddChild(UnequipTxt);
                        VBox->AddChildToVerticalBox(UnequipBtn);
                                // Разрешаем "Снять" для слотов, которые реально поддерживаем в UI/логике
                                const bool bSupportedUnequip =
                                    (EquippableItem->EquipmentSlot == Helmet) ||
                                    (EquippableItem->EquipmentSlot == Vest) ||
                                    (EquippableItem->EquipmentSlot == Belt) ||
                                    (EquippableItem->EquipmentSlot == Backpack) ||
                                    (EquippableItem->EquipmentSlot == Armor) ||
                                    (EquippableItem->EquipmentSlot == PrimaryWeapon) ||
                                    (EquippableItem->EquipmentSlot == WeaponBack) ||
                                    (EquippableItem->EquipmentSlot == Holster) ||
                                    (EquippableItem->EquipmentSlot == Melee);
                                UnequipBtn->SetIsEnabled(bSupportedUnequip);
                                if (!bSupportedUnequip)
                                {
                                    UnequipBtn->SetRenderOpacity(0.5f);
                                    UnequipTxt->SetColorAndOpacity(FLinearColor(0.6f, 0.6f, 0.6f, 0.7f));
                                }
                        UnequipBtn->OnClicked.Clear();
                        UnequipBtn->OnClicked.AddDynamic(this, &UInventoryItemWidget::OnUnequipClicked);
                    }
                    else
                    {
                        APlayerController* PC = Parent->GetOwningPlayer();
                        APlayerCharacter* PlayerChar = PC ? Cast<APlayerCharacter>(PC->GetPawn()) : nullptr;
                        UInventoryComponent* InvComp = PlayerChar ? PlayerChar->InventoryComponent : nullptr;

                        if (EquippableItem->IsA(UWeaponBaseItemData::StaticClass()))
                        {
							// Weapons: single "Экипировать" entry (no slot picker in context menu).
							UButton* EquipBtn = Parent->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
							UTextBlock* EquipTxt = Parent->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
							EquipTxt->SetText(FText::FromString(TEXT("Экипировать")));
							EquipBtn->AddChild(EquipTxt);
							VBox->AddChildToVerticalBox(EquipBtn);

							EEquipmentSlotType TargetSlot = EquippableItem->EquipmentSlot;
							if (EquippableItem->IsA(UPistolBaseItemData::StaticClass()))
							{
								TargetSlot = Holster;
							}
							else if (EquippableItem->IsA(UBladedBaseItemData::StaticClass()))
							{
								TargetSlot = Melee;
							}
							bool bCanEquip = true;
							if (InvComp)
							{
								bCanEquip = (InvComp->GetEquippedItem(TargetSlot) == nullptr);
							}
							EquipBtn->SetIsEnabled(bCanEquip);
							if (!bCanEquip)
							{
								EquipBtn->SetRenderOpacity(0.5f);
								EquipTxt->SetColorAndOpacity(FLinearColor(0.6f, 0.6f, 0.6f, 0.7f));
							}
							EquipBtn->OnClicked.Clear();
							EquipBtn->OnClicked.AddDynamic(this, &UInventoryItemWidget::OnEquipClicked);
                        }
                        else
                        {
                            // Надеть
                            UButton* EquipBtn = Parent->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
                            UTextBlock* EquipTxt = Parent->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
                            EquipTxt->SetText(FText::FromString(TEXT("Экипировать")));
                            EquipBtn->AddChild(EquipTxt);
                            VBox->AddChildToVerticalBox(EquipBtn);

                            // По умолчанию — можно экипировать
                            bool bCanEquip = true;

                            if (InvComp)
                            {
                                // Нельзя надеть разгрузку, если на броне есть моды
                                if (EquippableItem->EquipmentSlot == Vest)
                                {
                                    if (UEquippableItemData* EquippedArmor = InvComp->GetEquippedItem(Armor))
                                    {
                                        if (EquippedArmor->InstalledMods.Num() > 0)
                                        {
                                            bCanEquip = false;
                                        }
                                    }
                                }

                                // Нельзя надеть бронежилет с модами, если уже надета разгрузка
                                if (EquippableItem->EquipmentSlot == Armor && EquippableItem->InstalledMods.Num() > 0)
                                {
                                    if (UEquippableItemData* EquippedVest = InvComp->GetEquippedItem(Vest))
                                    {
                                        bCanEquip = false;
                                    }
                                }
                            }

                            EquipBtn->SetIsEnabled(bCanEquip);
                            if (!bCanEquip)
                            {
                                EquipBtn->SetRenderOpacity(0.5f);
                                EquipTxt->SetColorAndOpacity(FLinearColor(0.6f, 0.6f, 0.6f, 0.7f));
                            }

                            EquipBtn->OnClicked.Clear();
                            EquipBtn->OnClicked.AddDynamic(this, &UInventoryItemWidget::OnEquipClicked);
                        }
                    }
                }

                // Кнопка "Модифицировать" для любого модифицируемого элемента экипировки.
                if (UEquippableItemData* EqArmor = Cast<UEquippableItemData>(ItemData))
                {
                    if (EqArmor->bIsModdable)
                    {
                        UButton* ModifyBtn = Parent->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
                        UTextBlock* ModifyTxt = Parent->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
                        ModifyTxt->SetText(FText::FromString(TEXT("Модифицировать")));
                        ModifyBtn->AddChild(ModifyTxt);
                        VBox->AddChildToVerticalBox(ModifyBtn);
                        ModifyBtn->OnClicked.Clear();
                        ModifyBtn->OnClicked.AddDynamic(this, &UInventoryItemWidget::OnModifyArmorClicked);
                    }
                }

				// Кнопка "Подробно" для любого предмета (открывает окно параметров).
				if (ItemData)
				{
					UButton* DetailsBtn = Parent->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
					UTextBlock* DetailsTxt = Parent->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
					DetailsTxt->SetText(FText::FromString(TEXT("Подробно")));
					DetailsBtn->AddChild(DetailsTxt);
					VBox->AddChildToVerticalBox(DetailsBtn);
					DetailsBtn->OnClicked.Clear();
					DetailsBtn->OnClicked.AddDynamic(this, &UInventoryItemWidget::OnDetailsClicked);
				}

				// Медпредметы: «Использовать» или «Лечить → часть тела» (только выбитые в 0).
				if (UMedicalItemData* Med = Cast<UMedicalItemData>(ItemData))
				{
					MedicalActionProxies.Reset();

					auto MakePartLabel = [](const EBTZBodyPart Part) -> FText
					{
						switch (Part)
						{
						case EBTZBodyPart::Stomach: return FText::FromString(TEXT("Живот"));
						case EBTZBodyPart::LeftArm: return FText::FromString(TEXT("Левая рука"));
						case EBTZBodyPart::RightArm: return FText::FromString(TEXT("Правая рука"));
						case EBTZBodyPart::LeftLeg: return FText::FromString(TEXT("Левая нога"));
						case EBTZBodyPart::RightLeg: return FText::FromString(TEXT("Правая нога"));
						default: return FText::FromString(TEXT("Часть тела"));
						}
					};

					if (Med->MedicalType == EBTZMedicalItemType::DestroyedPartRestoreKit)
					{
						APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(Parent->GetOwningPlayerPawn());
						UBTZHealthComponent* HC = PlayerChar ? PlayerChar->HealthComponent : nullptr;
						const TArray<EBTZBodyPart> LockedParts = HC ? HC->GetLockedZeroParts() : TArray<EBTZBodyPart>();

						// "Лечить" header (disabled; real actions are per-part).
						{
							UButton* HealBtn = Parent->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
							UTextBlock* HealTxt = Parent->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
							HealTxt->SetText(FText::FromString(TEXT("Лечить")));
							HealBtn->AddChild(HealTxt);
							VBox->AddChildToVerticalBox(HealBtn);
							HealBtn->SetIsEnabled(false);
							if (LockedParts.Num() == 0)
							{
								HealBtn->SetRenderOpacity(0.5f);
								HealTxt->SetColorAndOpacity(FLinearColor(0.6f, 0.6f, 0.6f, 0.7f));
							}
						}

						for (const EBTZBodyPart Part : LockedParts)
						{
							UButton* PartBtn = Parent->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
							UTextBlock* PartTxt = Parent->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
							PartTxt->SetText(FText::Format(FText::FromString(TEXT("Лечить → {0}")), MakePartLabel(Part)));
							PartBtn->AddChild(PartTxt);
							VBox->AddChildToVerticalBox(PartBtn);

							UBTZMedicalContextActionProxy* Proxy = NewObject<UBTZMedicalContextActionProxy>(this);
							Proxy->Init(this, ItemData, Part);
							MedicalActionProxies.Add(Proxy);
							PartBtn->OnClicked.Clear();
							PartBtn->OnClicked.AddDynamic(Proxy, &UBTZMedicalContextActionProxy::HandleClicked);
						}
					}
					else
					{
						UButton* UseBtn = Parent->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
						UTextBlock* UseTxt = Parent->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
						UseTxt->SetText(FText::FromString(TEXT("Использовать")));
						UseBtn->AddChild(UseTxt);
						VBox->AddChildToVerticalBox(UseBtn);
						UseBtn->OnClicked.Clear();
						UseBtn->OnClicked.AddDynamic(this, &UInventoryItemWidget::OnUseMedicalItemClicked);
					}
				}

                // «Открыть»: модули (UEquipModBaseItemData) или экипировка с гридом (жилет/рюкзак и т.д.)
                bool bShowOpenStorage = false;
                if (UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(ItemData))
                {
                    bShowOpenStorage = EquipModItemShowsOpenStorageInUI(Mod);
                }
                else if (UEquippableItemData* EqSt = Cast<UEquippableItemData>(ItemData))
                {
                    bShowOpenStorage = EquippableItemShowsOpenStorageInUI(EqSt);
                }
                if (bShowOpenStorage)
                {
                    UButton* OpenBtn = Parent->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
                    UTextBlock* OpenTxt = Parent->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
                    OpenTxt->SetText(FText::FromString(TEXT("Открыть")));
                    OpenBtn->AddChild(OpenTxt);
                    VBox->AddChildToVerticalBox(OpenBtn);
                    OpenBtn->OnClicked.Clear();
                    OpenBtn->OnClicked.AddDynamic(this, &UInventoryItemWidget::OnOpenClicked);
                }
                
				// Магазины: «Зарядить» / «Разрядить»
				if (UWpnModMagBaseItemData* Mag = Cast<UWpnModMagBaseItemData>(ItemData))
				{
					// Зарядить (через выбор стака патронов ЛКМ)
					{
						UButton* LoadBtn = Parent->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
						UTextBlock* LoadTxt = Parent->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
						LoadTxt->SetText(FText::FromString(TEXT("Зарядить")));
						LoadBtn->AddChild(LoadTxt);
						VBox->AddChildToVerticalBox(LoadBtn);

						const bool bCanLoad = (Mag->AmmoCapacity > 0) && (Mag->CurrentCapacity < Mag->AmmoCapacity);
						LoadBtn->SetIsEnabled(bCanLoad);
						if (!bCanLoad)
						{
							LoadBtn->SetRenderOpacity(0.5f);
							LoadTxt->SetColorAndOpacity(FLinearColor(0.6f, 0.6f, 0.6f, 0.7f));
						}
						LoadBtn->OnClicked.Clear();
						LoadBtn->OnClicked.AddDynamic(this, &UInventoryItemWidget::OnLoadMagazineClicked);
					}

					// Разрядить
					{
						UButton* UnloadBtn = Parent->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
						UTextBlock* UnloadTxt = Parent->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
						UnloadTxt->SetText(FText::FromString(TEXT("Разрядить")));
						UnloadBtn->AddChild(UnloadTxt);
						VBox->AddChildToVerticalBox(UnloadBtn);

						const bool bCanUnload = (Mag->CurrentCapacity > 0);
						UnloadBtn->SetIsEnabled(bCanUnload);
						if (!bCanUnload)
						{
							UnloadBtn->SetRenderOpacity(0.5f);
							UnloadTxt->SetColorAndOpacity(FLinearColor(0.6f, 0.6f, 0.6f, 0.7f));
						}
						UnloadBtn->OnClicked.Clear();
						UnloadBtn->OnClicked.AddDynamic(this, &UInventoryItemWidget::OnUnloadMagazineClicked);
					}
				}

				// Оружие: «Разрядить» патронники
				if (UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(ItemData))
				{
					UButton* UnloadBtn = Parent->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
					UTextBlock* UnloadTxt = Parent->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
					UnloadTxt->SetText(FText::FromString(TEXT("Разрядить")));
					UnloadBtn->AddChild(UnloadTxt);
					VBox->AddChildToVerticalBox(UnloadBtn);

					const bool bCanUnload = (Firearm->CurrentChamberCapacity > 0);
					UnloadBtn->SetIsEnabled(bCanUnload);
					if (!bCanUnload)
					{
						UnloadBtn->SetRenderOpacity(0.5f);
						UnloadTxt->SetColorAndOpacity(FLinearColor(0.6f, 0.6f, 0.6f, 0.7f));
					}
					UnloadBtn->OnClicked.Clear();
					UnloadBtn->OnClicked.AddDynamic(this, &UInventoryItemWidget::OnUnloadFirearmClicked);

					// «Извлечь магазин»
					{
						UButton* ExtractBtn = Parent->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
						UTextBlock* ExtractTxt = Parent->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
						ExtractTxt->SetText(FText::FromString(TEXT("Извлечь магазин")));
						ExtractBtn->AddChild(ExtractTxt);
						VBox->AddChildToVerticalBox(ExtractBtn);

						bool bHasMag = false;
						for (const FInstalledWeaponMod& Iw : Firearm->InstalledWeaponMods)
						{
							if (Iw.ModItemData && Iw.ModItemData->IsA(UWpnModMagBaseItemData::StaticClass()))
							{
								bHasMag = true;
								break;
							}
						}
						ExtractBtn->SetIsEnabled(bHasMag);
						if (!bHasMag)
						{
							ExtractBtn->SetRenderOpacity(0.5f);
							ExtractTxt->SetColorAndOpacity(FLinearColor(0.6f, 0.6f, 0.6f, 0.7f));
						}
						ExtractBtn->OnClicked.Clear();
						ExtractBtn->OnClicked.AddDynamic(this, &UInventoryItemWidget::OnExtractFirearmMagazineClicked);
					}
				}

				// Труп: "Надеть на себя" (экипировать предмет в слот игрока).
				if (UEquippableItemData* Eq = Cast<UEquippableItemData>(ItemData))
				{
					if (UInventoryWidget* W = Parent)
					{
						if (ABTZBaseCharacter* LootCorpse = W->GetCorpseLootTarget())
						{
							if (UInventoryComponent* CorpseInv = LootCorpse->FindComponentByClass<UInventoryComponent>())
							{
								if (CorpseInv->ContainsItem(Eq))
								{
									APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(W->GetOwningPlayerPawn());
									UInventoryComponent* PlayerInv = PlayerChar ? PlayerChar->InventoryComponent : nullptr;
									const bool bSlotFree = PlayerInv ? (PlayerInv->GetEquippedItem(Eq->EquipmentSlot) == nullptr) : false;
									if (bSlotFree)
									{
										UButton* EquipSelfBtn = Parent->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
										UTextBlock* EquipSelfTxt = Parent->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
										EquipSelfTxt->SetText(FText::FromString(TEXT("Надеть на себя")));
										EquipSelfBtn->AddChild(EquipSelfTxt);
										VBox->AddChildToVerticalBox(EquipSelfBtn);
										EquipSelfBtn->OnClicked.Clear();
										EquipSelfBtn->OnClicked.AddDynamic(this, &UInventoryItemWidget::OnEquipSelfClicked);
									}
								}
							}
						}
					}
				}

                // Разделить стак (патроны / деньги)
                if (ItemData && BTZInventoryStackSplit::CanSplitStackItem(ItemData))
                {
                    UButton* SplitBtn = Parent->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
                    UTextBlock* SplitTxt = Parent->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
                    SplitTxt->SetText(FText::FromString(TEXT("Разделить стак")));
                    SplitTxt->SetColorAndOpacity(FLinearColor::White);
                    SplitBtn->AddChild(SplitTxt);
                    VBox->AddChildToVerticalBox(SplitBtn);
                    SplitBtn->OnClicked.Clear();
                    SplitBtn->OnClicked.AddDynamic(this, &UInventoryItemWidget::OnSplitStackClicked);
                }

                // Кнопка "Выбросить"
                {
                UButton* DropBtn = Parent->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
                UTextBlock* Txt = Parent->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
                    Txt->SetText(FText::FromString(TEXT("Выбросить")));
                    Txt->SetColorAndOpacity(FLinearColor::White);
                DropBtn->AddChild(Txt);
                    VBox->AddChildToVerticalBox(DropBtn);
                    DropBtn->OnClicked.Clear();
                    DropBtn->OnClicked.AddDynamic(this, &UInventoryItemWidget::OnDropClicked);
                }
                
                if (GEngine)
                {
                    GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow, TEXT("🔍 Added Drop button to context menu"));
                }
                if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Menu))
                {
                    const FVector2D ScreenPos = InMouseEvent.GetScreenSpacePosition();
                    const FVector2D Local = Root->GetCachedGeometry().AbsoluteToLocal(ScreenPos);
                    const FVector2D MenuSize = BTZContextMenuPositioning::MeasureWidgetSize(Menu);
                    S->SetAnchors(FAnchors(0.f,0.f,0.f,0.f));
                    S->SetAlignment(FVector2D(0.f,0.f));
                    S->SetPosition(BTZContextMenuPositioning::ComputeCanvasPosition(ScreenPos, Local, MenuSize, Parent));
                    if (MenuSize.X > 0.f && MenuSize.Y > 0.f)
                    {
                        S->SetSize(MenuSize);
                    }
                    else
                    {
                        S->SetSize(FVector2D(220.f, 200.f));
                    }
                    S->SetZOrder(9999);
                }
            }
        }
        return FReply::Handled();
    }
    if (Button == EKeys::LeftMouseButton)
    {
        if (UInventoryWidget* Parent = GetTypedOuter<UInventoryWidget>())
        {
            // ЛКМ по предмету должен также закрывать контекстное меню, иначе оно перехватывает клики и drag "через раз".
            if (UCanvasPanel* Root = Cast<UCanvasPanel>(Parent->WidgetTree->RootWidget))
            {
                TArray<UWidget*> Children = Root->GetAllChildren();
                for (UWidget* W : Children)
                {
                    if (W && W->GetFName() == TEXT("ContextMenu"))
                    {
                        Root->RemoveChild(W);
                        break;
                    }
                }
            }

            if (Parent->IsArmorModInstallWaitingForClick() && Parent->GetOpenedArmorForMods() && ItemData &&
                Parent->TryInstallModOnArmorFromWaiting(ItemData))
            {
                return FReply::Handled();
            }
            if (Parent->IsWeaponModInstallWaitingForClick() && Parent->GetOpenedWeaponForMods() && ItemData &&
                Parent->TryInstallWeaponModFromWaiting(ItemData))
            {
                return FReply::Handled();
            }
			if (Parent->IsMagazineLoadWaitingForClick() && ItemData &&
				Parent->TryLoadMagazineFromWaiting(ItemData))
			{
				return FReply::Handled();
			}
            // Если режим ожидания установки активен, но кликнули не по подходящему модулю — выходим из режима,
            // чтобы следующий drag не воспринимался как "клик для установки".
            if (Parent->IsArmorModInstallWaitingForClick() && ItemData)
            {
                Parent->CancelArmorModInstallWaitingClick();
            }
            if (Parent->IsWeaponModInstallWaitingForClick() && ItemData)
            {
                Parent->CancelWeaponModInstallWaitingClick();
            }
			if (Parent->IsMagazineLoadWaitingForClick() && ItemData)
			{
				Parent->CancelMagazineLoadWaitingClick();
			}
        }
        // Отладка: видно даже если сам drag не стартовал (не прошёл порог DetectDragIfPressed).
        if (GEngine)
        {
            const FString Name = ItemData ? ItemData->DisplayName.ToString() : TEXT("UnknownItem");
            GEngine->AddOnScreenDebugMessage(
                -1,
                0.75f,
                FColor::Green,
                FString::Printf(TEXT("DnD press: %s | size=%dx%d | rot=%s"), *Name, SizeX, SizeY, bRotated ? TEXT("true") : TEXT("false"))
            );
        }
        // Запускаем drag через DetectDragIfPressed (он вызовет NativeOnDragDetected)
        return UWidgetBlueprintLibrary::DetectDragIfPressed(InMouseEvent, this, EKeys::LeftMouseButton).NativeReply;
    }
    return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UInventoryItemWidget::OnExtractFirearmMagazineClicked()
{
	if (!ItemData)
	{
		return;
	}
	UInventoryWidget* Parent = GetTypedOuter<UInventoryWidget>();
	if (!Parent)
	{
		return;
	}
	APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(Parent->GetOwningPlayerPawn());
	if (!PlayerChar || !PlayerChar->InventoryComponent)
	{
		return;
	}
	ABTZPlayerController* PC = Cast<ABTZPlayerController>(Parent->GetOwningPlayer());
	if (!PC)
	{
		return;
	}

	UInventoryComponent* Inv = PlayerChar->InventoryComponent;
	ABTZBaseCharacter* LootCorpse = Parent->GetCorpseLootTarget();
	if (LootCorpse && ItemData)
	{
		if (UInventoryComponent* CorpseInv = LootCorpse->FindComponentByClass<UInventoryComponent>())
		{
			if (CorpseInv->ContainsItem(ItemData))
			{
				Inv = CorpseInv;
			}
		}
	}

	FInventoryNetDropLocation FirearmLoc;
	const bool bHasFirearmLoc = Inv->TryBuildNetDropLocationFromItem(ItemData, FirearmLoc);
	if (!bHasFirearmLoc)
	{
		FirearmLoc = FInventoryNetDropLocation();
	}

	UInventoryItemData* FirearmForRpc = ItemData;
	if (UEquippableItemData* EqStub = Cast<UEquippableItemData>(ItemData))
	{
		if (EqStub->bIsClientVisualStub && bHasFirearmLoc)
		{
			FirearmForRpc = nullptr;
		}
	}

	PC->Server_ExtractFirearmMagazine(FirearmForRpc, FirearmLoc, LootCorpse);
	Parent->RefreshInventoryUI();
	Parent->RefreshOpenedEquipModStorage();
}

FReply UInventoryItemWidget::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        if (UInventoryWidget* Parent = GetTypedOuter<UInventoryWidget>())
        {
            bool bOpenDbl = false;
            if (UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(ItemData))
            {
                bOpenDbl = EquipModItemShowsOpenStorageInUI(Mod);
            }
            else if (UEquippableItemData* EqSt = Cast<UEquippableItemData>(ItemData))
            {
                bOpenDbl = EquippableItemShowsOpenStorageInUI(EqSt);
            }
            if (bOpenDbl)
            {
				// Если это предмет трупа, открываем хранилище в контексте трупа (DnD работает с его инвентарём).
				if (ABTZBaseCharacter* LootCorpse = Parent->GetCorpseLootTarget())
				{
					if (UInventoryComponent* CInv = LootCorpse->FindComponentByClass<UInventoryComponent>())
					{
						if (ItemData && CInv->ContainsItem(ItemData))
						{
							Parent->OpenEquipModStorageWithContext(ItemData, LootCorpse);
							return FReply::Handled();
						}
					}
				}
                Parent->OpenEquipModStorage(ItemData);
                return FReply::Handled();
            }
        }
    }
    return Super::NativeOnMouseButtonDoubleClick(InGeometry, InMouseEvent);
}

void UInventoryItemWidget::OnSplitStackClicked()
{
    UInventoryWidget* Parent = GetTypedOuter<UInventoryWidget>();
    if (!Parent || !ItemData)
    {
        return;
    }

    if (UCanvasPanel* Root = Cast<UCanvasPanel>(Parent->WidgetTree->RootWidget))
    {
        TArray<UWidget*> Children = Root->GetAllChildren();
        for (UWidget* W : Children)
        {
            if (W && W->GetFName() == TEXT("ContextMenu"))
            {
                Root->RemoveChild(W);
                break;
            }
        }
    }

    Parent->RequestStackSplitAutoPlace(ItemData);
}

void UInventoryItemWidget::OnDropClicked()
{
    if (UInventoryWidget* Parent = GetTypedOuter<UInventoryWidget>())
    {
        if (!ItemData) return;
        
        APlayerController* PC = Parent->GetOwningPlayer();
        if (!PC) return;
        
        APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(PC->GetPawn());
        if (!PlayerChar || !PlayerChar->InventoryComponent) return;
        
        UInventoryComponent* InvComp = PlayerChar->InventoryComponent;
        ABTZBaseCharacter* LootCorpse = Parent->GetCorpseLootTarget();
        if (LootCorpse && ItemData)
        {
            if (UInventoryComponent* CorpseInv = LootCorpse->FindComponentByClass<UInventoryComponent>())
            {
                if (CorpseInv->ContainsItem(ItemData))
                {
                    InvComp = CorpseInv;
                }
            }
        }

        // Клиент: спавн и удаление только на сервере — тот же ItemInstance, что в инвентаре.
        if (!PlayerChar->HasAuthority())
        {
            FInventoryNetDropLocation Loc;
            InvComp->TryBuildNetDropLocationFromItem(ItemData, Loc);
            UInventoryItemData* ItemForRpc = ItemData;
            if (UEquippableItemData* EqStub = Cast<UEquippableItemData>(ItemData))
            {
                if (EqStub->bIsClientVisualStub)
                {
                    ItemForRpc = nullptr;
                }
            }
            if (ABTZPlayerController* BTZ = Cast<ABTZPlayerController>(PC))
            {
                BTZ->Server_DropItemToWorld(ItemForRpc, Loc, LootCorpse);
            }
            Parent->RefreshInventoryUI();
            Parent->RefreshOpenedEquipModStorage();
            RemoveFromParent();
            Parent->ClearItemPosition(ItemData);
            Parent->RemoveItemMapping(ItemData);
            if (UCanvasPanel* RootLocal = Cast<UCanvasPanel>(Parent->WidgetTree->RootWidget))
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
            return;
        }

        bool bItemRemoved = false;

        // Если предмет экипирован и это рюкзак — снимаем и выбрасываем в мир
        if (UEquippableItemData* EquippableItem = Cast<UEquippableItemData>(ItemData))
        {
            if (EquippableItem->bIsEquipped && EquippableItem->EquipmentSlot == Backpack)
            {
                if (InvComp->UnequipItemToInventory(Backpack, true))
                {
                    // Pickup рюкзака уже заспавнен в EquipmentComponent с переносом ItemInstance.
                    // Здесь НИЧЕГО дополнительно не спавним, чтобы не было дублей и потери содержимого.
                    // Обновляем UI и выходим.
                    Parent->UpdateEquipmentSlots();
                    Parent->UpdateBackpackStorageGrid();
                    Parent->RefreshInventoryUI();

                    // Закрыть меню
                    if (UCanvasPanel* RootLocal = Cast<UCanvasPanel>(Parent->WidgetTree->RootWidget))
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
                    return; // критично: не выполнять дальнейший код спавна
                }
            }
        }
        
        // Проверяем, экипирован ли предмет
        UEquippableItemData* EquippableItem = Cast<UEquippableItemData>(ItemData);
        if (EquippableItem && EquippableItem->bIsEquipped)
        {
            // ВАЖНО: UnequipItemToInventory(..., true) уже спавнит объект в мире через EquipmentComponent.
            // Если мы пойдём дальше в общий путь bItemRemoved -> SpawnActor, получим дубль.
            if (InvComp->UnequipItemToInventory(EquippableItem->EquipmentSlot, true))
            {
                if (GEngine)
                {
                    GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Orange,
                        FString::Printf(TEXT("🗑️ Экипированный предмет %s снят и выброшен (спавн выполнен Unequip)"), *ItemData->DisplayName.ToString()));
                }

                // Обновляем UI и выходим — НЕ спавним вручную второй раз
                Parent->UpdateEquipmentSlots();
                Parent->UpdateBackpackStorageGrid();
                Parent->UpdateVestGrid();
                Parent->RefreshInventoryUI();

                // Закрыть меню
                if (UCanvasPanel* RootLocal = Cast<UCanvasPanel>(Parent->WidgetTree->RootWidget))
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
                return;
            }

            // Fallback: если по какой-то причине снять+выбросить не удалось (несинхрон между bIsEquipped и EquipmentSlots),
            // принудительно удаляем предмет из слота/хранилищ и спавним его в мир вручную, чтобы он НЕ оставался в слоте.
            if (InvComp->RemoveFromAnyStorage(ItemData))
            {
                bItemRemoved = true;
            }
        }
        else
        {
            // Удаляем предмет из любого хранения (рюкзак, хранилища, пояс, карманы)
            if (InvComp->RemoveFromAnyStorage(ItemData))
            {
                bItemRemoved = true;
                if (GEngine)
                {
                    GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Orange, 
                        FString::Printf(TEXT("🗑️ Предмет %s удален из хранения и выброшен"), *ItemData->DisplayName.ToString()));
                }
            }
        }
        
        if (bItemRemoved)
        {
            // Спавним предмет перед игроком (для НЕ-рюкзака). Для рюкзака спавн уже сделан выше и сюда мы не попадём.
            FVector ViewLoc; FRotator ViewRot; PC->GetPlayerViewPoint(ViewLoc, ViewRot);
                            FVector SpawnLoc = ViewLoc + ViewRot.Vector() * 80.f + FVector(0.f, 0.f, 100.f);
                            // Для бронежилета — спавним от позиции root на меше (иначе может улетать вверх из-за вьюпоинта/камеры)
                            if (UEquippableItemData* Eq = Cast<UEquippableItemData>(ItemData))
                            {
                                if (Eq->EquipmentSlot == Armor)
                                {
                                    if (APlayerCharacter* PlayerChar2 = Cast<APlayerCharacter>(PC->GetPawn()))
                                    {
                                        if (USkeletalMeshComponent* M = PlayerChar2->GetMesh())
                                        {
                                            const FName RootSocket(TEXT("root"));
                                            if (M->DoesSocketExist(RootSocket))
                                            {
                                                SpawnLoc = M->GetSocketLocation(RootSocket) + PlayerChar2->GetActorForwardVector() * 80.f;
                                            }
                                            else
                                            {
                                                SpawnLoc = PlayerChar2->GetActorLocation() + PlayerChar2->GetActorForwardVector() * 80.f;
                                            }
                                        }
                                    }
                                }
                            }
            FActorSpawnParameters S; 
            S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
            
                            // Определяем Pickup-класс через единый маппер
                            TSubclassOf<AActor> DropClass = GetPickupClassForItem_Internal(ItemData);
            
            if (UWorld* World = GetWorld())
            {
                if (AActor* SpawnedActor = World->SpawnActor<AActor>(DropClass, SpawnLoc, ViewRot, S))
                {
                    // Передаём текущий экземпляр данных и принудительно применяем визуал (включая фолбэк для жилета)
                    ForceApplyWorldVisualsForDroppedItem(InvComp, SpawnedActor, ItemData);
                }
            }
            
            // Обновляем UI (принудительно)
            Parent->RefreshInventoryUI();
            Parent->RefreshOpenedEquipModStorage();
            
            // Удаляем виджет предмета (важно: этот виджет может быть в окне модуля, а не в RightPanelRef)
            RemoveFromParent();
            Parent->ClearItemPosition(ItemData);
            Parent->RemoveItemMapping(ItemData);
        }
        
        // Закрыть меню
        if (UCanvasPanel* RootLocal = Cast<UCanvasPanel>(Parent->WidgetTree->RootWidget))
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
}

void UInventoryItemWidget::OnOpenClicked()
{
    if (UInventoryWidget* Parent = GetTypedOuter<UInventoryWidget>())
    {
        if (!ItemData) return;

		if (ABTZBaseCharacter* LootCorpse = Parent->GetCorpseLootTarget())
		{
			if (UInventoryComponent* CInv = LootCorpse->FindComponentByClass<UInventoryComponent>())
			{
				if (CInv->ContainsItem(ItemData))
				{
					Parent->OpenEquipModStorageWithContext(ItemData, LootCorpse);
				}
				else
				{
					Parent->OpenEquipModStorage(ItemData);
				}
			}
			else
			{
				Parent->OpenEquipModStorage(ItemData);
			}
		}
		else
		{
			Parent->OpenEquipModStorage(ItemData);
		}

        // Закрыть меню
        if (UCanvasPanel* RootLocal = Cast<UCanvasPanel>(Parent->WidgetTree->RootWidget))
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
}

void UInventoryItemWidget::OnEquipSelfClicked()
{
	if (UInventoryWidget* Parent = GetTypedOuter<UInventoryWidget>())
	{
		UEquippableItemData* Eq = Cast<UEquippableItemData>(ItemData);
		if (!Eq)
		{
			return;
		}
		APlayerController* PC = Parent->GetOwningPlayer();
		if (ABTZPlayerController* BTZ = Cast<ABTZPlayerController>(PC))
		{
			BTZ->Server_DndEquipToSlot(Eq);
		}
		Parent->RefreshInventoryUI();
		Parent->RefreshOpenedEquipModStorage();

		// Закрыть меню
		if (UCanvasPanel* RootLocal = Cast<UCanvasPanel>(Parent->WidgetTree->RootWidget))
		{
			for (UWidget* W2 : RootLocal->GetAllChildren())
			{
				if (W2 && W2->GetFName() == TEXT("ContextMenu"))
				{
					RootLocal->RemoveChild(W2);
					break;
				}
			}
		}
	}
}

void UInventoryItemWidget::OnModifyArmorClicked()
{
    if (!ItemData) return;

    if (UInventoryWidget* Parent = GetTypedOuter<UInventoryWidget>())
    {
        if (UWeaponBaseItemData* WeaponData = Cast<UWeaponBaseItemData>(ItemData))
        {
            if (WeaponData->bIsModdable)
            {
                Parent->OpenWeaponModWindow(WeaponData);
            }
        }
        else if (UEquippableItemData* ArmorData = Cast<UEquippableItemData>(ItemData))
        {
            if (ArmorData->bIsModdable)
            {
                Parent->OpenArmorModWindow(ArmorData);
            }
        }

        // Закрыть контекстное меню
        if (UCanvasPanel* RootLocal = Cast<UCanvasPanel>(Parent->WidgetTree->RootWidget))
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
}

void UInventoryItemWidget::OnDetailsClicked()
{
	if (!ItemData)
	{
		return;
	}
	if (UInventoryWidget* Parent = GetTypedOuter<UInventoryWidget>())
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(92001, 2.5f, FColor::Cyan,
				FString::Printf(TEXT("[Details] Clicked: %s (%s)"),
					*ItemData->DisplayName.ToString(),
					*ItemData->GetClass()->GetName()));
		}
		Parent->ToggleItemDetailsWindow(ItemData);

		// Close context menu
		if (UCanvasPanel* RootLocal = Cast<UCanvasPanel>(Parent->WidgetTree ? Parent->WidgetTree->RootWidget : nullptr))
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
}

void UInventoryItemWidget::OnUseMedicalItemClicked()
{
	if (!ItemData)
	{
		return;
	}
	if (!Cast<UMedicalItemData>(ItemData))
	{
		return;
	}

	UInventoryWidget* Parent = GetTypedOuter<UInventoryWidget>();
	if (!Parent)
	{
		return;
	}

	ABTZPlayerController* PC = Cast<ABTZPlayerController>(Parent->GetOwningPlayer());
	if (!PC)
	{
		return;
	}

	PC->Server_UseMedicalItem(ItemData);
	Parent->RefreshInventoryUI();
	Parent->RefreshOpenedEquipModStorage();

	// Close context menu.
	if (UCanvasPanel* RootLocal = Cast<UCanvasPanel>(Parent->WidgetTree ? Parent->WidgetTree->RootWidget : nullptr))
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

void UInventoryItemWidget::OnLoadMagazineClicked()
{
	if (!ItemData)
	{
		return;
	}
	UWpnModMagBaseItemData* Mag = Cast<UWpnModMagBaseItemData>(ItemData);
	if (!Mag)
	{
		return;
	}
	UInventoryWidget* Parent = GetTypedOuter<UInventoryWidget>();
	if (!Parent)
	{
		return;
	}
	// Start waiting for ammo stack click.
	Parent->BeginMagazineLoadWaiting(Mag);

	// Close context menu (same approach as others).
	if (UCanvasPanel* RootLocal = Cast<UCanvasPanel>(Parent->WidgetTree ? Parent->WidgetTree->RootWidget : nullptr))
	{
		TArray<UWidget*> Children = RootLocal->GetAllChildren();
		for (UWidget* W : Children)
		{
			if (W && W->GetFName() == TEXT("ContextMenu"))
			{
				RootLocal->RemoveChild(W);
				break;
			}
		}
	}
}

void UInventoryItemWidget::OnUnloadMagazineClicked()
{
	if (!ItemData)
	{
		return;
	}
	UWpnModMagBaseItemData* Mag = Cast<UWpnModMagBaseItemData>(ItemData);
	if (!Mag)
	{
		return;
	}
	UInventoryWidget* Parent = GetTypedOuter<UInventoryWidget>();
	if (!Parent)
	{
		return;
	}
	APlayerController* PC = Parent->GetOwningPlayer();
	APlayerCharacter* PlayerChar = PC ? Cast<APlayerCharacter>(PC->GetPawn()) : nullptr;
	UInventoryComponent* Inv = PlayerChar ? PlayerChar->InventoryComponent : nullptr;
	if (!Inv)
	{
		return;
	}
	FInventoryNetDropLocation MagLoc;
	if (!Inv->TryBuildNetDropLocationFromItem(Mag, MagLoc))
	{
		MagLoc = FInventoryNetDropLocation();
	}
	if (ABTZPlayerController* BTZ = Cast<ABTZPlayerController>(PC))
	{
		BTZ->Server_StartUnloadMagazine(Mag, MagLoc);
	}
	Parent->RefreshInventoryUI();
	Parent->RefreshOpenedEquipModStorage();

	if (UCanvasPanel* RootLocal = Cast<UCanvasPanel>(Parent->WidgetTree ? Parent->WidgetTree->RootWidget : nullptr))
	{
		TArray<UWidget*> Children = RootLocal->GetAllChildren();
		for (UWidget* W : Children)
		{
			if (W && W->GetFName() == TEXT("ContextMenu"))
			{
				RootLocal->RemoveChild(W);
				break;
			}
		}
	}
}

void UInventoryItemWidget::OnUnloadFirearmClicked()
{
	if (!ItemData)
	{
		return;
	}
	UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(ItemData);
	if (!Firearm)
	{
		return;
	}
	UInventoryWidget* Parent = GetTypedOuter<UInventoryWidget>();
	if (!Parent)
	{
		return;
	}
	APlayerController* PC = Parent->GetOwningPlayer();
	APlayerCharacter* PlayerChar = PC ? Cast<APlayerCharacter>(PC->GetPawn()) : nullptr;
	UInventoryComponent* Inv = PlayerChar ? PlayerChar->InventoryComponent : nullptr;
	if (!Inv)
	{
		return;
	}

	FInventoryNetDropLocation FirearmLoc;
	const bool bHasFirearmLoc = Inv->TryBuildNetDropLocationFromItem(Firearm, FirearmLoc);
	if (!bHasFirearmLoc)
	{
		FirearmLoc = FInventoryNetDropLocation();
	}
	if (ABTZPlayerController* BTZ = Cast<ABTZPlayerController>(PC))
	{
		UInventoryItemData* FirearmForRpc = Firearm;
		if (UEquippableItemData* EqStub = Cast<UEquippableItemData>(Firearm))
		{
			if (EqStub->bIsClientVisualStub)
			{
				// Prefer resolving on server by net-drop location when possible.
				// If we failed to build location, keep pointer as best-effort.
				if (bHasFirearmLoc)
				{
					FirearmForRpc = nullptr;
				}
			}
		}
		BTZ->Server_UnloadFirearmChambers(FirearmForRpc, FirearmLoc);
	}
	Parent->RefreshInventoryUI();
	Parent->RefreshOpenedEquipModStorage();

	if (UCanvasPanel* RootLocal = Cast<UCanvasPanel>(Parent->WidgetTree ? Parent->WidgetTree->RootWidget : nullptr))
	{
		TArray<UWidget*> Children = RootLocal->GetAllChildren();
		for (UWidget* W : Children)
		{
			if (W && W->GetFName() == TEXT("ContextMenu"))
			{
				RootLocal->RemoveChild(W);
				break;
			}
		}
	}
}

void UInventoryItemWidget::OnEquipClicked()
{
	if (!ItemData)
	{
		return;
	}
	UEquippableItemData* EquippableItem = Cast<UEquippableItemData>(ItemData);
	if (!EquippableItem)
	{
		return;
	}
	UInventoryWidget* Parent = GetTypedOuter<UInventoryWidget>();
	if (!Parent)
	{
		return;
	}
	APlayerController* PC = Parent->GetOwningPlayer();
	if (ABTZPlayerController* BTZ = Cast<ABTZPlayerController>(PC))
	{
		// Equip is server-authoritative.
		BTZ->Server_DndEquipToSlot(EquippableItem);
	}
	Parent->RefreshInventoryUI();
	Parent->RefreshOpenedEquipModStorage();

	// Close context menu.
	if (UCanvasPanel* RootLocal = Cast<UCanvasPanel>(Parent->WidgetTree ? Parent->WidgetTree->RootWidget : nullptr))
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

void UInventoryItemWidget::InternalEquipWeaponSlot(EEquipmentSlotType TargetSlot)
{
	UWeaponBaseItemData* W = Cast<UWeaponBaseItemData>(this->ItemData);
	if (!W)
	{
		return;
	}
	if (W->IsA(UPistolBaseItemData::StaticClass()) && TargetSlot != Holster)
	{
		return;
	}
	UInventoryWidget* Parent = this->GetTypedOuter<UInventoryWidget>();
	if (!Parent)
	{
		return;
	}
	APlayerController* PC = Parent->GetOwningPlayer();
	APlayerCharacter* PlayerChar = PC ? Cast<APlayerCharacter>(PC->GetPawn()) : nullptr;
	if (!PlayerChar || !PlayerChar->InventoryComponent)
	{
		return;
	}
	UInventoryComponent* InvComp = PlayerChar->InventoryComponent;
	if (InvComp->GetEquippedItem(TargetSlot))
	{
		return;
	}
	AWeaponBase::ApplyWeaponSlotToEquippableData(W, TargetSlot);
	InvComp->RemoveFromAnyStorage(W);
	InvComp->BackpackItems.AddUnique(W);
	const bool bEquipped = InvComp->EquipItemFromInventory(W);
	if (bEquipped)
	{
		Parent->ClearItemPosition(W);
		Parent->RefreshInventoryUI();
	}
	else
	{
		InvComp->RemoveSpecificFromBackpack(W);
	}
	if (UCanvasPanel* RootLocal = Cast<UCanvasPanel>(Parent->WidgetTree->RootWidget))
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

void UInventoryItemWidget::OnEquipPrimaryWeaponClicked()
{
	InternalEquipWeaponSlot(PrimaryWeapon);
}

void UInventoryItemWidget::OnEquipWeaponBackClicked()
{
	InternalEquipWeaponSlot(WeaponBack);
}

void UInventoryItemWidget::OnEquipHolsterClicked()
{
	InternalEquipWeaponSlot(Holster);
}

void UInventoryItemWidget::OnEquipMeleeWeaponClicked()
{
	InternalEquipWeaponSlot(Melee);
}

void UInventoryItemWidget::OnUnequipClicked()
{
    if (!ItemData) 
    {
        if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("❌ ItemData is null"));
        return;
    }
    
    UEquippableItemData* EquippableItem = Cast<UEquippableItemData>(ItemData);
    if (!EquippableItem) 
    {
        if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, 
            FString::Printf(TEXT("❌ ItemData is not UEquippableItemData. Class: %s"), 
                ItemData ? *ItemData->GetClass()->GetName() : TEXT("null")));
        return;
    }
    
    // Получаем PlayerCharacter
    if (UInventoryWidget* Parent = GetTypedOuter<UInventoryWidget>())
    {
        APlayerController* PC = Parent->GetOwningPlayer();
        if (PC)
        {
            APlayerCharacter* PlayerChar = Cast<APlayerCharacter>(PC->GetPawn());
            if (PlayerChar && PlayerChar->InventoryComponent)
            {
                UInventoryComponent* InvComp = PlayerChar->InventoryComponent;
                
                // Снимаем жилет: если есть рюкзак — кладём в инвентарь, иначе — выбрасываем в мир
                bool bUnequipped = false;
                if (EquippableItem->EquipmentSlot == Vest)
                {
                    const bool bHasBackpack = (InvComp->GetEquippedItem(Backpack) != nullptr);
                    bUnequipped = InvComp->UnequipItemToInventory(Vest, bHasBackpack ? false : true);
                }
                else
                {
                    bUnequipped = InvComp->UnequipItemToInventory(EquippableItem->EquipmentSlot, false);
                }
                if (bUnequipped)
                {
                    if (GEngine)
                    {
                        GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green, 
                            FString::Printf(TEXT("✅ Снято: %s"), *EquippableItem->DisplayName.ToString()));
                        
                        // Диагностика размера рюкзака перед обновлением UI
                        GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Cyan, 
                            FString::Printf(TEXT("🔍 Backpack size before UI update: %d"), InvComp->BackpackItems.Num()));
                        
                        // Проверяем, есть ли предмет в рюкзаке
                        if (InvComp->BackpackItems.Contains(EquippableItem))
                        {
                            GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green, 
                                TEXT("✅ Item found in backpack after unequip"));
                        }
                        else
                        {
                            GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, 
                                TEXT("❌ Item NOT found in backpack after unequip"));
                        }
                        
                        // Проверяем флаг bIsEquipped
                        GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Cyan, 
                            FString::Printf(TEXT("🔍 Item bIsEquipped flag: %s"), EquippableItem->bIsEquipped ? TEXT("true") : TEXT("false")));
                    }
                    
                    // Принудительно очищаем соответствующие UI зоны и обновляем
                    if (EquippableItem->EquipmentSlot == Vest)
                    {
                        Parent->ForceClearVestGrids();
                        Parent->UpdateEquipmentSlots();
                        Parent->UpdateBackpackStorageGrid();
                        Parent->RefreshInventoryUI();
                    }
                    else if (EquippableItem->EquipmentSlot == Backpack)
                    {
                        // Для рюкзака: принудительно прячем/удаляем его грид
                        if (GEngine)
                        {
                            GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("🗑️ Снят рюкзак - скрываем грид хранилища"));
                        }
                        Parent->UpdateEquipmentSlots();
                        Parent->UpdateBackpackStorageGrid();
                    }
                    
                    // Принудительно очищаем грид рюкзака при снятии рюкзака
                    if (EquippableItem->EquipmentSlot == Backpack)
                    {
                        if (GEngine)
                        {
                            GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("🗑️ Снят рюкзак - принудительно очищаем грид"));
                        }
                        
                        // Backpack grid removed - no longer needed
                    }
                    
                    // Обновляем UI
                    Parent->RefreshInventoryUI();
                    
                    // Для других предметов (не жилет и не рюкзак) просто обновляем гриды
                    if (EquippableItem->EquipmentSlot != Vest && EquippableItem->EquipmentSlot != Backpack)
                    {
                        // Для других предметов просто обновляем гриды
                        FTimerHandle TimerHandle;
                        UInventoryWidget* ParentWidget = Parent;
                        GetWorld()->GetTimerManager().SetTimer(TimerHandle, [ParentWidget]()
                        {
                            if (ParentWidget)
                            {
                                ParentWidget->UpdateVestGrid();
                                // Backpack grid removed - no longer needed
                                if (GEngine)
                                {
                                    GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Cyan, TEXT("🔄 Принудительно обновлен грид жилета после снятия"));
                                }
                            }
                        }, 0.1f, false);
                    }
                }
                else
                {
                    if (GEngine)
                    {
                        GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, 
                            TEXT("❌ Не удалось снять предмет"));
                    }
                }
            }
        }
    }
    
        // Закрыть меню
    if (UInventoryWidget* Parent = GetTypedOuter<UInventoryWidget>())
    {
        if (UCanvasPanel* RootLocal = Cast<UCanvasPanel>(Parent->WidgetTree->RootWidget))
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
}

FReply UInventoryItemWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    if (InKeyEvent.GetKey() == EKeys::R && ItemData && ItemData->bRotatable)
    {
        // Локальная обработка вращения и обновление DragVisual, если активен drag
		const FVector2D PrevSize = ComputeDragVisualLocalSize();
        bRotated = !bRotated;
		const FVector2D DragLocalSize(PrevSize.Y, PrevSize.X);
		const int32 VX = FMath::Max(1, bRotated ? SizeY : SizeX);
		const int32 VY = FMath::Max(1, bRotated ? SizeX : SizeY);
		const FVector2D CellSize(
			FMath::Max(1.f, DragLocalSize.X / static_cast<float>(VX)),
			FMath::Max(1.f, DragLocalSize.Y / static_cast<float>(VY)));
        UpdateVisualSize(CellSize);
        if (UDragDropOperation* Op = UWidgetBlueprintLibrary::GetDragDroppingContent())
        {
            if (UInventoryItemWidget* DragVisual = Cast<UInventoryItemWidget>(Op->DefaultDragVisual))
            {
                DragVisual->bRotated = bRotated;
                DragVisual->UpdateVisualSize(CellSize);
				SyncDragVisualLayout(DragVisual, DragLocalSize);
            }
        }
        return FReply::Handled();
    }
    return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UInventoryItemWidget::NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation)
{
	if (bLootSearchUnrevealed)
	{
		OutOperation = nullptr;
		return;
	}

    if (GEngine)
    {
        const FString Name = ItemData ? ItemData->DisplayName.ToString() : TEXT("UnknownItem");
        GEngine->AddOnScreenDebugMessage(
            -1,
            1.0f,
            FColor::Green,
            FString::Printf(TEXT("DND start: %s | size=%dx%d | rotated=%s"), *Name, SizeX, SizeY, bRotated ? TEXT("true") : TEXT("false"))
        );
    }
    UE_LOG(LogTemp, Warning, TEXT("DnD NativeOnDragDetected: Item=%s rot=%d"), ItemData ? *ItemData->GetName() : TEXT("null"), (int32)bRotated);

    // Разрешаем нормальный drag даже если предмет находится в гриде —
    // перенос/удаление обработаем на стадии Drop
    UDragDropOperation* Op = UWidgetBlueprintLibrary::CreateDragDropOperation(UDragDropOperation::StaticClass());
    if (Op)
    {
		const FVector2D LocalSize = InGeometry.GetLocalSize().GetMax() > 1.f
			? InGeometry.GetLocalSize()
			: ComputeDragVisualLocalSize();
		const int32 VX = FMath::Max(1, bRotated ? SizeY : SizeX);
		const int32 VY = FMath::Max(1, bRotated ? SizeX : SizeY);
		const FVector2D CellSize(
			FMath::Max(1.f, LocalSize.X / static_cast<float>(VX)),
			FMath::Max(1.f, LocalSize.Y / static_cast<float>(VY)));

        UInventoryItemWidget* DragVisual = CreateWidget<UInventoryItemWidget>(GetOwningPlayer(), UInventoryItemWidget::StaticClass());
        if (DragVisual)
        {
            DragVisual->Init(ItemData, nullptr, CellSize);
            DragVisual->bRotated = bRotated;
            DragVisual->UpdateVisualSize(CellSize);
            DragVisual->SetTint(FLinearColor(1.f, 1.f, 1.f, 0.85f));
            DragVisual->SetVisibility(ESlateVisibility::HitTestInvisible);
			// Force layout size now: otherwise DesiredSize stays ~0 for a few frames and the
			// MouseDown/Center pivots appear to lag behind the cursor (esp. over mod windows).
			SyncDragVisualLayout(DragVisual, LocalSize);
            Op->DefaultDragVisual = DragVisual;
        }
		Op->Payload = this;
		// Center follows cursor stably when visual size/rotation changes during drag.
		// MouseDown keeps a grab offset from the SOURCE widget; if DesireSize differs or rotates, it drifts.
		Op->Pivot = EDragPivot::CenterCenter;
		Op->Offset = FVector2D::ZeroVector;
		OutOperation = Op;
    }
    // Подсветка исходного виджета
    SetTint(FLinearColor(1.f, 1.f, 0.f, 1.f));
}

void UInventoryItemWidget::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
    if (UInventoryWidget* ParentInv = GetTypedOuter<UInventoryWidget>())
    {
        ParentInv->SetHoveredItem(this);
    }
}

void UInventoryItemWidget::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseLeave(InMouseEvent);
    if (UInventoryWidget* ParentInv = GetTypedOuter<UInventoryWidget>())
    {
        ParentInv->ClearHoveredItem(this);
    }
}

void UInventoryItemWidget::UpdateVisualSize(const FVector2D& CellSize)
{
    if (bWeaponInventoryCompositeIcon)
    {
        return;
    }
    if (!Image) return;
    const int32 VX = bRotated ? SizeY : SizeX;
    const int32 VY = bRotated ? SizeX : SizeY;
    FSlateBrush Brush = Image->GetBrush();
    Brush.ImageSize = FVector2D(CellSize.X * VX, CellSize.Y * VY);
    Image->SetBrush(Brush);
}

void UInventoryItemWidget::SyncDragVisualLayout(UInventoryItemWidget* DragVisual, const FVector2D& LocalSize)
{
	if (!DragVisual || !DragVisual->WidgetTree)
	{
		return;
	}

	const FVector2D SafeSize(
		FMath::Max(1.f, LocalSize.X),
		FMath::Max(1.f, LocalSize.Y));

	USizeBox* SizeBox = Cast<USizeBox>(DragVisual->WidgetTree->RootWidget);
	if (!SizeBox)
	{
		UWidget* ExistingRoot = DragVisual->WidgetTree->RootWidget;
		SizeBox = DragVisual->WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DragVisualSizeBox"));
		DragVisual->WidgetTree->RootWidget = SizeBox;
		if (ExistingRoot && ExistingRoot != SizeBox)
		{
			SizeBox->ClearChildren();
			SizeBox->AddChild(ExistingRoot);
		}
	}

	SizeBox->SetWidthOverride(SafeSize.X);
	SizeBox->SetHeightOverride(SafeSize.Y);
	SizeBox->SetMinDesiredWidth(SafeSize.X);
	SizeBox->SetMinDesiredHeight(SafeSize.Y);
	SizeBox->SetMaxDesiredWidth(SafeSize.X);
	SizeBox->SetMaxDesiredHeight(SafeSize.Y);

	DragVisual->InvalidateLayoutAndVolatility();
	DragVisual->ForceLayoutPrepass();
}

FVector2D UInventoryItemWidget::ComputeDragVisualLocalSize() const
{
	const int32 VX = FMath::Max(1, bRotated ? SizeY : SizeX);
	const int32 VY = FMath::Max(1, bRotated ? SizeX : SizeY);

	if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Slot))
	{
		const FVector2D SlotSize = CanvasSlot->GetSize();
		if (SlotSize.X > 1.f && SlotSize.Y > 1.f)
		{
			return SlotSize;
		}
	}

	const FVector2D GeomSize = GetCachedGeometry().GetLocalSize();
	if (GeomSize.X > 1.f && GeomSize.Y > 1.f)
	{
		return GeomSize;
	}

	float CellPx = 60.f;
	if (const UInventoryWidget* Parent = GetTypedOuter<UInventoryWidget>())
	{
		CellPx = FMath::Max(1.f, Parent->GetScaledGridCellPx());
	}
	return FVector2D(CellPx * VX, CellPx * VY);
}

void UInventoryItemWidget::SetTint(const FLinearColor& Color)
{
    if (Image)
    {
        Image->SetColorAndOpacity(Color);
    }
}

namespace
{
	static UCanvasPanel* EnsureCanvasRootForLootSearchOverlay(UInventoryItemWidget* Widget)
	{
		if (!Widget || !Widget->WidgetTree)
		{
			return nullptr;
		}
		if (UCanvasPanel* Canvas = Cast<UCanvasPanel>(Widget->WidgetTree->RootWidget))
		{
			return Canvas;
		}
		if (UImage* Img = Cast<UImage>(Widget->WidgetTree->RootWidget))
		{
			UCanvasPanel* Canvas = Widget->WidgetTree->ConstructWidget<UCanvasPanel>(
				UCanvasPanel::StaticClass(),
				TEXT("LootSearchOverlayRoot"));
			Widget->WidgetTree->RootWidget = Canvas;
			Widget->Image = Img;
			if (UCanvasPanelSlot* ImgSlot = Canvas->AddChildToCanvas(Img))
			{
				ImgSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
				ImgSlot->SetOffsets(FMargin(0.f));
			}
			return Canvas;
		}
		return nullptr;
	}

	static void SetImageWidgetsVisible(UInventoryItemWidget* Widget, const bool bVisible)
	{
		if (!Widget)
		{
			return;
		}
		const ESlateVisibility Vis = bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed;
		if (Widget->Image)
		{
			Widget->Image->SetVisibility(Vis);
		}
		if (Widget->WidgetTree)
		{
			if (UCanvasPanel* Canvas = Cast<UCanvasPanel>(Widget->WidgetTree->RootWidget))
			{
				const TArray<UWidget*>& Children = Canvas->GetAllChildren();
				for (UWidget* Child : Children)
				{
					if (Cast<UImage>(Child))
					{
						Child->SetVisibility(Vis);
					}
				}
			}
		}
	}
}

void UInventoryItemWidget::SetLootSearchUnrevealed(const bool bUnrevealed)
{
	bLootSearchUnrevealed = bUnrevealed;
	SetIsEnabled(!bUnrevealed);

	if (bUnrevealed)
	{
		SetImageWidgetsVisible(this, false);

		if (MagazineWheel)
		{
			MagazineWheel->SetVisibility(ESlateVisibility::Collapsed);
		}
		if (StackText)
		{
			StackText->SetVisibility(ESlateVisibility::Collapsed);
		}

		if (UCanvasPanel* RootCanvas = EnsureCanvasRootForLootSearchOverlay(this))
		{
			if (!LootSearchQuestionText)
			{
				LootSearchQuestionText = WidgetTree->ConstructWidget<UTextBlock>(
					UTextBlock::StaticClass(),
					TEXT("LootSearchQuestionText"));
				if (UCanvasPanelSlot* Ts = RootCanvas->AddChildToCanvas(LootSearchQuestionText))
				{
					Ts->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
					Ts->SetAlignment(FVector2D(0.5f, 0.5f));
					Ts->SetZOrder(200);
				}
			}
			if (LootSearchQuestionText)
			{
				LootSearchQuestionText->SetText(FText::FromString(TEXT("?")));
				LootSearchQuestionText->SetColorAndOpacity(FLinearColor(0.9f, 0.9f, 0.95f, 1.f));
				LootSearchQuestionText->SetJustification(ETextJustify::Center);
				LootSearchQuestionText->SetVisibility(ESlateVisibility::HitTestInvisible);
			}
		}

		SetTint(FLinearColor(0.12f, 0.12f, 0.14f, 0.85f));
	}
	else
	{
		SetImageWidgetsVisible(this, true);
		SetTint(FLinearColor::White);

		if (LootSearchQuestionText)
		{
			LootSearchQuestionText->SetVisibility(ESlateVisibility::Collapsed);
		}
		if (StackText)
		{
			StackText->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		if (MagazineWheel && ItemData)
		{
			MagazineWheel->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}
}

#undef INVENTORY_ADD_WEAPON_EQUIP_BTN

