#include "BTZContinuumZoneGraphV2.h"

#include "BTZContinuumAgentRecord.h"
#include "BTZContinuumSettings.h"
#include "BTZContinuumZoneGraph.h"
#include "BTZContinuumZoneNode.h"
#include "BTZContinuumZonePortal.h"

namespace BTZContinuumZoneGraphV2Private
{
	struct FZoneSearchNode
	{
		int32 ZoneId = 0;
		float Cost = 0.f;
		int32 ParentZoneId = 0;
	};

	static const FBTZContinuumZoneEdge* FindEdgeBetween(
		const ABTZContinuumZoneNode* FromNode,
		const int32 ToZoneId)
	{
		if (!FromNode)
		{
			return nullptr;
		}
		for (const FBTZContinuumZoneEdge& Edge : FromNode->OutgoingEdges)
		{
			if (Edge.TargetZoneId == ToZoneId)
			{
				return &Edge;
			}
		}
		return nullptr;
	}

	static void BuildWeightedAdjacency(
		const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes,
		const FBTZContinuumZoneGraphQuery& Query,
		TMap<int32, TArray<TPair<int32, float>>>& OutAdj)
	{
		OutAdj.Reset();
		const UBTZContinuumSettings* Settings = Query.Settings;
		if (!Settings)
		{
			return;
		}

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
				if (Edge.TargetZoneId <= 0 || Edge.EdgeType == EBTZContinuumZoneEdgeType::Blocked)
				{
					continue;
				}
				const ABTZContinuumZoneNode* Dest = FBTZContinuumZoneGraph::FindZoneById(
					Edge.TargetZoneId, ZoneNodes);
				const float DynamicThreat = Query.GetDynamicThreat
					? Query.GetDynamicThreat(Edge.TargetZoneId)
					: 0.f;
				const float Cost = FBTZContinuumZoneGraphV2::ComputeEdgeTravelSec(
					Edge, Dest, *Settings, DynamicThreat);
				Neighbors.Add(TPair<int32, float>(Edge.TargetZoneId, Cost));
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
				if (!Edge.bBidirectional
					|| Edge.TargetZoneId <= 0
					|| Edge.EdgeType == EBTZContinuumZoneEdgeType::Blocked)
				{
					continue;
				}
				const ABTZContinuumZoneNode* Dest = FBTZContinuumZoneGraph::FindZoneById(
					Edge.TargetZoneId, ZoneNodes);
				const float DynamicThreat = Query.GetDynamicThreat
					? Query.GetDynamicThreat(Node->ZoneId)
					: 0.f;
				const float Cost = FBTZContinuumZoneGraphV2::ComputeEdgeTravelSec(
					Edge, Node, *Settings, DynamicThreat);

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
					Rev.Add(TPair<int32, float>(Node->ZoneId, Cost));
				}
			}
		}
	}
}

float FBTZContinuumZoneGraphV2::ComputeEdgeTravelSec(
	const FBTZContinuumZoneEdge& Edge,
	const ABTZContinuumZoneNode* DestNode,
	const UBTZContinuumSettings& Settings,
	const float DestDynamicThreat)
{
	if (Edge.EdgeType == EBTZContinuumZoneEdgeType::Blocked)
	{
		return TNumericLimits<float>::Max();
	}

	float Cost = FMath::Max(1.f, Edge.TravelCostSec);
	Cost += FMath::Max(0.f, Edge.ThreatCostAddSec);

	if (DestNode && Settings.bEnableZoneGraphThreatWeights)
	{
		Cost += DestNode->ZoneThreatLevel * Settings.ZoneBaseThreatCostSec;
		Cost += DestNode->AnomalyLevel * Settings.ZoneAnomalyCostSec;
	}

	if (Settings.bEnableZoneGraphThreatWeights)
	{
		Cost += FMath::Max(0.f, DestDynamicThreat) * Settings.DynamicThreatCostSec;
	}

	if (Edge.EdgeType == EBTZContinuumZoneEdgeType::Portal)
	{
		Cost *= FMath::Max(0.1f, Edge.PortalCostMultiplier);
	}

	return FMath::Max(1.f, Cost);
}

