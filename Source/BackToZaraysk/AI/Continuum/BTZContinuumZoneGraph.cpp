#include "BTZContinuumZoneGraph.h"

#include "BTZContinuumAgentRecord.h"
#include "BTZContinuumZoneNode.h"
#include "BackToZaraysk/AI/Economy/BTZBotQuestSubsystem.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadTypes.h"

namespace BTZContinuumZoneGraphPrivate
{
	struct FZoneSearchNode
	{
		int32 ZoneId = 0;
		float Cost = 0.f;
		int32 ParentZoneId = 0;
	};

	static void BuildAdjacency(
		const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes,
		TMap<int32, TArray<TPair<int32, float>>>& OutAdj)
	{
		OutAdj.Reset();
		for (const TWeakObjectPtr<ABTZContinuumZoneNode>& Weak : ZoneNodes)
		{
			const ABTZContinuumZoneNode* Node = Weak.Get();
			if (!Node || Node->ZoneId <= 0)
			{
				continue;
			}

			TArray<TPair<int32, float>>& Neighbors = OutAdj.FindOrAdd(Node->ZoneId);
			for (const FBTZContinuumZoneEdge& Edge : Node->OutgoingEdges)
			{
				if (Edge.TargetZoneId <= 0)
				{
					continue;
				}
				Neighbors.Add(TPair<int32, float>(Edge.TargetZoneId, FMath::Max(1.f, Edge.TravelCostSec)));
			}
		}

		for (const TWeakObjectPtr<ABTZContinuumZoneNode>& Weak : ZoneNodes)
		{
			const ABTZContinuumZoneNode* Node = Weak.Get();
			if (!Node)
			{
				continue;
			}
			for (const FBTZContinuumZoneEdge& Edge : Node->OutgoingEdges)
			{
				if (!Edge.bBidirectional || Edge.TargetZoneId <= 0)
				{
					continue;
				}
				TArray<TPair<int32, float>>& Rev = OutAdj.FindOrAdd(Edge.TargetZoneId);
				bool bHas = false;
				for (const TPair<int32, float>& N : Rev)
				{
					if (N.Key == Node->ZoneId)
					{
						bHas = true;
						break;
					}
				}
				if (!bHas)
				{
					Rev.Add(TPair<int32, float>(Node->ZoneId, FMath::Max(1.f, Edge.TravelCostSec)));
				}
			}
		}
	}

	static const FBTZContinuumAgentRecord* FindSquadLeaderRecord(
		const FBTZContinuumAgentRecord& Self,
		const TMap<int32, FBTZContinuumAgentRecord>* AllAgents)
	{
		if (!AllAgents || Self.SquadId == 0)
		{
			return nullptr;
		}
		for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : *AllAgents)
		{
			const FBTZContinuumAgentRecord& R = Pair.Value;
			if (R.SquadId == Self.SquadId
				&& R.SquadRole == EBTZBotSquadRole::Leader
				&& R.TargetZoneId == Self.TargetZoneId
				&& R.Presence == EBTZContinuumPresence::Offline)
			{
				return &R;
			}
		}
		return nullptr;
	}

	static FVector ComputeSquadFollowerOffset(const FBTZContinuumAgentRecord& Record)
	{
		const float Angle = static_cast<float>(Record.AgentId.Value % 8) * (2.f * PI / 8.f);
		const float Radius = 220.f;
		return FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.f);
	}
}

ABTZContinuumZoneNode* FBTZContinuumZoneGraph::FindZoneById(
	const int32 ZoneId,
	const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes)
{
	if (ZoneId <= 0)
	{
		return nullptr;
	}
	for (const TWeakObjectPtr<ABTZContinuumZoneNode>& Weak : ZoneNodes)
	{
		if (ABTZContinuumZoneNode* Node = Weak.Get())
		{
			if (Node->GetZoneId() == ZoneId)
			{
				return Node;
			}
		}
	}
	return nullptr;
}

