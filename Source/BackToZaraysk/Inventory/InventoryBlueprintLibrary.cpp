#include "InventoryBlueprintLibrary.h"
#include "InventoryComponent.h"
#include "InventoryItemData.h"
#include "EquippableItemData.h"
#include "BTZItemIconCaptureSubsystem.h"
#include "Engine/Texture.h"
#include "BackToZaraysk/Characters/PlayerCharacter.h"
#include "BackToZaraysk/Components/EquipmentComponent.h"
#include "BackToZaraysk/GameData/Items/TacticalVest.h"
#include "BackToZaraysk/GameData/Items/ArmorBase.h"
#include "BackToZaraysk/GameData/Items/BulletproofVestBege.h"
#include "BackToZaraysk/GameData/Items/HelmetBase.h"
#include "BackToZaraysk/GameData/Items/Cap01.h"
#include "BackToZaraysk/GameData/Items/BackpackBase.h"
#include "BackToZaraysk/GameData/Items/BeltBase.h"
#include "BackToZaraysk/GameData/Items/VestBase.h"
#include "BackToZaraysk/GameData/Items/ItemBase.h"
#include "BackToZaraysk/GameData/Items/MedicalBase.h"
#include "BackToZaraysk/GameData/Items/AmmoBase.h"
#include "BackToZaraysk/GameData/Items/MoneyBase.h"
#include "BackToZaraysk/GameData/Items/EquipModBase.h"
#include "BackToZaraysk/GameData/Items/WeaponBase.h"
#include "BackToZaraysk/GameData/Items/WpnModBase.h"
#include "BackToZaraysk/GameData/Items/PistolBase.h"
#include "BackToZaraysk/GameData/Items/FirearmBase.h"
#include "BackToZaraysk/GameData/Items/BladedBase.h"
#include "BackToZaraysk/GameData/Items/ThrowableBase.h"
#include "BackToZaraysk/GameData/Items/MagicBase.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBackpack.h"
#include "BackToZaraysk/GameData/Items/Test/PickupParallelepiped.h"
#include "BackToZaraysk/GameData/Items/Test/PickupCube.h"
#include "Kismet/GameplayStatics.h"

bool UInventoryBlueprintLibrary::EquipItemOnPlayer(UObject* WorldContextObject, UEquippableItemData* Item)
{
    if (!Item)
    {
        UE_LOG(LogTemp, Warning, TEXT("InventoryBlueprintLibrary: Item is null"));
        return false;
    }
    
    APlayerCharacter* PlayerChar = GetPlayerCharacter(WorldContextObject);
    if (!PlayerChar || !PlayerChar->InventoryComponent)
    {
        UE_LOG(LogTemp, Error, TEXT("InventoryBlueprintLibrary: PlayerCharacter or InventoryComponent not found"));
        return false;
    }
    
    return PlayerChar->InventoryComponent->EquipItemFromInventory(Item);
}

bool UInventoryBlueprintLibrary::UnequipItemFromSlot(UObject* WorldContextObject, EEquipmentSlotType SlotType)
{
    APlayerCharacter* PlayerChar = GetPlayerCharacter(WorldContextObject);
    if (!PlayerChar || !PlayerChar->InventoryComponent)
    {
        UE_LOG(LogTemp, Error, TEXT("InventoryBlueprintLibrary: PlayerCharacter or InventoryComponent not found"));
        return false;
    }
    
    return PlayerChar->InventoryComponent->UnequipItemToInventory(SlotType);
}

UEquippableItemData* UInventoryBlueprintLibrary::GetEquippedItemFromSlot(UObject* WorldContextObject, EEquipmentSlotType SlotType)
{
    APlayerCharacter* PlayerChar = GetPlayerCharacter(WorldContextObject);
    if (!PlayerChar || !PlayerChar->InventoryComponent)
    {
        return nullptr;
    }
    
    return PlayerChar->InventoryComponent->GetEquippedItem(SlotType);
}

bool UInventoryBlueprintLibrary::IsEquipmentSlotOccupied(UObject* WorldContextObject, EEquipmentSlotType SlotType)
{
    APlayerCharacter* PlayerChar = GetPlayerCharacter(WorldContextObject);
    if (!PlayerChar || !PlayerChar->EquipmentComponent)
    {
        return false;
    }
    
    return PlayerChar->EquipmentComponent->IsSlotOccupied(SlotType);
}

