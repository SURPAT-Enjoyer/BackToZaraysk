#include "BackToZaraysk/AI/Continuum/BTZGlobalContinuumSubsystem.h"

#include "BackToZaraysk/AI/Continuum/BTZContinuumAnchor.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumRespawn.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumRespawnSquadDefinition.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumSettings.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumSubsystem.h"
#include "BackToZaraysk/AI/Continuum/BTZGlobalWorldGraphAsset.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/Core/BTZGameInstance.h"
#include "BackToZaraysk/Travel/BTZMapDescriptor.h"

namespace
{
	float GetNodeAffinityForGoal(const FBTZGlobalWorldGraphNode& Node, const EBTZBotLongTermGoal Goal)
	{
		switch (Goal)
		{
		case EBTZBotLongTermGoal::Trade:
			return Node.TradeScore;
		case EBTZBotLongTermGoal::Money:
			return Node.WealthScore;
		case EBTZBotLongTermGoal::Survive:
			return Node.SafetyScore;
		case EBTZBotLongTermGoal::KillTarget:
			return Node.ConflictScore;
		case EBTZBotLongTermGoal::Migration:
		case EBTZBotLongTermGoal::RevealZone:
			return Node.ExplorationScore;
		default:
			return 0.f;
		}
	}

	bool AgentSaveDataOccupiesMap(const FBTZContinuumAgentSaveData& Agent, const FName MapId)
	{
		if (!MapId.IsValid()
			|| Agent.Presence == EBTZContinuumPresence::Dead
			|| Agent.HealthRatio <= KINDA_SMALL_NUMBER)
		{
			return false;
		}

		if (Agent.InterMapTravelRemainingSec > KINDA_SMALL_NUMBER)
		{
			return Agent.InterMapTravelDestinationMapId == MapId;
		}
		return Agent.CurrentMapId == MapId;
	}
}

const UBTZGlobalWorldGraphAsset* UBTZGlobalContinuumSubsystem::LoadGlobalWorldGraph() const
{
	const UBTZGameInstance* GI = Cast<UBTZGameInstance>(GetGameInstance());
	return GI ? GI->LoadGlobalWorldGraphAsset() : nullptr;
}

int32 UBTZGlobalContinuumSubsystem::GetMapBotCapacity(const FName MapId) const
{
	if (!MapId.IsValid())
	{
		return 0;
	}

	if (const UBTZGlobalWorldGraphAsset* Graph = LoadGlobalWorldGraph())
	{
		for (const FBTZGlobalWorldGraphNode& Node : Graph->Nodes)
		{
			if (Node.MapId == MapId)
			{
				return FMath::Max(0, Node.BotCapacity);
			}
		}
	}
	return 0;
}

int32 UBTZGlobalContinuumSubsystem::CountOccupyingSquadsInSnapshot(const FName MapId) const
{
	if (!MapId.IsValid())
	{
		return 0;
	}

	TSet<int32> SeenSquadIds;
	int32 Count = 0;
	for (const FBTZContinuumAgentSaveData& Agent : Agents)
	{
		if (!AgentSaveDataOccupiesMap(Agent, MapId))
		{
			continue;
		}

		if (Agent.SquadId != 0)
		{
			if (SeenSquadIds.Contains(Agent.SquadId))
			{
				continue;
			}
			SeenSquadIds.Add(Agent.SquadId);
		}
		++Count;
	}
	return Count;
}

int32 UBTZGlobalContinuumSubsystem::ResolveOccupyingSquadCount(const FName MapId) const
{
	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const UWorld* World = GI->GetWorld())
		{
			if (const UBTZContinuumSubsystem* Local = World->GetSubsystem<UBTZContinuumSubsystem>())
			{
				return Local->CountOccupyingSquadsOnMap(MapId);
			}
		}
	}
	return CountOccupyingSquadsInSnapshot(MapId);
}

bool UBTZGlobalContinuumSubsystem::CanMapAcceptIncomingSquad(const FName MapId, const bool bStoryCritical) const
{
	if (bStoryCritical || !MapId.IsValid())
	{
		return true;
	}

	const int32 Capacity = GetMapBotCapacity(MapId);
	if (Capacity <= 0)
	{
		return true; // 0 = unlimited
	}

	return ResolveOccupyingSquadCount(MapId) < Capacity;
}

