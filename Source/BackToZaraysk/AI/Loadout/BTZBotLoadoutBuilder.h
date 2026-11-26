#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/AI/Loadout/BTZBotLoadoutTypes.h"
#include "UObject/SoftObjectPtr.h"
#include "BTZBotLoadoutBuilder.generated.h"

class AActor;

class UInventoryComponent;
class UBTZBotLoadoutProfile;
class UInventoryItemData;
class UEquippableItemData;
class UWeaponBaseItemData;
class UWpnModMagBaseItemData;
class UFirearmBaseItemData;
class UAmmoBaseItemData;
class UEquipModBaseItemData;

/**
 * Серверный билдер лода бота: создаёт ItemData, экипирует, ставит моды и патроны.
 */
UCLASS()
class BACKTOZARAYSK_API UBTZBotLoadoutBuilder : public UObject
{
	GENERATED_BODY()

public:
	/** Применить профиль к инвентарю (только authority). */
	static bool ApplyProfile(UInventoryComponent* Inventory, const UBTZBotLoadoutProfile* Profile, int32 RandomSeed = 0);

private:
	static UInventoryItemData* CreateLoadoutItem(
		AActor* Owner,
		const TSoftClassPtr<AActor>& PickupBlueprint,
		const TSoftClassPtr<UInventoryItemData>& ItemClassFallback,
		const FBTZLoadoutItemState& State,
		FRandomStream& Rng,
		UInventoryComponent* Inv);
	static bool EquipInSlotOrder(UInventoryComponent* Inv, const TArray<FBTZLoadoutEquipEntry>& Entries, FRandomStream& Rng, TMap<EEquipmentSlotType, UEquippableItemData*>& OutEquipped);
	static UEquippableItemData* GetEquipped(UInventoryComponent* Inv, EEquipmentSlotType Slot);
	static UWeaponBaseItemData* GetEquippedWeapon(UInventoryComponent* Inv, EEquipmentSlotType Slot);
	static UWpnModMagBaseItemData* FindMagazineOnWeapon(UWeaponBaseItemData* Weapon, FName SocketName);
	static void FillMagazineFromAmmoProps(UWpnModMagBaseItemData* Mag, const UAmmoBaseItemData* AmmoProps, int32 Rounds);
	static void FillFirearmChambersFromAmmoProps(UFirearmBaseItemData* Firearm, const UAmmoBaseItemData* AmmoProps, int32 Rounds);
	static bool PlaceInEquipStorage(UEquippableItemData* Equip, UInventoryItemData* Item, UInventoryComponent* Inv);
	static bool PlaceInPocketAuto(UInventoryComponent* Inv, int32 PocketIndex, UInventoryItemData* Item);
	static bool RollGridLoot(UInventoryComponent* Inv, const FBTZLoadoutGridLootRoll& Roll, FRandomStream& Rng);
	static const FBTZLoadoutLootPoolEntry* PickWeighted(const TArray<FBTZLoadoutLootPoolEntry>& Pool, FRandomStream& Rng);
	static int32 GetEquipSlotSortPriority(EEquipmentSlotType Slot);
};
