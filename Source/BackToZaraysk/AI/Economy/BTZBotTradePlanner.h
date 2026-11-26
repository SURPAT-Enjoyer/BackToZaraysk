#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/AI/Economy/BTZBotTradeTypes.h"

class AActor;
class UBTZContinuumSettings;
struct FBTZContinuumAgentRecord;
class UBTZShopDefinition;
class UBTZShopSubsystem;
class UInventoryComponent;

class BACKTOZARAYSK_API UBTZBotTradePlanner
{
public:
	static bool BuildTradePlan(
		UBTZShopSubsystem* Shop,
		UInventoryComponent* Inventory,
		AActor* Vendor,
		UBTZShopDefinition* ShopDefinition,
		const UBTZContinuumSettings& Settings,
		FBTZBotTradePlan& OutPlan);

	static bool EvaluateNeedsTradeVisit(
		UInventoryComponent* Inventory,
		UBTZShopDefinition* ShopDefinition,
		const UBTZContinuumSettings& Settings);

	static bool BuildOfflineTradePlan(
		UBTZShopSubsystem* Shop,
		const FBTZContinuumAgentRecord& Record,
		AActor* Vendor,
		UBTZShopDefinition* ShopDefinition,
		const UBTZContinuumSettings& Settings,
		FBTZBotTradePlan& OutPlan,
		int32& OutJunkStacksToSell);

	static bool EvaluateOfflineNeedsTradeVisit(
		const FBTZContinuumAgentRecord& Record,
		UBTZShopDefinition* ShopDefinition,
		const UBTZContinuumSettings& Settings);
};
