#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BTZInventoryAuthorityService.generated.h"

class APickupBase;
class APlayerCharacter;
class ABTZBaseCharacter;
class AContainerBase;
class UInventoryComponent;
class UInventoryItemData;

/**
 * Серверные операции с инвентарём без PlayerController / UI.
 * Используется ботами и может вызываться из RPC игрока.
 */
UCLASS()
class BACKTOZARAYSK_API UBTZInventoryAuthorityService : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Проброс размера/иконки/веса и полей оружия из актора-пикапа в ItemData. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Authority")
	static void ApplyItemDataOverridesFromPickup(const APickupBase* Pickup, UInventoryItemData* Data);

	/**
	 * Подобрать предмет с земли (та же логика, что у игрока).
	 * @return true если предмет принят в инвентарь и пикап уничтожен.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Authority", meta = (WorldContext = "WorldContextObject"))
	static bool AuthorityPickupWorldActor(
		UObject* WorldContextObject,
		APlayerCharacter* Character,
		APickupBase* Pickup,
		float MaxDistanceCm = 500.f);

	/** Перенести один предмет из внешнего инвентаря (труп / контейнер) в инвентарь бота. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Authority", meta = (WorldContext = "WorldContextObject"))
	static bool AuthorityTakeItemToBot(
		UObject* WorldContextObject,
		APlayerCharacter* Bot,
		UInventoryItemData* Item,
		float MaxDistanceCm = 350.f);

	/** Забрать один подходящий предмет с трупа (ближайший в списке). */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Authority", meta = (WorldContext = "WorldContextObject"))
	static bool AuthorityTakeOneItemFromCorpse(
		UObject* WorldContextObject,
		APlayerCharacter* Bot,
		ABTZBaseCharacter* Corpse,
		float MaxDistanceCm = 350.f);

	/** Забрать один предмет из контейнера. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Authority", meta = (WorldContext = "WorldContextObject"))
	static bool AuthorityTakeOneItemFromContainer(
		UObject* WorldContextObject,
		APlayerCharacter* Bot,
		AContainerBase* Container,
		float MaxDistanceCm = 350.f);

	/** Есть ли ещё предметы для лута у актора (труп / контейнер). */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Authority")
	static bool ActorHasRemainingLoot(AActor* SourceActor);

	/** Есть ли у источника предметы, которые конкретный бот может забрать. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Authority")
	static bool ActorHasRemainingBotLoot(APlayerCharacter* Bot, AActor* SourceActor);

	/** Экипировать свободные слоты и установить моды из карманов/хранилищ. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Authority", meta = (WorldContext = "WorldContextObject"))
	static void AuthorityOptimizeBotInventory(UObject* WorldContextObject, APlayerCharacter* Bot);

	/** @return приоритет для сортировки лута (оружие и моды выше). */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Authority")
	static int32 GetLootItemPriority(const UInventoryItemData* Item);

	/** Пикап на земле — оружие / мод оружия / мод брони. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Authority")
	static int32 GetWorldPickupLootPriority(const APickupBase* Pickup);

	/** Бот может подобрать предмет: есть слот экипировки или место в гридах инвентаря. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Authority")
	static bool BotCanAcceptWorldPickup(UInventoryComponent* Inv, const APickupBase* Pickup);

	/** Можно ли перенести предмет в инвентарь бота (в т.ч. после экипировки рюкзака из карманов). */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Authority")
	static bool BotCanAcceptLootItem(UInventoryComponent* Inv, const UInventoryItemData* Item);

	/** Есть ли у трупа/контейнера хотя бы один предмет, который бот сможет забрать. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Authority")
	static bool BotCanLootActor(UInventoryComponent* Inv, AActor* SourceActor);

	/** Горизонтальная + вертикальная дистанция до пикапа (для предметов на платформах / столах). */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Authority")
	static bool IsWithinPickupReach(
		const FVector& ActorLocation,
		const FVector& PickupLocation,
		float MaxHorizontalCm,
		float MaxVerticalCm);
};