bool UBTZGlobalContinuumSubsystem::TryResolvePreferredInterMapDestination(
	const int32 AgentIdValue,
	const FName CurrentMapId,
	const EBTZBotLongTermGoal Goal,
	FName& OutTargetMapId,
	float& OutTravelCostSec,
	const FName PreferredMapId,
	const bool bStoryCritical) const
{
	OutTargetMapId = NAME_None;
	OutTravelCostSec = 0.f;

	if (!CurrentMapId.IsValid())
	{
		return false;
	}

	const UBTZGlobalWorldGraphAsset* Graph = LoadGlobalWorldGraph();
	if (!Graph)
	{
		return false;
	}

	const FBTZGlobalWorldGraphNode* CurrentNode = nullptr;
	for (const FBTZGlobalWorldGraphNode& Node : Graph->Nodes)
	{
		if (Node.MapId == CurrentMapId)
		{
			CurrentNode = &Node;
			break;
		}
	}

	if (!CurrentNode || CurrentNode->Edges.Num() <= 0)
	{
		return false;
	}

	auto AcceptEdge = [&](const FBTZGlobalWorldGraphEdge& Edge) -> bool
	{
		if (!Edge.TargetMapId.IsValid() || Edge.TargetMapId == CurrentMapId)
		{
			return false;
		}
		if (!CanMapAcceptIncomingSquad(Edge.TargetMapId, bStoryCritical))
		{
			return false;
		}
		OutTargetMapId = Edge.TargetMapId;
		OutTravelCostSec = FMath::Max(0.f, Edge.TravelCostSec);
		return true;
	};

	// Prefer traveling toward the player's active map when it is a direct neighbor.
	if (PreferredMapId.IsValid() && PreferredMapId != CurrentMapId)
	{
		for (const FBTZGlobalWorldGraphEdge& Edge : CurrentNode->Edges)
		{
			if (Edge.TargetMapId == PreferredMapId && AcceptEdge(Edge))
			{
				return true;
			}
		}
	}

	// Score-based pick when node affinities are authored.
	{
		const FBTZGlobalWorldGraphEdge* BestEdge = nullptr;
		float BestAffinity = -1.f;
		float BestTravelCost = -1.f;
		const int32 StartIndex = FMath::Abs(AgentIdValue) % CurrentNode->Edges.Num();
		for (int32 Offset = 0; Offset < CurrentNode->Edges.Num(); ++Offset)
		{
			const FBTZGlobalWorldGraphEdge& Edge = CurrentNode->Edges[(StartIndex + Offset) % CurrentNode->Edges.Num()];
			if (!Edge.TargetMapId.IsValid() || Edge.TargetMapId == CurrentMapId)
			{
				continue;
			}
			if (!CanMapAcceptIncomingSquad(Edge.TargetMapId, bStoryCritical))
			{
				continue;
			}

			const FBTZGlobalWorldGraphNode* TargetNode = nullptr;
			for (const FBTZGlobalWorldGraphNode& Node : Graph->Nodes)
			{
				if (Node.MapId == Edge.TargetMapId)
				{
					TargetNode = &Node;
					break;
				}
			}

			const float Affinity = TargetNode ? GetNodeAffinityForGoal(*TargetNode, Goal) : 0.f;
			if (Affinity <= KINDA_SMALL_NUMBER)
			{
				continue;
			}

			const float TravelCost = FMath::Max(0.f, Edge.TravelCostSec);
			const bool bBetterAffinity = Affinity > BestAffinity + KINDA_SMALL_NUMBER;
			const bool bEqualAffinityBetterTravel =
				FMath::IsNearlyEqual(Affinity, BestAffinity, KINDA_SMALL_NUMBER) && TravelCost > BestTravelCost;
			if (!BestEdge || bBetterAffinity || bEqualAffinityBetterTravel)
			{
				BestEdge = &Edge;
				BestAffinity = Affinity;
				BestTravelCost = TravelCost;
			}
		}

		if (BestEdge && AcceptEdge(*BestEdge))
		{
			return true;
		}
	}

	// Fallback: any neighbor (graph scores are often still 0 in early setups).
	const int32 FallbackStart = FMath::Abs(AgentIdValue) % CurrentNode->Edges.Num();
	for (int32 Offset = 0; Offset < CurrentNode->Edges.Num(); ++Offset)
	{
		const FBTZGlobalWorldGraphEdge& Edge = CurrentNode->Edges[(FallbackStart + Offset) % CurrentNode->Edges.Num()];
		if (AcceptEdge(Edge))
		{
			return true;
		}
	}

	return false;
}

bool UBTZGlobalContinuumSubsystem::TryPickInterMapMigrationTarget(
	const FBTZContinuumAgentSaveData& Agent,
	const UBTZGlobalWorldGraphAsset& Graph,
	FName& OutTargetMapId,
	float& OutTravelCostSec) const
{
	const EBTZBotLongTermGoal Goal = Agent.ActiveLongTermGoal != EBTZBotLongTermGoal::None
		? Agent.ActiveLongTermGoal
		: Agent.SpawnLongTermGoal;

	return TryResolvePreferredInterMapDestination(
		Agent.AgentIdValue,
		Agent.CurrentMapId,
		Goal,
		OutTargetMapId,
		OutTravelCostSec,
		LastKnownActiveMapId,
		Agent.bStoryCritical);
}

