#pragma once

#include "CoreMinimal.h"
#include "EquipmentBase.h"
#include "BackToZaraysk/Inventory/EquipmentSlotType.h"
#include "WeaponCarryState.h"
#include "WeaponBase.generated.h"

class UTexture2D;
class UEquippableItemData;
class UInventoryItemData;

UENUM(BlueprintType)
enum class EWeaponClass : uint8
{
	Rifle UMETA(DisplayName = "rifle"),
	AssaultRifle UMETA(DisplayName = "assaultRifle"),
	Carbine UMETA(DisplayName = "carbine"),
	Pistol UMETA(DisplayName = "pistol"),
	Shotgun UMETA(DisplayName = "shotgun"),
	Melee UMETA(DisplayName = "melee"),
	Magic UMETA(DisplayName = "magic"),
	Throwable UMETA(DisplayName = "throwable"),
};

/**
 * Базовый класс оружия: если задан Skeletal Mesh — только он (корневой Static очищается, не рисуется).
 * Иначе при заданном Static Mesh — он; если оба пусты — куб 1×1×1 (uu).
 */
UCLASS(Blueprintable)
class BACKTOZARAYSK_API AWeaponBase : public AEquipmentBase
{
	GENERATED_BODY()

public:
	AWeaponBase();

	static FName GetDefaultAttachSocketForWeaponSlot(EEquipmentSlotType Slot);

	/**
	 * Итоговый сокет для экипировки оружия (не в руках): сначала Attach Idle из CDO класса пикапа (BP),
	 * иначе унаследованный AttachSocketName (базовый Equipment), иначе AttachSocketName в ItemData, иначе дефолт по слоту.
	 */
	static FName ResolveAttachSocketForItemData(const UEquippableItemData* ItemData);

	/** Сокет для экипированного меша: кобура (idle) или в руках по Attach In Hand в ItemData. */
	static FName GetAttachSocketForCarryState(const UEquippableItemData* ItemData, EWeaponCarryState State);

	virtual FName GetEffectiveEquipSocketName() const override;

	/**
	 * Выставить слот экипировки и сокет/трансформ для данных (подбор, контекстное меню, DnD).
	 * Если задан OptionalAttachFromActor и у него в Equipment|Attachment указан сокет (не None), он попадает в ItemData вместо дефолта по слоту.
	 */
	static void ApplyWeaponSlotToEquippableData(UEquippableItemData* Eq, EEquipmentSlotType Slot,
		const AEquipmentBase* OptionalAttachFromActor = nullptr);

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void SyncActorDefaultsToItemInstance_Impl() override;

public:
	/** Класс оружия (для логики/анимаций/категоризации). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	EWeaponClass WeaponClass = EWeaponClass::Rifle;

	/** Сокет, когда оружие не удерживается в руках (кобура, спина и т.д.). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Attachment", meta = (DisplayName = "Attach Idle Socket Name"))
	FName AttachIdleSocketName = NAME_None;

	/** Сокет для режима «оружие в руках» (для логики доставания/анимаций). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Attachment", meta = (DisplayName = "Attach In Hand Socket Name"))
	FName AttachInHandSocketName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Inventory", meta = (ClampMin = "1", UIMin = "1", DisplayName = "Inventory Size X"))
	int32 InventorySizeX = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Inventory", meta = (ClampMin = "1", UIMin = "1", DisplayName = "Inventory Size Y"))
	int32 InventorySizeY = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Inventory", meta = (DisplayName = "Inventory Icon Texture"))
	TObjectPtr<UTexture2D> InventoryIconTexture = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Inventory", meta = (ClampMin = "0.01", UIMin = "0.01"))
	float WeightKg = 1.f;

	/** Коэффициент изменения прочности оружия при использовании. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Condition", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01"))
	float Solidity = 1.f;

	/**
	 * Имена сокетов меша, которые не показываются в окне модификации (без маркера и контекстного меню).
	 * Список с галочками в категории Mod Sockets в Details; галочка снята — сокет в этом списке.
	 */
	UPROPERTY(EditAnywhere, Category = "Weapon|Mod Sockets")
	TArray<FName> ModSocketsHiddenFromModWindow;

private:
	void ApplyInventoryIconOverride();
	void ApplyEditorOverridesToItemInstance();

	/** Обновить видимый меш пикапа: Skeletal (если задан) → иначе Static → иначе куб Engine. */
	void UpdateWeaponPickupMeshFromComponents();
};
