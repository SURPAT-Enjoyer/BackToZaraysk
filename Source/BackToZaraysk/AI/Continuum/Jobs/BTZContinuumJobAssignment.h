#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumAgentRecord.h"

class ABTZContinuumJobPathNode;
class ABTZContinuumJobPoint;
class ABTZBotCharacter;
class UBTZContinuumSubsystem;
class UWorld;

/**
 * Хелперы назначения Continuum Job Points (claim / destination / path advance).
 */
class BACKTOZARAYSK_API FBTZContinuumJobAssignment
{
public:
	static bool IsJobScheduleActive(const ABTZContinuumJobPoint& Job, const UWorld* World);

	static int32 CountWorkersOnJob(
		const UBTZContinuumSubsystem& Continuum,
		FName JobId,
		int32 IgnoreAgentId = 0);

	static bool CanAgentKeepJob(
		const UBTZContinuumSubsystem& Continuum,
		const FBTZContinuumAgentRecord& Record,
		const ABTZContinuumJobPoint& Job,
		bool bIgnoreMinTime);

	static ABTZContinuumJobPoint* FindBestJobForAgent(
		UBTZContinuumSubsystem& Continuum,
		const FBTZContinuumAgentRecord& Record);

	static bool AuthorityAssignJob(
		UBTZContinuumSubsystem& Continuum,
		FBTZContinuumAgentRecord& Record,
		ABTZContinuumJobPoint& Job);

	static void AuthorityClearJobProgress(FBTZContinuumAgentRecord& Record);

	static bool TryGetJobDestination(
		const UBTZContinuumSubsystem& Continuum,
		const FBTZContinuumAgentRecord& Record,
		FVector& OutLocation,
		float& OutFacingYaw);

	static ABTZContinuumJobPathNode* FindPathNodeById(
		const ABTZContinuumJobPoint& Job,
		FName NodeId);

	/** Радиус прибытия к текущей цели job (центр / path node). */
	static float ResolveArrivalRadiusCm(
		const UBTZContinuumSubsystem& Continuum,
		const FBTZContinuumAgentRecord& Record);

	/** Offline/online: продвинуть entry → path dwell/look/next. DeltaSec — реальное время. */
	static void AdvanceJobProgress(
		UBTZContinuumSubsystem& Continuum,
		FBTZContinuumAgentRecord& Record,
		float DeltaSec,
		bool bArrivedAtDestination);
};