void UBTZGlobalContinuumSubsystem::Tick(const float DeltaTime)
{
	if (!bHasRuntimeSnapshot)
	{
		return;
	}

	// While a world Continuum exists it owns agent records; Capture would wipe Global tick progress.
	// Off-map inter-map starts run in UBTZContinuumSubsystem::EvaluateOffMapInterMapTravel.
	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const UWorld* World = GI->GetWorld())
		{
			if (World->GetSubsystem<UBTZContinuumSubsystem>())
			{
				RuntimeSimulationSeconds += FMath::Max(0.f, DeltaTime);
				return;
			}
		}
	}

	const UBTZGlobalWorldGraphAsset* Graph = LoadGlobalWorldGraph();
	RuntimeSimulationSeconds += FMath::Max(0.f, DeltaTime);
	for (FBTZContinuumAgentSaveData& Agent : Agents)
	{
			const bool bIsOffMap = LastKnownActiveMapId.IsValid() && Agent.CurrentMapId.IsValid() && Agent.CurrentMapId != LastKnownActiveMapId;
			if (bIsOffMap && Agent.Presence == EBTZContinuumPresence::Online)
			{
				Agent.Presence = EBTZContinuumPresence::Offline;
			}

			if (bIsOffMap
				&& Agent.Presence == EBTZContinuumPresence::Offline
				&& Agent.HealthRatio > KINDA_SMALL_NUMBER
				&& Agent.InterMapTravelRemainingSec <= KINDA_SMALL_NUMBER
				&& Agent.TargetZoneId <= 0
				&& !Agent.OfflineMoveGoal.IsNearlyZero())
			{
				const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
				const float Arrival = Settings ? FMath::Max(25.f, Settings->OfflineArrivalRadiusCm) : 60.f;
				const float Speed = Settings ? FMath::Max(10.f, Settings->OfflineWalkSpeedCmPerSec) : 180.f;

				FVector ToGoal = Agent.OfflineMoveGoal - Agent.WorldLocation;
				ToGoal.Z = 0.f;
				const float Dist = ToGoal.Size();
				if (Dist <= Arrival)
				{
					Agent.WorldLocation.X = Agent.OfflineMoveGoal.X;
					Agent.WorldLocation.Y = Agent.OfflineMoveGoal.Y;
					Agent.OfflineMoveGoal = FVector::ZeroVector;
				}
				else
				{
					const FVector Dir = ToGoal / Dist;
					const float Move = FMath::Min(Speed * DeltaTime, Dist);
					Agent.WorldLocation += Dir * Move;
					Agent.SpawnYawDegrees = Dir.Rotation().Yaw;
				}
			}

			if (Graph
				&& bIsOffMap
				&& Agent.Presence == EBTZContinuumPresence::Offline
				&& Agent.HealthRatio > KINDA_SMALL_NUMBER
				&& Agent.InterMapTravelRemainingSec <= KINDA_SMALL_NUMBER
				&& Agent.TargetZoneId <= 0
				&& Agent.OfflineZoneTravelRemainingSec <= KINDA_SMALL_NUMBER
				&& Agent.OfflineMoveGoal.IsNearlyZero()
				&& (Agent.SquadId == 0 || Agent.SquadRole == EBTZBotSquadRole::Leader))
			{
				FName TargetMapId = NAME_None;
				float TravelCostSec = 0.f;
				if (TryPickInterMapMigrationTarget(Agent, *Graph, TargetMapId, TravelCostSec) && TargetMapId.IsValid())
				{
					const FName OriginMapId = Agent.CurrentMapId;
					Agent.InterMapTravelOriginMapId = OriginMapId;
					Agent.InterMapTravelDestinationMapId = TargetMapId;
					Agent.InterMapTravelRemainingSec = TravelCostSec;
					Agent.InterMapTravelTotalSec = TravelCostSec;
					Agent.PendingTravelSpawnZoneId = -1;
					Agent.CurrentZoneId = 0;
					Agent.TargetZoneId = 0;
					Agent.OfflineZoneTravelRemainingSec = 0.f;
					Agent.OfflineZoneTravelTotalSec = 0.f;
					Agent.OfflineZoneTravelOrigin = FVector::ZeroVector;
					Agent.OfflineZoneTravelArrivalLocation = FVector::ZeroVector;
					Agent.OfflineMoveGoal = FVector::ZeroVector;

					if (TravelCostSec <= KINDA_SMALL_NUMBER)
					{
						Agent.CurrentMapId = TargetMapId;
						Agent.InterMapTravelOriginMapId = NAME_None;
						Agent.InterMapTravelDestinationMapId = NAME_None;
					}

					if (Agent.SquadId != 0)
					{
						for (FBTZContinuumAgentSaveData& SquadMember : Agents)
						{
							if (SquadMember.AgentIdValue == Agent.AgentIdValue
								|| SquadMember.SquadId != Agent.SquadId
								|| SquadMember.Presence == EBTZContinuumPresence::Dead)
							{
								continue;
							}

							SquadMember.InterMapTravelOriginMapId = OriginMapId;
							SquadMember.InterMapTravelDestinationMapId = TargetMapId;
							SquadMember.InterMapTravelRemainingSec = TravelCostSec;
							SquadMember.InterMapTravelTotalSec = TravelCostSec;
							SquadMember.PendingTravelSpawnZoneId = -1;
							SquadMember.CurrentZoneId = 0;
							SquadMember.TargetZoneId = 0;
							SquadMember.OfflineZoneTravelRemainingSec = 0.f;
							SquadMember.OfflineZoneTravelTotalSec = 0.f;
							SquadMember.OfflineZoneTravelOrigin = FVector::ZeroVector;
							SquadMember.OfflineZoneTravelArrivalLocation = FVector::ZeroVector;
							SquadMember.OfflineMoveGoal = FVector::ZeroVector;

							if (TravelCostSec <= KINDA_SMALL_NUMBER)
							{
								SquadMember.CurrentMapId = TargetMapId;
								SquadMember.InterMapTravelOriginMapId = NAME_None;
								SquadMember.InterMapTravelDestinationMapId = NAME_None;
							}
						}
					}
				}
			}

			if (!bIsOffMap || Agent.InterMapTravelRemainingSec <= 0.f)
			{
				if (bIsOffMap
					&& Agent.TargetZoneId > 0
					&& Agent.Presence == EBTZContinuumPresence::Offline
					&& Agent.HealthRatio > KINDA_SMALL_NUMBER
					&& Agent.OfflineZoneTravelRemainingSec > 0.f)
				{
					Agent.OfflineZoneTravelRemainingSec = FMath::Max(0.f, Agent.OfflineZoneTravelRemainingSec - DeltaTime);
					if (Agent.OfflineZoneTravelRemainingSec <= KINDA_SMALL_NUMBER)
					{
						Agent.CurrentZoneId = Agent.TargetZoneId;
						Agent.TargetZoneId = 0;
						Agent.OfflineZoneTravelRemainingSec = 0.f;
						Agent.OfflineZoneTravelTotalSec = 0.f;
						Agent.OfflineZoneTravelOrigin = FVector::ZeroVector;
						Agent.OfflineZoneTravelArrivalLocation = FVector::ZeroVector;
						Agent.OfflineMoveGoal = FVector::ZeroVector;
					}
				}
				continue;
			}

			Agent.InterMapTravelRemainingSec = FMath::Max(0.f, Agent.InterMapTravelRemainingSec - DeltaTime);
			if (Agent.InterMapTravelRemainingSec <= KINDA_SMALL_NUMBER)
			{
				Agent.InterMapTravelRemainingSec = 0.f;
				Agent.InterMapTravelTotalSec = 0.f;
				if (Agent.InterMapTravelDestinationMapId.IsValid())
				{
					Agent.CurrentMapId = Agent.InterMapTravelDestinationMapId;
				}
				Agent.InterMapTravelOriginMapId = NAME_None;
				Agent.InterMapTravelDestinationMapId = NAME_None;
			}
	}

	if (const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get())
	{
		if (Settings->bEnableAnchorRespawn)
		{
			RespawnAccum += DeltaTime;
			if (RespawnAccum >= Settings->AnchorRespawnEvaluationIntervalSec)
			{
				RespawnAccum = 0.f;
				AuthorityEnsureAnchorRespawnsFromWorldGraph();
				// Без TimeSubsystem между картами: 1 eval ≈ IntervalSec wall-clock → game minutes
				// через грубый масштаб 1 wall-sec = 1 game-minute * (не идеально, но offline-only).
				const float GameMinutesDelta = Settings->AnchorRespawnEvaluationIntervalSec;
				FBTZContinuumRespawn::AuthorityEvaluateAll(
					AnchorRespawns,
					GameMinutesDelta,
					nullptr,
					nullptr,
					this,
					*Settings);
			}
		}
	}
}

TStatId UBTZGlobalContinuumSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBTZGlobalContinuumSubsystem, STATGROUP_Tickables);
}

bool UBTZGlobalContinuumSubsystem::IsTickable() const
{
	return true;
}

void UBTZGlobalContinuumSubsystem::AuthorityExportToSaveGame(UBTZContinuumSaveGame& OutSave) const
{
	OutSave.Agents = Agents;
	OutSave.NextAgentId = NextAgentId;
	OutSave.NextSquadId = NextBootstrapSquadId;
	OutSave.AnchorRespawns = AnchorRespawns;
}

float UBTZGlobalContinuumSubsystem::ResolveInterMapTravelCost(const FName FromMapId, const FName ToMapId) const
{
	if (!FromMapId.IsValid() || !ToMapId.IsValid() || FromMapId == ToMapId)
	{
		return 0.f;
	}

	if (const UBTZGlobalWorldGraphAsset* Graph = LoadGlobalWorldGraph())
	{
		for (const FBTZGlobalWorldGraphNode& Node : Graph->Nodes)
		{
			if (Node.MapId != FromMapId)
			{
				continue;
			}

			for (const FBTZGlobalWorldGraphEdge& Edge : Node.Edges)
			{
				if (Edge.TargetMapId == ToMapId)
				{
					return FMath::Max(0.f, Edge.TravelCostSec);
				}
			}
		}
	}

	return 30.f;
}

void UBTZGlobalContinuumSubsystem::CaptureFromWorldContinuum(const UBTZContinuumSubsystem* Continuum)
{
	if (!Continuum)
	{
		return;
	}

	Continuum->AuthorityExportRuntimeSnapshot(Agents, NextAgentId);
	bHasRuntimeSnapshot = Agents.Num() > 0;
	LastKnownActiveMapId = BTZMapDescriptorUtils::ResolveActiveMapId(Continuum->GetWorld());
}

