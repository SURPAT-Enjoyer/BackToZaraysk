#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumTradeTypes.h"
#include "BackToZaraysk/AI/Economy/BTZBotTradeTypes.h"
#include "BackToZaraysk/AI/Economy/BTZBotQuestTypes.h"
#include "BackToZaraysk/AI/Loadout/BTZBotRankTypes.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadTypes.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BackToZaraysk/Inventory/LootSearch/BTZLootSearchTypes.h"
#include "BTZContinuumRespawnTypes.h"
#include "BTZContinuumTypes.h"
#include "BTZContinuumSaveGame.generated.h"

/** Сериализуемая копия записи агента (без pawn). */
USTRUCT(BlueprintType)
struct FBTZContinuumAgentSaveData
{
	GENERATED_BODY()

	UPROPERTY()
	int32 AgentIdValue = 0;

	UPROPERTY()
	EBTZContinuumPresence Presence = EBTZContinuumPresence::Online;

	UPROPERTY()
	FVector WorldLocation = FVector::ZeroVector;

	UPROPERTY()
	FName CurrentMapId = NAME_None;

	UPROPERTY()
	int32 PendingTravelSpawnZoneId = 0;

	UPROPERTY()
	float InterMapTravelRemainingSec = 0.f;

	UPROPERTY()
	float InterMapTravelTotalSec = 0.f;

	UPROPERTY()
	FName InterMapTravelOriginMapId = NAME_None;

	UPROPERTY()
	FName InterMapTravelDestinationMapId = NAME_None;

	UPROPERTY()
	float SpawnYawDegrees = 0.f;

	UPROPERTY()
	FString BotClassPath;

	UPROPERTY()
	bool bApplyLoadoutOnSpawn = true;

	UPROPERTY()
	FString BehaviorArchetypePath;

	UPROPERTY()
	EBTZFactionId FactionId = EBTZFactionId::Neutral;

	UPROPERTY()
	EBTZSpeciesId SpeciesId = EBTZSpeciesId::Human;

	UPROPERTY()
	EBTZBotRank BotRank = EBTZBotRank::Regular;

	UPROPERTY()
	int32 LoadoutRandomSeed = 0;

	UPROPERTY()
	EBTZBotLongTermGoal SpawnLongTermGoal = EBTZBotLongTermGoal::None;

	UPROPERTY()
	EBTZBotLongTermGoal ActiveLongTermGoal = EBTZBotLongTermGoal::None;

	UPROPERTY()
	int32 SquadId = 0;

	UPROPERTY()
	EBTZBotSquadRole SquadRole = EBTZBotSquadRole::Assault;

	UPROPERTY()
	float HealthRatio = 1.f;

	UPROPERTY()
	bool bFollowsSquadLongTermGoal = false;

	UPROPERTY()
	int32 AnchorId = 0;

	UPROPERTY()
	int32 PendingAnchorTravelId = 0;

	UPROPERTY()
	FName AssignedJobId = NAME_None;

	UPROPERTY()
	float JobTimeAccumGameMinutes = 0.f;

	UPROPERTY()
	FName JobPathNodeId = NAME_None;

	UPROPERTY()
	int32 JobPathLookIndex = 0;

	UPROPERTY()
	float JobPathDwellRemainingSec = 0.f;

	UPROPERTY()
	int32 JobPathDirection = 1;

	UPROPERTY()
	bool bJobInterrupted = false;

	UPROPERTY()
	bool bJobEnteredWork = false;

	UPROPERTY()
	bool bResolveLocationFromAnchor = false;

	UPROPERTY()
	FVector OfflineMoveGoal = FVector::ZeroVector;

	UPROPERTY()
	int32 OfflinePatrolPointIndex = 0;

	UPROPERTY()
	int32 CurrentZoneId = 0;

	UPROPERTY()
	int32 TargetZoneId = 0;

	UPROPERTY()
	float OfflineZoneTravelRemainingSec = 0.f;

	UPROPERTY()
	float OfflineZoneTravelTotalSec = 0.f;

	UPROPERTY()
	FVector OfflineZoneTravelOrigin = FVector::ZeroVector;

	UPROPERTY()
	FVector OfflineZoneTravelArrivalLocation = FVector::ZeroVector;

	UPROPERTY()
	float LootRemainingRatio = 1.f;

	UPROPERTY()
	int32 LootBaselineItemCount = 0;

	UPROPERTY()
	bool bCorpseFullyLooted = false;

	UPROPERTY()
	bool bZoneCombatLooted = false;

	UPROPERTY()
	bool bStoryCritical = false;

	UPROPERTY()
	double LastTradeTimeSeconds = 0.0;

	UPROPERTY()
	int32 AbstractCurrency = 0;

	UPROPERTY()
	int32 AbstractFoodStacks = 0;

	UPROPERTY()
	int32 AbstractMedicalStacks = 0;

	UPROPERTY()
	int32 AbstractSellableJunkStacks = 0;

	UPROPERTY()
	TArray<uint8> AbstractEquippedCalibers;

	UPROPERTY()
	TArray<FBTZContinuumAmmoStockEntry> AbstractAmmoStacks;

	UPROPERTY()
	int32 PendingTradeCurrencyGrant = 0;

	UPROPERTY()
	TArray<FBTZBotTradeBuyRequest> PendingTradeItemGrants;

	UPROPERTY()
	TArray<FBTZBotActiveQuest> ActiveBotQuests;

	UPROPERTY()
	double NextQuestOfferTimeSeconds = 0.0;
};

USTRUCT()
struct FBTZLootSearchRecordSaveData
{
	GENERATED_BODY()

	/** For now: single-player = 0; future-proofing for splitscreen/multiplayer profiles. */
	UPROPERTY()
	int32 PlayerIndex = 0;

	UPROPERTY()
	FBTZLootSearchTargetKey Key;

	UPROPERTY()
	bool bFullySearched = false;

	UPROPERTY()
	TArray<uint32> RevealedItemIds;
};

UCLASS()
class BACKTOZARAYSK_API UBTZContinuumSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	int32 NextAgentId = 1;

	UPROPERTY()
	FString SavedLevelName;

	UPROPERTY()
	TArray<FBTZContinuumAgentSaveData> Agents;

	/** Loot search progress (per player profile). */
	UPROPERTY()
	TArray<FBTZLootSearchRecordSaveData> LootSearchRecords;

	UPROPERTY()
	int32 NextSquadId = 1;

	/** Runtime респавна якорей (таймеры, контроль, конфиг для off-map). */
	UPROPERTY()
	TArray<FBTZContinuumAnchorRespawnRuntime> AnchorRespawns;
};