ABTZContinuumZoneNode* FBTZContinuumZoneGraph::FindZoneAtLocation(
	const FVector& WorldLocation,
	const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes)
{
	ABTZContinuumZoneNode* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();

	for (const TWeakObjectPtr<ABTZContinuumZoneNode>& Weak : ZoneNodes)
	{
		ABTZContinuumZoneNode* Node = Weak.Get();
		if (!Node || !Node->ContainsLocation2D(WorldLocation))
		{
			continue;
		}
		const float DistSq = FVector::DistSquared2D(WorldLocation, Node->GetZoneCenter());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Node;
		}
	}
	return Best;
}

bool FBTZContinuumZoneGraph::FindShortestPath(
	const int32 FromZoneId,
	const int32 ToZoneId,
	const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes,
	TArray<int32>& OutZonePath,
	float& OutTotalTravelSec)
{
	OutZonePath.Reset();
	OutTotalTravelSec = 0.f;

	if (FromZoneId <= 0 || ToZoneId <= 0 || FromZoneId == ToZoneId)
	{
		if (FromZoneId == ToZoneId && FromZoneId > 0)
		{
			OutZonePath.Add(FromZoneId);
		}
		return FromZoneId == ToZoneId;
	}

	TMap<int32, TArray<TPair<int32, float>>> Adj;
	BTZContinuumZoneGraphPrivate::BuildAdjacency(ZoneNodes, Adj);

	if (!Adj.Contains(FromZoneId))
	{
		return false;
	}

	TMap<int32, BTZContinuumZoneGraphPrivate::FZoneSearchNode> Best;
	TArray<int32> Open;
	Best.Add(FromZoneId, { FromZoneId, 0.f, 0 });
	Open.Add(FromZoneId);

	while (Open.Num() > 0)
	{
		int32 BestIdx = 0;
		for (int32 i = 1; i < Open.Num(); ++i)
		{
			if (Best.FindRef(Open[i]).Cost < Best.FindRef(Open[BestIdx]).Cost)
			{
				BestIdx = i;
			}
		}

		const int32 CurrentId = Open[BestIdx];
		Open.RemoveAtSwap(BestIdx);

		if (CurrentId == ToZoneId)
		{
			TArray<int32> Reversed;
			int32 Walk = ToZoneId;
			while (Walk != 0)
			{
				Reversed.Add(Walk);
				const int32 Parent = Best.FindRef(Walk).ParentZoneId;
				if (Parent == Walk || Parent == 0)
				{
					break;
				}
				Walk = Parent;
			}
			Algo::Reverse(Reversed);
			OutZonePath = Reversed;
			OutTotalTravelSec = Best.FindRef(ToZoneId).Cost;
			return true;
		}

		const float CurrentCost = Best.FindRef(CurrentId).Cost;
		const TArray<TPair<int32, float>>* Neighbors = Adj.Find(CurrentId);
		if (!Neighbors)
		{
			continue;
		}

		for (const TPair<int32, float>& Edge : *Neighbors)
		{
			const float NewCost = CurrentCost + Edge.Value;
			BTZContinuumZoneGraphPrivate::FZoneSearchNode* Existing = Best.Find(Edge.Key);
			if (!Existing || NewCost < Existing->Cost)
			{
				Best.Add(Edge.Key, { Edge.Key, NewCost, CurrentId });
				if (!Open.Contains(Edge.Key))
				{
					Open.Add(Edge.Key);
				}
			}
		}
	}

	return false;
}

bool FBTZContinuumZoneGraph::TryPickRandomNeighborZone(
	const int32 CurrentZoneId,
	const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes,
	int32& OutTargetZoneId,
	float& OutTravelSec)
{
	OutTargetZoneId = 0;
	OutTravelSec = 0.f;

	const ABTZContinuumZoneNode* Current = FindZoneById(CurrentZoneId, ZoneNodes);
	if (!Current)
	{
		return false;
	}

	TArray<TPair<int32, float>> Options;
	for (const FBTZContinuumZoneEdge& Edge : Current->OutgoingEdges)
	{
		if (Edge.TargetZoneId > 0 && Edge.TargetZoneId != CurrentZoneId)
		{
			Options.Add(TPair<int32, float>(Edge.TargetZoneId, Edge.TravelCostSec));
		}
	}

	if (Options.Num() == 0)
	{
		return false;
	}

	const int32 Pick = FMath::RandRange(0, Options.Num() - 1);
	OutTargetZoneId = Options[Pick].Key;
	OutTravelSec = FMath::Max(1.f, Options[Pick].Value);
	return true;
}

