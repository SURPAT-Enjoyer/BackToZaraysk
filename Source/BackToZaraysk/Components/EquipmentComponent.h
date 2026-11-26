#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BackToZaraysk/Inventory/EquipmentSlotType.h"
#include "BackToZaraysk/GameData/Items/WeaponCarryState.h"
#include "Components/SceneComponent.h"
#include "EquipmentComponent.generated.h"

class UEquippableItemData;
class USkeletalMeshComponent;

/**
 * Компонент для управления экипировкой персонажа
 * Отображает экипированные предметы на модели персонажа
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class BACKTOZARAYSK_API UEquipmentComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UEquipmentComponent();

    // Экипировать предмет
    UFUNCTION(BlueprintCallable, Category="Equipment")
    bool EquipItem(UEquippableItemData* ItemData);
    
    // Снять предмет
    UFUNCTION(BlueprintCallable, Category="Equipment")
    bool UnequipItem(EEquipmentSlotType SlotType, bool bDropToWorld = false);
    
    // Получить экипированный предмет из слота
    UFUNCTION(BlueprintCallable, Category="Equipment")
    UEquippableItemData* GetEquippedItem(EEquipmentSlotType SlotType) const;
    
    // Проверить, занят ли слот
    UFUNCTION(BlueprintCallable, Category="Equipment")
    bool IsSlotOccupied(EEquipmentSlotType SlotType) const;

    /** Обновить визуалы модов на экипированной броне (вызвать после установки/снятия мода в инвентаре). */
    UFUNCTION(BlueprintCallable, Category="Equipment")
    void RefreshEquippedArmorMods();

    /** Обновить визуалы модов на экипированном предмете в конкретном слоте. */
    UFUNCTION(BlueprintCallable, Category="Equipment")
    void RefreshEquippedItemMods(EEquipmentSlotType SlotType);

    /** Настроить визуал и физику выброшенного в мир предмета экипировки (броня с/без модов, жилет и т.д.). Вызывать после спавна пикапа и присвоения ItemInstance. */
    static void SetupDroppedEquipmentVisual(class AEquipmentBase* Equip, class UInventoryItemData* ItemData);

    /** Синхронизировать меши экипировки с реплицированными слотами инвентаря (удалённые клиенты). */
    void SyncFromInventoryEquipmentSlots(class UInventoryComponent* Inv);

    /** Перепривязать визуал оружия к сокету кобуры или «в руках» (слот Holster и др. с UWeaponBaseItemData). */
    UFUNCTION(BlueprintCallable, Category="Equipment|Weapon")
    void ApplyWeaponCarryVisual(EEquipmentSlotType SlotType, EWeaponCarryState State);

    /** Визуальный компонент экипировки для слота (если создан). Удобно для отладки/трассировок. */
    UFUNCTION(BlueprintPure, Category="Equipment|Debug")
    USceneComponent* GetEquipmentVisualComponent(EEquipmentSlotType SlotType) const;

protected:
    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    // Карта экипированных предметов: Слот -> ItemData
    UPROPERTY()
    TMap<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*> EquippedItems;
    
    // Карта визуальных компонентов экипировки: Слот -> SceneComponent (SkeletalMeshComponent или StaticMeshComponent)
    UPROPERTY()
    TMap<TEnumAsByte<EEquipmentSlotType>, USceneComponent*> EquipmentMeshComponents;
    
    // Ссылка на меш персонажа
    UPROPERTY()
    USkeletalMeshComponent* CharacterMesh;

    // Для некоторых слотов (например, Helmet) можем фоллоуить сокет вручную, если меш персонажа скрыт.
    struct FBoneFollowEntry
    {
        FName SocketName = NAME_None;
        FTransform RelativeToSocket = FTransform::Identity;
    };

    TMap<TEnumAsByte<EEquipmentSlotType>, FBoneFollowEntry> BoneFollowBySlot;
    
    // Создать и прикрепить компонент меша для экипировки (Skeletal или Static)
    USceneComponent* CreateEquipmentMeshComponent(EEquipmentSlotType SlotType, UEquippableItemData* ItemData);

    /** Прикрепить визуалы установленных модов к мешу брони (вызывается после экипировки брони). */
    void RefreshArmorModAttachments(USceneComponent* ArmorMeshComponent, UEquippableItemData* ArmorItemData);

public:
    /** Прикрепить меши модов к произвольному мешу (например, на пикапе при выбросе брони). Owner — актор-владелец новых компонентов. */
    static void AttachArmorModsToMesh(AActor* Owner, USceneComponent* ArmorMeshComponent, UEquippableItemData* ArmorItemData);

    /** Прикрепить меши модов оружия по имени сокета на меш оружия. */
    static void AttachWeaponModsToMesh(AActor* Owner, USceneComponent* WeaponMeshComponent, class UWeaponBaseItemData* WeaponItemData);

private:
    // Удалить компонент меша экипировки
    void RemoveEquipmentMeshComponent(EEquipmentSlotType SlotType);
};