bool UBTZGlobalContinuumSubsystem::RestoreToWorldContinuum(UBTZContinuumSubsystem* Continuum)
{
	if (!Continuum || !bHasRuntimeSnapshot)
	{
		return false;
	}

	Continuum->AuthorityImportRuntimeSnapshot(Agents, NextAgentId);
	LastKnownActiveMapId = BTZMapDescriptorUtils::ResolveActiveMapId(Continuum->GetWorld());
	return true;
}

void UBTZGlobalContinuumSubsystem::SetLastKnownActiveMapId(const FName MapId)
{
	LastKnownActiveMapId = MapId;
}

namespace
{
	EBTZFactionId ResolvePopulationFaction(const EBTZPopulationFactionChoice Choice, FRandomStream& Rng)
	{
		switch (Choice)
		{
		case EBTZPopulationFactionChoice::Neutral: return EBTZFactionId::Neutral;
		case EBTZPopulationFactionChoice::Bandits: return EBTZFactionId::Bandits;
		case EBTZPopulationFactionChoice::Military: return EBTZFactionId::Military;
		case EBTZPopulationFactionChoice::Duty: return EBTZFactionId::Duty;
		case EBTZPopulationFactionChoice::Civilians: return EBTZFactionId::Civilians;
		case EBTZPopulationFactionChoice::Wildlife: return EBTZFactionId::Wildlife;
		case EBTZPopulationFactionChoice::Mutants: return EBTZFactionId::Mutants;
		case EBTZPopulationFactionChoice::Random:
		default:
		{
			static const EBTZFactionId Options[] = {
				EBTZFactionId::Bandits,
				EBTZFactionId::Military,
				EBTZFactionId::Duty,
				EBTZFactionId::Civilians,
				EBTZFactionId::Neutral,
			};
			return Options[Rng.RandRange(0, UE_ARRAY_COUNT(Options) - 1)];
		}
		}
	}

	EBTZBotRank ResolvePopulationRank(const EBTZPopulationRankChoice Choice, FRandomStream& Rng)
	{
		switch (Choice)
		{
		case EBTZPopulationRankChoice::Recruit: return EBTZBotRank::Recruit;
		case EBTZPopulationRankChoice::Regular: return EBTZBotRank::Regular;
		case EBTZPopulationRankChoice::Veteran: return EBTZBotRank::Veteran;
		case EBTZPopulationRankChoice::Elite: return EBTZBotRank::Elite;
		case EBTZPopulationRankChoice::Random:
		default:
		{
			static const EBTZBotRank Options[] = {
				EBTZBotRank::Recruit,
				EBTZBotRank::Regular,
				EBTZBotRank::Veteran,
				EBTZBotRank::Elite,
			};
			return Options[Rng.RandRange(0, UE_ARRAY_COUNT(Options) - 1)];
		}
		}
	}

	EBTZBotLongTermGoal ResolvePopulationGoal(const EBTZPopulationGoalChoice Choice, FRandomStream& Rng)
	{
		switch (Choice)
		{
		case EBTZPopulationGoalChoice::None: return EBTZBotLongTermGoal::None;
		case EBTZPopulationGoalChoice::Money: return EBTZBotLongTermGoal::Money;
		case EBTZPopulationGoalChoice::RevealZone: return EBTZBotLongTermGoal::RevealZone;
		case EBTZPopulationGoalChoice::Migration: return EBTZBotLongTermGoal::Migration;
		case EBTZPopulationGoalChoice::Trade: return EBTZBotLongTermGoal::Trade;
		case EBTZPopulationGoalChoice::KillTarget: return EBTZBotLongTermGoal::KillTarget;
		case EBTZPopulationGoalChoice::Survive: return EBTZBotLongTermGoal::Survive;
		case EBTZPopulationGoalChoice::Random:
		default:
		{
			static const EBTZBotLongTermGoal Options[] = {
				EBTZBotLongTermGoal::Money,
				EBTZBotLongTermGoal::RevealZone,
				EBTZBotLongTermGoal::Migration,
				EBTZBotLongTermGoal::Trade,
				EBTZBotLongTermGoal::KillTarget,
				EBTZBotLongTermGoal::Survive,
			};
			return Options[Rng.RandRange(0, UE_ARRAY_COUNT(Options) - 1)];
		}
		}
	}

	EBTZBotSquadRole ResolvePopulationRole(const EBTZPopulationRoleChoice Choice, FRandomStream& Rng)
	{
		switch (Choice)
		{
		case EBTZPopulationRoleChoice::Leader: return EBTZBotSquadRole::Leader;
		case EBTZPopulationRoleChoice::Assault: return EBTZBotSquadRole::Assault;
		case EBTZPopulationRoleChoice::Sniper: return EBTZBotSquadRole::Sniper;
		case EBTZPopulationRoleChoice::Support: return EBTZBotSquadRole::Support;
		case EBTZPopulationRoleChoice::Heavy: return EBTZBotSquadRole::Heavy;
		case EBTZPopulationRoleChoice::Medic: return EBTZBotSquadRole::Medic;
		case EBTZPopulationRoleChoice::Engineer: return EBTZBotSquadRole::Engineer;
		case EBTZPopulationRoleChoice::Random:
		default:
		{
			static const EBTZBotSquadRole Options[] = {
				EBTZBotSquadRole::Assault,
				EBTZBotSquadRole::Sniper,
				EBTZBotSquadRole::Support,
				EBTZBotSquadRole::Heavy,
				EBTZBotSquadRole::Medic,
				EBTZBotSquadRole::Engineer,
			};
			return Options[Rng.RandRange(0, UE_ARRAY_COUNT(Options) - 1)];
		}
		}
	}
}

