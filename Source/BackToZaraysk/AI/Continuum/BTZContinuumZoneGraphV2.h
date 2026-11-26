#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BTZContinuumZoneTypes.h"

class ABTZContinuumZoneNode;
class ABTZContinuumZonePortal;
class UBTZContinuumSettings;
struct FBTZContinuumAgentRecord;

/** Контекст для взвешенного Zone Graph v2. */
struct FBTZContinuumZoneGraphQuery
{
	EBTZBotLongTermGoal MigrationGoal = EBTZBotLongTermGoal::RevealZone;
	const UBTZContinuumSettings* Settings = nullptr;
	TFunction<float(int32 ZoneId)> GetDynamicThreat;
};

/**
 * Zone Graph v2: угроза зон, взвешенные рёбра, порталы, выбор цели миграции.
 */
class BACKTOZARAYSK_API FBTZContinuumZoneGraphV2
{
public:
	static float ComputeEdgeTravelSec(
		const FBTZContinuumZoneEdge& Edge,
		const ABTZContinuumZoneNode* DestNode,
		const UBTZContinuumSettings& Settings,
		float DestDynamicThreat);

	static bool FindShortestPathWeighted(
		int32 FromZoneId,
		int32 ToZoneId,
		const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes,
		const FBTZContinuumZoneGraphQuery& Query,
		TArray<int32>& OutZonePath,
		float& OutTotalTravelSec);

	static bool TryPickMigrationTarget(
		const FBTZContinuumAgentRecord& Record,
		const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes,
		const TArray<TWeakObjectPtr<ABTZContinuumZonePortal>>& ZonePortals,
		const FBTZContinuumZoneGraphQuery& Query,
		bool bPreferRandomNeighbor,
		int32& OutTargetZoneId,
		float& OutTravelSec,
		FVector& OutArrivalLocation);

	static ABTZContinuumZonePortal* FindPortalLink(
		int32 FromZoneId,
		int32 ToZoneId,
		const TArray<TWeakObjectPtr<ABTZContinuumZonePortal>>& ZonePortals);
};
