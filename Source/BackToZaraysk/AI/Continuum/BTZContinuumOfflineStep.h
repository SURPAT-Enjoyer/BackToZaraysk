#pragma once

#include "CoreMinimal.h"
#include "BTZContinuumAgentRecord.h"
#include "BTZContinuumAnchorTypes.h"

class ABTZContinuumAnchor;
class ABTZContinuumZoneNode;
class UBTZContinuumSettings;
class UBTZContinuumSubsystem;

/**
 * Упрощённый шаг симуляции для offline-агентов Continuum (без NavMesh и AI).
 * При AssignedJobId — движение к Job Point / path; иначе — JobHint якоря (патруль/центр).
 */
class BACKTOZARAYSK_API UBTZContinuumOfflineStep
{
public:
	static FVector PickOfflineMoveGoal(
		FBTZContinuumAgentRecord& Record,
		const ABTZContinuumAnchor* Anchor,
		EBTZContinuumAnchorJobHint EffectiveJobHint);

	static void StepAgent(
		FBTZContinuumAgentRecord& Record,
		float DeltaSeconds,
		const UBTZContinuumSettings& Settings,
		const ABTZContinuumAnchor* Anchor,
		EBTZContinuumAnchorJobHint EffectiveJobHint,
		const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes,
		const TMap<int32, FBTZContinuumAgentRecord>* AllAgentsForSquadFormation = nullptr);

	/**
	 * Инициализация offline-цели.
	 * Если есть AssignedJobId и передан Continuum — цель с Job Point (не патруль якоря).
	 */
	static void AuthorityInitOfflineState(
		FBTZContinuumAgentRecord& Record,
		const ABTZContinuumAnchor* Anchor,
		EBTZContinuumAnchorJobHint EffectiveJobHint,
		const UBTZContinuumSubsystem* Continuum = nullptr);

	static void AuthoritySyncHiddenPawnFromRecord(FBTZContinuumAgentRecord& Record);
};