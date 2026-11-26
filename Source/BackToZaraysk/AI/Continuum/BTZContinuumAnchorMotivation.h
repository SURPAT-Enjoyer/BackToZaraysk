#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BTZContinuumAgentRecord.h"
#include "BTZContinuumAnchorTypes.h"

class ABTZBotCharacter;
class ABTZContinuumAnchor;
class UBTZContinuumSettings;
class UBTZContinuumSubsystem;

/**
 * Anchor → motivation: перепривязка лагеря, SuggestedLongTermGoal, суточное расписание job.
 */
class BACKTOZARAYSK_API UBTZContinuumAnchorMotivation
{
public:
	static float GetSimulatedHourOfDay(const UWorld* World, const UBTZContinuumSettings& Settings);

	static EBTZContinuumAnchorJobHint GetEffectiveJobHint(
		const ABTZContinuumAnchor& Anchor,
		const UWorld* World,
		const UBTZContinuumSettings& Settings);

	/** Ближайший / лучший по GoalValue якорь в радиусе влияния (или nullptr). */
	static ABTZContinuumAnchor* FindBestAnchorAtLocation(
		const UBTZContinuumSubsystem& Subsystem,
		const FVector& WorldLocation,
		EBTZFactionId FactionId,
		int32 IgnoreAgentIdForOccupancy = 0,
		EBTZBotLongTermGoal Goal = EBTZBotLongTermGoal::None,
		EBTZSpeciesId SpeciesId = EBTZSpeciesId::Human);

	/** Перепривязать запись к якорю под текущей позицией, если изменился лагерь. */
	static bool AuthorityTryRebindRecordAnchor(
		UBTZContinuumSubsystem& Subsystem,
		FBTZContinuumAgentRecord& Record,
		const UBTZContinuumSettings& Settings);

	/** Применить SuggestedLongTermGoal якоря к записи и online pawn / скваду. */
	static void AuthorityApplyAnchorSuggestedGoal(
		UBTZContinuumSubsystem& Subsystem,
		FBTZContinuumAgentRecord& Record,
		const ABTZContinuumAnchor& Anchor,
		const UBTZContinuumSettings& Settings);
};
