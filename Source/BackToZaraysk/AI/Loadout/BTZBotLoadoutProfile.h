#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BackToZaraysk/AI/Loadout/BTZBotLoadoutTypes.h"
#include "BTZBotLoadoutProfile.generated.h"

class UBTZBotBehaviorArchetype;

/**
 * Профиль экипировки бота: слоты, моды, патроны, случайный лут в гридах.
 * Привязывается к (Faction, Rank) через UBTZBotLoadoutRegistry или напрямую на боте.
 */
UCLASS(BlueprintType)
class BACKTOZARAYSK_API UBTZBotLoadoutProfile : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout|Identity")
	FBTZBotLoadoutKey Identity;

	/** Если задан — бот всегда получает этот архетип поведения (иначе реестр). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior")
	TSoftObjectPtr<UBTZBotBehaviorArchetype> BehaviorArchetype;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout|Equipment")
	TArray<FBTZLoadoutEquipEntry> Equipment;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout|Mods")
	TArray<FBTZLoadoutArmorModEntry> ArmorMods;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout|Mods")
	TArray<FBTZLoadoutWeaponModEntry> WeaponMods;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout|Ammo")
	TArray<FBTZLoadoutMagazineFillEntry> MagazineFills;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout|Ammo")
	TArray<FBTZLoadoutChamberFillEntry> ChamberFills;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout|Loot")
	TArray<FBTZLoadoutGridLootRoll> GridLootRolls;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
