#include "BTZContinuumJobAssignment.h"



#include "BTZContinuumJobLookArrow.h"

#include "BTZContinuumJobPathNode.h"

#include "BTZContinuumJobPoint.h"

#include "BackToZaraysk/AI/Continuum/BTZContinuumSubsystem.h"

#include "BackToZaraysk/AI/BTZBotCharacter.h"

#include "BackToZaraysk/Time/BTZTimeLibrary.h"



bool FBTZContinuumJobAssignment::IsJobScheduleActive(const ABTZContinuumJobPoint& Job, const UWorld* World)

{

	return Job.IsScheduleActiveNow(World);

}



int32 FBTZContinuumJobAssignment::CountWorkersOnJob(

	const UBTZContinuumSubsystem& Continuum,

	const FName JobId,

	const int32 IgnoreAgentId)

{

	return Continuum.CountWorkersOnJob(JobId, IgnoreAgentId);

}



bool FBTZContinuumJobAssignment::CanAgentKeepJob(

	const UBTZContinuumSubsystem& Continuum,

	const FBTZContinuumAgentRecord& Record,

	const ABTZContinuumJobPoint& Job,

	const bool bIgnoreMinTime)

{

	if (!Job.IsAssignable() || Job.GetJobId() != Record.AssignedJobId)

	{

		return false;

	}

	if (!Job.AcceptsOccupant(Record))

	{

		return false;

	}



	const int32 Workers = CountWorkersOnJob(Continuum, Job.GetJobId(), Record.AgentId.Value);

	if (Workers >= Job.MaxWorkers)

	{

		return false;

	}



	if (!bIgnoreMinTime && !IsJobScheduleActive(Job, Continuum.GetWorld()))

	{

		// Schedule ended: keep until MinJobTime satisfied ("доиграть"), then drop.

		return Record.JobTimeAccumGameMinutes < Job.MinJobTimeGameMinutes;

	}



	if (!IsJobScheduleActive(Job, Continuum.GetWorld()))

	{

		return false;

	}



	return true;

}



ABTZContinuumJobPoint* FBTZContinuumJobAssignment::FindBestJobForAgent(

	UBTZContinuumSubsystem& Continuum,

	const FBTZContinuumAgentRecord& Record)

{

	ABTZContinuumJobPoint* Best = nullptr;

	int32 BestPriority = TNumericLimits<int32>::Max();

	float BestDistSq = TNumericLimits<float>::Max();



	const TArray<TWeakObjectPtr<ABTZContinuumJobPoint>>& Jobs = Continuum.GetRegisteredJobPoints();

	for (const TWeakObjectPtr<ABTZContinuumJobPoint>& Weak : Jobs)

	{

		ABTZContinuumJobPoint* Job = Weak.Get();

		if (!Job || !Job->IsAssignable())

		{

			continue;

		}

		if (Record.AnchorId <= 0 || Job->GetAnchorId() != Record.AnchorId)

		{

			continue;

		}

		if (!Job->AcceptsOccupant(Record))

		{

			continue;

		}

		if (!IsJobScheduleActive(*Job, Continuum.GetWorld()))

		{

			continue;

		}



		const int32 Workers = CountWorkersOnJob(Continuum, Job->GetJobId(), Record.AgentId.Value);

		if (Workers >= Job->MaxWorkers)

		{

			continue;

		}



		// Score by distance to Job Point center (entry), not first path node.

		const float DistSq = FVector::DistSquared2D(Record.WorldLocation, Job->GetDefaultWorkLocation());

		const int32 Pri = FMath::Clamp(Job->Priority, 1, 5);



		if (Pri < BestPriority

			|| (Pri == BestPriority && DistSq < BestDistSq))

		{

			BestPriority = Pri;

			BestDistSq = DistSq;

			Best = Job;

		}

	}



	return Best;

}



void FBTZContinuumJobAssignment::AuthorityClearJobProgress(FBTZContinuumAgentRecord& Record)

{

	Record.AssignedJobId = NAME_None;

	Record.JobTimeAccumGameMinutes = 0.f;

	Record.JobPathNodeId = NAME_None;

	Record.JobPathLookIndex = 0;

	Record.JobPathDwellRemainingSec = 0.f;

	Record.JobPathDirection = 1;

	Record.bJobInterrupted = false;

	Record.bJobEnteredWork = false;

}



bool FBTZContinuumJobAssignment::AuthorityAssignJob(

	UBTZContinuumSubsystem& Continuum,

	FBTZContinuumAgentRecord& Record,

	ABTZContinuumJobPoint& Job)

