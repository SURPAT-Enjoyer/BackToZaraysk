#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BackToZaraysk/AI/Loadout/BTZBotRankTypes.h"
#include "BackToZaraysk/Inventory/EquipmentSlotType.h"
#include "BTZBotLoadoutTypes.generated.h"

class UInventoryItemData;
class UEquippableItemData;
class UEquipModBaseItemData;
class AAmmoBase;
class AActor;

/** Куда класть случайный лут при спавне. */
UENUM(BlueprintType)
enum class EBTZLoadoutGridTarget : uint8
{
	Pocket1 UMETA(DisplayName = "Pocket 1"),
	Pocket2 UMETA(DisplayName = "Pocket 2"),
	Pocket3 UMETA(DisplayName = "Pocket 3"),
	Pocket4 UMETA(DisplayName = "Pocket 4"),
	VestStorage UMETA(DisplayName = "Equipped Vest Storage"),
	BackpackStorage UMETA(DisplayName = "Equipped Backpack Storage"),
	BeltStorage UMETA(DisplayName = "Equipped Belt Storage"),
};

USTRUCT(BlueprintType)
struct FBTZBotLoadoutKey
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	EBTZFactionId Faction = EBTZFactionId::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	EBTZBotRank Rank = EBTZBotRank::Regular;

	bool operator==(const FBTZBotLoadoutKey& Other) const
	{
		return Faction == Other.Faction && Rank == Other.Rank;
	}
};

FORCEINLINE uint32 GetTypeHash(const FBTZBotLoadoutKey& Key)
{
	return HashCombine(GetTypeHash(Key.Faction), GetTypeHash(Key.Rank));
}

/** Случайное целое в [Min, Max] включительно. Min/Max = 100 → фиксированное значение. */
USTRUCT(BlueprintType)
struct FBTZLoadoutIntRange
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout", meta = (ClampMin = "0"))
	int32 Min = 100;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout", meta = (ClampMin = "0"))
	int32 Max = 100;

	int32 Sample(FRandomStream& Rng) const
	{
		const int32 Lo = FMath::Min(Min, Max);
		const int32 Hi = FMath::Max(Min, Max);
		if (Lo == Hi)
		{
			return Lo;
		}
		return Rng.RandRange(Lo, Hi);
	}
};