bool FBTZContinuumZoneGraph::TryPickDistantExplorationZone(
	const int32 CurrentZoneId,
	const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes,
	int32& OutTargetZoneId,
	float& OutTravelSec)
{
	OutTargetZoneId = 0;
	OutTravelSec = 0.f;

	if (CurrentZoneId <= 0)
	{
		return false;
	}

	int32 BestTarget = 0;
	float BestPathCost = -1.f;

	for (const TWeakObjectPtr<ABTZContinuumZoneNode>& Weak : ZoneNodes)
	{
		const ABTZContinuumZoneNode* Candidate = Weak.Get();
		if (!Candidate)
		{
			continue;
		}
		const int32 ZoneId = Candidate->GetZoneId();
		if (ZoneId <= 0 || ZoneId == CurrentZoneId)
		{
			continue;
		}

		TArray<int32> Path;
		float PathCost = 0.f;
		if (!FindShortestPath(CurrentZoneId, ZoneId, ZoneNodes, Path, PathCost))
		{
			continue;
		}

		if (PathCost > BestPathCost)
		{
			BestPathCost = PathCost;
			BestTarget = ZoneId;
			OutTravelSec = PathCost;
		}
	}

	if (BestTarget <= 0)
	{
		return TryPickRandomNeighborZone(CurrentZoneId, ZoneNodes, OutTargetZoneId, OutTravelSec);
	}

	OutTargetZoneId = BestTarget;
	return true;
}

void FBTZContinuumZoneGraph::AuthorityBeginTravelToZone(
	FBTZContinuumAgentRecord& Record,
	const int32 TargetZoneId,
	const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes,
	const float TravelSecOverride)
{
	if (TargetZoneId <= 0 || TargetZoneId == Record.CurrentZoneId)
	{
		Record.TargetZoneId = 0;
		Record.OfflineZoneTravelRemainingSec = 0.f;
		Record.OfflineZoneTravelTotalSec = 0.f;
		return;
	}

	const ABTZContinuumZoneNode* Dest = FindZoneById(TargetZoneId, ZoneNodes);
	const ABTZContinuumZoneNode* Origin = FindZoneById(Record.CurrentZoneId, ZoneNodes);
	if (!Dest)
	{
		return;
	}

	float TravelSec = TravelSecOverride > 0.f ? TravelSecOverride : 60.f;
	if (TravelSecOverride <= 0.f && Origin)
	{
		TArray<int32> Path;
		float PathCost = 0.f;
		if (FindShortestPath(Record.CurrentZoneId, TargetZoneId, ZoneNodes, Path, PathCost))
		{
			TravelSec = FMath::Max(1.f, PathCost);
		}
		else
		{
			TravelSec = FMath::Max(1.f, Origin->GetTravelCostTo(TargetZoneId));
		}
	}

	Record.TargetZoneId = TargetZoneId;
	Record.OfflineZoneTravelTotalSec = TravelSec;
	Record.OfflineZoneTravelRemainingSec = TravelSec;
	Record.OfflineZoneTravelOrigin = Record.WorldLocation;
	Record.OfflineMoveGoal = FVector::ZeroVector;
}