{

	if (!Job.IsAssignable() || !Job.AcceptsOccupant(Record) || !IsJobScheduleActive(Job, Continuum.GetWorld()))

	{

		return false;

	}

	if (CountWorkersOnJob(Continuum, Job.GetJobId(), Record.AgentId.Value) >= Job.MaxWorkers)

	{

		return false;

	}



	AuthorityClearJobProgress(Record);

	Record.AssignedJobId = Job.GetJobId();

	Record.JobPathDirection = 1;

	Record.bJobEnteredWork = false;

	// Always approach Job Point center first; path nodes unlock after entry.

	Record.OfflineMoveGoal = Job.GetDefaultWorkLocation();

	Record.SpawnYawDegrees = Job.GetDefaultFacingYaw();

	return true;

}



ABTZContinuumJobPathNode* FBTZContinuumJobAssignment::FindPathNodeById(

	const ABTZContinuumJobPoint& Job,

	const FName NodeId)

{

	if (NodeId.IsNone())

	{

		return nullptr;

	}



	TArray<ABTZContinuumJobPathNode*, TInlineAllocator<32>> Stack;

	TSet<const ABTZContinuumJobPathNode*> Visited;

	for (const TObjectPtr<ABTZContinuumJobPathNode>& RootPtr : Job.PathRoots)

	{

		if (ABTZContinuumJobPathNode* Root = RootPtr.Get())

		{

			Stack.Add(Root);

		}

	}



	while (Stack.Num() > 0)

	{

		ABTZContinuumJobPathNode* Node = Stack.Pop(EAllowShrinking::No);

		if (!Node || Visited.Contains(Node))

		{

			continue;

		}

		Visited.Add(Node);



		const FName Id = Node->NodeId.IsNone() ? FName(*Node->GetName()) : Node->NodeId;

		if (Id == NodeId)

		{

			return Node;

		}

		for (const TObjectPtr<ABTZContinuumJobPathNode>& NextPtr : Node->NextNodes)

		{

			if (ABTZContinuumJobPathNode* Next = NextPtr.Get())

			{

				Stack.Add(Next);

			}

		}

	}

	return nullptr;

}



float FBTZContinuumJobAssignment::ResolveArrivalRadiusCm(

	const UBTZContinuumSubsystem& Continuum,

	const FBTZContinuumAgentRecord& Record)

{

	ABTZContinuumJobPoint* Job = Continuum.FindJobPointById(Record.AssignedJobId);

	if (!Job)

	{

		return 45.f;

	}



	if (!Record.bJobEnteredWork)

	{

		return FMath::Max(10.f, Job->EntryArrivalRadiusCm);

	}



	if (Job->IsPathMode())

	{

		if (const ABTZContinuumJobPathNode* Node = FindPathNodeById(*Job, Record.JobPathNodeId))

		{

			return FMath::Max(10.f, Node->ArrivalRadiusCm);

		}

	}



	return FMath::Max(10.f, Job->EntryArrivalRadiusCm);

}



bool FBTZContinuumJobAssignment::TryGetJobDestination(

	const UBTZContinuumSubsystem& Continuum,

	const FBTZContinuumAgentRecord& Record,

	FVector& OutLocation,

	float& OutFacingYaw)

{

	OutLocation = FVector::ZeroVector;

	OutFacingYaw = Record.SpawnYawDegrees;



	ABTZContinuumJobPoint* Job = Continuum.FindJobPointById(Record.AssignedJobId);

	if (!Job)

	{

		return false;

	}



	// Phase 1: walk to Job Point center before work/path.

	if (!Record.bJobEnteredWork)

	{

		OutLocation = Job->GetDefaultWorkLocation();

		OutFacingYaw = Job->GetDefaultFacingYaw();

		return true;

	}



	if (!Job->IsPathMode())

	{

		OutLocation = Job->GetDefaultWorkLocation();

		OutFacingYaw = Job->GetDefaultFacingYaw();

		return true;

	}



	ABTZContinuumJobPathNode* Node = FindPathNodeById(*Job, Record.JobPathNodeId);

	if (!Node)

	{

		Node = Job->ResolveStartPathNode();

	}

	if (!Node)

	{

		return false;

	}



	OutLocation = Node->GetNodeLocation();



	TArray<ABTZContinuumJobLookArrow*> Looks;

	Node->GetSortedLookArrows(Looks);

	if (Looks.Num() > 0)

	{

		const int32 LookIdx = FMath::Clamp(Record.JobPathLookIndex, 0, Looks.Num() - 1);

		OutFacingYaw = Looks[LookIdx]->GetLookYawDegrees();

	}

	else

	{

		OutFacingYaw = Node->GetActorRotation().Yaw;

	}

	return true;

}



void FBTZContinuumJobAssignment::AdvanceJobProgress(

	UBTZContinuumSubsystem& Continuum,

	FBTZContinuumAgentRecord& Record,

	const float DeltaSec,

	const bool bArrivedAtDestination)