bool UBTZGlobalContinuumSubsystem::AuthorityBootstrapPopulationFromGraph(const bool bOnlyIfEmpty)
{
	if (bOnlyIfEmpty && (bHasRuntimeSnapshot || Agents.Num() > 0))
	{
		return false;
	}

	const UBTZGlobalWorldGraphAsset* Graph = LoadGlobalWorldGraph();
	if (!Graph)
	{
		return false;
	}

	Agents.Reset();

	for (const FBTZGlobalWorldGraphNode& Node : Graph->Nodes)
	{
		if (!Node.MapId.IsValid() || Node.Population.Num() == 0)
		{
			continue;
		}

		const int32 Capacity = FMath::Max(0, Node.BotCapacity);
		int32 SpawnedSquadsOnNode = 0;

		for (int32 SquadIndex = 0; SquadIndex < Node.Population.Num(); ++SquadIndex)
		{
			if (Capacity > 0 && SpawnedSquadsOnNode >= Capacity)
			{
				break;
			}

			const FBTZGlobalPopulationSquadSeed& SquadSeed = Node.Population[SquadIndex];
			if (SquadSeed.Members.Num() == 0 || SquadSeed.SpawnAnchorId <= 0)
			{
				continue;
			}

			const bool bUseSquad = SquadSeed.Members.Num() > 1;
			const int32 SquadId = bUseSquad ? NextBootstrapSquadId++ : 0;
			const int32 BaseSeed =
				SquadSeed.SquadRandomSeed != 0
					? SquadSeed.SquadRandomSeed
					: (HashCombine(GetTypeHash(Node.MapId), SquadIndex * 73856093) ^ (SquadId * 19349663));
			FRandomStream SquadRng(BaseSeed);

			const EBTZFactionId FactionId = ResolvePopulationFaction(SquadSeed.Faction, SquadRng);
			const EBTZBotRank BotRank = ResolvePopulationRank(SquadSeed.BotRank, SquadRng);
			const EBTZBotLongTermGoal Goal = ResolvePopulationGoal(SquadSeed.InitialLongTermGoal, SquadRng);

			bool bHasLeader = false;
			for (const FBTZGlobalPopulationMemberSeed& Entry : SquadSeed.Members)
			{
				if (Entry.Role == EBTZPopulationRoleChoice::Leader)
				{
					bHasLeader = true;
					break;
				}
			}

			for (int32 MemberIndex = 0; MemberIndex < SquadSeed.Members.Num(); ++MemberIndex)
			{
				const FBTZGlobalPopulationMemberSeed& Entry = SquadSeed.Members[MemberIndex];
				FRandomStream MemberRng(BaseSeed ^ ((MemberIndex + 1) * 83492791));

				EBTZBotSquadRole Role = ResolvePopulationRole(Entry.Role, MemberRng);
				if (!bHasLeader && bUseSquad && MemberIndex == 0)
				{
					Role = EBTZBotSquadRole::Leader;
				}

				FBTZContinuumAgentSaveData Agent;
				Agent.AgentIdValue = NextAgentId++;
				Agent.Presence = EBTZContinuumPresence::Offline;
				Agent.CurrentMapId = Node.MapId;
				// Координаты подтянутся с ABTZContinuumAnchor при регистрации карты.
				Agent.WorldLocation = Entry.RelativeLocation;
				Agent.SpawnYawDegrees = 0.f;
				Agent.bResolveLocationFromAnchor = true;
				Agent.BotClassPath = Entry.BotClass
					? Entry.BotClass->GetPathName()
					: ABTZBotCharacter::StaticClass()->GetPathName();
				Agent.bApplyLoadoutOnSpawn = true;
				Agent.FactionId = FactionId;
				Agent.SpeciesId = EBTZSpeciesId::Human;
				if (Entry.BotClass)
				{
					if (const ABTZBotCharacter* CDO = Entry.BotClass->GetDefaultObject<ABTZBotCharacter>())
					{
						Agent.SpeciesId = CDO->Species;
					}
				}
				Agent.BotRank = BotRank;
				Agent.LoadoutRandomSeed = BaseSeed + MemberIndex;
				Agent.SpawnLongTermGoal = Goal;
				Agent.ActiveLongTermGoal = Goal;
				Agent.SquadId = SquadId;
				Agent.SquadRole = Role;
				Agent.HealthRatio = 1.f;
				Agent.bFollowsSquadLongTermGoal = bUseSquad;
				Agent.AnchorId = SquadSeed.SpawnAnchorId;
				Agents.Add(Agent);
			}

			++SpawnedSquadsOnNode;
		}
	}

	bHasRuntimeSnapshot = Agents.Num() > 0;
	AuthorityEnsureAnchorRespawnsFromWorldGraph();
	return bHasRuntimeSnapshot;
}

