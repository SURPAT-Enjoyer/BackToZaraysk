#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/AI/Loadout/BTZBotLoadoutTypes.h"

class AActor;
class APickupBase;
class AAmmoBase;
class UInventoryComponent;
class UInventoryItemData;
class UAmmoBaseItemData;

/** Создание ItemData для лода: BP пикап (приоритет) или класс ItemData. */
class BACKTOZARAYSK_API FBTZBotLoadoutItemFactory
{
public:
	static bool HasItemSource(const TSoftClassPtr<AActor>& PickupBlueprint, const TSoftClassPtr<UInventoryItemData>& ItemClass);

	static TSubclassOf<UInventoryItemData> ResolveItemDataClass(
		const TSoftClassPtr<AActor>& PickupBlueprint,
		const TSoftClassPtr<UInventoryItemData>& ItemClassFallback);

	static APickupBase* ResolvePickupCDO(const TSoftClassPtr<AActor>& PickupBlueprint);

	static UInventoryItemData* CreateItem(
		AActor* Owner,
		const TSoftClassPtr<AActor>& PickupBlueprint,
		const TSoftClassPtr<UInventoryItemData>& ItemClassFallback,
		const FBTZLoadoutItemState& State,
		FRandomStream& Rng,
		UInventoryComponent* Inv);

	static bool HasAmmoSource(const TSoftClassPtr<AAmmoBase>& AmmoPickupBlueprint, const TSoftClassPtr<UAmmoBaseItemData>& AmmoClass);

	static TSubclassOf<UAmmoBaseItemData> ResolveAmmoDataClass(
		const TSoftClassPtr<AAmmoBase>& AmmoPickupBlueprint,
		const TSoftClassPtr<UAmmoBaseItemData>& AmmoClassFallback);

	static AAmmoBase* ResolveAmmoPickupCDO(const TSoftClassPtr<AAmmoBase>& AmmoPickupBlueprint);
};