FText UInventoryBlueprintLibrary::GetEquipmentSlotName(EEquipmentSlotType SlotType)
{
    switch (SlotType)
    {
        case None:
            return FText::FromString(TEXT("Нет"));
        case Helmet:
            return FText::FromString(TEXT("Шлем"));
        case Vest:
            return FText::FromString(TEXT("Разгрузка"));
        case Belt:
            return FText::FromString(TEXT("Пояс"));
        case Backpack:
            return FText::FromString(TEXT("Рюкзак"));
        case PrimaryWeapon:
            return FText::FromString(TEXT("Основное оружие"));
        case SecondaryWeapon:
            return FText::FromString(TEXT("Запасное оружие"));
        case Melee:
            return FText::FromString(TEXT("Холодное оружие"));
        case Armor:
            return FText::FromString(TEXT("Бронежилет"));
        case WeaponBack:
            return FText::FromString(TEXT("Оружие на спине"));
        case Holster:
            return FText::FromString(TEXT("Кобура"));
        default:
            return FText::FromString(TEXT("Неизвестно"));
    }
}

AActor* UInventoryBlueprintLibrary::SpawnTestTacticalVest(UObject* WorldContextObject, FVector SpawnLocation)
{
    UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
    if (!World)
    {
        UE_LOG(LogTemp, Error, TEXT("InventoryBlueprintLibrary: World not found"));
        return nullptr;
    }
    
    // Спавним тактический жилет
    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
    
    ATacticalVest* Vest = World->SpawnActor<ATacticalVest>(
        ATacticalVest::StaticClass(),
        SpawnLocation,
        FRotator::ZeroRotator,
        SpawnParams
    );
    
    if (Vest)
    {
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, 
                TEXT("✅ Тестовый тактический жилет создан!"));
        }
    }
    else
    {
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Red, 
                TEXT("❌ Ошибка создания тактического жилета!"));
        }
    }
    
    return Vest;
}

APlayerCharacter* UInventoryBlueprintLibrary::GetPlayerCharacter(UObject* WorldContextObject)
{
    if (!WorldContextObject)
    {
        UE_LOG(LogTemp, Error, TEXT("InventoryBlueprintLibrary: WorldContextObject is null"));
        return nullptr;
    }
    
    APlayerController* PC = UGameplayStatics::GetPlayerController(WorldContextObject, 0);
    if (!PC)
    {
        UE_LOG(LogTemp, Error, TEXT("InventoryBlueprintLibrary: PlayerController not found"));
        return nullptr;
    }
    
    return Cast<APlayerCharacter>(PC->GetPawn());
}

// Внутренний C++-хелпер для использования из нативного кода
TSubclassOf<AActor> GetPickupClassForItem_Internal(const UInventoryItemData* ItemData)
{
    if (!ItemData)
    {
        return APickupCube::StaticClass();
    }
    if (ItemData->AuthoritativePickupActorClass)
    {
        return ItemData->AuthoritativePickupActorClass;
    }
    // Явный класс актора в данных — главный источник (до эвристик IsA(...)->базовый C++ пикап).
    if (const UEquippableItemData* EqPreferred = Cast<UEquippableItemData>(ItemData))
    {
        if (EqPreferred->PickupActorClass)
        {
            return EqPreferred->PickupActorClass;
        }
    }
    // Более специфичные типы должны идти раньше слота (иначе всё Armor будет маппиться в AArmorBase)
    if (ItemData->IsA(UBulletproofVestBegeItemData::StaticClass()))
    {
        return ABulletproofVestBege::StaticClass();
    }
    if (ItemData->IsA(UCap01ItemData::StaticClass()))
    {
        return ACap01::StaticClass();
    }
    if (ItemData->IsA(UBackpackBaseItemData::StaticClass()))
    {
        return ABackpackBase::StaticClass();
    }
    if (ItemData->IsA(UBeltBaseItemData::StaticClass()))
    {
        return ABeltBase::StaticClass();
    }
    if (ItemData->IsA(UVestBaseItemData::StaticClass()))
    {
        return AVestBase::StaticClass();
    }
    if (ItemData->IsA(UEquipModBaseItemData::StaticClass()))
    {
        return AEquipModBase::StaticClass();
    }
    if (ItemData->IsA(UWpnModBaseItemData::StaticClass()))
    {
        return AWpnModBase::StaticClass();
    }
    if (ItemData->IsA(UPistolBaseItemData::StaticClass()))
    {
        return APistolBase::StaticClass();
    }
    if (ItemData->IsA(UFirearmBaseItemData::StaticClass()))
    {
        return AFirearmBase::StaticClass();
    }
    if (ItemData->IsA(UBladedBaseItemData::StaticClass()))
    {
        return ABladedBase::StaticClass();
    }
    if (ItemData->IsA(UThrowableBaseItemData::StaticClass()))
    {
        return AThrowableBase::StaticClass();
    }
    if (ItemData->IsA(UMagicBaseItemData::StaticClass()))
    {
        return AMagicBase::StaticClass();
    }
    if (ItemData->IsA(UWeaponBaseItemData::StaticClass()))
    {
        return AWeaponBase::StaticClass();
    }
    if (ItemData->IsA(UMedicalItemData::StaticClass()))
    {
        return AMedicalBase::StaticClass();
    }
    if (ItemData->IsA(UAmmoBaseItemData::StaticClass()))
    {
        return AAmmoBase::StaticClass();
    }
    if (ItemData->IsA(UMoneyItemData::StaticClass()))
    {
        return AMoneyBase::StaticClass();
    }
    if (ItemData->IsA(UItemBaseItemData::StaticClass()))
    {
        return AItemBase::StaticClass();
    }
    if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(ItemData))
    {
        // Иначе — старое поведение по типу слота
        switch (Eq->EquipmentSlot)
        {
            case Helmet:   return AHelmetBase::StaticClass();
            case Vest:     return ATacticalVest::StaticClass();
            case Belt:     return ABeltBase::StaticClass();
            case Backpack: return APickupBackpack::StaticClass();
            case Armor:    return AArmorBase::StaticClass();
            default:       break;
        }
    }
    if (ItemData->SizeInCellsX == 2 && ItemData->SizeInCellsY == 1)
    {
        return APickupParallelepiped::StaticClass();
    }
    return APickupCube::StaticClass();
}

