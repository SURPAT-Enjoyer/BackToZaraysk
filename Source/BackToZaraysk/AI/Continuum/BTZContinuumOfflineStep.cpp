#include "BTZContinuumOfflineStep.h"

#include "BTZContinuumAnchor.h"
#include "BTZContinuumAnchorTypes.h"
#include "BTZContinuumSettings.h"
#include "BTZContinuumSubsystem.h"
#include "BTZContinuumZoneGraph.h"
#include "BTZContinuumZoneNode.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/AI/Continuum/Jobs/BTZContinuumJobAssignment.h"

FVector UBTZContinuumOfflineStep::PickOfflineMoveGoal(
	FBTZContinuumAgentRecord& Record,
	const ABTZContinuumAnchor* Anchor,
	const EBTZContinuumAnchorJobHint EffectiveJobHint)
{
	if (!Anchor)
	{
		return Record.WorldLocation;
	}

	switch (EffectiveJobHint)
	{
	case EBTZContinuumAnchorJobHint::Rest:
	case EBTZContinuumAnchorJobHint::Trade:
		return Anchor->GetAnchorCenter();
	case EBTZContinuumAnchorJobHint::Loot:
		return Anchor->GetAnchorCenter();
	case EBTZContinuumAnchorJobHint::Patrol:
	default:
		if (Anchor->PatrolPoints.Num() > 0)
		{
			const int32 Idx = FMath::Clamp(Record.OfflinePatrolPointIndex, 0, Anchor->PatrolPoints.Num() - 1);
			const FVector Goal = Anchor->GetPatrolPointWorldLocation(Anchor->PatrolPoints[Idx]);
			Record.OfflinePatrolPointIndex = (Idx + 1) % Anchor->PatrolPoints.Num();
			return Goal;
		}
		{
			const int32 Seed = Record.AgentId.Value * 31 + Record.OfflinePatrolPointIndex;
			++Record.OfflinePatrolPointIndex;
			return Anchor->PickPatrolDestination(Seed);
		}
	}
}

void UBTZContinuumOfflineStep::AuthorityInitOfflineState(
	FBTZContinuumAgentRecord& Record,
	const ABTZContinuumAnchor* Anchor,
	const EBTZContinuumAnchorJobHint EffectiveJobHint,
	const UBTZContinuumSubsystem* Continuum)
{
	Record.OfflinePatrolPointIndex = 0;

	// Keep assigned workers on their Job Point instead of re-rolling anchor patrol/center.
	if (Continuum
		&& Record.AssignedJobId.IsValid()
		&& Record.PendingAnchorTravelId <= 0
		&& Record.TargetZoneId <= 0)
	{
		FVector JobDest = FVector::ZeroVector;
		float JobYaw = Record.SpawnYawDegrees;
		if (FBTZContinuumJobAssignment::TryGetJobDestination(*Continuum, Record, JobDest, JobYaw))
		{
			Record.OfflineMoveGoal = JobDest;
			Record.SpawnYawDegrees = JobYaw;
			return;
		}
	}

	Record.OfflineMoveGoal = PickOfflineMoveGoal(Record, Anchor, EffectiveJobHint);
}

void UBTZContinuumOfflineStep::AuthoritySyncHiddenPawnFromRecord(FBTZContinuumAgentRecord& Record)
{
	if (Record.Presence == EBTZContinuumPresence::Dead || Record.HealthRatio <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	ABTZBotCharacter* Bot = Record.OnlinePawn.Get();
	if (!IsValid(Bot) || Bot->IsDead())
	{
		return;
	}

	Bot->SetActorLocation(Record.WorldLocation, false, nullptr, ETeleportType::TeleportPhysics);
	Bot->SetActorRotation(FRotator(0.f, Record.SpawnYawDegrees, 0.f));
}

void UBTZContinuumOfflineStep::StepAgent(
	FBTZContinuumAgentRecord& Record,
	const float DeltaSeconds,
	const UBTZContinuumSettings& Settings,
	const ABTZContinuumAnchor* Anchor,
	const EBTZContinuumAnchorJobHint EffectiveJobHint,
	const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes,
	const TMap<int32, FBTZContinuumAgentRecord>* AllAgentsForSquadFormation)
{
	if (Record.Presence != EBTZContinuumPresence::Offline
		|| Record.HealthRatio <= KINDA_SMALL_NUMBER
		|| DeltaSeconds <= 0.f)
	{
		return;
	}

	if (Settings.bEnableZoneGraph && Record.TargetZoneId > 0)
	{
		FBTZContinuumZoneGraph::StepZoneTravel(Record, DeltaSeconds, ZoneNodes, AllAgentsForSquadFormation);
		AuthoritySyncHiddenPawnFromRecord(Record);
		return;
	}

	const bool bAnchorTravel = Record.PendingAnchorTravelId > 0;
	const bool bAssignedJob =
		Record.AssignedJobId.IsValid() && !bAnchorTravel;

	if (Record.OfflineMoveGoal.IsNearlyZero())
	{
		if (bAssignedJob)
		{
			// Caller (EvaluateOfflineSimulation) should have set job destination.
			AuthoritySyncHiddenPawnFromRecord(Record);
			return;
		}
		if (bAnchorTravel)
		{
			AuthoritySyncHiddenPawnFromRecord(Record);
			return;
		}
		Record.OfflineMoveGoal = PickOfflineMoveGoal(Record, Anchor, EffectiveJobHint);
	}

	FVector Loc = Record.WorldLocation;
	FVector ToGoal = Record.OfflineMoveGoal - Loc;
	ToGoal.Z = 0.f;

	const float Dist = ToGoal.Size();
	const float Arrival = bAssignedJob
		? FMath::Max(10.f, Settings.OfflineArrivalRadiusCm)
		: FMath::Max(25.f, Settings.OfflineArrivalRadiusCm);
	const float Speed = FMath::Max(10.f, Settings.OfflineWalkSpeedCmPerSec);
	const float StepDist = Speed * DeltaSeconds;

	if (Dist <= Arrival)
	{
		Loc.X = Record.OfflineMoveGoal.X;
		Loc.Y = Record.OfflineMoveGoal.Y;
		Record.WorldLocation = Loc;
		// Assigned job: stay put (path advance updates OfflineMoveGoal externally).
		// No job: cycle patrol / anchor JobHint goals.
		if (!bAnchorTravel && !bAssignedJob)
		{
			Record.OfflineMoveGoal = PickOfflineMoveGoal(Record, Anchor, EffectiveJobHint);
		}
	}
	else
	{
		const FVector Dir = ToGoal / Dist;
		const float Move = FMath::Min(StepDist, Dist);
		Loc += Dir * Move;
		Record.WorldLocation = Loc;
		Record.SpawnYawDegrees = Dir.Rotation().Yaw;
	}

	AuthoritySyncHiddenPawnFromRecord(Record);
}