bool FBTZContinuumZoneGraphV2::FindShortestPathWeighted(
	const int32 FromZoneId,
	const int32 ToZoneId,
	const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes,
	const FBTZContinuumZoneGraphQuery& Query,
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
	BTZContinuumZoneGraphV2Private::BuildWeightedAdjacency(ZoneNodes, Query, Adj);
	if (!Adj.Contains(FromZoneId))
	{
		return false;
	}

	TMap<int32, BTZContinuumZoneGraphV2Private::FZoneSearchNode> Best;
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
			BTZContinuumZoneGraphV2Private::FZoneSearchNode* Existing = Best.Find(Edge.Key);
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

ABTZContinuumZonePortal* FBTZContinuumZoneGraphV2::FindPortalLink(
	const int32 FromZoneId,
	const int32 ToZoneId,
	const TArray<TWeakObjectPtr<ABTZContinuumZonePortal>>& ZonePortals)
{
	if (FromZoneId <= 0 || ToZoneId <= 0)
	{
		return nullptr;
	}

	ABTZContinuumZonePortal* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	for (const TWeakObjectPtr<ABTZContinuumZonePortal>& Weak : ZonePortals)
	{
		ABTZContinuumZonePortal* Portal = Weak.Get();
		if (!Portal || Portal->GetZoneId() != FromZoneId || Portal->GetTargetZoneId() != ToZoneId)
		{
			continue;
		}

		if (ABTZContinuumZonePortal* Linked = Portal->GetLinkedPortal())
		{
			return Linked;
		}

		const float DistSq = Portal->GetActorLocation().SizeSquared2D();
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Portal;
		}
	}

	if (Best)
	{
		for (const TWeakObjectPtr<ABTZContinuumZonePortal>& Weak : ZonePortals)
		{
			ABTZContinuumZonePortal* Candidate = Weak.Get();
			if (!Candidate || Candidate->GetZoneId() != ToZoneId)
			{
				continue;
			}
			if (Candidate->GetTargetZoneId() == FromZoneId)
			{
				return Candidate;
			}
		}
	}

	return Best;
}

