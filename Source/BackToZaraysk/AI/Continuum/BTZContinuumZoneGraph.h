#pragma once

#include "CoreMinimal.h"
#include "BTZContinuumZoneTypes.h"

class ABTZContinuumZoneNode;
class UBTZContinuumSettings;
struct FBTZContinuumAgentRecord;

/**
 * Поиск пути и offline-переходы по Zone Graph (без NavMesh).
 */
class BACKTOZARAYSK_API FBTZContinuumZoneGraph
{
public:
	static bool FindShortestPath(
		int32 FromZoneId,
		int32 ToZoneId,
		const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes,
		TArray<int32>& OutZonePath,
		float& OutTotalTravelSec);

	static ABTZContinuumZoneNode* FindZoneAtLocation(
		const FVector& WorldLocation,
		const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes);

	static ABTZContinuumZoneNode* FindZoneById(
		int32 ZoneId,
		const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes);

	static bool TryPickRandomNeighborZone(
		int32 CurrentZoneId,
		const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes,
		int32& OutTargetZoneId,
		float& OutTravelSec);

	/** Целевая зона с максимальной «дистанцией» по графу (исследование). */
	static bool TryPickDistantExplorationZone(
		int32 CurrentZoneId,
		const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes,
		int32& OutTargetZoneId,
		float& OutTravelSec);

	static void StepZoneTravel(
		FBTZContinuumAgentRecord& Record,
		float DeltaSeconds,
		const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes,
		const TMap<int32, FBTZContinuumAgentRecord>* AllAgentsForSquadFormation = nullptr);

	static void AuthorityBeginTravelToZone(
		FBTZContinuumAgentRecord& Record,
		int32 TargetZoneId,
		const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes,
		float TravelSecOverride = 0.f);
};