{

	ABTZContinuumJobPoint* Job = Continuum.FindJobPointById(Record.AssignedJobId);

	if (!Job || DeltaSec <= 0.f)

	{

		return;

	}



	// Enter work only when close to Job Point center.

	if (!Record.bJobEnteredWork)

	{

		Record.OfflineMoveGoal = Job->GetDefaultWorkLocation();

		if (!bArrivedAtDestination)

		{

			return;

		}



		Record.bJobEnteredWork = true;

		Record.SpawnYawDegrees = Job->GetDefaultFacingYaw();

		Record.WorldLocation = Job->GetDefaultWorkLocation();



		if (Job->IsPathMode())

		{

			if (ABTZContinuumJobPathNode* Start = Job->ResolveStartPathNode())

			{

				Record.JobPathNodeId = Start->NodeId.IsNone() ? FName(*Start->GetName()) : Start->NodeId;

				Record.JobPathLookIndex = 0;

				Record.JobPathDwellRemainingSec = 0.f;

				Record.OfflineMoveGoal = Start->GetNodeLocation();

			}

		}

		else

		{

			Record.OfflineMoveGoal = Job->GetDefaultWorkLocation();

		}

		return;

	}



	if (!Job->IsPathMode())

	{

		if (bArrivedAtDestination)

		{

			Record.SpawnYawDegrees = Job->GetDefaultFacingYaw();

			Record.OfflineMoveGoal = Job->GetDefaultWorkLocation();

		}

		return;

	}



	ABTZContinuumJobPathNode* Node = FindPathNodeById(*Job, Record.JobPathNodeId);

	if (!Node)

	{

		Node = Job->ResolveStartPathNode();

		if (!Node)

		{

			return;

		}

		Record.JobPathNodeId = Node->NodeId.IsNone() ? FName(*Node->GetName()) : Node->NodeId;

		Record.OfflineMoveGoal = Node->GetNodeLocation();

		return;

	}



	if (!bArrivedAtDestination)

	{

		Record.OfflineMoveGoal = Node->GetNodeLocation();

		return;

	}



	TArray<ABTZContinuumJobLookArrow*> Looks;

	Node->GetSortedLookArrows(Looks);

	if (Job->bRandomizeLookOrder && Looks.Num() > 1 && Record.JobPathDwellRemainingSec <= KINDA_SMALL_NUMBER && Record.JobPathLookIndex == 0)

	{

		for (int32 i = Looks.Num() - 1; i > 0; --i)

		{

			const int32 j = FMath::RandRange(0, i);

			Looks.Swap(i, j);

		}

	}



	if (Record.JobPathDwellRemainingSec <= KINDA_SMALL_NUMBER && Record.JobPathLookIndex == 0)

	{

		Record.JobPathDwellRemainingSec = FMath::Max(0.f, Node->DwellSec);

	}



	if (Record.JobPathDwellRemainingSec > KINDA_SMALL_NUMBER)

	{

		Record.JobPathDwellRemainingSec = FMath::Max(0.f, Record.JobPathDwellRemainingSec - DeltaSec);

		Record.WorldLocation = Node->GetNodeLocation();

		Record.OfflineMoveGoal = Node->GetNodeLocation();

		return;

	}



	if (Looks.Num() > 0 && Record.JobPathLookIndex < Looks.Num())

	{

		ABTZContinuumJobLookArrow* Look = Looks[Record.JobPathLookIndex];

		Record.SpawnYawDegrees = Look->GetLookYawDegrees();

		Record.JobPathDwellRemainingSec = FMath::Max(0.1f, Look->LookDurationSec);

		++Record.JobPathLookIndex;

		Record.OfflineMoveGoal = Node->GetNodeLocation();

		return;

	}



	// Advance to next node.

	Record.JobPathLookIndex = 0;

	Record.JobPathDwellRemainingSec = 0.f;



	ABTZContinuumJobPathNode* Next = nullptr;

	if (Node->NextNodes.Num() > 0)

	{

		Next = Node->NextNodes[0].Get();

	}



	if (!Next)

	{

		switch (Job->PathTraversal)

		{

		case EBTZContinuumJobPathTraversal::Loop:

			Next = Job->ResolveStartPathNode();

			Record.JobPathDirection = 1;

			break;

		case EBTZContinuumJobPathTraversal::PingPong:

			Record.JobPathDirection *= -1;

			if (Record.JobPathDirection > 0)

			{

				Next = Job->ResolveStartPathNode();

			}

			else if (Node->NextNodes.Num() > 0)

			{

				Next = Job->ResolveStartPathNode();

				Record.JobPathDirection = 1;

			}

			break;

		case EBTZContinuumJobPathTraversal::Once:

		default:

			Record.OfflineMoveGoal = Node->GetNodeLocation();

			return;

		}

	}



	if (Next)

	{

		Record.JobPathNodeId = Next->NodeId.IsNone() ? FName(*Next->GetName()) : Next->NodeId;

		Record.OfflineMoveGoal = Next->GetNodeLocation();

	}

}