void FBTZContinuumZoneGraph::StepZoneTravel(
	FBTZContinuumAgentRecord& Record,
	const float DeltaSeconds,
	const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes,
	const TMap<int32, FBTZContinuumAgentRecord>* AllAgentsForSquadFormation)
{
	if (Record.TargetZoneId <= 0
		|| Record.Presence != EBTZContinuumPresence::Offline
		|| Record.HealthRatio <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	const ABTZContinuumZoneNode* Dest = FindZoneById(Record.TargetZoneId, ZoneNodes);
	if (!Dest)
	{
		Record.TargetZoneId = 0;
		return;
	}

	const FVector DestCenter = Dest->GetZoneCenter();
	Record.OfflineZoneTravelRemainingSec = FMath::Max(0.f, Record.OfflineZoneTravelRemainingSec - DeltaSeconds);

	const float Total = FMath::Max(1.f, Record.OfflineZoneTravelTotalSec);
	const float Alpha = 1.f - (Record.OfflineZoneTravelRemainingSec / Total);
	const FVector Origin = Record.OfflineZoneTravelOrigin.IsNearlyZero()
		? Record.WorldLocation
		: Record.OfflineZoneTravelOrigin;

	FVector GoalCenter = DestCenter;
	if (Record.SquadRole != EBTZBotSquadRole::Leader)
	{
		if (const FBTZContinuumAgentRecord* Leader = BTZContinuumZoneGraphPrivate::FindSquadLeaderRecord(
			Record, AllAgentsForSquadFormation))
		{
			GoalCenter = Leader->WorldLocation + BTZContinuumZoneGraphPrivate::ComputeSquadFollowerOffset(Record);
		}
	}

	FVector Loc = FMath::Lerp(Origin, GoalCenter, FMath::Clamp(Alpha, 0.f, 1.f));
	Loc.Z = Record.WorldLocation.Z;
	Record.WorldLocation = Loc;

	FVector Dir = GoalCenter - Origin;
	Dir.Z = 0.f;
	if (!Dir.IsNearlyZero())
	{
		Record.SpawnYawDegrees = Dir.GetSafeNormal().Rotation().Yaw;
	}

	if (Record.OfflineZoneTravelRemainingSec <= KINDA_SMALL_NUMBER)
	{
		const FBTZContinuumAgentRecord* Leader = BTZContinuumZoneGraphPrivate::FindSquadLeaderRecord(
			Record, AllAgentsForSquadFormation);
		const bool bLeader = Record.SquadRole == EBTZBotSquadRole::Leader || Record.SquadId == 0;
		const bool bLeaderFinished = bLeader || !Leader || Leader->TargetZoneId == 0;

		if (bLeaderFinished)
		{
			const int32 ArrivedZoneId = bLeader ? Record.TargetZoneId : (Leader ? Leader->CurrentZoneId : Record.TargetZoneId);
			if (ArrivedZoneId > 0)
			{
				Record.CurrentZoneId = ArrivedZoneId;
				UBTZBotQuestSubsystem::AuthorityNotifyBotReachedZone(Record, ArrivedZoneId);
			}
			if (bLeader)
			{
				if (!Record.OfflineZoneTravelArrivalLocation.IsNearlyZero())
				{
					Record.WorldLocation = FVector(
						Record.OfflineZoneTravelArrivalLocation.X,
						Record.OfflineZoneTravelArrivalLocation.Y,
						Record.WorldLocation.Z);
				}
				else
				{
					Record.WorldLocation = FVector(DestCenter.X, DestCenter.Y, Record.WorldLocation.Z);
				}
				Record.AnchorId = Dest->DefaultAnchorId > 0 ? Dest->DefaultAnchorId : Record.AnchorId;
				Record.OfflineZoneTravelArrivalLocation = FVector::ZeroVector;
			}
			else if (Leader)
			{
				Record.WorldLocation = Leader->WorldLocation + BTZContinuumZoneGraphPrivate::ComputeSquadFollowerOffset(Record);
				Record.AnchorId = Leader->AnchorId;
			}
			Record.TargetZoneId = 0;
			Record.OfflineZoneTravelTotalSec = 0.f;
			Record.OfflineZoneTravelRemainingSec = 0.f;
			Record.OfflineZoneTravelOrigin = FVector::ZeroVector;
		}
	}
}
