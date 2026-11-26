#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "BackToZaraysk/Trade/BTZShopDefinition.h"
#include "BackToZaraysk/Trade/BTZShopTypes.h"
#include "BackToZaraysk/Inventory/InventoryNetTypes.h"
#include "BTZShopSubsystem.generated.h"

class AActor;
class ABTZPlayerController;
class UBTZShopDefinition;
class UInventoryComponent;

USTRUCT()
struct FBTZShopVendorAssortment
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<AActor> Vendor = nullptr;

	UPROPERTY()
	TObjectPtr<UBTZShopDefinition> ShopDefinition = nullptr;

	UPROPERTY()
	TMap<FName, int32> RemainingSaleStockByRow;

	UPROPERTY()
	TArray<FName> NeverRestockExhaustedRows;

	UPROPERTY()
	double LastRefreshTimeSeconds = 0.0;
};

USTRUCT()
struct FBTZShopSession
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<AActor> Vendor = nullptr;

	UPROPERTY()
	TObjectPtr<UBTZShopDefinition> ShopDefinition = nullptr;
};

UCLASS()
class BACKTOZARAYSK_API UBTZShopSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UBTZShopSubsystem* Get(const UWorld* World);

	virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	bool AuthorityOpenShop(ABTZPlayerController* Controller, AActor* Vendor, UBTZShopDefinition* ShopDefinition);
	void AuthorityCloseShop(ABTZPlayerController* Controller);

	bool AuthorityBuyItem(ABTZPlayerController* Controller, FName RowId, int32 Count);

	bool AuthoritySellItems(ABTZPlayerController* Controller, const TArray<FBTZShopSellItemRequest>& SellRequests);

	bool AuthorityBarterExchange(ABTZPlayerController* Controller, FName RowId);

	bool TryGetActiveSession(ABTZPlayerController* Controller, FBTZShopSession& OutSession) const;

	FBTZShopClientView BuildClientView(
		ABTZPlayerController* Controller,
		const FBTZShopSession& Session) const;

	void AuthorityExportVendorStocks(TArray<FBTZShopVendorStockSaveEntry>& OutEntries) const;
	void AuthorityImportVendorStocks(const TArray<FBTZShopVendorStockSaveEntry>& InEntries);
	void AuthorityExportLifetimePurchases(TArray<FBTZShopLifetimePurchaseSaveEntry>& OutEntries) const;
	void AuthorityImportLifetimePurchases(const TArray<FBTZShopLifetimePurchaseSaveEntry>& InEntries);

	bool AuthorityPrepareVendor(AActor* Vendor, UBTZShopDefinition* ShopDefinition);

	int32 AuthorityGetRemainingSaleStock(
		AActor* Vendor,
		UBTZShopDefinition* ShopDefinition,
		FName RowId) const;

	bool AuthorityTraderBuyItem(const FBTZShopTraderContext& Context, FName RowId, int32 Count);

	bool AuthorityTraderSellItems(
		const FBTZShopTraderContext& Context,
		const TArray<FBTZShopSellItemRequest>& SellRequests);

	bool AuthorityTraderSellItems(
		const FBTZShopTraderContext& Context,
		const TArray<UInventoryItemData*>& Items);

	int32 AuthorityComputeSaleUnitPrice(const FBTZShopTraderContext& Context, FName RowId) const;

	bool AuthorityTraderDeductSaleStock(
		AActor* Vendor,
		UBTZShopDefinition* ShopDefinition,
		FName RowId,
		int32 Count,
		const FString& LifetimeActorKey);

	bool AuthorityGrantShopItemFromPickup(UInventoryComponent* Inventory, TSubclassOf<APickupBase> PickupClass, int32 Count);

	static FString MakeBotTraderLifetimeKey(int32 AgentId);

private:
	static FString ResolvePlayerSaveNetId(ABTZPlayerController* Controller);
	static FName MakeLifetimePurchaseKey(const FString& PlayerNetId, FName ShopId, FName RowId);

	int32 GetLifetimePurchaseCount(const FString& PlayerNetId, FName ShopId, FName RowId) const;
	void AddLifetimePurchaseCount(const FString& PlayerNetId, FName ShopId, FName RowId, int32 Delta);

	bool IsNeverRestockExhausted(const FBTZShopVendorAssortment& Assortment, FName RowId) const;
	void MarkNeverRestockExhausted(FBTZShopVendorAssortment& Assortment, FName RowId);

	static FName MakeVendorStockSaveKey(FName VendorKey, FName ShopId);
	static FName ResolveVendorPersistenceKey(AActor* Vendor);
	void SyncVendorAssortmentToSave(const FBTZShopVendorAssortment& Assortment);
	bool TryRestoreVendorAssortmentFromSave(FBTZShopVendorAssortment& Assortment, AActor* Vendor, UBTZShopDefinition* ShopDefinition);

	float ComputeBuyReputationMultiplier(const UBTZShopDefinition* ShopDefinition, int32 Reputation) const;
	float ComputeSellReputationMultiplier(const UBTZShopDefinition* ShopDefinition, int32 Reputation) const;
	bool ValidateTradeDistance(ABTZPlayerController* Controller, const FBTZShopSession& Session) const;
	bool ValidateTradeDistanceForActor(AActor* Trader, AActor* Vendor, float MaxDistCm) const;
	FBTZNarrativeContext BuildTraderNarrativeContext(const FBTZShopTraderContext& Context) const;

	FBTZShopVendorAssortment* FindOrCreateVendorAssortment(AActor* Vendor, UBTZShopDefinition* ShopDefinition);
	const FBTZShopVendorAssortment* FindVendorAssortment(AActor* Vendor) const;
	void EnsureVendorAssortmentFresh(FBTZShopVendorAssortment& Assortment);
	void RollSaleAssortment(FBTZShopVendorAssortment& Assortment);
	void TickAssortmentRefresh();
	void NotifyActiveSessionsForVendor(AActor* Vendor);

	int32 GetRemainingSaleStock(const FBTZShopVendorAssortment& Assortment, FName RowId) const;
	void SetRemainingSaleStock(FBTZShopVendorAssortment& Assortment, FName RowId, int32 Value);

	bool AuthorityGrantShopItem(UInventoryComponent* Inventory, const FBTZShopSaleEntry& Entry, int32 Count);

	UPROPERTY()
	TMap<TObjectPtr<AActor>, FBTZShopVendorAssortment> VendorAssortments;

	UPROPERTY()
	TMap<FName, FBTZShopVendorStockSaveEntry> PersistedVendorStocks;

	UPROPERTY()
	TMap<FName, int32> LifetimePurchaseCountByKey;

	UPROPERTY()
	TMap<TObjectPtr<ABTZPlayerController>, FBTZShopSession> ActiveSessions;

	FTimerHandle AssortmentRefreshTimerHandle;
};
