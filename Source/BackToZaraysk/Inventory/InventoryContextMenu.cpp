#include "InventoryContextMenu.h"
#include "InventoryItemData.h"
#include "InventoryWidget.h"
#include "BackToZaraysk/Inventory/InventoryStackSplit.h"
#include "EquippableItemData.h"
#include "InventoryComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "BackToZaraysk/UI/BTZContextMenuPositioning.h"

void UInventoryContextMenu::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    if (!bPendingReposition || GetVisibility() == ESlateVisibility::Collapsed)
    {
        return;
    }

    // After one frame, geometry is valid and includes any late layout changes (buttons shown/hidden etc.).
    ApplyViewportClampedPosition(PendingScreenPosition);
    bPendingReposition = false;
}

void UInventoryContextMenu::ApplyViewportClampedPosition(const FVector2D& ScreenPosition)
{
    // Force a prepass to ensure DesiredSize/CachedGeometry are up to date.
    ForceLayoutPrepass();

    FVector2D MenuSize = GetCachedGeometry().GetLocalSize();
    if (MenuSize.X <= 0.f || MenuSize.Y <= 0.f)
    {
        MenuSize = GetDesiredSize();
    }

    const FVector2D Pos = BTZContextMenuPositioning::ComputeViewportPosition(ScreenPosition, MenuSize, this);
    SetPositionInViewport(Pos, false);
}

void UInventoryContextMenu::ShowMenuForItem(UInventoryItemData* Item, FVector2D ScreenPosition)
{
    if (!Item)
    {
        UE_LOG(LogTemp, Warning, TEXT("InventoryContextMenu: Item is null"));
        return;
    }
    
    CurrentItem = Item;
    UpdateMenuState();
    
    SetVisibility(ESlateVisibility::Visible);
    PendingScreenPosition = ScreenPosition;
    bPendingReposition = true;

    // Try immediate positioning (works in most cases), then correct on next tick if layout grows.
    ApplyViewportClampedPosition(ScreenPosition);
    
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Cyan, 
            FString::Printf(TEXT("📋 Контекстное меню: %s"), *Item->DisplayName.ToString()));
    }
}

void UInventoryContextMenu::HideMenu()
{
    CurrentItem = nullptr;
    bIsEquippableItem = false;
    bIsItemEquipped = false;
    bPendingReposition = false;
    SetVisibility(ESlateVisibility::Collapsed);
}

void UInventoryContextMenu::EquipItem()
{
    if (!CurrentItem)
    {
        UE_LOG(LogTemp, Warning, TEXT("InventoryContextMenu: No item selected"));
        return;
    }
    
    UEquippableItemData* EquippableItem = Cast<UEquippableItemData>(CurrentItem);
    if (!EquippableItem)
    {
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, 
                TEXT("❌ Этот предмет нельзя экипировать!"));
        }
        return;
    }

    // Дополнительная защита: если по текущему состоянию экипировка запрещена (броня с модами / надета разгрузка),
    // не даём действию выполняться, даже если кнопка по каким-то причинам осталась активной в BP.
    if (!CanEquipItem())
    {
        return;
    }
    
    // Получаем компонент инвентаря игрока
    APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
    if (!PC) return;
    
    APawn* PlayerPawn = PC->GetPawn();
    if (!PlayerPawn) return;
    
    UInventoryComponent* InventoryComp = PlayerPawn->FindComponentByClass<UInventoryComponent>();
    if (!InventoryComp)
    {
        UE_LOG(LogTemp, Error, TEXT("InventoryContextMenu: InventoryComponent not found!"));
        return;
    }
    
    // Экипируем предмет
    if (InventoryComp->EquipItemFromInventory(EquippableItem))
    {
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green, 
                FString::Printf(TEXT("✅ Экипировано: %s"), *EquippableItem->DisplayName.ToString()));
        }
        HideMenu();
    }
}

void UInventoryContextMenu::UnequipItem()
{
    if (!CurrentItem)
    {
        UE_LOG(LogTemp, Warning, TEXT("InventoryContextMenu: No item selected"));
        return;
    }
    
    UEquippableItemData* EquippableItem = Cast<UEquippableItemData>(CurrentItem);
    if (!EquippableItem || !EquippableItem->bIsEquipped)
    {
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, 
                TEXT("❌ Предмет не экипирован!"));
        }
        return;
    }
    
    // Получаем компонент инвентаря игрока
    APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
    if (!PC) return;
    
    APawn* PlayerPawn = PC->GetPawn();
    if (!PlayerPawn) return;
    
    UInventoryComponent* InventoryComp = PlayerPawn->FindComponentByClass<UInventoryComponent>();
    if (!InventoryComp)
    {
        UE_LOG(LogTemp, Error, TEXT("InventoryContextMenu: InventoryComponent not found!"));
        return;
    }
    
    // Снимаем предмет
    if (InventoryComp->UnequipItemToInventory(EquippableItem->EquipmentSlot))
    {
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green, 
                FString::Printf(TEXT("✅ Снято: %s"), *EquippableItem->DisplayName.ToString()));
        }
        HideMenu();
    }
}