bool FBTZContinuumZoneGraphV2::TryPickMigrationTarget(
	const FBTZContinuumAgentRecord& Record,
	const TArray<TWeakObjectPtr<ABTZContinuumZoneNode>>& ZoneNodes,
	const TArray<TWeakObjectPtr<ABTZContinuumZonePortal>>& ZonePortals,
	const FBTZContinuumZoneGraphQuery& Query,
	const bool bPreferRandomNeighbor,
	int32& OutTargetZoneId,
	float& OutTravelSec,
	FVector& OutArrivalLocation)
{
	OutTargetZoneId = 0;
	OutTravelSec = 0.f;
	OutArrivalLocation = FVector::ZeroVector;

	const int32 CurrentZoneId = Record.CurrentZoneId;
	if (CurrentZoneId <= 0 || !Query.Settings)
	{
		return false;
	}

	const UBTZContinuumSettings& Settings = *Query.Settings;
	const EBTZBotLongTermGoal Goal = Record.ActiveLongTermGoal != EBTZBotLongTermGoal::None
		? Record.ActiveLongTermGoal
		: Record.SpawnLongTermGoal;

	if (bPreferRandomNeighbor)
	{
		const ABTZContinuumZoneNode* Current = FBTZContinuumZoneGraph::FindZoneById(CurrentZoneId, ZoneNodes);
		if (!Current)
		{
			return false;
		}

		TArray<TPair<int32, float>> Options;
		for (const FBTZContinuumZoneEdge& Edge : Current->OutgoingEdges)
		{
			if (Edge.TargetZoneId <= 0
				|| Edge.TargetZoneId == CurrentZoneId
				|| Edge.EdgeType == EBTZContinuumZoneEdgeType::Blocked)
			{
				continue;
			}
			const ABTZContinuumZoneNode* Dest = FBTZContinuumZoneGraph::FindZoneById(Edge.TargetZoneId, ZoneNodes);
			const float DynamicThreat = Query.GetDynamicThreat ? Query.GetDynamicThreat(Edge.TargetZoneId) : 0.f;
			const float Cost = ComputeEdgeTravelSec(Edge, Dest, Settings, DynamicThreat);
			Options.Add(TPair<int32, float>(Edge.TargetZoneId, Cost));
		}

		if (Options.Num() == 0)
		{
			return false;
		}

		const int32 Pick = FMath::RandRange(0, Options.Num() - 1);
		OutTargetZoneId = Options[Pick].Key;
		OutTravelSec = FMath::Max(1.f, Options[Pick].Value);
	}
	else
	{
		int32 BestTarget = 0;
		float BestScore = -TNumericLimits<float>::Max();
		float BestTravelSec = 0.f;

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

			if (Settings.bAvoidHighAnomalyZones
				&& Goal != EBTZBotLongTermGoal::RevealZone
				&& Candidate->AnomalyLevel >= Settings.HighAnomalyBlockThreshold)
			{
				continue;
			}

			TArray<int32> Path;
			float PathCost = 0.f;
			if (!FindShortestPathWeighted(CurrentZoneId, ZoneId, ZoneNodes, Query, Path, PathCost))
			{
				continue;
			}

			const float DynamicThreat = Query.GetDynamicThreat ? Query.GetDynamicThreat(ZoneId) : 0.f;
			const float ZoneThreat = Candidate->ZoneThreatLevel + DynamicThreat;
			float Score = PathCost;
			if (Goal == EBTZBotLongTermGoal::RevealZone)
			{
				Score = PathCost + ZoneThreat * Settings.RevealZoneThreatBonusSec;
			}
			else
			{
				Score = PathCost - ZoneThreat * Settings.MigrationThreatAvoidSec;
			}

			if (Score > BestScore)
			{
				BestScore = Score;
				BestTarget = ZoneId;
				BestTravelSec = PathCost;
			}
		}

		if (BestTarget <= 0)
		{
			return FBTZContinuumZoneGraph::TryPickRandomNeighborZone(
				CurrentZoneId, ZoneNodes, OutTargetZoneId, OutTravelSec);
		}

		OutTargetZoneId = BestTarget;
		OutTravelSec = FMath::Max(1.f, BestTravelSec);
	}

	for (const TWeakObjectPtr<ABTZContinuumZonePortal>& Weak : ZonePortals)
	{
		ABTZContinuumZonePortal* Entry = Weak.Get();
		if (!Entry || Entry->GetZoneId() != CurrentZoneId || Entry->GetTargetZoneId() != OutTargetZoneId)
		{
			continue;
		}
		if (ABTZContinuumZonePortal* Linked = Entry->GetLinkedPortal())
		{
			if (Linked->GetZoneId() == OutTargetZoneId)
			{
				OutArrivalLocation = Linked->GetArrivalLocation();
				break;
			}
		}
	}

	if (OutArrivalLocation.IsNearlyZero())
	{
		const ABTZContinuumZoneNode* FromNode = FBTZContinuumZoneGraph::FindZoneById(CurrentZoneId, ZoneNodes);
		const FBTZContinuumZoneEdge* Edge = BTZContinuumZoneGraphV2Private::FindEdgeBetween(
			FromNode, OutTargetZoneId);
		if (Edge && Edge->EdgeType == EBTZContinuumZoneEdgeType::Portal)
		{
			for (const TWeakObjectPtr<ABTZContinuumZonePortal>& Weak : ZonePortals)
			{
				if (ABTZContinuumZonePortal* DestPortal = Weak.Get())
				{
					if (DestPortal->GetZoneId() == OutTargetZoneId)
					{
						OutArrivalLocation = DestPortal->GetArrivalLocation();
						break;
					}
				}
			}
		}
	}

	return OutTargetZoneId > 0;
}