void UBTZGlobalContinuumSubsystem::ClearRuntimeSnapshot()
{
	LastKnownActiveMapId = NAME_None;
	bHasRuntimeSnapshot = false;
	NextAgentId = 1;
	NextBootstrapSquadId = 1;
	RuntimeSimulationSeconds = 0.0;
	RespawnAccum = 0.f;
	Agents.Reset();
	AnchorRespawns.Reset();
}

bool UBTZGlobalContinuumSubsystem::CanMapAcceptIncomingNonStorySquad(const FName MapId) const
{
	if (!MapId.IsValid())
	{
		return true;
	}

	const int32 Capacity = GetMapBotCapacity(MapId);
	if (Capacity <= 0)
	{
		return true;
	}

	return CountOccupyingNonStorySquads(MapId) < Capacity;
}

int32 UBTZGlobalContinuumSubsystem::CountOccupyingNonStorySquads(const FName MapId) const
{
	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const UWorld* World = GI->GetWorld())
		{
			if (const UBTZContinuumSubsystem* Local = World->GetSubsystem<UBTZContinuumSubsystem>())
			{
				return Local->CountOccupyingNonStorySquadsOnMap(MapId);
			}
		}
	}

	if (!MapId.IsValid())
	{
		return 0;
	}

	TSet<int32> SeenSquadIds;
	int32 Count = 0;
	for (const FBTZContinuumAgentSaveData& Agent : Agents)
	{
		if (Agent.Presence == EBTZContinuumPresence::Dead
			|| Agent.HealthRatio <= KINDA_SMALL_NUMBER
			|| Agent.bStoryCritical)
		{
			continue;
		}

		const bool bInbound =
			Agent.InterMapTravelRemainingSec > KINDA_SMALL_NUMBER
			&& Agent.InterMapTravelDestinationMapId == MapId;
		const bool bOnMap =
			Agent.InterMapTravelRemainingSec <= KINDA_SMALL_NUMBER
			&& Agent.CurrentMapId == MapId;
		if (!bInbound && !bOnMap)
		{
			continue;
		}

		if (Agent.SquadId != 0)
		{
			if (SeenSquadIds.Contains(Agent.SquadId))
			{
				continue;
			}
			SeenSquadIds.Add(Agent.SquadId);
		}
		++Count;
	}
	return Count;
}

int32 UBTZGlobalContinuumSubsystem::AuthorityAllocateSquadId()
{
	return NextBootstrapSquadId++;
}

void UBTZGlobalContinuumSubsystem::AuthoritySetNextSquadId(const int32 InNextSquadId)
{
	NextBootstrapSquadId = FMath::Max(1, InNextSquadId);
}

void UBTZGlobalContinuumSubsystem::AuthorityUpsertAnchorRespawnFromAnchor(
	ABTZContinuumAnchor* Anchor,
	const FName MapId)
{
	if (!Anchor || Anchor->GetAnchorId() <= 0 || !MapId.IsValid())
	{
		return;
	}

	FBTZContinuumAnchorRespawnRuntime* Found = nullptr;
	for (FBTZContinuumAnchorRespawnRuntime& Runtime : AnchorRespawns)
	{
		if (Runtime.MapId == MapId && Runtime.AnchorId == Anchor->GetAnchorId())
		{
			Found = &Runtime;
			break;
		}
	}

	const bool bNew = Found == nullptr;
	if (bNew)
	{
		Found = &AnchorRespawns.AddDefaulted_GetRef();
	}

	FBTZContinuumRespawn::UpsertRuntimeFromAnchor(*Found, *Anchor, MapId);
	FBTZContinuumRespawn::ApplyPermanentControlFromChoices(
		*Found,
		Anchor->PermanentControllingFaction,
		Anchor->PermanentControllingSpecies);
	if (bNew && !Found->bControlLocked)
	{
		FBTZContinuumRespawn::ApplyInitialControlFromChoices(
			*Found,
			Anchor->InitialControllingFaction,
			Anchor->InitialControllingSpecies);
	}
	FBTZContinuumRespawn::UpdateControlFromSaveAgents(*Found, Agents);
	Anchor->ControllingFaction = Found->ControllingFaction;
	Anchor->ControllingSpecies = Found->ControllingSpecies;
	Anchor->bRespawnContested = Found->bContested;
}