void UInventoryContextMenu::UseItem()
{
    if (!CurrentItem)
    {
        UE_LOG(LogTemp, Warning, TEXT("InventoryContextMenu: No item selected"));
        return;
    }
    
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow, 
            TEXT("⚠️ UseItem - функционал еще не реализован"));
    }
    
    HideMenu();
}

void UInventoryContextMenu::DropItem()
{
    if (!CurrentItem)
    {
        UE_LOG(LogTemp, Warning, TEXT("InventoryContextMenu: No item selected"));
        return;
    }
    
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow, 
            TEXT("⚠️ DropItem - функционал еще не реализован"));
    }
    
    HideMenu();
}

void UInventoryContextMenu::SplitStack()
{
    if (!CurrentItem || !BTZInventoryStackSplit::CanSplitStackItem(CurrentItem))
    {
        HideMenu();
        return;
    }

    TArray<UUserWidget*> Widgets;
    UWidgetBlueprintLibrary::GetAllWidgetsOfClass(GetWorld(), Widgets, UInventoryWidget::StaticClass(), false);
    for (UUserWidget* W : Widgets)
    {
        if (UInventoryWidget* InvW = Cast<UInventoryWidget>(W))
        {
            InvW->RequestStackSplitAutoPlace(CurrentItem);
            HideMenu();
            return;
        }
    }

    HideMenu();
}

bool UInventoryContextMenu::CanEquipItem() const
{
    if (!CurrentItem) return false;
    
    UEquippableItemData* EquippableItem = Cast<UEquippableItemData>(CurrentItem);
    if (!EquippableItem) return false;
    
    // Нельзя экипировать уже экипированный предмет
    if (EquippableItem->bIsEquipped)
    {
        return false;
    }

    // Дополнительные ограничения зависят от уже надетой экипировки (Armor/Vest).
    APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
    APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
    UInventoryComponent* InventoryComp = PlayerPawn ? PlayerPawn->FindComponentByClass<UInventoryComponent>() : nullptr;

    if (InventoryComp)
    {
        // Запрет: если на броне есть моды, "Надеть" для разгрузки должно быть неактивно.
        if (EquippableItem->EquipmentSlot == Vest)
        {
            if (UEquippableItemData* EquippedArmor = InventoryComp->GetEquippedItem(Armor))
            {
                if (EquippedArmor->InstalledMods.Num() > 0)
                {
                    return false;
                }
            }
        }

        // Запрет: если уже надета разгрузка, нельзя надеть бронежилет с модами.
        if (EquippableItem->EquipmentSlot == Armor && EquippableItem->InstalledMods.Num() > 0)
        {
            if (UEquippableItemData* EquippedVest = InventoryComp->GetEquippedItem(Vest))
            {
                return false;
            }
        }
    }

    return true;
}

bool UInventoryContextMenu::CanUnequipItem() const
{
    if (!CurrentItem) return false;
    
    UEquippableItemData* EquippableItem = Cast<UEquippableItemData>(CurrentItem);
    if (!EquippableItem) return false;
    
    // Можно снять только экипированный предмет
    return EquippableItem->bIsEquipped;
}

bool UInventoryContextMenu::CanUseItem() const
{
    // Пока все предметы можно "использовать" (заглушка)
    return CurrentItem != nullptr;
}

void UInventoryContextMenu::UpdateMenuState()
{
    if (!CurrentItem)
    {
        bIsEquippableItem = false;
        bIsItemEquipped = false;
        return;
    }
    
    UEquippableItemData* EquippableItem = Cast<UEquippableItemData>(CurrentItem);
    bIsEquippableItem = (EquippableItem != nullptr);
    bIsItemEquipped = bIsEquippableItem && EquippableItem->bIsEquipped;

    // Синхронизируем флаги с теми же ограничениями, что и в CanEquipItem,
    // чтобы кнопка "Надеть" корректно отключалась и в UI.
    if (bIsEquippableItem && !bIsItemEquipped)
    {
        APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
        APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
        UInventoryComponent* InventoryComp = PlayerPawn ? PlayerPawn->FindComponentByClass<UInventoryComponent>() : nullptr;

        if (InventoryComp)
        {
            // Нельзя надеть разгрузку, если на броне есть моды
            if (EquippableItem->EquipmentSlot == Vest)
            {
                if (UEquippableItemData* EquippedArmor = InventoryComp->GetEquippedItem(Armor))
                {
                    if (EquippedArmor->InstalledMods.Num() > 0)
                    {
                        bIsEquippableItem = false;
                    }
                }
            }

            // Нельзя надеть бронежилет с модами, если уже надета разгрузка
            if (EquippableItem->EquipmentSlot == Armor && EquippableItem->InstalledMods.Num() > 0)
            {
                if (UEquippableItemData* EquippedVest = InventoryComp->GetEquippedItem(Vest))
                {
                    bIsEquippableItem = false;
                }
            }
        }
    }
    
    UE_LOG(LogTemp, Log, TEXT("InventoryContextMenu: Item=%s, Equippable=%d, Equipped=%d"),
        *CurrentItem->DisplayName.ToString(), bIsEquippableItem, bIsItemEquipped);
}




