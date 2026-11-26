#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BackToZaraysk/Inventory/InventoryNetTypes.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BTZShopTypes.generated.h"

class UInventoryComponent;
class UInventoryItemData;
class UBTZShopDefinition;
class UMoneyItemData;
class APickupBase;
class UTexture2D;

USTRUCT(BlueprintType)
struct FBTZShopStockClientRow
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FName RowId;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FText DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	TSubclassOf<APickupBase> PickupBlueprintClass;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FName Category;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	TObjectPtr<UTexture2D> Icon = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 BuyPrice = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 StockRemaining = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 MaxPurchaseCount = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	bool bPurchaseByStack = false;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 UnitsPerStack = 1;
};

USTRUCT(BlueprintType)
struct FBTZShopPurchaseClientRow
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FName RowId;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FText DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	TSubclassOf<APickupBase> PickupBlueprintClass;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	TObjectPtr<UTexture2D> Icon = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 SellPrice = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	bool bSellByStack = false;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 UnitsPerStack = 1;
};

/** Запрос продажи: SellUnitCount = 0 — весь стак / весь предмет. */
USTRUCT(BlueprintType)
struct FBTZShopSellItemRequest
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FInventoryNetDropLocation Location;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 SellUnitCount = 0;
};

USTRUCT(BlueprintType)
struct FBTZShopBarterClientRow
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FName RowId;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FText RequiredDisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FText RewardDisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	TObjectPtr<UTexture2D> RequiredIcon = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	TObjectPtr<UTexture2D> RewardIcon = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 RequiredCount = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 RewardCount = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	bool bRequiredByStack = false;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	bool bRewardByStack = false;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 RequiredUnitsPerStack = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 RewardUnitsPerStack = 1;

	/** -1 = без лимита. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 RemainingExchanges = -1;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	bool bCanExchange = false;
};

USTRUCT(BlueprintType)
struct FBTZShopClientView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	bool bSessionActive = false;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FName ShopId;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FText VendorDisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	TObjectPtr<UTexture2D> VendorIcon = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 CurrencyTotal = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FText CurrencyDisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 ReputationValue = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FText ReputationFactionName;

	/** Множитель цены покупки от репутации (1.0 = без изменений). */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	float BuyReputationMultiplier = 1.f;

	/** Множитель выплаты при продаже от репутации. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	float SellReputationMultiplier = 1.f;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	TArray<FName> SaleCategories;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	TArray<FBTZShopStockClientRow> StockRows;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	TArray<FBTZShopPurchaseClientRow> PurchaseRows;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	TArray<FBTZShopBarterClientRow> BarterRows;
};

/** Контекст торговли без UI-сессии (бот или игрок). */
USTRUCT(BlueprintType)
struct FBTZShopTraderContext
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UInventoryComponent> Inventory = nullptr;

	UPROPERTY()
	TObjectPtr<AActor> Trader = nullptr;

	UPROPERTY()
	TObjectPtr<AActor> Vendor = nullptr;

	UPROPERTY()
	TObjectPtr<UBTZShopDefinition> ShopDefinition = nullptr;

	UPROPERTY()
	FString LifetimeActorKey;

	UPROPERTY()
	EBTZFactionId TraderFaction = EBTZFactionId::Neutral;

	UPROPERTY()
	bool bRequireDistanceCheck = true;
};
