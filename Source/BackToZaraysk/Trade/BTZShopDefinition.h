#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BTZShopDefinition.generated.h"

class APickupBase;
class UMoneyItemData;

/** Позиция в ассортименте продажи торговца (игрок покупает у NPC). */
USTRUCT(BlueprintType)
struct FBTZShopSaleEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Sale")
	FName RowId;

	/** Blueprint пикапа в мире (BP патронов, жилета и т.д.) — источник иконки, стака и свойств. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Sale")
	TSubclassOf<APickupBase> PickupBlueprintClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Sale", meta = (ClampMin = "0"))
	int32 BaseBuyPrice = 0;

	/** Шанс (0..1), что позиция появится в продаже при обновлении ассортимента. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Sale", meta = (ClampMin = "0", ClampMax = "1"))
	float SpawnChance = 1.f;

	/** Минимальное количество единиц (стаков/шт.) в продаже после успешного ролла. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Sale", meta = (ClampMin = "0"))
	int32 MinQuantity = 1;

	/** Максимальное количество единиц (стаков/шт.) в продаже после успешного ролла. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Sale", meta = (ClampMin = "0"))
	int32 MaxQuantity = 1;

	/** Категория для фильтра в UI (например Ammo, Medical). Пусто = без категории. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Sale")
	FName Category;

	/** После обнуления stock не восстанавливать при refresh (квестовый уникальный товар). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Sale")
	bool bNeverRestock = false;

	/** Лимит покупок на игрока за всё сохранение (-1 = без лимита, 1 = уникальный квестовый). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Sale")
	int32 MaxLifetimePurchasesPerPlayer = -1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Sale")
	TArray<FBTZNarrativeCondition> AvailabilityConditions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Sale")
	TArray<FBTZNarrativeEffect> OnPurchaseEffects;
};

/** Позиция в списке скупки торговца (игрок продаёт NPC). */
USTRUCT(BlueprintType)
struct FBTZShopPurchaseEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Purchase")
	FName RowId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Purchase")
	TSubclassOf<APickupBase> PickupBlueprintClass;

	/** Базовая цена для расчёта выплаты при продаже торговцу. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Purchase", meta = (ClampMin = "0"))
	int32 BaseBuyPrice = 0;

	/** Множитель выплаты: итог = BaseBuyPrice × BuyCoefficient. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Purchase", meta = (ClampMin = "0"))
	float BuyCoefficient = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Purchase")
	TArray<FBTZNarrativeCondition> AvailabilityConditions;
};

/** Обмен предметов без валюты (бартер). */
USTRUCT(BlueprintType)
struct FBTZShopBarterEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Barter")
	FName RowId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Barter")
	TSubclassOf<APickupBase> RequiredPickupBlueprintClass;

	/** Сколько «единиц» отдаёт игрок (как Count при покупке стака). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Barter", meta = (ClampMin = "1"))
	int32 RequiredCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Barter")
	TSubclassOf<APickupBase> RewardPickupBlueprintClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Barter", meta = (ClampMin = "1"))
	int32 RewardCount = 1;

	/** Лимит обменов на игрока за сохранение (-1 = без лимита). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Barter")
	int32 MaxExchangesPerPlayer = -1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Barter")
	TArray<FBTZNarrativeCondition> AvailabilityConditions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Barter")
	TArray<FBTZNarrativeEffect> OnExchangeEffects;
};

UCLASS(BlueprintType)
class BACKTOZARAYSK_API UBTZShopDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
	FName ShopId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
	TSubclassOf<UMoneyItemData> CurrencyItemClass;

	/** Множитель цены покупки у торговца (игрок → NPC). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "0.01"))
	float BuyPriceMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
	float MaxTradeDistanceCm = 350.f;

	/** Интервал обновления ассортимента продажи (секунды). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "1"))
	float AssortmentRefreshIntervalSeconds = 60.f;

	/** Фракция, чья репутация влияет на цены (None = без модификатора). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Reputation")
	EBTZFactionId ReputationFaction = EBTZFactionId::None;

	/** Скидка на покупку за каждые +100 репутации (0.02 = 2% дешевле). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Reputation", meta = (ClampMin = "0"))
	float BuyDiscountPer100Reputation = 0.02f;

	/** Бонус к продаже за каждые +100 репутации (0.02 = +2% к выплате). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Reputation", meta = (ClampMin = "0"))
	float SellBonusPer100Reputation = 0.02f;

	/** Нижняя граница множителя цены от репутации. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Reputation", meta = (ClampMin = "0.01"))
	float ReputationPriceMultiplierMin = 0.5f;

	/** Верхняя граница множителя цены от репутации. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Reputation", meta = (ClampMin = "0.01"))
	float ReputationPriceMultiplierMax = 2.f;

	/** Что торговец продаёт игроку. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
	TArray<FBTZShopSaleEntry> SaleStock;

	/** Что торговец покупает у игрока. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
	TArray<FBTZShopPurchaseEntry> PurchaseStock;

	/** Обмены предметов (бартер). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
	TArray<FBTZShopBarterEntry> BarterOffers;

	const FBTZShopSaleEntry* FindSaleEntry(FName RowId) const;
	const FBTZShopPurchaseEntry* FindPurchaseEntry(FName RowId) const;
	const FBTZShopBarterEntry* FindBarterEntry(FName RowId) const;
	const FBTZShopPurchaseEntry* FindPurchaseEntryForPickup(TSubclassOf<AActor> PickupClass) const;
};