/** Состояние предмета при спавне (прочность, износ, стак). */
USTRUCT(BlueprintType)
struct FBTZLoadoutItemState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout|Condition")
	FBTZLoadoutIntRange ConditionPercent = {70, 90};

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout|Condition")
	FBTZLoadoutIntRange CurrentHeat = {0, 0};

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout|Ammo", meta = (ClampMin = "1"))
	FBTZLoadoutIntRange StackCount = {1, 1};

	/**
	 * Настройка магазина: какие патроны и сколько зарядить в магазин при спавне.
	 * Работает для предметов типа UWpnModMagBaseItemData, которые создаются из лоадаута
	 * (в грид-луте / в хранилищах, и т.д.).
	 *
	 * Источник патронов:
	 * - если задан Ammo Pickup Blueprint — берём его ItemClass и синкаем Details (иконка/меш/прочее),
	 * - иначе используем Ammo ItemData Class (fallback).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout|Magazine",
		meta=(DisplayName="Loaded Ammo Pickup Blueprint", AllowedClasses="/Script/BackToZaraysk.AmmoBase"))
	TSoftClassPtr<AAmmoBase> MagazineLoadedAmmoPickupBlueprint;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout|Magazine",
		meta=(DisplayName="Loaded Ammo ItemData Class (fallback)"))
	TSoftClassPtr<class UAmmoBaseItemData> MagazineLoadedAmmoClass;

	/** Количество патронов в магазине. Если Min/Max = 0 — зарядить до максимальной ёмкости магазина. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout|Magazine")
	FBTZLoadoutIntRange MagazineLoadedRounds = {0, 0};
};

USTRUCT(BlueprintType)
struct FBTZLoadoutEquipEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	TEnumAsByte<EEquipmentSlotType> Slot = EEquipmentSlotType::None;

	/** BP пикапа/экипировки в мире (приоритет). Копируются все Details с актора. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout",
		meta = (DisplayName = "Pickup Blueprint", AllowedClasses = "/Script/BackToZaraysk.PickupBase"))
	TSoftClassPtr<AActor> PickupBlueprint;

	/** Fallback, если Pickup Blueprint не задан. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout", meta = (DisplayName = "Item Data Class (fallback)"))
	TSoftClassPtr<UEquippableItemData> ItemClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	FBTZLoadoutItemState State;
};

USTRUCT(BlueprintType)
struct FBTZLoadoutStorageLootEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout",
		meta = (DisplayName = "Pickup Blueprint", AllowedClasses = "/Script/BackToZaraysk.PickupBase"))
	TSoftClassPtr<AActor> PickupBlueprint;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout", meta = (DisplayName = "Item Data Class (fallback)"))
	TSoftClassPtr<UInventoryItemData> ItemClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	FBTZLoadoutItemState State;
};

USTRUCT(BlueprintType)
struct FBTZLoadoutArmorModEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	TEnumAsByte<EEquipmentSlotType> ArmorSlot = EEquipmentSlotType::Armor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout",
		meta = (DisplayName = "Mod Pickup Blueprint", AllowedClasses = "/Script/BackToZaraysk.PickupBase"))
	TSoftClassPtr<AActor> ModPickupBlueprint;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout", meta = (DisplayName = "Mod Item Data (fallback)"))
	TSoftClassPtr<UInventoryItemData> ModClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout", meta = (ClampMin = "0", ClampMax = "3"))
	int32 SideIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout", meta = (ClampMin = "0"))
	int32 CellX = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout", meta = (ClampMin = "0"))
	int32 CellY = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	FBTZLoadoutItemState ModState;

	/** Предметы внутри хранилища установленного мода (если у мода есть грид). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	TArray<FBTZLoadoutStorageLootEntry> ModStorageLoot;
};

USTRUCT(BlueprintType)
struct FBTZLoadoutWeaponModEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	TEnumAsByte<EEquipmentSlotType> WeaponSlot = EEquipmentSlotType::PrimaryWeapon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	FName SocketName = TEXT("Magazine");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout",
		meta = (DisplayName = "Mod Pickup Blueprint", AllowedClasses = "/Script/BackToZaraysk.PickupBase"))
	TSoftClassPtr<AActor> ModPickupBlueprint;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout", meta = (DisplayName = "Mod Item Data (fallback)"))
	TSoftClassPtr<UInventoryItemData> ModClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	FBTZLoadoutItemState ModState;
};

USTRUCT(BlueprintType)
struct FBTZLoadoutMagazineFillEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	TEnumAsByte<EEquipmentSlotType> WeaponSlot = EEquipmentSlotType::PrimaryWeapon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	FName MagazineSocketName = TEXT("Magazine");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout", meta = (DisplayName = "Ammo Pickup Blueprint"))
	TSoftClassPtr<AAmmoBase> AmmoPickupBlueprint;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout", meta = (DisplayName = "Ammo Item Data (fallback)"))
	TSoftClassPtr<class UAmmoBaseItemData> AmmoClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	FBTZLoadoutIntRange RoundCount = {0, 0};
};

USTRUCT(BlueprintType)
struct FBTZLoadoutChamberFillEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	TEnumAsByte<EEquipmentSlotType> WeaponSlot = EEquipmentSlotType::PrimaryWeapon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout", meta = (DisplayName = "Ammo Pickup Blueprint"))
	TSoftClassPtr<AAmmoBase> AmmoPickupBlueprint;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout", meta = (DisplayName = "Ammo Item Data (fallback)"))
	TSoftClassPtr<class UAmmoBaseItemData> AmmoClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	FBTZLoadoutIntRange RoundCount = {0, 0};
};

USTRUCT(BlueprintType)
struct FBTZLoadoutLootPoolEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout",
		meta = (DisplayName = "Pickup Blueprint", AllowedClasses = "/Script/BackToZaraysk.PickupBase"))
	TSoftClassPtr<AActor> PickupBlueprint;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout", meta = (DisplayName = "Item Data Class (fallback)"))
	TSoftClassPtr<UInventoryItemData> ItemClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout", meta = (ClampMin = "0.0"))
	float Weight = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	FBTZLoadoutItemState State;
};

USTRUCT(BlueprintType)
struct FBTZLoadoutGridLootRoll
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	EBTZLoadoutGridTarget Target = EBTZLoadoutGridTarget::Pocket1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	TArray<FBTZLoadoutLootPoolEntry> Pool;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	FBTZLoadoutIntRange RollCount = {0, 0};
};
