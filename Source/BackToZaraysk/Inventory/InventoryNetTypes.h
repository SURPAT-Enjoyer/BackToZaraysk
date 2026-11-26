#pragma once

#include "CoreMinimal.h"
#include "EquipmentSlotType.h"
#include "InventoryNetTypes.generated.h"

/** Где лежит предмет — чтобы сервер нашёл реальный UObject без клиентского stub-указателя. */
UENUM(BlueprintType)
enum class EInventoryNetDropSource : uint8
{
	None UMETA(Hidden),
	EquippedSlot,
	Backpack,
	Belt,
	Pocket,
	EquipStorage,
	/** Сам установленный мод на экипировке (владелец хранилища). */
	InstalledModOwner,
	InstalledModStorage,
};

USTRUCT(BlueprintType)
struct BACKTOZARAYSK_API FInventoryNetDropLocation
{
	GENERATED_BODY()

	UPROPERTY()
	EInventoryNetDropSource Source = EInventoryNetDropSource::None;

	UPROPERTY()
	TEnumAsByte<EEquipmentSlotType> EquippedSlot = EEquipmentSlotType::None;

	UPROPERTY()
	int32 BackpackIndex = -1;

	UPROPERTY()
	int32 BeltIndex = -1;

	UPROPERTY()
	int32 PocketIndex = 0;

	UPROPERTY()
	int32 PocketArrayIndex = -1;

	/** Родительский экипированный предмет, в чьём внутреннем хранилище лежит предмет. */
	UPROPERTY()
	TEnumAsByte<EEquipmentSlotType> ParentEquippedSlot = EEquipmentSlotType::None;

	/** Для предметов из хранилища установленного мода на экипировке. */
	UPROPERTY()
	int32 ParentInstalledModIndex = -1;

	UPROPERTY()
	int32 StorageItemIndexInParent = -1;
};