void UBTZGlobalContinuumSubsystem::AuthorityEnsureAnchorRespawnsFromWorldGraph()
{
	const UBTZGlobalWorldGraphAsset* Graph = LoadGlobalWorldGraph();
	if (!Graph)
	{
		return;
	}

	for (const FBTZGlobalWorldGraphNode& Node : Graph->Nodes)
	{
		if (!Node.MapId.IsValid())
		{
			continue;
		}

		for (const FBTZGlobalWorldGraphAnchorRespawn& GraphRespawn : Node.AnchorRespawns)
		{
			if (GraphRespawn.AnchorId <= 0)
			{
				continue;
			}

			FBTZContinuumAnchorRespawnRuntime* Found = nullptr;
			for (FBTZContinuumAnchorRespawnRuntime& Runtime : AnchorRespawns)
			{
				if (Runtime.MapId == Node.MapId && Runtime.AnchorId == GraphRespawn.AnchorId)
				{
					Found = &Runtime;
					break;
				}
			}

			if (!Found)
			{
				Found = &AnchorRespawns.AddDefaulted_GetRef();
				FBTZContinuumRespawn::UpsertRuntimeFromWorldGraph(*Found, GraphRespawn, Node.MapId);
				FBTZContinuumRespawn::ApplyPermanentControlFromChoices(
					*Found,
					GraphRespawn.PermanentControllingFaction,
					GraphRespawn.PermanentControllingSpecies);
				if (!Found->bControlLocked)
				{
					FBTZContinuumRespawn::ApplyInitialControlFromChoices(
						*Found,
						GraphRespawn.InitialControllingFaction,
						GraphRespawn.InitialControllingSpecies);
				}
			}
			else if (!Found->bEnableRespawn && GraphRespawn.bEnableRespawn && Found->Entries.Num() == 0)
			{
				FBTZContinuumRespawn::UpsertRuntimeFromWorldGraph(*Found, GraphRespawn, Node.MapId);
				FBTZContinuumRespawn::ApplyPermanentControlFromChoices(
					*Found,
					GraphRespawn.PermanentControllingFaction,
					GraphRespawn.PermanentControllingSpecies);
				if (!Found->bControlLocked
					&& Found->ControllingFaction == EBTZFactionId::None
					&& Found->ControllingSpecies == EBTZSpeciesId::None
					&& !Found->bContested)
				{
					FBTZContinuumRespawn::ApplyInitialControlFromChoices(
						*Found,
						GraphRespawn.InitialControllingFaction,
						GraphRespawn.InitialControllingSpecies);
				}
			}
			else
			{
				FBTZContinuumRespawn::ApplyPermanentControlFromChoices(
					*Found,
					GraphRespawn.PermanentControllingFaction,
					GraphRespawn.PermanentControllingSpecies);
			}
		}
	}
}

void UBTZGlobalContinuumSubsystem::AuthoritySpawnRespawnSquadRecords(
	const FName MapId,
	const int32 AnchorId,
	const int32 ZoneId,
	const FVector& AnchorLocation,
	const float AnchorYawDegrees,
	const int32 SquadId,
	const UBTZContinuumRespawnSquadDefinition& Def,
	const TArray<FBTZSquadManualSpawnEntry>& Members,
	const FBTZContinuumRespawnResolvedIdentity& Identity)
{
	const bool bUseSquad = Members.Num() > 1;
	const int32 BaseSeed =
		Def.SquadRandomSeed != 0
			? Def.SquadRandomSeed
			: (HashCombine(GetTypeHash(MapId), AnchorId * 73856093) ^ (SquadId * 19349663));

	for (int32 MemberIndex = 0; MemberIndex < Members.Num(); ++MemberIndex)
	{
		const FBTZSquadManualSpawnEntry& Entry = Members[MemberIndex];
		FBTZContinuumAgentSaveData Agent;
		Agent.AgentIdValue = NextAgentId++;
		Agent.Presence = EBTZContinuumPresence::Offline;
		Agent.CurrentMapId = MapId;
		Agent.WorldLocation = AnchorLocation + Entry.RelativeLocation;
		Agent.SpawnYawDegrees = AnchorYawDegrees;
		Agent.bResolveLocationFromAnchor = false;
		Agent.BotClassPath = Entry.BotClass
			? Entry.BotClass->GetPathName()
			: (Def.BotClass ? Def.BotClass->GetPathName() : ABTZBotCharacter::StaticClass()->GetPathName());
		Agent.bApplyLoadoutOnSpawn = Def.bApplyLoadoutOnSpawn;
		Agent.FactionId = Identity.FactionId;
		Agent.SpeciesId = Identity.SpeciesId;
		if (Entry.BotClass && Def.Species == EBTZRespawnSpeciesChoice::FromBotClass)
		{
			if (const ABTZBotCharacter* CDO = Entry.BotClass->GetDefaultObject<ABTZBotCharacter>())
			{
				Agent.SpeciesId = CDO->Species;
			}
		}
		Agent.BotRank = Identity.BotRank;
		Agent.LoadoutRandomSeed = BaseSeed + MemberIndex;
		Agent.SpawnLongTermGoal = Identity.LongTermGoal;
		Agent.ActiveLongTermGoal = Identity.LongTermGoal;
		Agent.SquadId = bUseSquad ? SquadId : 0;
		Agent.SquadRole = Entry.Role;
		Agent.HealthRatio = 1.f;
		Agent.bFollowsSquadLongTermGoal = bUseSquad;
		Agent.AnchorId = AnchorId;
		Agent.CurrentZoneId = ZoneId;
		Agent.bStoryCritical = false;
		Agents.Add(Agent);
	}

	bHasRuntimeSnapshot = Agents.Num() > 0;
}