TSubclassOf<AActor> UInventoryBlueprintLibrary::GetPickupClassForItem(const UInventoryItemData* ItemData)
{
    if (!ItemData)
    {
        return APickupCube::StaticClass();
    }
    if (ItemData->AuthoritativePickupActorClass)
    {
        return ItemData->AuthoritativePickupActorClass;
    }
    if (const UEquippableItemData* EqPreferred = Cast<UEquippableItemData>(ItemData))
    {
        if (EqPreferred->PickupActorClass)
        {
            return EqPreferred->PickupActorClass;
        }
    }
    if (ItemData->IsA(UBulletproofVestBegeItemData::StaticClass()))
    {
        return ABulletproofVestBege::StaticClass();
    }
    if (ItemData->IsA(UCap01ItemData::StaticClass()))
    {
        return ACap01::StaticClass();
    }
    if (ItemData->IsA(UBackpackBaseItemData::StaticClass()))
    {
        return ABackpackBase::StaticClass();
    }
    if (ItemData->IsA(UBeltBaseItemData::StaticClass()))
    {
        return ABeltBase::StaticClass();
    }
    if (ItemData->IsA(UVestBaseItemData::StaticClass()))
    {
        return AVestBase::StaticClass();
    }
    if (ItemData->IsA(UEquipModBaseItemData::StaticClass()))
    {
        return AEquipModBase::StaticClass();
    }
    if (ItemData->IsA(UWpnModBaseItemData::StaticClass()))
    {
        return AWpnModBase::StaticClass();
    }
    if (ItemData->IsA(UPistolBaseItemData::StaticClass()))
    {
        return APistolBase::StaticClass();
    }
    if (ItemData->IsA(UFirearmBaseItemData::StaticClass()))
    {
        return AFirearmBase::StaticClass();
    }
    if (ItemData->IsA(UBladedBaseItemData::StaticClass()))
    {
        return ABladedBase::StaticClass();
    }
    if (ItemData->IsA(UThrowableBaseItemData::StaticClass()))
    {
        return AThrowableBase::StaticClass();
    }
    if (ItemData->IsA(UMagicBaseItemData::StaticClass()))
    {
        return AMagicBase::StaticClass();
    }
    if (ItemData->IsA(UWeaponBaseItemData::StaticClass()))
    {
        return AWeaponBase::StaticClass();
    }
    if (ItemData->IsA(UMedicalItemData::StaticClass()))
    {
        return AMedicalBase::StaticClass();
    }
    if (ItemData->IsA(UAmmoBaseItemData::StaticClass()))
    {
        return AAmmoBase::StaticClass();
    }
    if (ItemData->IsA(UMoneyItemData::StaticClass()))
    {
        return AMoneyBase::StaticClass();
    }
    if (ItemData->IsA(UItemBaseItemData::StaticClass()))
    {
        return AItemBase::StaticClass();
    }
    if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(ItemData))
    {
        switch (Eq->EquipmentSlot)
        {
            case Helmet:   return AHelmetBase::StaticClass();
            case Vest:     return ATacticalVest::StaticClass();
            case Belt:     return ABeltBase::StaticClass();
            case Backpack: return APickupBackpack::StaticClass();
            case Armor:    return AArmorBase::StaticClass();
            default:       break;
        }
    }
    if (ItemData->SizeInCellsX == 2 && ItemData->SizeInCellsY == 1)
    {
        return APickupParallelepiped::StaticClass();
    }
    return APickupCube::StaticClass();
}





UTexture* UInventoryBlueprintLibrary::ResolveInventoryItemIcon(UObject* WorldContextObject, UInventoryItemData* ItemData)
{
	if (!ItemData)
	{
		return nullptr;
	}

	if (UBTZItemIconCaptureSubsystem* Capture = UBTZItemIconCaptureSubsystem::Get(WorldContextObject))
	{
		if (UTexture* Resolved = Capture->ResolveItemIcon(ItemData))
		{
			return Resolved;
		}
	}

	return ItemData->Icon;
}
