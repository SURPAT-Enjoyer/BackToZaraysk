#include "BTZContinuumSubsystem.h"

#include "BTZContinuumAnchor.h"
#include "BTZGlobalContinuumSubsystem.h"
#include "BTZContinuumOfflineCombat.h"
#include "BTZContinuumOfflineEconomy.h"
#include "BackToZaraysk/AI/Economy/BTZBotQuestSubsystem.h"
#include "BTZContinuumOfflineTrade.h"
#include "BTZContinuumAnchorMotivation.h"
#include "BTZContinuumOfflineStep.h"
#include "BTZContinuumRespawn.h"
#include "BTZContinuumRespawnSquadDefinition.h"
#include "BTZContinuumSettings.h"
#include "BTZContinuumPersistence.h"
#include "BTZContinuumSaveGame.h"
#include "BTZContinuumZoneGraph.h"
#include "BTZContinuumZoneGraphV2.h"
#include "BTZContinuumZonePortal.h"
#include "BTZContinuumZoneNode.h"
#include "BackToZaraysk/AI/Continuum/Jobs/BTZContinuumJobAssignment.h"
#include "BackToZaraysk/AI/Continuum/Jobs/BTZContinuumJobPoint.h"
#include "BackToZaraysk/AI/Continuum/Jobs/BTZContinuumJobPathNode.h"
#include "BackToZaraysk/AI/BTZBotJobComponent.h"
#include "BackToZaraysk/AI/BTZAIController.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "Animation/AnimMontage.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BackToZaraysk/AI/Economy/BTZBotTradeComponent.h"
#include "BackToZaraysk/AI/Behavior/BTZBotBehaviorApplicator.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquad.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadBehaviorApplicator.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadAwareness.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadMemberComponent.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadTypes.h"
#include "BackToZaraysk/Health/BTZHealthComponent.h"
#include "BackToZaraysk/Inventory/LootSearch/BTZLootSearchSubsystem.h"
#include "BackToZaraysk/Narrative/Components/BTZNarrativeParticipantComponent.h"
#include "BackToZaraysk/Travel/BTZMapDescriptor.h"
#include "BackToZaraysk/Travel/BTZTravelSpawnZone.h"
#include "BackToZaraysk/Time/BTZTimeSubsystem.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Hearing.h"
#include "Perception/AISense_Sight.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "Components/CapsuleComponent.h"
#include "CollisionQueryParams.h"
#include "BackToZaraysk/Health/BTZHealthComponent.h"

namespace
{
	int32 GNextContinuumAgentId = 1;

	void SetNextContinuumAgentId(const int32 NextId)
	{
		GNextContinuumAgentId = FMath::Max(GNextContinuumAgentId, NextId);
	}

	FName GetContinuumCurrentMapId(const UWorld* World)
	{
		return BTZMapDescriptorUtils::ResolveActiveMapId(World);
	}

	bool IsRecordOnCurrentMap(const UWorld* World, const FBTZContinuumAgentRecord& Record)
	{
		return Record.CurrentMapId.IsNone() || Record.CurrentMapId == GetContinuumCurrentMapId(World);
	}

	bool CanRecordMaterializeOnCurrentMap(const UWorld* World, const FBTZContinuumAgentRecord& Record)
	{
		return IsRecordOnCurrentMap(World, Record) && Record.InterMapTravelRemainingSec <= KINDA_SMALL_NUMBER;
	}

	EBTZBotLongTermGoal ResolveRecordGoal(const FBTZContinuumAgentRecord& Record)
	{
		return Record.ActiveLongTermGoal != EBTZBotLongTermGoal::None
			? Record.ActiveLongTermGoal
			: Record.SpawnLongTermGoal;
	}

	float ComputeAnchorSelectScore(
		const ABTZContinuumAnchor& Anchor,
		const FVector& WorldLocation,
		const EBTZBotLongTermGoal Goal,
		const float DistanceBias)
	{
		const float DistCm = FVector::Dist2D(WorldLocation, Anchor.GetAnchorCenter());
		const float DistTerm = DistanceBias / (1.f + DistCm);
		if (Goal == EBTZBotLongTermGoal::None)
		{
			return DistTerm;
		}
		return Anchor.GetGoalValue(Goal) + DistTerm;
	}
}

UBTZContinuumSubsystem* UBTZContinuumSubsystem::Get(const UWorld* World)
{
	return World ? World->GetSubsystem<UBTZContinuumSubsystem>() : nullptr;
}

void UBTZContinuumSubsystem::MarkRuntimeSnapshotDirty()
{
	bRuntimeSnapshotDirty = true;
}

void UBTZContinuumSubsystem::SyncGlobalRuntimeSnapshotIfNeeded()
{
	if (!bRuntimeSnapshotDirty)
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GI = World->GetGameInstance())
		{
			if (UBTZGlobalContinuumSubsystem* Global = GI->GetSubsystem<UBTZGlobalContinuumSubsystem>())
			{
				Global->CaptureFromWorldContinuum(this);
			}
		}
	}

	bRuntimeSnapshotDirty = false;
}

void UBTZContinuumSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	SwitchAccum = 0.f;
	OfflineStepAccum = 0.f;
	OnlineGoalsAccum = 0.f;
	AnchorMotivationAccum = 0.f;
	JobAssignAccum = 0.f;
	RespawnAccum = 0.f;
	OfflineStepCursor = 0;

	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GI = World->GetGameInstance())
		{
			if (UBTZGlobalContinuumSubsystem* Global = GI->GetSubsystem<UBTZGlobalContinuumSubsystem>())
			{
				Global->RestoreToWorldContinuum(this);
			}
		}
	}

	bRuntimeSnapshotDirty = false;
}

void UBTZContinuumSubsystem::Deinitialize()
{
	if (const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get())
	{
		UWorld* World = GetWorld();
		const bool bCanPersist =
			Settings->bAutoSaveContinuumOnWorldTearDown
			&& World
			&& World->GetAuthGameMode()
			&& World->GetNetMode() != NM_Client;
		if (bCanPersist)
		{
			AuthoritySaveContinuum(Settings->DefaultSaveSlotName, 0);
		}
	}

	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GI = World->GetGameInstance())
		{
			if (UBTZGlobalContinuumSubsystem* Global = GI->GetSubsystem<UBTZGlobalContinuumSubsystem>())
			{
				Global->CaptureFromWorldContinuum(this);
			}
		}
	}

	RegisteredAnchors.Reset();
	RegisteredZoneNodes.Reset();
	RegisteredZonePortals.Reset();
	RegisteredJobPoints.Reset();
	Agents.Reset();
	Super::Deinitialize();
}

void UBTZContinuumSubsystem::RegisterZoneNode(ABTZContinuumZoneNode* ZoneNode)
{
	if (ZoneNode)
	{
		RegisteredZoneNodes.AddUnique(ZoneNode);
	}
}

void UBTZContinuumSubsystem::UnregisterZoneNode(ABTZContinuumZoneNode* ZoneNode)
{
	if (ZoneNode)
	{
		RegisteredZoneNodes.Remove(ZoneNode);
	}
}

void UBTZContinuumSubsystem::RegisterZonePortal(ABTZContinuumZonePortal* ZonePortal)
{
	if (ZonePortal)
	{
		RegisteredZonePortals.AddUnique(ZonePortal);
	}
}

void UBTZContinuumSubsystem::UnregisterZonePortal(ABTZContinuumZonePortal* ZonePortal)
{
	if (ZonePortal)
	{
		RegisteredZonePortals.Remove(ZonePortal);
	}
}

float UBTZContinuumSubsystem::ComputeZoneDynamicThreat(const int32 ZoneId) const
{
	if (ZoneId <= 0)
	{
		return 0.f;
	}

	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	if (!Settings || !Settings->bEnableZoneGraphThreatWeights)
	{
		return 0.f;
	}

	float Threat = 0.f;
	int32 OfflineAgentCount = 0;
	bool bRecentCombat = false;

	for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		const FBTZContinuumAgentRecord& R = Pair.Value;
		if (R.Presence == EBTZContinuumPresence::Dead || R.CurrentZoneId != ZoneId)
		{
			continue;
		}
		if (R.bZoneCombatLooted)
		{
			bRecentCombat = true;
		}
		if (R.Presence == EBTZContinuumPresence::Offline && R.HealthRatio > KINDA_SMALL_NUMBER)
		{
			++OfflineAgentCount;
		}
	}

	Threat += static_cast<float>(FMath::Max(0, OfflineAgentCount - 1)) * Settings->PerHostileOfflineAgentThreat;
	if (bRecentCombat)
	{
		Threat += Settings->RecentZoneCombatThreatBoost;
	}

	return FMath::Clamp(Threat, 0.f, 1.f);
}

ABTZContinuumZoneNode* UBTZContinuumSubsystem::FindZoneNodeById(const int32 ZoneId) const
{
	return FBTZContinuumZoneGraph::FindZoneById(ZoneId, RegisteredZoneNodes);
}

ABTZContinuumZoneNode* UBTZContinuumSubsystem::FindZoneAtWorldLocation(const FVector& WorldLocation) const
{
	return FBTZContinuumZoneGraph::FindZoneAtLocation(WorldLocation, RegisteredZoneNodes);
}

void UBTZContinuumSubsystem::AuthorityResolveAgentZone(FBTZContinuumAgentRecord& Record)
{
	if (ABTZContinuumZoneNode* Zone = FBTZContinuumZoneGraph::FindZoneAtLocation(Record.WorldLocation, RegisteredZoneNodes))
	{
		Record.CurrentZoneId = Zone->GetZoneId();
		if (Record.AnchorId <= 0 && Zone->DefaultAnchorId > 0)
		{
			Record.AnchorId = Zone->DefaultAnchorId;
		}
	}
}

int32 UBTZContinuumSubsystem::GetRegisteredZoneNodeCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<ABTZContinuumZoneNode>& Weak : RegisteredZoneNodes)
	{
		if (Weak.IsValid())
		{
			++Count;
		}
	}
	return Count;
}

void UBTZContinuumSubsystem::AuthorityBeginSquadZoneTravel(
	const int32 SquadId,
	const int32 TargetZoneId,
	const float TravelSec,
	const FVector& ArrivalLocation)
{
	if (SquadId == 0 || TargetZoneId <= 0)
	{
		return;
	}

	for (TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		FBTZContinuumAgentRecord& R = Pair.Value;
		if (R.SquadId == SquadId
			&& R.Presence != EBTZContinuumPresence::Dead
			&& R.TargetZoneId == 0)
		{
			AuthorityClearPendingAnchorTravel(R);
			FBTZContinuumJobAssignment::AuthorityClearJobProgress(R);
			FBTZContinuumZoneGraph::AuthorityBeginTravelToZone(R, TargetZoneId, RegisteredZoneNodes, TravelSec);
			R.OfflineZoneTravelArrivalLocation = ArrivalLocation;
			if (R.Presence == EBTZContinuumPresence::Offline)
			{
				UBTZContinuumOfflineStep::AuthoritySyncHiddenPawnFromRecord(R);
			}
		}
	}
}

void UBTZContinuumSubsystem::TryStartZoneMigration(FBTZContinuumAgentRecord& Record)
{
	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	if (!Settings || !Settings->bEnableZoneGraph || Record.TargetZoneId > 0)
	{
		return;
	}

	if (Record.SquadId != 0 && Record.SquadRole != EBTZBotSquadRole::Leader)
	{
		return;
	}

	const EBTZBotLongTermGoal Goal = Record.ActiveLongTermGoal != EBTZBotLongTermGoal::None
		? Record.ActiveLongTermGoal
		: Record.SpawnLongTermGoal;
	if (Goal != EBTZBotLongTermGoal::RevealZone && Goal != EBTZBotLongTermGoal::Migration)
	{
		return;
	}

	if (Record.CurrentZoneId <= 0)
	{
		AuthorityResolveAgentZone(Record);
	}
	if (Record.CurrentZoneId <= 0)
	{
		return;
	}

	if (FMath::FRand() > Settings->OfflineZoneMigrationChance)
	{
		return;
	}

	int32 TargetZone = 0;
	float TravelSec = 0.f;
	FVector ArrivalLocation = FVector::ZeroVector;

	FBTZContinuumZoneGraphQuery Query;
	Query.Settings = Settings;
	Query.MigrationGoal = Goal;
	Query.GetDynamicThreat = [this](const int32 ZoneId)
	{
		return ComputeZoneDynamicThreat(ZoneId);
	};

	const bool bPicked = FBTZContinuumZoneGraphV2::TryPickMigrationTarget(
		Record,
		RegisteredZoneNodes,
		RegisteredZonePortals,
		Query,
		Settings->bOfflineMigrationPreferRandomNeighbor,
		TargetZone,
		TravelSec,
		ArrivalLocation);

	if (!bPicked)
	{
		return;
	}

	if (Record.SquadId != 0)
	{
		AuthorityBeginSquadZoneTravel(Record.SquadId, TargetZone, TravelSec, ArrivalLocation);
	}
	else
	{
		AuthorityClearPendingAnchorTravel(Record);
		FBTZContinuumJobAssignment::AuthorityClearJobProgress(Record);
		FBTZContinuumZoneGraph::AuthorityBeginTravelToZone(Record, TargetZone, RegisteredZoneNodes, TravelSec);
		Record.OfflineZoneTravelArrivalLocation = ArrivalLocation;
	}
}

void UBTZContinuumSubsystem::AuthorityClearPendingAnchorTravel(FBTZContinuumAgentRecord& Record)
{
	Record.PendingAnchorTravelId = 0;
}

void UBTZContinuumSubsystem::AuthorityBeginSoloAnchorTravel(
	FBTZContinuumAgentRecord& Record,
	const int32 TargetAnchorId,
	const FVector& Destination)
{
	if (TargetAnchorId <= 0 || Destination.IsNearlyZero())
	{
		return;
	}

	Record.PendingAnchorTravelId = TargetAnchorId;
	Record.OfflineMoveGoal = Destination;
	FBTZContinuumJobAssignment::AuthorityClearJobProgress(Record);
	if (Record.Presence == EBTZContinuumPresence::Offline)
	{
		UBTZContinuumOfflineStep::AuthoritySyncHiddenPawnFromRecord(Record);
	}
	MarkRuntimeSnapshotDirty();
}

void UBTZContinuumSubsystem::AuthorityBeginSquadAnchorTravel(
	const int32 SquadId,
	const int32 TargetAnchorId,
	const FVector& Destination)
{
	if (SquadId == 0 || TargetAnchorId <= 0 || Destination.IsNearlyZero())
	{
		return;
	}

	for (TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		FBTZContinuumAgentRecord& R = Pair.Value;
		if (R.SquadId != SquadId || R.Presence == EBTZContinuumPresence::Dead)
		{
			continue;
		}

		R.PendingAnchorTravelId = TargetAnchorId;
		R.OfflineMoveGoal = Destination;
		FBTZContinuumJobAssignment::AuthorityClearJobProgress(R);
		if (R.Presence == EBTZContinuumPresence::Offline)
		{
			UBTZContinuumOfflineStep::AuthoritySyncHiddenPawnFromRecord(R);
		}
	}
	MarkRuntimeSnapshotDirty();
}

void UBTZContinuumSubsystem::TryStartDistantAnchorMigration(FBTZContinuumAgentRecord& Record)
{
	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	if (!Settings
		|| !Settings->bEnableAnchorMotivation
		|| !Settings->bEnableDistantAnchorMigration
		|| Record.Presence == EBTZContinuumPresence::Dead
		|| Record.HealthRatio <= KINDA_SMALL_NUMBER
		|| Record.TargetZoneId > 0
		|| Record.PendingAnchorTravelId > 0)
	{
		return;
	}

	if (Record.SquadId != 0 && Record.SquadRole != EBTZBotSquadRole::Leader)
	{
		return;
	}

	const EBTZBotLongTermGoal Goal = Record.ActiveLongTermGoal != EBTZBotLongTermGoal::None
		? Record.ActiveLongTermGoal
		: Record.SpawnLongTermGoal;
	if (Goal == EBTZBotLongTermGoal::None)
	{
		return;
	}

	if (Settings->DistantAnchorMigrationChance < 1.f - KINDA_SMALL_NUMBER
		&& FMath::FRand() > Settings->DistantAnchorMigrationChance)
	{
		return;
	}

	ABTZContinuumAnchor* Best = FindNearestAcceptingAnchor(
		Record.WorldLocation,
		Record.FactionId,
		Record.AgentId.Value,
		Goal,
		Record.SpeciesId);
	if (!Best || Best->GetAnchorId() == Record.AnchorId)
	{
		return;
	}

	// Local rebind covers anchors whose influence already contains the agent.
	if (Best->ContainsLocation2D(Record.WorldLocation))
	{
		return;
	}

	const float DistanceBias = FMath::Max(0.f, Settings->AnchorGoalValueDistanceBias);
	const float BestDistCm = FVector::Dist2D(Record.WorldLocation, Best->GetAnchorCenter());
	const float BestScore = Best->GetGoalValue(Goal) + DistanceBias / (1.f + BestDistCm);

	float CurrentScore = 0.f;
	if (Record.AnchorId > 0)
	{
		if (const ABTZContinuumAnchor* Current = FindAnchorById(Record.AnchorId))
		{
			const float CurrentDistCm = FVector::Dist2D(Record.WorldLocation, Current->GetAnchorCenter());
			CurrentScore = Current->GetGoalValue(Goal) + DistanceBias / (1.f + CurrentDistCm);
		}
	}

	if (BestScore <= CurrentScore + Settings->DistantAnchorMinScoreImprovement)
	{
		return;
	}

	const FVector Destination = Best->GetAnchorCenter();
	if (Record.SquadId != 0)
	{
		AuthorityBeginSquadAnchorTravel(Record.SquadId, Best->GetAnchorId(), Destination);
	}
	else
	{
		AuthorityBeginSoloAnchorTravel(Record, Best->GetAnchorId(), Destination);
	}

	UE_LOG(LogTemp, Verbose,
		TEXT("[Continuum] Distant anchor travel: agent %d squad %d → AnchorId %d (score %.1f → %.1f, goal %d)"),
		Record.AgentId.Value,
		Record.SquadId,
		Best->GetAnchorId(),
		CurrentScore,
		BestScore,
		static_cast<int32>(Goal));
}

bool UBTZContinuumSubsystem::AuthorityTryCompletePendingAnchorTravel(FBTZContinuumAgentRecord& Record)
{
	if (Record.PendingAnchorTravelId <= 0
		|| Record.Presence == EBTZContinuumPresence::Dead
		|| Record.HealthRatio <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	ABTZContinuumAnchor* Target = FindAnchorById(Record.PendingAnchorTravelId);
	if (!Target)
	{
		AuthorityClearPendingAnchorTravel(Record);
		return false;
	}

	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	const float ArrivalCm = Settings ? FMath::Max(25.f, Settings->OfflineArrivalRadiusCm) : 120.f;
	const float DistCm = FVector::Dist2D(Record.WorldLocation, Target->GetAnchorCenter());
	if (!Target->ContainsLocation2D(Record.WorldLocation) && DistCm > ArrivalCm)
	{
		return false;
	}

	const int32 ArrivedAnchorId = Record.PendingAnchorTravelId;
	auto CompleteOne = [this, ArrivedAnchorId, Target, Settings](FBTZContinuumAgentRecord& R)
	{
		if (R.PendingAnchorTravelId != ArrivedAnchorId)
		{
			return;
		}

		AuthorityAssignAgentAnchor(R.AgentId, Target);
		AuthorityClearPendingAnchorTravel(R);
		R.OfflineMoveGoal = FVector::ZeroVector;

		if (Settings)
		{
			UBTZContinuumAnchorMotivation::AuthorityApplyAnchorSuggestedGoal(*this, R, *Target, *Settings);
			if (R.Presence == EBTZContinuumPresence::Offline)
			{
				const EBTZContinuumAnchorJobHint JobHint =
					UBTZContinuumAnchorMotivation::GetEffectiveJobHint(*Target, GetWorld(), *Settings);
				UBTZContinuumOfflineStep::AuthorityInitOfflineState(R, Target, JobHint, this);
			}
		}

		if (ABTZBotCharacter* Bot = R.OnlinePawn.Get())
		{
			if (IsValid(Bot) && !Bot->IsDead() && !Bot->IsContinuumSuspended())
			{
				// Keep online pawn in sync with newly bound camp.
			}
		}
	};

	if (Record.SquadId != 0 && Record.SquadRole == EBTZBotSquadRole::Leader)
	{
		for (TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
		{
			if (Pair.Value.SquadId == Record.SquadId
				&& Pair.Value.Presence != EBTZContinuumPresence::Dead)
			{
				CompleteOne(Pair.Value);
			}
		}
	}
	else
	{
		CompleteOne(Record);
	}

	MarkRuntimeSnapshotDirty();
	return true;
}

FBTZContinuumAgentRecord* UBTZContinuumSubsystem::FindLoadedRecordForSquadMember(
	const int32 SquadId,
	const EBTZBotSquadRole Role,
	const FName CurrentMapId)
{
	if (SquadId == 0)
	{
		return nullptr;
	}

	const FName MapFilter = CurrentMapId.IsNone() ? GetContinuumCurrentMapId(GetWorld()) : CurrentMapId;

	for (TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		FBTZContinuumAgentRecord& R = Pair.Value;
		if (R.SquadId == SquadId
			&& R.SquadRole == Role
			&& R.Presence != EBTZContinuumPresence::Dead
			&& !R.OnlinePawn.IsValid()
			&& (MapFilter.IsNone() || R.CurrentMapId.IsNone() || R.CurrentMapId == MapFilter)
			&& R.InterMapTravelRemainingSec <= KINDA_SMALL_NUMBER)
		{
			return &R;
		}
	}
	return nullptr;
}

bool UBTZContinuumSubsystem::AuthoritySaveContinuum(const FString& SlotName, const int32 UserIndex)
{
	int32 NextId = 0;
	return BTZContinuumPersistence::AuthoritySaveToSlot(this, SlotName, UserIndex, NextId);
}

bool UBTZContinuumSubsystem::AuthorityLoadContinuum(const FString& SlotName, const int32 UserIndex)
{
	int32 NextId = 0;
	return BTZContinuumPersistence::AuthorityLoadFromSlot(this, SlotName, UserIndex, NextId);
}

void UBTZContinuumSubsystem::AuthorityTryLoadDefaultSlot()
{
	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	if (!Settings || !Settings->bRestoreContinuumOnLevelStart)
	{
		return;
	}
	AuthorityLoadContinuum(Settings->DefaultSaveSlotName, 0);
}

void UBTZContinuumSubsystem::AuthorityExportToSaveGame(UBTZContinuumSaveGame& OutSave) const
{
	OutSave.Agents.Reset();
	OutSave.Agents.Reserve(Agents.Num());

	int32 MaxId = 0;
	int32 MaxSquadId = 0;
	for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		FBTZContinuumAgentSaveData SaveData;
		BTZContinuumPersistence::RecordToSaveData(Pair.Value, SaveData);
		OutSave.Agents.Add(SaveData);
		MaxId = FMath::Max(MaxId, Pair.Key);
		MaxSquadId = FMath::Max(MaxSquadId, Pair.Value.SquadId);
	}

	OutSave.NextAgentId = FMath::Max(MaxId + 1, GNextContinuumAgentId);
	OutSave.NextSquadId = FMath::Max(1, MaxSquadId + 1);
	if (UWorld* World = GetWorld())
	{
		OutSave.SavedLevelName = World->GetMapName();
		if (UGameInstance* GI = World->GetGameInstance())
		{
			if (UBTZGlobalContinuumSubsystem* Global = GI->GetSubsystem<UBTZGlobalContinuumSubsystem>())
			{
				OutSave.AnchorRespawns = Global->GetAnchorRespawnRuntimes();
				OutSave.NextSquadId = FMath::Max(OutSave.NextSquadId, Global->GetNextSquadId());
			}
		}
	}

	if (UBTZLootSearchSubsystem* LootSearch = UBTZLootSearchSubsystem::Get(GetWorld()))
	{
		LootSearch->AuthorityExportToSaveData(OutSave.LootSearchRecords, 0);
	}
}

void UBTZContinuumSubsystem::AuthorityExportRuntimeSnapshot(
	TArray<FBTZContinuumAgentSaveData>& OutAgents,
	int32& OutNextAgentId) const
{
	OutAgents.Reset();
	OutAgents.Reserve(Agents.Num());

	int32 MaxId = 0;
	for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		FBTZContinuumAgentSaveData SaveData;
		BTZContinuumPersistence::RecordToSaveData(Pair.Value, SaveData);
		OutAgents.Add(SaveData);
		MaxId = FMath::Max(MaxId, Pair.Key);
	}

	OutNextAgentId = FMath::Max(MaxId + 1, GNextContinuumAgentId);
}

void UBTZContinuumSubsystem::AuthorityImportFromSaveGame(const UBTZContinuumSaveGame& InSave)
{
	Agents.Reset();
	for (const FBTZContinuumAgentSaveData& SaveData : InSave.Agents)
	{
		if (SaveData.AgentIdValue <= 0)
		{
			continue;
		}
		FBTZContinuumAgentRecord Record;
		BTZContinuumPersistence::SaveDataToRecord(SaveData, Record);
		if (Record.CurrentMapId.IsNone())
		{
			Record.CurrentMapId = GetContinuumCurrentMapId(GetWorld());
		}
		if (Record.Presence == EBTZContinuumPresence::Online && !Record.OnlinePawn.IsValid())
		{
			Record.Presence = EBTZContinuumPresence::Offline;
		}
		Agents.Add(SaveData.AgentIdValue, Record);
	}
	SetNextContinuumAgentId(InSave.NextAgentId);
	MarkRuntimeSnapshotDirty();

	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GI = World->GetGameInstance())
		{
			if (UBTZGlobalContinuumSubsystem* Global = GI->GetSubsystem<UBTZGlobalContinuumSubsystem>())
			{
				TArray<FBTZContinuumAnchorRespawnRuntime>& Runtimes = Global->GetAnchorRespawnRuntimesMutable();
				Runtimes = InSave.AnchorRespawns;
				Global->AuthoritySetNextSquadId(InSave.NextSquadId);
				Global->AuthorityEnsureAnchorRespawnsFromWorldGraph();
			}
		}
	}

	if (UBTZLootSearchSubsystem* LootSearch = UBTZLootSearchSubsystem::Get(GetWorld()))
	{
		LootSearch->AuthorityImportFromSaveData(InSave.LootSearchRecords, 0);
	}

	SyncGlobalRuntimeSnapshotIfNeeded();
}

void UBTZContinuumSubsystem::AuthorityImportRuntimeSnapshot(
	const TArray<FBTZContinuumAgentSaveData>& InAgents,
	const int32 InNextAgentId)
{
	Agents.Reset();
	const FName ActiveMapId = GetContinuumCurrentMapId(GetWorld());
	for (const FBTZContinuumAgentSaveData& SaveData : InAgents)
	{
		if (SaveData.AgentIdValue <= 0)
		{
			continue;
		}

		FBTZContinuumAgentRecord Record;
		BTZContinuumPersistence::SaveDataToRecord(SaveData, Record);
		if (Record.CurrentMapId.IsNone())
		{
			Record.CurrentMapId = ActiveMapId;
		}
		// Inter-map timer keeps counting from departure (Capture/Restore).
		// Do not force-complete inbound travel just because the player loaded the destination.
		if (Record.Presence == EBTZContinuumPresence::Online)
		{
			Record.Presence = EBTZContinuumPresence::Offline;
		}
		Record.OnlinePawn = nullptr;
		Agents.Add(SaveData.AgentIdValue, Record);
	}

	SetNextContinuumAgentId(InNextAgentId);
	bRuntimeSnapshotDirty = false;
}

void UBTZContinuumSubsystem::RegisterAnchor(ABTZContinuumAnchor* Anchor)
{
	if (!Anchor)
	{
		return;
	}
	RegisteredAnchors.AddUnique(Anchor);

	const int32 AnchorId = Anchor->GetAnchorId();
	if (AnchorId <= 0)
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GI = World->GetGameInstance())
		{
			if (UBTZGlobalContinuumSubsystem* Global = GI->GetSubsystem<UBTZGlobalContinuumSubsystem>())
			{
				Global->AuthorityUpsertAnchorRespawnFromAnchor(Anchor, GetContinuumCurrentMapId(World));
			}
		}
	}

	const FVector AnchorLoc = Anchor->GetActorLocation();
	const float AnchorYaw = Anchor->GetActorRotation().Yaw;
	for (TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		FBTZContinuumAgentRecord& Record = Pair.Value;
		if (Record.AnchorId != AnchorId || !Record.bResolveLocationFromAnchor)
		{
			continue;
		}

		const FVector RelativeOffset = Record.WorldLocation;
		Record.WorldLocation = AnchorLoc + RelativeOffset;
		Record.SpawnYawDegrees = AnchorYaw;
		Record.BoundAnchor = Anchor;
		Record.bResolveLocationFromAnchor = false;
		MarkRuntimeSnapshotDirty();
	}
	SyncGlobalRuntimeSnapshotIfNeeded();
}

void UBTZContinuumSubsystem::UnregisterAnchor(ABTZContinuumAnchor* Anchor)
{
	if (!Anchor)
	{
		return;
	}
	RegisteredAnchors.Remove(Anchor);
}

void UBTZContinuumSubsystem::RegisterJobPoint(ABTZContinuumJobPoint* JobPoint)
{
	if (JobPoint)
	{
		RegisteredJobPoints.AddUnique(JobPoint);
	}
}

void UBTZContinuumSubsystem::UnregisterJobPoint(ABTZContinuumJobPoint* JobPoint)
{
	if (JobPoint)
	{
		RegisteredJobPoints.Remove(JobPoint);
	}
}

bool UBTZContinuumSubsystem::HasJobPointsForAnchor(const int32 AnchorId) const
{
	if (AnchorId <= 0)
	{
		return false;
	}
	for (const TWeakObjectPtr<ABTZContinuumJobPoint>& Weak : RegisteredJobPoints)
	{
		if (const ABTZContinuumJobPoint* Job = Weak.Get())
		{
			if (Job->GetAnchorId() == AnchorId && Job->IsAssignable())
			{
				return true;
			}
		}
	}
	return false;
}

ABTZContinuumJobPoint* UBTZContinuumSubsystem::FindJobPointById(const FName JobId) const
{
	if (JobId.IsNone())
	{
		return nullptr;
	}
	for (const TWeakObjectPtr<ABTZContinuumJobPoint>& Weak : RegisteredJobPoints)
	{
		if (ABTZContinuumJobPoint* Job = Weak.Get())
		{
			if (Job->GetJobId() == JobId)
			{
				return Job;
			}
		}
	}
	return nullptr;
}

int32 UBTZContinuumSubsystem::CountWorkersOnJob(const FName JobId, const int32 IgnoreAgentId) const
{
	if (!JobId.IsValid())
	{
		return 0;
	}
	int32 Count = 0;
	for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		if (Pair.Key == IgnoreAgentId)
		{
			continue;
		}
		if (Pair.Value.AssignedJobId == JobId
			&& Pair.Value.Presence != EBTZContinuumPresence::Dead
			&& Pair.Value.HealthRatio > KINDA_SMALL_NUMBER)
		{
			++Count;
		}
	}
	return Count;
}

void UBTZContinuumSubsystem::AuthorityReleaseJob(const FBTZContinuumAgentId AgentId)
{
	if (FBTZContinuumAgentRecord* Record = FindMutableAgentRecord(AgentId))
	{
		FBTZContinuumJobAssignment::AuthorityClearJobProgress(*Record);
		OnlineJobMontageKeys.Remove(AgentId.Value);
		MarkRuntimeSnapshotDirty();
	}
}

void UBTZContinuumSubsystem::AuthorityNotifyJobInterrupted(const FBTZContinuumAgentId AgentId)
{
	if (FBTZContinuumAgentRecord* Record = FindMutableAgentRecord(AgentId))
	{
		if (Record->AssignedJobId.IsValid())
		{
			Record->bJobInterrupted = true;
			MarkRuntimeSnapshotDirty();
		}
	}
}

void UBTZContinuumSubsystem::AuthorityTryResumeOrReassignJob(const FBTZContinuumAgentId AgentId)
{
	FBTZContinuumAgentRecord* Record = FindMutableAgentRecord(AgentId);
	if (!Record || Record->Presence == EBTZContinuumPresence::Dead)
	{
		return;
	}

	Record->bJobInterrupted = false;

	if (Record->AssignedJobId.IsValid())
	{
		if (ABTZContinuumJobPoint* Job = FindJobPointById(Record->AssignedJobId))
		{
			if (FBTZContinuumJobAssignment::CanAgentKeepJob(*this, *Record, *Job, true))
			{
				MarkRuntimeSnapshotDirty();
				return;
			}
		}
	}

	FBTZContinuumJobAssignment::AuthorityClearJobProgress(*Record);
	if (ABTZContinuumJobPoint* Best = FBTZContinuumJobAssignment::FindBestJobForAgent(*this, *Record))
	{
		FBTZContinuumJobAssignment::AuthorityAssignJob(*this, *Record, *Best);
	}
	MarkRuntimeSnapshotDirty();
}

bool UBTZContinuumSubsystem::GetAssignedJobDestinationForBot(
	const ABTZBotCharacter* Bot,
	FVector& OutLocation,
	float* OutFacingYaw) const
{
	OutLocation = FVector::ZeroVector;
	if (!Bot)
	{
		return false;
	}
	FBTZContinuumAgentRecord Record;
	if (!TryGetAgentRecord(Bot->GetContinuumAgentId(), Record) || !Record.AssignedJobId.IsValid())
	{
		return false;
	}
	float Yaw = 0.f;
	if (!FBTZContinuumJobAssignment::TryGetJobDestination(*this, Record, OutLocation, Yaw))
	{
		return false;
	}
	if (OutFacingYaw)
	{
		*OutFacingYaw = Yaw;
	}
	return true;
}

UAnimMontage* UBTZContinuumSubsystem::ResolveAssignedJobMontageForBot(const ABTZBotCharacter* Bot) const
{
	if (!Bot)
	{
		return nullptr;
	}
	FBTZContinuumAgentRecord Record;
	if (!TryGetAgentRecord(Bot->GetContinuumAgentId(), Record)
		|| Record.AssignedJobId.IsNone()
		|| !Record.bJobEnteredWork)
	{
		return nullptr;
	}
	ABTZContinuumJobPoint* Job = FindJobPointById(Record.AssignedJobId);
	if (!Job)
	{
		return nullptr;
	}
	if (!Job->IsPathMode())
	{
		return Job->WorkMontage.LoadSynchronous();
	}
	if (ABTZContinuumJobPathNode* Node = FBTZContinuumJobAssignment::FindPathNodeById(*Job, Record.JobPathNodeId))
	{
		return Node->NodeMontage.LoadSynchronous();
	}
	return nullptr;
}

float UBTZContinuumSubsystem::GetAssignedJobMoveAcceptanceForBot(const ABTZBotCharacter* Bot) const
{
	if (!Bot)
	{
		return 0.f;
	}
	FBTZContinuumAgentRecord Record;
	if (!TryGetAgentRecord(Bot->GetContinuumAgentId(), Record) || Record.AssignedJobId.IsNone())
	{
		return 0.f;
	}
	// Slightly tighter than Continuum arrival so MoveTo finishes inside the work radius.
	const float Arrival = FBTZContinuumJobAssignment::ResolveArrivalRadiusCm(*this, Record);
	return FMath::Max(15.f, Arrival * 0.85f);
}

bool UBTZContinuumSubsystem::TryEnrichJobFromAssignedJobPoint(const ABTZBotCharacter* Bot, FBTZBotJob& InOutJob)
{
	if (!Bot || Bot->IsContinuumSuspended())
	{
		return false;
	}

	FBTZContinuumAgentRecord* Record = FindMutableAgentRecord(Bot->GetContinuumAgentId());
	if (!Record || !Record->AssignedJobId.IsValid())
	{
		return false;
	}

	ABTZContinuumJobPoint* Job = FindJobPointById(Record->AssignedJobId);
	if (!Job)
	{
		return false;
	}

	FVector Dest;
	float Yaw = 0.f;
	if (!FBTZContinuumJobAssignment::TryGetJobDestination(*this, *Record, Dest, Yaw))
	{
		return false;
	}

	switch (Job->WorkType)
	{
	case EBTZContinuumJobWorkType::Rest:
	case EBTZContinuumJobWorkType::Idle:
	case EBTZContinuumJobWorkType::Trade:
	case EBTZContinuumJobWorkType::Guard:
		InOutJob.Type = EBTZBotJobType::RestIdle;
		break;
	case EBTZContinuumJobWorkType::Loot:
		InOutJob.Type = EBTZBotJobType::LootWorld;
		break;
	case EBTZContinuumJobWorkType::Patrol:
	default:
		InOutJob.Type = EBTZBotJobType::PatrolIdle;
		break;
	}
	InOutJob.TargetLocation = Dest;
	InOutJob.TargetActor = nullptr;
	return true;
}

void UBTZContinuumSubsystem::EvaluateJobAssignment()
{
	UWorld* World = GetWorld();
	if (!World || RegisteredJobPoints.Num() == 0)
	{
		return;
	}

	float GameMinutesDelta = 0.f;
	if (UBTZTimeSubsystem* Time = UBTZTimeSubsystem::Get(World))
	{
		Time->EnsureInitialized();
		const float DayLen = FMath::Max(1.f, Time->GetDayLengthSec());
		const float Interval = FMath::Max(0.25f, UBTZContinuumSettings::Get()
			? UBTZContinuumSettings::Get()->AnchorMotivationEvaluationIntervalSec
			: 2.f);
		GameMinutesDelta = (Interval * Time->GetTimeScale() / DayLen) * (24.f * 60.f);
	}

	TArray<int32> LivingIds;
	LivingIds.Reserve(Agents.Num());
	for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		if (Pair.Value.Presence != EBTZContinuumPresence::Dead
			&& Pair.Value.HealthRatio > KINDA_SMALL_NUMBER
			&& CanRecordMaterializeOnCurrentMap(World, Pair.Value)
			&& Pair.Value.PendingAnchorTravelId <= 0
			&& Pair.Value.TargetZoneId <= 0
			&& !Pair.Value.bJobInterrupted)
		{
			LivingIds.Add(Pair.Key);
		}
	}

	if (LivingIds.Num() == 0)
	{
		return;
	}

	const int32 Count = LivingIds.Num();
	for (int32 i = 0; i < Count; ++i)
	{
		const int32 Idx = (JobAssignCursor + i) % LivingIds.Num();
		FBTZContinuumAgentRecord* Record = Agents.Find(LivingIds[Idx]);
		if (!Record)
		{
			continue;
		}

		if (Record->AssignedJobId.IsValid())
		{
			Record->JobTimeAccumGameMinutes += GameMinutesDelta;
			if (ABTZContinuumJobPoint* Job = FindJobPointById(Record->AssignedJobId))
			{
				if (FBTZContinuumJobAssignment::CanAgentKeepJob(*this, *Record, *Job, false))
				{
					continue;
				}
			}
			FBTZContinuumJobAssignment::AuthorityClearJobProgress(*Record);
		}

		if (!HasJobPointsForAnchor(Record->AnchorId))
		{
			continue;
		}

		if (ABTZContinuumJobPoint* Best = FBTZContinuumJobAssignment::FindBestJobForAgent(*this, *Record))
		{
			FBTZContinuumJobAssignment::AuthorityAssignJob(*this, *Record, *Best);
		}
	}

	JobAssignCursor = (JobAssignCursor + Count) % FMath::Max(1, LivingIds.Num());
	MarkRuntimeSnapshotDirty();
}

void UBTZContinuumSubsystem::AuthorityStepAssignedJob(
	FBTZContinuumAgentRecord& Record,
	const float DeltaSec,
	const bool bArrived)
{
	FBTZContinuumJobAssignment::AdvanceJobProgress(*this, Record, DeltaSec, bArrived);
}

void UBTZContinuumSubsystem::AuthorityTickOnlineAssignedJob(ABTZBotCharacter* Bot, const float DeltaSec)
{
	if (!Bot || Bot->IsContinuumSuspended() || DeltaSec <= 0.f)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World || !World->GetAuthGameMode())
	{
		return;
	}

	FBTZContinuumAgentRecord* Record = FindMutableAgentRecord(Bot->GetContinuumAgentId());
	if (!Record || Record->AssignedJobId.IsNone() || Record->bJobInterrupted)
	{
		return;
	}

	FVector Dest;
	float FacingYaw = 0.f;
	if (!FBTZContinuumJobAssignment::TryGetJobDestination(*this, *Record, Dest, FacingYaw))
	{
		return;
	}

	const bool bWasEntered = Record->bJobEnteredWork;
	const FName PrevPathNodeId = Record->JobPathNodeId;
	const int32 PrevLookIndex = Record->JobPathLookIndex;

	const float ArrivalDistCm = FBTZContinuumJobAssignment::ResolveArrivalRadiusCm(*this, *Record);
	// 2D: Job Point / path nodes sit on the floor; bot location is capsule center (Z ~ half-height).
	const bool bArrived = FVector::DistSquared2D(Bot->GetActorLocation(), Dest) <= FMath::Square(ArrivalDistCm);
	AuthorityStepAssignedJob(*Record, DeltaSec, bArrived);

	const bool bPhaseChanged = (bWasEntered != Record->bJobEnteredWork)
		|| (PrevPathNodeId != Record->JobPathNodeId)
		|| (PrevLookIndex != Record->JobPathLookIndex);
	if (bPhaseChanged)
	{
		if (ABTZAIController* AIC = Cast<ABTZAIController>(Bot->GetController()))
		{
			AIC->AuthorityRequestContinuumJobMove();
		}
		else if (UBTZBotJobComponent* JobComp = Bot->FindComponentByClass<UBTZBotJobComponent>())
		{
			JobComp->AuthorityRefreshJobNow();
		}
	}

	if (!Record->bJobEnteredWork)
	{
		OnlineJobMontageKeys.Remove(Record->AgentId.Value);
		if (UCharacterMovementComponent* Move = Bot->GetCharacterMovement())
		{
			Move->bOrientRotationToMovement = true;
		}
		return;
	}

	// After entry, path goal may switch to first node — wait until there for montage/facing.
	if (!FBTZContinuumJobAssignment::TryGetJobDestination(*this, *Record, Dest, FacingYaw))
	{
		return;
	}
	const float WorkArrivalCm = FBTZContinuumJobAssignment::ResolveArrivalRadiusCm(*this, *Record);
	if (FVector::DistSquared2D(Bot->GetActorLocation(), Dest) > FMath::Square(WorkArrivalCm))
	{
		OnlineJobMontageKeys.Remove(Record->AgentId.Value);
		if (UCharacterMovementComponent* Move = Bot->GetCharacterMovement())
		{
			Move->bOrientRotationToMovement = true;
		}
		return;
	}

	// Face Job Point arrow / look arrow while stationed.
	{
		const FRotator FaceRot(0.f, FacingYaw, 0.f);
		Bot->SetActorRotation(FaceRot);
		if (ABTZAIController* AIC = Cast<ABTZAIController>(Bot->GetController()))
		{
			AIC->SetControlRotation(FaceRot);
			const FVector Focus = Bot->GetActorLocation() + FaceRot.Vector() * 250.f;
			AIC->SetFocalPoint(Focus, EAIFocusPriority::Gameplay);
		}
		if (UCharacterMovementComponent* Move = Bot->GetCharacterMovement())
		{
			Move->bOrientRotationToMovement = false;
		}
	}

	UAnimMontage* Montage = ResolveAssignedJobMontageForBot(Bot);
	if (!Montage)
	{
		return;
	}

	const FName MontageKey = FName(*FString::Printf(
		TEXT("%s|%s|%d"),
		*Record->AssignedJobId.ToString(),
		*Record->JobPathNodeId.ToString(),
		Record->JobPathLookIndex));
	if (const FName* Prev = OnlineJobMontageKeys.Find(Record->AgentId.Value))
	{
		if (*Prev == MontageKey)
		{
			return;
		}
	}

	Bot->PlayAnimMontage(Montage);
	OnlineJobMontageKeys.Add(Record->AgentId.Value, MontageKey);
}

ABTZContinuumAnchor* UBTZContinuumSubsystem::FindAnchorById(const int32 AnchorId) const
{
	if (AnchorId <= 0)
	{
		return nullptr;
	}
	for (const TWeakObjectPtr<ABTZContinuumAnchor>& Weak : RegisteredAnchors)
	{
		if (const ABTZContinuumAnchor* A = Weak.Get())
		{
			if (A->GetAnchorId() == AnchorId)
			{
				return const_cast<ABTZContinuumAnchor*>(A);
			}
		}
	}
	return nullptr;
}

int32 UBTZContinuumSubsystem::CountAgentsAtAnchor(const int32 AnchorId) const
{
	if (AnchorId <= 0)
	{
		return 0;
	}
	int32 Count = 0;
	for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		if (Pair.Value.AnchorId == AnchorId && Pair.Value.Presence != EBTZContinuumPresence::Dead)
		{
			++Count;
		}
	}
	return Count;
}

void UBTZContinuumSubsystem::AuthorityAssignAgentAnchor(const FBTZContinuumAgentId AgentId, const int32 AnchorId)
{
	if (!AgentId.IsValid() || AnchorId <= 0)
	{
		return;
	}
	if (FBTZContinuumAgentRecord* Record = Agents.Find(AgentId.Value))
	{
		Record->AnchorId = AnchorId;
		if (ABTZContinuumAnchor* Anchor = FindAnchorById(AnchorId))
		{
			Record->BoundAnchor = Anchor;
		}
	}
}

void UBTZContinuumSubsystem::AuthorityAssignAgentAnchor(const FBTZContinuumAgentId AgentId, ABTZContinuumAnchor* Anchor)
{
	if (!AgentId.IsValid() || !Anchor)
	{
		return;
	}

	FBTZContinuumAgentRecord* Record = Agents.Find(AgentId.Value);
	if (!Record)
	{
		return;
	}

	Record->BoundAnchor = Anchor;
	if (Anchor->GetAnchorId() > 0)
	{
		Record->AnchorId = Anchor->GetAnchorId();
	}
}

ABTZContinuumAnchor* UBTZContinuumSubsystem::ResolveAnchorForAgent(const ABTZBotCharacter* Bot) const
{
	if (!Bot)
	{
		return nullptr;
	}

	const FBTZContinuumAgentId AgentId = Bot->GetContinuumAgentId();
	FBTZContinuumAgentRecord RecordCopy;
	const FBTZContinuumAgentRecord* Record = nullptr;
	if (AgentId.IsValid() && TryGetAgentRecord(AgentId, RecordCopy))
	{
		Record = &RecordCopy;
	}

	if (Record && Record->BoundAnchor.IsValid())
	{
		return Record->BoundAnchor.Get();
	}

	if (Record && Record->AnchorId > 0)
	{
		if (ABTZContinuumAnchor* Anchor = FindAnchorById(Record->AnchorId))
		{
			return Anchor;
		}
	}

	const FVector Loc = Bot->GetActorLocation();
	const EBTZFactionId Faction = Bot->GetFactionId();
	const EBTZSpeciesId Species = Bot->GetSpeciesId();
	const EBTZBotLongTermGoal Goal = Record ? ResolveRecordGoal(*Record) : EBTZBotLongTermGoal::None;

	ABTZContinuumAnchor* Best = FindBestAnchorAtLocation(
		Loc,
		Faction,
		AgentId.IsValid() ? AgentId.Value : 0,
		Goal,
		Species);
	if (!Best)
	{
		Best = FindNearestAcceptingAnchor(
			Loc,
			Faction,
			AgentId.IsValid() ? AgentId.Value : 0,
			Goal,
			Species);
	}

	return Best;
}

void UBTZContinuumSubsystem::AuthoritySetAgentLastTradeTime(
	const FBTZContinuumAgentId AgentId,
	const double TimeSeconds)
{
	if (!AgentId.IsValid())
	{
		return;
	}
	if (FBTZContinuumAgentRecord* Record = Agents.Find(AgentId.Value))
	{
		Record->LastTradeTimeSeconds = TimeSeconds;
	}
}

ABTZContinuumAnchor* UBTZContinuumSubsystem::FindBestAnchorAtLocation(
	const FVector& WorldLocation,
	const EBTZFactionId FactionId,
	const int32 IgnoreAgentIdForOccupancy,
	const EBTZBotLongTermGoal Goal,
	const EBTZSpeciesId SpeciesId) const
{
	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	const float DistanceBias = Settings ? FMath::Max(0.f, Settings->AnchorGoalValueDistanceBias) : 1000.f;

	ABTZContinuumAnchor* Best = nullptr;
	float BestScore = -TNumericLimits<float>::Max();

	for (const TWeakObjectPtr<ABTZContinuumAnchor>& Weak : RegisteredAnchors)
	{
		ABTZContinuumAnchor* Anchor = Weak.Get();
		if (!Anchor || !Anchor->AcceptsOccupant(FactionId, SpeciesId))
		{
			continue;
		}
		if (!Anchor->ContainsLocation2D(WorldLocation))
		{
			continue;
		}
		if (Anchor->MaxOccupants > 0)
		{
			int32 Occupants = CountAgentsAtAnchor(Anchor->GetAnchorId());
			if (IgnoreAgentIdForOccupancy > 0)
			{
				if (const FBTZContinuumAgentRecord* Self = Agents.Find(IgnoreAgentIdForOccupancy))
				{
					if (Self->AnchorId == Anchor->GetAnchorId())
					{
						--Occupants;
					}
				}
			}
			if (Occupants >= Anchor->MaxOccupants)
			{
				continue;
			}
		}

		const float Score = ComputeAnchorSelectScore(*Anchor, WorldLocation, Goal, DistanceBias);
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Anchor;
		}
	}

	return Best;
}

ABTZContinuumAnchor* UBTZContinuumSubsystem::FindNearestAcceptingAnchor(
	const FVector& WorldLocation,
	const EBTZFactionId FactionId,
	const int32 IgnoreAgentIdForOccupancy,
	const EBTZBotLongTermGoal Goal,
	const EBTZSpeciesId SpeciesId) const
{
	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	const float DistanceBias = Settings ? FMath::Max(0.f, Settings->AnchorGoalValueDistanceBias) : 1000.f;

	ABTZContinuumAnchor* Best = nullptr;
	float BestScore = -TNumericLimits<float>::Max();

	for (const TWeakObjectPtr<ABTZContinuumAnchor>& Weak : RegisteredAnchors)
	{
		ABTZContinuumAnchor* Anchor = Weak.Get();
		if (!Anchor || !Anchor->AcceptsOccupant(FactionId, SpeciesId))
		{
			continue;
		}
		if (Anchor->MaxOccupants > 0)
		{
			int32 Occupants = CountAgentsAtAnchor(Anchor->GetAnchorId());
			if (IgnoreAgentIdForOccupancy > 0)
			{
				if (const FBTZContinuumAgentRecord* Self = Agents.Find(IgnoreAgentIdForOccupancy))
				{
					if (Self->AnchorId == Anchor->GetAnchorId())
					{
						--Occupants;
					}
				}
			}
			if (Occupants >= Anchor->MaxOccupants)
			{
				continue;
			}
		}

		const float Score = ComputeAnchorSelectScore(*Anchor, WorldLocation, Goal, DistanceBias);
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Anchor;
		}
	}

	return Best;
}

void UBTZContinuumSubsystem::AuthorityBindAgentToBestAnchor(ABTZBotCharacter* Bot)
{
	if (!Bot || !Bot->HasAuthority())
	{
		return;
	}

	const FBTZContinuumAgentId AgentId = Bot->GetContinuumAgentId();
	if (!AgentId.IsValid())
	{
		return;
	}

	EBTZBotLongTermGoal Goal = EBTZBotLongTermGoal::None;
	if (const FBTZContinuumAgentRecord* Record = Agents.Find(AgentId.Value))
	{
		Goal = ResolveRecordGoal(*Record);
	}

	ABTZContinuumAnchor* Best = FindBestAnchorAtLocation(
		Bot->GetActorLocation(),
		Bot->GetFactionId(),
		AgentId.Value,
		Goal,
		Bot->GetSpeciesId());
	// After inter-map travel bots often spawn outside InfluenceRadius — still bind nearest camp.
	if (!Best)
	{
		Best = FindNearestAcceptingAnchor(
			Bot->GetActorLocation(),
			Bot->GetFactionId(),
			AgentId.Value,
			Goal,
			Bot->GetSpeciesId());
	}
	if (!Best)
	{
		return;
	}

	AuthorityAssignAgentAnchor(AgentId, Best);

	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	if (FBTZContinuumAgentRecord* Record = Agents.Find(AgentId.Value))
	{
		if (Settings)
		{
			UBTZContinuumAnchorMotivation::AuthorityApplyAnchorSuggestedGoal(*this, *Record, *Best, *Settings);
		}
	}
}

void UBTZContinuumSubsystem::AuthorityAdvanceAgentPatrolPoint(const FBTZContinuumAgentId AgentId)
{
	if (!AgentId.IsValid())
	{
		return;
	}

	FBTZContinuumAgentRecord* Record = Agents.Find(AgentId.Value);
	if (!Record)
	{
		return;
	}

	ABTZContinuumAnchor* Anchor = FindAnchorById(Record->AnchorId);
	if (!Anchor || Anchor->PatrolPoints.Num() <= 0)
	{
		return;
	}

	Record->OfflinePatrolPointIndex = (Record->OfflinePatrolPointIndex + 1) % Anchor->PatrolPoints.Num();
}

bool UBTZContinuumSubsystem::GetPatrolDestinationForBot(const ABTZBotCharacter* Bot, FVector& OutLocation) const
{
	if (!Bot || Bot->IsContinuumSuspended())
	{
		return false;
	}

	float FacingYaw = 0.f;
	if (GetAssignedJobDestinationForBot(Bot, OutLocation, &FacingYaw))
	{
		return true;
	}

	FBTZContinuumAgentRecord RecordCopy;
	const FBTZContinuumAgentRecord* Record = nullptr;
	if (const FBTZContinuumAgentId AgentId = Bot->GetContinuumAgentId(); AgentId.IsValid())
	{
		if (TryGetAgentRecord(AgentId, RecordCopy))
		{
			Record = &RecordCopy;
			if (RecordCopy.PendingAnchorTravelId > 0 || RecordCopy.TargetZoneId > 0)
			{
				return false;
			}
			if (HasJobPointsForAnchor(RecordCopy.AnchorId))
			{
				// Jobs own this anchor — no legacy patrol until assigned.
				return false;
			}
		}
	}

	const ABTZContinuumAnchor* Anchor = ResolveAnchorForAgent(Bot);
	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	if (!Anchor || !Settings)
	{
		return false;
	}

	const EBTZContinuumAnchorJobHint EffectiveHint =
		UBTZContinuumAnchorMotivation::GetEffectiveJobHint(*Anchor, GetWorld(), *Settings);
	if (EffectiveHint == EBTZContinuumAnchorJobHint::None)
	{
		return false;
	}

	const bool bHasPatrolRoute = Anchor->PatrolPoints.Num() > 0 || Anchor->PatrolRadiusCm > 50.f;
	if (EffectiveHint != EBTZContinuumAnchorJobHint::Patrol && !bHasPatrolRoute)
	{
		return false;
	}

	const FBTZContinuumAgentId AgentId = Bot->GetContinuumAgentId();
	const int32 Seed = AgentId.IsValid() ? AgentId.Value * 17 + static_cast<int32>(GetWorld()->GetTimeSeconds()) : 0;
	if (Anchor->PatrolPoints.Num() > 0)
	{
		const int32 Idx = FMath::Clamp(
			Record ? Record->OfflinePatrolPointIndex : 0,
			0,
			Anchor->PatrolPoints.Num() - 1);
		OutLocation = Anchor->GetPatrolPointWorldLocation(Anchor->PatrolPoints[Idx]);
	}
	else
	{
		OutLocation = Anchor->PickPatrolDestination(Seed);
	}

	return !OutLocation.IsNearlyZero();
}

bool UBTZContinuumSubsystem::GetZoneMigrationDestinationForBot(
	const ABTZBotCharacter* Bot,
	FVector& OutLocation) const
{
	if (!Bot || Bot->IsContinuumSuspended())
	{
		return false;
	}

	const FBTZContinuumAgentId AgentId = Bot->GetContinuumAgentId();
	if (!AgentId.IsValid())
	{
		return false;
	}

	FBTZContinuumAgentRecord RecordCopy;
	if (!TryGetAgentRecord(AgentId, RecordCopy) || RecordCopy.TargetZoneId <= 0)
	{
		return false;
	}

	if (RecordCopy.SquadId != 0 && RecordCopy.SquadRole != EBTZBotSquadRole::Leader)
	{
		return false;
	}

	const ABTZContinuumZoneNode* Dest = FindZoneNodeById(RecordCopy.TargetZoneId);
	if (!Dest)
	{
		return false;
	}

	OutLocation = Dest->GetZoneCenter();
	return !OutLocation.IsNearlyZero();
}

bool UBTZContinuumSubsystem::GetAnchorMigrationDestinationForBot(
	const ABTZBotCharacter* Bot,
	FVector& OutLocation) const
{
	if (!Bot || Bot->IsContinuumSuspended())
	{
		return false;
	}

	const FBTZContinuumAgentId AgentId = Bot->GetContinuumAgentId();
	if (!AgentId.IsValid())
	{
		return false;
	}

	FBTZContinuumAgentRecord RecordCopy;
	if (!TryGetAgentRecord(AgentId, RecordCopy) || RecordCopy.PendingAnchorTravelId <= 0)
	{
		return false;
	}

	if (RecordCopy.SquadId != 0 && RecordCopy.SquadRole != EBTZBotSquadRole::Leader)
	{
		return false;
	}

	const ABTZContinuumAnchor* Dest = FindAnchorById(RecordCopy.PendingAnchorTravelId);
	if (!Dest)
	{
		return false;
	}

	OutLocation = Dest->GetAnchorCenter();
	return !OutLocation.IsNearlyZero();
}

bool UBTZContinuumSubsystem::IsAgentMigratingZone(const FBTZContinuumAgentId AgentId) const
{
	FBTZContinuumAgentRecord Record;
	return AgentId.IsValid() && TryGetAgentRecord(AgentId, Record) && Record.TargetZoneId > 0;
}

bool UBTZContinuumSubsystem::IsAgentMigratingToAnchor(const FBTZContinuumAgentId AgentId) const
{
	FBTZContinuumAgentRecord Record;
	return AgentId.IsValid() && TryGetAgentRecord(AgentId, Record) && Record.PendingAnchorTravelId > 0;
}

void UBTZContinuumSubsystem::AuthorityCompleteOnlineZoneTravel(const FBTZContinuumAgentId AgentId)
{
	if (!AgentId.IsValid())
	{
		return;
	}

	FBTZContinuumAgentRecord* Record = Agents.Find(AgentId.Value);
	if (!Record || Record->Presence != EBTZContinuumPresence::Online || Record->TargetZoneId <= 0)
	{
		return;
	}

	const int32 ArrivedZoneId = Record->TargetZoneId;
	const ABTZContinuumZoneNode* Dest = FindZoneNodeById(ArrivedZoneId);
	if (!Dest)
	{
		Record->TargetZoneId = 0;
		return;
	}

	const bool bLeader = Record->SquadRole == EBTZBotSquadRole::Leader || Record->SquadId == 0;
	if (!bLeader)
	{
		return;
	}

	auto CompleteRecordArrival = [this, ArrivedZoneId, Dest](FBTZContinuumAgentRecord& R)
	{
		R.CurrentZoneId = ArrivedZoneId;
		R.TargetZoneId = 0;
		R.OfflineZoneTravelRemainingSec = 0.f;
		R.OfflineZoneTravelTotalSec = 0.f;
		R.OfflineZoneTravelOrigin = FVector::ZeroVector;
		R.OfflineMoveGoal = FVector::ZeroVector;

		UBTZBotQuestSubsystem::AuthorityNotifyBotReachedZone(R, ArrivedZoneId);

		if (Dest->DefaultAnchorId > 0)
		{
			R.AnchorId = Dest->DefaultAnchorId;
			if (ABTZContinuumAnchor* Anchor = FindAnchorById(Dest->DefaultAnchorId))
			{
				R.BoundAnchor = Anchor;
				if (const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get())
				{
					UBTZContinuumAnchorMotivation::AuthorityApplyAnchorSuggestedGoal(
						*this, R, *Anchor, *Settings);
				}
			}
		}
	};

	CompleteRecordArrival(*Record);

	if (ABTZBotCharacter* LeaderBot = Record->OnlinePawn.Get())
	{
		FVector ArrivalLoc = !Record->OfflineZoneTravelArrivalLocation.IsNearlyZero()
			? Record->OfflineZoneTravelArrivalLocation
			: Dest->GetZoneCenter();
		AuthorityTeleportBotToStandingLocation(LeaderBot, ArrivalLoc);
		Record->WorldLocation = LeaderBot->GetActorLocation();
		Record->OfflineZoneTravelArrivalLocation = FVector::ZeroVector;
	}

	if (Record->SquadId != 0)
	{
		for (TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
		{
			FBTZContinuumAgentRecord& Member = Pair.Value;
			if (Member.SquadId != Record->SquadId
				|| Member.Presence != EBTZContinuumPresence::Online
				|| Member.TargetZoneId != ArrivedZoneId)
			{
				continue;
			}

			CompleteRecordArrival(Member);
			if (ABTZBotCharacter* MemberBot = Member.OnlinePawn.Get())
			{
				FVector SlotGoal = Record->WorldLocation;
				if (UBTZBotSquadMemberComponent* MC = MemberBot->GetSquadMemberComponent())
				{
					if (ABTZBotSquad* Squad = MC->GetSquad())
					{
						FVector ComputedSlot;
						if (UBTZBotSquadAwareness::ComputeFollowSlotGoal(MemberBot, Squad, ComputedSlot))
						{
							SlotGoal = ComputedSlot;
						}
					}
				}
				AuthorityTeleportBotToStandingLocation(MemberBot, SlotGoal);
				Member.WorldLocation = MemberBot->GetActorLocation();
			}
		}
	}
}

bool UBTZContinuumSubsystem::TryEnrichJobFromAnchor(
	const ABTZBotCharacter* Bot,
	FBTZBotJob& InOutJob,
	const EBTZBotLongTermGoal Goal)
{
	if (!Bot || Bot->IsContinuumSuspended())
	{
		return false;
	}

	const FBTZContinuumAgentId AgentId = Bot->GetContinuumAgentId();
	FBTZContinuumAgentRecord* MutableRecord = AgentId.IsValid() ? Agents.Find(AgentId.Value) : nullptr;
	ABTZContinuumAnchor* Anchor = ResolveAnchorForAgent(Bot);

	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	if (!Anchor || !Settings)
	{
		return false;
	}

	// Hybrid: Job Points on this anchor fully own work assignment.
	if (HasJobPointsForAnchor(Anchor->GetAnchorId()))
	{
		return TryEnrichJobFromAssignedJobPoint(Bot, InOutJob);
	}

	const EBTZContinuumAnchorJobHint EffectiveHint =
		UBTZContinuumAnchorMotivation::GetEffectiveJobHint(*Anchor, GetWorld(), *Settings);
	if (EffectiveHint == EBTZContinuumAnchorJobHint::None)
	{
		return false;
	}

	if (const UBTZBotTradeComponent* TradeComponent = Bot->FindComponentByClass<UBTZBotTradeComponent>())
	{
		if (!TradeComponent->IsStoryCriticalBot()
			&& Anchor->HasTradeVendor()
			&& (EffectiveHint == EBTZContinuumAnchorJobHint::Trade || TradeComponent->WantsToVisitTrader()))
		{
			if (InOutJob.Type == EBTZBotJobType::PatrolIdle || InOutJob.Type == EBTZBotJobType::RestIdle)
			{
				InOutJob.Type = EBTZBotJobType::RestIdle;
				if (AActor* Vendor = Anchor->ResolveVendorActor())
				{
					InOutJob.TargetLocation = Vendor->GetActorLocation();
				}
				else
				{
					InOutJob.TargetLocation = Anchor->GetAnchorCenter();
				}
				return true;
			}
		}
	}

	const int32 Seed = AgentId.IsValid() ? AgentId.Value * 17 + static_cast<int32>(GetWorld()->GetTimeSeconds()) : 0;

	switch (EffectiveHint)
	{
	case EBTZContinuumAnchorJobHint::Rest:
	case EBTZContinuumAnchorJobHint::Trade:
		if (InOutJob.Type == EBTZBotJobType::PatrolIdle)
		{
			InOutJob.Type = EBTZBotJobType::RestIdle;
			InOutJob.TargetLocation = Anchor->GetAnchorCenter();
			return true;
		}
		break;
	case EBTZContinuumAnchorJobHint::Loot:
		if (Goal == EBTZBotLongTermGoal::Money || InOutJob.Type == EBTZBotJobType::LootWorld)
		{
			InOutJob.Type = EBTZBotJobType::LootWorld;
			InOutJob.TargetLocation = Anchor->GetAnchorCenter();
			return true;
		}
		break;
	case EBTZContinuumAnchorJobHint::Patrol:
	default:
		if (InOutJob.Type == EBTZBotJobType::PatrolIdle || InOutJob.Type == EBTZBotJobType::RestIdle)
		{
			InOutJob.Type = EBTZBotJobType::PatrolIdle;
			if (Anchor->PatrolPoints.Num() > 0)
			{
				const int32 Idx = FMath::Clamp(
					MutableRecord ? MutableRecord->OfflinePatrolPointIndex : 0,
					0,
					Anchor->PatrolPoints.Num() - 1);
				InOutJob.TargetLocation = Anchor->GetPatrolPointWorldLocation(Anchor->PatrolPoints[Idx]);
			}
			else
			{
				InOutJob.TargetLocation = Anchor->PickPatrolDestination(Seed);
			}
			return true;
		}
		break;
	}

	return false;
}

TStatId UBTZContinuumSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBTZContinuumSubsystem, STATGROUP_Tickables);
}

bool UBTZContinuumSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UBTZContinuumSubsystem::Tick(const float DeltaTime)
{
	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	if (!Settings)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World || !World->GetAuthGameMode())
	{
		return;
	}

	if (UBTZTimeSubsystem* Time = UBTZTimeSubsystem::Get(World))
	{
		Time->EnsureInitialized();
		const float DayLen = FMath::Max(1.f, Time->GetDayLengthSec());
		const float GameMinutesDelta = (DeltaTime * Time->GetTimeScale() / DayLen) * (24.f * 60.f);
		if (GameMinutesDelta > 0.f)
		{
			for (const TWeakObjectPtr<ABTZContinuumAnchor>& Weak : RegisteredAnchors)
			{
				if (ABTZContinuumAnchor* Anchor = Weak.Get())
				{
					Anchor->AuthorityTickGoalValueRefresh(GameMinutesDelta);
				}
			}
		}
	}

	for (TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		if (Pair.Value.InterMapTravelRemainingSec <= 0.f)
		{
			continue;
		}

		Pair.Value.InterMapTravelRemainingSec = FMath::Max(0.f, Pair.Value.InterMapTravelRemainingSec - DeltaTime);
		if (Pair.Value.InterMapTravelRemainingSec <= KINDA_SMALL_NUMBER)
		{
			Pair.Value.InterMapTravelRemainingSec = 0.f;
			Pair.Value.InterMapTravelTotalSec = 0.f;
			if (Pair.Value.InterMapTravelDestinationMapId.IsValid())
			{
				Pair.Value.CurrentMapId = Pair.Value.InterMapTravelDestinationMapId;
			}
			Pair.Value.InterMapTravelOriginMapId = NAME_None;
			Pair.Value.InterMapTravelDestinationMapId = NAME_None;
			AuthorityApplyPendingTravelSpawnLocation(Pair.Value);
			MarkRuntimeSnapshotDirty();
		}
	}

	// Co-travelers land at TravelSpawnZone; do not wait for OnlineRadius vs origin coords.
	AuthorityMaterializePendingTravelArrivals();

	if (Settings->bEnablePresenceSwitch || Settings->bSpawnDeadAgentCorpses)
	{
		SwitchAccum += DeltaTime;
		if (SwitchAccum >= Settings->SwitchEvaluationIntervalSec)
		{
			SwitchAccum = 0.f;
			if (Settings->bEnablePresenceSwitch)
			{
				EvaluatePresenceSwitch();
			}
			if (Settings->bSpawnDeadAgentCorpses)
			{
				EvaluateDeadCorpsePresence();
			}
		}
	}

	if (Settings->bEnableOfflineSimulation)
	{
		OfflineStepAccum += DeltaTime;
		if (OfflineStepAccum >= Settings->OfflineStepIntervalSec)
		{
			OfflineStepAccum = 0.f;
			EvaluateOffMapInterMapTravel();
			EvaluateOfflineSimulation();
		}
	}

	if (Settings->bEnableZoneGraph)
	{
		OnlineGoalsAccum += DeltaTime;
		if (OnlineGoalsAccum >= Settings->OfflineStepIntervalSec)
		{
			OnlineGoalsAccum = 0.f;
			EvaluateOnlineContinuumGoals();
		}
	}

	if (Settings->bEnableAnchorMotivation)
	{
		AnchorMotivationAccum += DeltaTime;
		if (AnchorMotivationAccum >= Settings->AnchorMotivationEvaluationIntervalSec)
		{
			AnchorMotivationAccum = 0.f;
			EvaluateAnchorMotivation();
			EvaluateJobAssignment();
		}
	}

	if (Settings->bEnableAnchorRespawn)
	{
		RespawnAccum += DeltaTime;
		if (RespawnAccum >= Settings->AnchorRespawnEvaluationIntervalSec)
		{
			RespawnAccum = 0.f;
			EvaluateAnchorRespawn();
		}
	}

	if (Settings->bDrawContinuumDebug)
	{
		TArray<FVector> PlayerFocusLocs;
		if (CollectPlayerFocusLocations(PlayerFocusLocs))
		{
			const float DebugLife = FMath::Max(Settings->SwitchEvaluationIntervalSec, Settings->OfflineStepIntervalSec);
			const float OfflineRadiusCm = Settings->OnlineRadiusCm + Settings->OnlineHysteresisCm;
			for (const FVector& Focus : PlayerFocusLocs)
			{
				DrawDebugSphere(World, Focus, Settings->OnlineRadiusCm, 24, FColor(100, 200, 255, 40), false, DebugLife, 0, 2.f);
				DrawDebugSphere(World, Focus, OfflineRadiusCm, 24, FColor(80, 140, 200, 25), false, DebugLife, 0, 1.f);
			}
		}
		const float DebugLife = FMath::Max(Settings->SwitchEvaluationIntervalSec, Settings->OfflineStepIntervalSec);
		for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
		{
			const FBTZContinuumAgentRecord& R = Pair.Value;
			if (R.Presence == EBTZContinuumPresence::Dead)
			{
				const bool bCorpseVisible = R.OnlinePawn.IsValid();
				const FColor DeadCol = bCorpseVisible ? FColor(180, 80, 80) : FColor(90, 90, 90);
				DrawDebugSphere(World, R.WorldLocation, 55.f, 8, DeadCol, false, DebugLife, 0, 1.5f);
				continue;
			}
			const FColor Col = R.Presence == EBTZContinuumPresence::Online ? FColor::Green : FColor(160, 160, 200);
			DrawDebugSphere(World, R.WorldLocation, 55.f, 8, Col, false, DebugLife, 0, 1.5f);
			if (R.TargetZoneId > 0)
			{
				if (const ABTZContinuumZoneNode* Dest = FindZoneNodeById(R.TargetZoneId))
				{
					DrawDebugLine(World, R.WorldLocation, Dest->GetZoneCenter(), FColor(255, 220, 80), false, DebugLife, 0, 3.f);
				}
			}
			else if (R.Presence == EBTZContinuumPresence::Offline && !R.OfflineMoveGoal.IsNearlyZero())
			{
				DrawDebugLine(World, R.WorldLocation, R.OfflineMoveGoal, FColor(140, 140, 220), false, DebugLife, 0, 2.f);
			}
		}
	}

	// Online bots: Continuum Job Point overlay (AssignedJobId / work type / phase).
	for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		const FBTZContinuumAgentRecord& R = Pair.Value;
		if (R.Presence != EBTZContinuumPresence::Online)
		{
			continue;
		}

		ABTZBotCharacter* Bot = R.OnlinePawn.Get();
		if (!IsValid(Bot) || Bot->IsDead() || Bot->IsContinuumSuspended())
		{
			continue;
		}

		FString JobLabel = TEXT("Job: none");
		FColor JobColor = FColor(160, 160, 160);
		if (!R.AssignedJobId.IsNone())
		{
			JobColor = R.bJobInterrupted ? FColor(255, 160, 60) : FColor(120, 255, 140);
			FString WorkName = TEXT("?");
			FString Phase = R.bJobEnteredWork ? TEXT("work") : TEXT("to entry");
			if (const ABTZContinuumJobPoint* JobPoint = FindJobPointById(R.AssignedJobId))
			{
				WorkName = StaticEnum<EBTZContinuumJobWorkType>()->GetNameStringByValue(
					static_cast<int64>(JobPoint->WorkType));
				WorkName.ReplaceInline(TEXT("EBTZContinuumJobWorkType::"), TEXT(""));
				if (JobPoint->IsPathMode())
				{
					if (!R.bJobEnteredWork)
					{
						Phase = TEXT("to JobPoint");
					}
					else if (!R.JobPathNodeId.IsNone())
					{
						Phase = FString::Printf(TEXT("path:%s"), *R.JobPathNodeId.ToString());
					}
					else
					{
						Phase = TEXT("path");
					}
				}
			}
			if (R.bJobInterrupted)
			{
				Phase = TEXT("interrupted");
			}
			JobLabel = FString::Printf(TEXT("Job: %s [%s] (%s)"),
				*R.AssignedJobId.ToString(),
				*WorkName,
				*Phase);
		}

		const FVector TextLoc = Bot->GetActorLocation() + FVector(0.f, 0.f, 125.f);
		DrawDebugString(World, TextLoc, JobLabel, nullptr, JobColor, 0.f, true, 1.1f);
	}

	// Squad leader overlay: BotJob type + bound Continuum anchor.
	for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		const FBTZContinuumAgentRecord& R = Pair.Value;
		if (R.Presence != EBTZContinuumPresence::Online
			|| R.SquadId == 0
			|| R.SquadRole != EBTZBotSquadRole::Leader)
		{
			continue;
		}

		ABTZBotCharacter* Leader = R.OnlinePawn.Get();
		if (!IsValid(Leader) || Leader->IsDead())
		{
			continue;
		}

		FString JobName = TEXT("None");
		if (const UBTZBotJobComponent* JobComp = Leader->FindComponentByClass<UBTZBotJobComponent>())
		{
			JobName = StaticEnum<EBTZBotJobType>()->GetNameStringByValue(
				static_cast<int64>(JobComp->GetCurrentJob().Type));
			JobName.ReplaceInline(TEXT("EBTZBotJobType::"), TEXT(""));
		}

		FString AnchorName = TEXT("none");
		float GoalValue = 0.f;
		const EBTZBotLongTermGoal Goal = ResolveRecordGoal(R);
		const ABTZContinuumAnchor* BoundAnchor = R.BoundAnchor.Get();
		if (!BoundAnchor && R.AnchorId > 0)
		{
			BoundAnchor = FindAnchorById(R.AnchorId);
		}
		if (BoundAnchor)
		{
			AnchorName = FString::Printf(TEXT("%d %s"), BoundAnchor->GetAnchorId(), *BoundAnchor->GetName());
			GoalValue = BoundAnchor->GetGoalValue(Goal);
		}
		else if (R.AnchorId > 0)
		{
			AnchorName = FString::Printf(TEXT("%d (unloaded)"), R.AnchorId);
		}

		const FString Label = FString::Printf(
			TEXT("Squad %d\nBotJob: %s\nAnchor: %s\nGoalVal: %.2f"),
			R.SquadId,
			*JobName,
			*AnchorName,
			GoalValue);
		const FVector TextLoc = Leader->GetActorLocation() + FVector(0.f, 0.f, 155.f);
		DrawDebugString(World, TextLoc, Label, nullptr, FColor::Yellow, 0.f, true, 1.15f);
	}

	SyncGlobalRuntimeSnapshotIfNeeded();
}

void UBTZContinuumSubsystem::EvaluateOffMapInterMapTravel()
{
	UWorld* World = GetWorld();
	if (!World || !World->GetAuthGameMode())
	{
		return;
	}

	const FName ActiveMapId = GetContinuumCurrentMapId(World);
	if (!ActiveMapId.IsValid())
	{
		return;
	}

	UGameInstance* GI = World->GetGameInstance();
	UBTZGlobalContinuumSubsystem* Global = GI ? GI->GetSubsystem<UBTZGlobalContinuumSubsystem>() : nullptr;
	if (!Global)
	{
		return;
	}

	Global->SetLastKnownActiveMapId(ActiveMapId);

	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	const float Chance = Settings ? FMath::Clamp(Settings->OffMapInterMapMigrationChance, 0.f, 1.f) : 0.35f;

	for (TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		FBTZContinuumAgentRecord& Record = Pair.Value;
		if (Record.Presence == EBTZContinuumPresence::Dead
			|| Record.HealthRatio <= KINDA_SMALL_NUMBER
			|| !Record.CurrentMapId.IsValid()
			|| Record.CurrentMapId == ActiveMapId
			|| Record.InterMapTravelRemainingSec > KINDA_SMALL_NUMBER
			|| Record.TargetZoneId > 0
			|| Record.OfflineZoneTravelRemainingSec > KINDA_SMALL_NUMBER
			|| !Record.OfflineMoveGoal.IsNearlyZero())
		{
			continue;
		}

		if (Record.SquadId != 0 && Record.SquadRole != EBTZBotSquadRole::Leader)
		{
			continue;
		}

		if (Record.Presence == EBTZContinuumPresence::Online)
		{
			Record.Presence = EBTZContinuumPresence::Offline;
			Record.OnlinePawn = nullptr;
		}

		if (Chance < 1.f - KINDA_SMALL_NUMBER && FMath::FRand() > Chance)
		{
			continue;
		}

		const EBTZBotLongTermGoal Goal = Record.ActiveLongTermGoal != EBTZBotLongTermGoal::None
			? Record.ActiveLongTermGoal
			: Record.SpawnLongTermGoal;

		FName TargetMapId = NAME_None;
		float TravelCostSec = 0.f;
		if (!Global->TryResolvePreferredInterMapDestination(
				Record.AgentId.Value,
				Record.CurrentMapId,
				Goal,
				TargetMapId,
				TravelCostSec,
				ActiveMapId,
				Record.bStoryCritical)
			|| !TargetMapId.IsValid()
			|| TargetMapId == Record.CurrentMapId)
		{
			continue;
		}

		AuthorityBeginOffMapInterMapTravel(Record, TargetMapId, TravelCostSec);
	}
}

void UBTZContinuumSubsystem::AuthorityBeginOffMapInterMapTravel(
	FBTZContinuumAgentRecord& LeaderRecord,
	const FName TargetMapId,
	const float TravelCostSec)
{
	if (!TargetMapId.IsValid() || LeaderRecord.CurrentMapId == TargetMapId)
	{
		return;
	}

	const FName OriginMapId = LeaderRecord.CurrentMapId;
	const float Cost = FMath::Max(0.f, TravelCostSec);

	auto ApplyTravel = [OriginMapId, TargetMapId, Cost](FBTZContinuumAgentRecord& R)
	{
		R.InterMapTravelOriginMapId = OriginMapId;
		R.InterMapTravelDestinationMapId = TargetMapId;
		R.InterMapTravelRemainingSec = Cost;
		R.InterMapTravelTotalSec = Cost;
		R.PendingTravelSpawnZoneId = -1;
		R.CurrentZoneId = 0;
		R.TargetZoneId = 0;
		R.OfflineZoneTravelRemainingSec = 0.f;
		R.OfflineZoneTravelTotalSec = 0.f;
		R.OfflineZoneTravelOrigin = FVector::ZeroVector;
		R.OfflineZoneTravelArrivalLocation = FVector::ZeroVector;
		R.OfflineMoveGoal = FVector::ZeroVector;
		R.AnchorId = 0;
		R.BoundAnchor = nullptr;
		R.PendingAnchorTravelId = 0;
		R.AssignedJobId = NAME_None;
		R.JobTimeAccumGameMinutes = 0.f;
		R.JobPathNodeId = NAME_None;
		R.JobPathLookIndex = 0;
		R.JobPathDwellRemainingSec = 0.f;
		R.JobPathDirection = 1;
		R.bJobInterrupted = false;
		R.bJobEnteredWork = false;
		R.Presence = EBTZContinuumPresence::Offline;
		R.OnlinePawn = nullptr;

		if (Cost <= KINDA_SMALL_NUMBER)
		{
			R.CurrentMapId = TargetMapId;
			R.InterMapTravelOriginMapId = NAME_None;
			R.InterMapTravelDestinationMapId = NAME_None;
		}
	};

	ApplyTravel(LeaderRecord);

	if (LeaderRecord.SquadId != 0)
	{
		for (TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
		{
			FBTZContinuumAgentRecord& Member = Pair.Value;
			if (Member.AgentId.Value == LeaderRecord.AgentId.Value
				|| Member.SquadId != LeaderRecord.SquadId
				|| Member.Presence == EBTZContinuumPresence::Dead)
			{
				continue;
			}
			ApplyTravel(Member);
		}
	}

	UE_LOG(LogTemp, Log,
		TEXT("[Continuum] Off-map inter-map: agent %d squad %d %s → %s (%.1fs)"),
		LeaderRecord.AgentId.Value,
		LeaderRecord.SquadId,
		*OriginMapId.ToString(),
		*TargetMapId.ToString(),
		Cost);

	MarkRuntimeSnapshotDirty();
}

void UBTZContinuumSubsystem::EvaluateOfflineSimulation()
{
	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	if (!Settings)
	{
		return;
	}

	if (Settings->bEnableOfflineCombat)
	{
		UBTZContinuumOfflineCombat::Evaluate(Agents, *Settings, *this);
	}

	TArray<int32> OfflineIds;
	OfflineIds.Reserve(Agents.Num());
	for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		if (Pair.Value.Presence == EBTZContinuumPresence::Offline)
		{
			if (!CanRecordMaterializeOnCurrentMap(GetWorld(), Pair.Value))
			{
				continue;
			}
			OfflineIds.Add(Pair.Key);
		}
	}

	if (OfflineIds.Num() == 0)
	{
		return;
	}

	const float StepDt = Settings->OfflineStepIntervalSec;
	const int32 MaxPerStep = Settings->MaxOfflineAgentsPerStep > 0 ? Settings->MaxOfflineAgentsPerStep : OfflineIds.Num();
	const int32 Count = FMath::Min(MaxPerStep, OfflineIds.Num());

	for (int32 i = 0; i < Count; ++i)
	{
		const int32 Idx = (OfflineStepCursor + i) % OfflineIds.Num();
		const int32 AgentId = OfflineIds[Idx];
		FBTZContinuumAgentRecord* Record = Agents.Find(AgentId);
		if (!Record || Record->Presence != EBTZContinuumPresence::Offline || Record->HealthRatio <= KINDA_SMALL_NUMBER)
		{
			continue;
		}

		TryStartZoneMigration(*Record);

		ABTZContinuumAnchor* Anchor = FindAnchorById(Record->AnchorId);
		EBTZContinuumAnchorJobHint JobHint = EBTZContinuumAnchorJobHint::Patrol;
		if (Anchor)
		{
			JobHint = UBTZContinuumAnchorMotivation::GetEffectiveJobHint(*Anchor, GetWorld(), *Settings);
		}

		const bool bHasAssignedJob =
			Record->AssignedJobId.IsValid()
			&& Record->PendingAnchorTravelId <= 0
			&& Record->TargetZoneId <= 0;

		if (bHasAssignedJob)
		{
			FVector JobDest;
			float JobYaw = 0.f;
			if (FBTZContinuumJobAssignment::TryGetJobDestination(*this, *Record, JobDest, JobYaw))
			{
				Record->OfflineMoveGoal = JobDest;
			}
		}

		UBTZContinuumOfflineStep::StepAgent(
			*Record, StepDt, *Settings, Anchor, JobHint, RegisteredZoneNodes, &Agents);

		if (bHasAssignedJob)
		{
			FVector JobDest;
			float JobYaw = 0.f;
			if (FBTZContinuumJobAssignment::TryGetJobDestination(*this, *Record, JobDest, JobYaw))
			{
				const float Dist = FVector::Dist2D(Record->WorldLocation, JobDest);
				const float ArrivalCm = FBTZContinuumJobAssignment::ResolveArrivalRadiusCm(*this, *Record);
				const bool bArrived = Dist <= ArrivalCm;
				if (bArrived)
				{
					Record->WorldLocation.X = JobDest.X;
					Record->WorldLocation.Y = JobDest.Y;
					Record->SpawnYawDegrees = JobYaw;
				}
				AuthorityStepAssignedJob(*Record, StepDt, bArrived);

				// Refresh goal after path/dwell advance so next step walks to the new node.
				if (FBTZContinuumJobAssignment::TryGetJobDestination(*this, *Record, JobDest, JobYaw))
				{
					Record->OfflineMoveGoal = JobDest;
				}
			}
		}

		AuthorityTryCompletePendingAnchorTravel(*Record);

		if (Settings->bEnableBotTrade && Anchor && Record->PendingAnchorTravelId <= 0)
		{
			UBTZContinuumOfflineTrade::AuthorityTryOfflineTrade(*Record, Anchor, GetWorld(), *Settings);
		}
	}

	OfflineStepCursor = (OfflineStepCursor + Count) % FMath::Max(1, OfflineIds.Num());
}

void UBTZContinuumSubsystem::EvaluateAnchorMotivation()
{
	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	if (!Settings || !Settings->bEnableAnchorMotivation)
	{
		return;
	}

	TArray<int32> LivingAgentIds;
	LivingAgentIds.Reserve(Agents.Num());
	for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		if (Pair.Value.Presence != EBTZContinuumPresence::Dead
			&& Pair.Value.HealthRatio > KINDA_SMALL_NUMBER
			&& CanRecordMaterializeOnCurrentMap(GetWorld(), Pair.Value))
		{
			LivingAgentIds.Add(Pair.Key);
		}
	}

	if (LivingAgentIds.Num() == 0)
	{
		return;
	}

	const int32 MaxPerTick = Settings->MaxAnchorMotivationAgentsPerTick > 0
		? Settings->MaxAnchorMotivationAgentsPerTick
		: LivingAgentIds.Num();
	const int32 Count = FMath::Min(MaxPerTick, LivingAgentIds.Num());

	for (int32 i = 0; i < Count; ++i)
	{
		const int32 Idx = (AnchorMotivationCursor + i) % LivingAgentIds.Num();
		const int32 AgentId = LivingAgentIds[Idx];
		FBTZContinuumAgentRecord* Record = Agents.Find(AgentId);
		if (!Record)
		{
			continue;
		}

		if (Record->Presence == EBTZContinuumPresence::Online)
		{
			if (ABTZBotCharacter* Bot = Record->OnlinePawn.Get())
			{
				if (IsValid(Bot) && !Bot->IsDead() && !Bot->IsContinuumSuspended())
				{
					Record->WorldLocation = Bot->GetActorLocation();
					Record->SpawnYawDegrees = Bot->GetActorRotation().Yaw;
				}
			}
		}

		if (AuthorityTryCompletePendingAnchorTravel(*Record))
		{
			continue;
		}

		if (Record->PendingAnchorTravelId > 0)
		{
			// Keep OfflineMoveGoal pointed at the destination camp while traveling.
			if (const ABTZContinuumAnchor* Dest = FindAnchorById(Record->PendingAnchorTravelId))
			{
				Record->OfflineMoveGoal = Dest->GetAnchorCenter();
			}
			continue;
		}

		const bool bRebound = UBTZContinuumAnchorMotivation::AuthorityTryRebindRecordAnchor(
			*this, *Record, *Settings);

		if (!bRebound && Record->ActiveLongTermGoal == EBTZBotLongTermGoal::None)
		{
			if (ABTZContinuumAnchor* Anchor = FindAnchorById(Record->AnchorId))
			{
				UBTZContinuumAnchorMotivation::AuthorityApplyAnchorSuggestedGoal(
					*this, *Record, *Anchor, *Settings);
			}
		}

		if (!bRebound)
		{
			TryStartDistantAnchorMigration(*Record);
		}
	}

	AnchorMotivationCursor = (AnchorMotivationCursor + Count) % FMath::Max(1, LivingAgentIds.Num());
}

void UBTZContinuumSubsystem::EvaluateOnlineContinuumGoals()
{
	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	if (!Settings || !Settings->bEnableZoneGraph)
	{
		return;
	}

	for (TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		FBTZContinuumAgentRecord& Record = Pair.Value;
		if (Record.Presence != EBTZContinuumPresence::Online || !CanRecordMaterializeOnCurrentMap(GetWorld(), Record))
		{
			continue;
		}

		ABTZBotCharacter* Bot = Record.OnlinePawn.Get();
		if (!IsValid(Bot) || Bot->IsDead() || Bot->IsContinuumSuspended())
		{
			continue;
		}

		SnapshotFromBot(Record, Bot, Record.SquadId);

		if (Record.TargetZoneId > 0)
		{
			continue;
		}

		if (Record.SquadId != 0 && Record.SquadRole != EBTZBotSquadRole::Leader)
		{
			continue;
		}

		TryStartZoneMigration(Record);
	}
}

int32 UBTZContinuumSubsystem::GetOnlineAgentCount() const
{
	int32 Count = 0;
	for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		if (Pair.Value.Presence == EBTZContinuumPresence::Online && Pair.Value.OnlinePawn.IsValid())
		{
			++Count;
		}
	}
	return Count;
}

int32 UBTZContinuumSubsystem::CountOccupyingSquadsOnMap(const FName MapId) const
{
	if (!MapId.IsValid())
	{
		return 0;
	}

	TSet<int32> SeenSquadIds;
	int32 Count = 0;
	for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		const FBTZContinuumAgentRecord& R = Pair.Value;
		if (R.Presence == EBTZContinuumPresence::Dead || R.HealthRatio <= KINDA_SMALL_NUMBER)
		{
			continue;
		}

		const bool bInbound =
			R.InterMapTravelRemainingSec > KINDA_SMALL_NUMBER
			&& R.InterMapTravelDestinationMapId == MapId;
		const bool bOnMap =
			R.InterMapTravelRemainingSec <= KINDA_SMALL_NUMBER
			&& R.CurrentMapId == MapId;
		if (!bInbound && !bOnMap)
		{
			continue;
		}

		if (R.SquadId != 0)
		{
			if (SeenSquadIds.Contains(R.SquadId))
			{
				continue;
			}
			SeenSquadIds.Add(R.SquadId);
		}
		++Count;
	}
	return Count;
}

int32 UBTZContinuumSubsystem::CountOccupyingNonStorySquadsOnMap(const FName MapId) const
{
	if (!MapId.IsValid())
	{
		return 0;
	}

	TSet<int32> SeenSquadIds;
	int32 Count = 0;
	for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		const FBTZContinuumAgentRecord& R = Pair.Value;
		if (R.Presence == EBTZContinuumPresence::Dead
			|| R.HealthRatio <= KINDA_SMALL_NUMBER
			|| R.bStoryCritical)
		{
			continue;
		}

		const bool bInbound =
			R.InterMapTravelRemainingSec > KINDA_SMALL_NUMBER
			&& R.InterMapTravelDestinationMapId == MapId;
		const bool bOnMap =
			R.InterMapTravelRemainingSec <= KINDA_SMALL_NUMBER
			&& R.CurrentMapId == MapId;
		if (!bInbound && !bOnMap)
		{
			continue;
		}

		if (R.SquadId != 0)
		{
			if (SeenSquadIds.Contains(R.SquadId))
			{
				continue;
			}
			SeenSquadIds.Add(R.SquadId);
		}
		++Count;
	}
	return Count;
}

void UBTZContinuumSubsystem::EvaluateAnchorRespawn()
{
	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	if (!Settings || !Settings->bEnableAnchorRespawn)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World || !World->GetAuthGameMode())
	{
		return;
	}

	UGameInstance* GI = World->GetGameInstance();
	UBTZGlobalContinuumSubsystem* Global = GI ? GI->GetSubsystem<UBTZGlobalContinuumSubsystem>() : nullptr;
	if (!Global)
	{
		return;
	}

	const FName ActiveMapId = GetContinuumCurrentMapId(World);
	for (const TWeakObjectPtr<ABTZContinuumAnchor>& Weak : RegisteredAnchors)
	{
		if (ABTZContinuumAnchor* Anchor = Weak.Get())
		{
			Global->AuthorityUpsertAnchorRespawnFromAnchor(Anchor, ActiveMapId);
		}
	}
	Global->AuthorityEnsureAnchorRespawnsFromWorldGraph();

	float GameMinutesDelta = Settings->AnchorRespawnEvaluationIntervalSec;
	if (UBTZTimeSubsystem* Time = UBTZTimeSubsystem::Get(World))
	{
		Time->EnsureInitialized();
		const float DayLen = FMath::Max(1.f, Time->GetDayLengthSec());
		GameMinutesDelta =
			(Settings->AnchorRespawnEvaluationIntervalSec * Time->GetTimeScale() / DayLen) * (24.f * 60.f);
	}

	const int32 Spawned = FBTZContinuumRespawn::AuthorityEvaluateAll(
		Global->GetAnchorRespawnRuntimesMutable(),
		GameMinutesDelta,
		World,
		this,
		Global,
		*Settings);

	for (const TWeakObjectPtr<ABTZContinuumAnchor>& Weak : RegisteredAnchors)
	{
		ABTZContinuumAnchor* Anchor = Weak.Get();
		if (!Anchor)
		{
			continue;
		}
		for (const FBTZContinuumAnchorRespawnRuntime& Runtime : Global->GetAnchorRespawnRuntimes())
		{
			if (Runtime.MapId == ActiveMapId && Runtime.AnchorId == Anchor->GetAnchorId())
			{
				Anchor->ControllingFaction = Runtime.ControllingFaction;
				Anchor->ControllingSpecies = Runtime.ControllingSpecies;
				Anchor->bRespawnContested = Runtime.bContested;
				break;
			}
		}
	}

	if (Spawned > 0)
	{
		MarkRuntimeSnapshotDirty();
		SyncGlobalRuntimeSnapshotIfNeeded();
	}
}

void UBTZContinuumSubsystem::AuthoritySpawnRespawnSquadRecords(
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
	UWorld* World = GetWorld();
	if (!World || !World->GetAuthGameMode() || Members.Num() == 0)
	{
		return;
	}

	const bool bUseSquad = Members.Num() > 1;
	const int32 BaseSeed =
		Def.SquadRandomSeed != 0
			? Def.SquadRandomSeed
			: (HashCombine(GetTypeHash(MapId), AnchorId * 73856093) ^ (SquadId * 19349663));

	ABTZContinuumAnchor* LiveAnchor = FindAnchorById(AnchorId);
	const bool bOnActiveMap = MapId == GetContinuumCurrentMapId(World);

	for (int32 MemberIndex = 0; MemberIndex < Members.Num(); ++MemberIndex)
	{
		const FBTZSquadManualSpawnEntry& Entry = Members[MemberIndex];
		const int32 NewId = AllocateAgentId();

		FBTZContinuumAgentRecord Record;
		Record.AgentId.Value = NewId;
		Record.Presence = EBTZContinuumPresence::Offline;
		Record.CurrentMapId = MapId;
		Record.WorldLocation = AnchorLocation + Entry.RelativeLocation;
		Record.SpawnYawDegrees = AnchorYawDegrees;
		Record.bResolveLocationFromAnchor = false;
		Record.BotClass = Entry.BotClass ? Entry.BotClass : Def.BotClass;
		if (!Record.BotClass)
		{
			Record.BotClass = ABTZBotCharacter::StaticClass();
		}
		Record.bApplyLoadoutOnSpawn = Def.bApplyLoadoutOnSpawn;
		Record.FactionId = Identity.FactionId;
		Record.SpeciesId = Identity.SpeciesId;
		if (Entry.BotClass)
		{
			if (const ABTZBotCharacter* CDO = Entry.BotClass->GetDefaultObject<ABTZBotCharacter>())
			{
				// Manual entry class may override species only when DA said FromBotClass.
				if (Def.Species == EBTZRespawnSpeciesChoice::FromBotClass)
				{
					Record.SpeciesId = CDO->Species;
				}
			}
		}
		Record.BotRank = Identity.BotRank;
		Record.LoadoutRandomSeed = BaseSeed + MemberIndex;
		Record.SpawnLongTermGoal = Identity.LongTermGoal;
		Record.ActiveLongTermGoal = Identity.LongTermGoal;
		Record.SquadId = bUseSquad ? SquadId : 0;
		Record.SquadRole = Entry.Role;
		Record.HealthRatio = 1.f;
		Record.bFollowsSquadLongTermGoal = bUseSquad;
		Record.AnchorId = AnchorId;
		Record.CurrentZoneId = ZoneId;
		Record.bStoryCritical = false;
		if (LiveAnchor && bOnActiveMap)
		{
			Record.BoundAnchor = LiveAnchor;
		}

		Agents.Add(NewId, Record);
	}

	MarkRuntimeSnapshotDirty();
}

bool UBTZContinuumSubsystem::TryGetAgentRecord(const FBTZContinuumAgentId AgentId, FBTZContinuumAgentRecord& OutRecord) const
{
	if (!AgentId.IsValid())
	{
		return false;
	}
	if (const FBTZContinuumAgentRecord* Found = Agents.Find(AgentId.Value))
	{
		OutRecord = *Found;
		return true;
	}
	return false;
}

FBTZContinuumAgentRecord* UBTZContinuumSubsystem::FindMutableAgentRecord(const FBTZContinuumAgentId AgentId)
{
	if (!AgentId.IsValid())
	{
		return nullptr;
	}
	return Agents.Find(AgentId.Value);
}

bool UBTZContinuumSubsystem::IsAgentOnline(const FBTZContinuumAgentId AgentId) const
{
	if (!AgentId.IsValid())
	{
		return false;
	}
	if (const FBTZContinuumAgentRecord* Found = Agents.Find(AgentId.Value))
	{
		return Found->Presence == EBTZContinuumPresence::Online && Found->OnlinePawn.IsValid();
	}
	return false;
}

int32 UBTZContinuumSubsystem::AllocateAgentId()
{
	return GNextContinuumAgentId++;
}

void UBTZContinuumSubsystem::SnapshotFromBot(
	FBTZContinuumAgentRecord& Record,
	ABTZBotCharacter* Bot,
	const int32 SquadId)
{
	if (!Bot)
	{
		return;
	}

	Record.WorldLocation = Bot->GetActorLocation();
	Record.CurrentMapId = GetContinuumCurrentMapId(Bot->GetWorld());
	Record.SpawnYawDegrees = Bot->GetActorRotation().Yaw;
	Record.BotClass = Bot->GetClass();
	Record.bApplyLoadoutOnSpawn = Bot->bApplyLoadoutOnSpawn;
	Record.BehaviorArchetypeOverride = Bot->BehaviorArchetypeOverride;
	Record.FactionId = Bot->GetFactionId();
	Record.SpeciesId = Bot->GetSpeciesId();
	Record.BotRank = Bot->BotRank;
	Record.LoadoutRandomSeed = Bot->LoadoutRandomSeed;
	Record.SquadId = SquadId;
	Record.SquadRole = Bot->GetSquadRole();
	Record.OnlinePawn = Bot;
	Record.Presence = EBTZContinuumPresence::Online;
	Record.bFollowsSquadLongTermGoal = SquadId != 0;
	// Absolute world coords written — do not reinterpret as anchor-relative offset later.
	Record.bResolveLocationFromAnchor = false;

	if (const UBTZBotSquadMemberComponent* MC = Bot->GetSquadMemberComponent())
	{
		Record.BoundSquad = MC->GetSquad();
	}

	if (const UBTZHealthComponent* Health = Bot->HealthComponent)
	{
		const float MaxH = Health->GetMaxTotalHealth();
		Record.HealthRatio = MaxH > KINDA_SMALL_NUMBER ? Health->GetTotalHealth() / MaxH : 1.f;
	}

	if (const UBTZBotMotivationComponent* Mot = Bot->FindComponentByClass<UBTZBotMotivationComponent>())
	{
		Record.SpawnLongTermGoal = Mot->GetSpawnLongTermGoal();
		Record.ActiveLongTermGoal = Mot->GetLongTermGoal();
	}

	Record.bStoryCritical = false;
	if (const UBTZNarrativeParticipantComponent* Narrative = Bot->FindComponentByClass<UBTZNarrativeParticipantComponent>())
	{
		Record.bStoryCritical = Narrative->bStoryCritical;
	}

	AuthorityResolveAgentZone(Record);

	const UBTZContinuumSettings* EconomySettings = UBTZContinuumSettings::Get();
	if (!EconomySettings || EconomySettings->bEnableOfflineEconomy)
	{
		UBTZContinuumOfflineEconomy::AuthoritySyncRecordLootFromPawn(Record, Bot);
	}

	if (!EconomySettings || EconomySettings->bEnableBotTrade)
	{
		UBTZContinuumOfflineTrade::AuthorityImportTradeSnapshotFromPawn(Record, Bot);
	}
}

bool UBTZContinuumSubsystem::CollectPlayerFocusLocations(TArray<FVector>& OutLocations) const
{
	OutLocations.Reset();

	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (const APlayerController* PC = It->Get())
		{
			if (const APawn* Pawn = PC->GetPawn())
			{
				OutLocations.Add(Pawn->GetActorLocation());
			}
		}
	}
	return OutLocations.Num() > 0;
}

float UBTZContinuumSubsystem::GetAgentDistanceSqTo(const FBTZContinuumAgentRecord& Record, const FVector& Focus) const
{
	return FVector::DistSquared2D(Record.WorldLocation, Focus);
}

void UBTZContinuumSubsystem::GetAgentNearestPlayerDistSq(
	const FVector& AgentLocation,
	const TArray<FVector>& PlayerLocations,
	float& OutDistSq,
	int32& OutPlayerIndex) const
{
	OutDistSq = TNumericLimits<float>::Max();
	OutPlayerIndex = 0;
	if (PlayerLocations.Num() == 0)
	{
		return;
	}

	for (int32 i = 0; i < PlayerLocations.Num(); ++i)
	{
		const float DistSq = FVector::DistSquared2D(AgentLocation, PlayerLocations[i]);
		if (DistSq < OutDistSq)
		{
			OutDistSq = DistSq;
			OutPlayerIndex = i;
		}
	}
}

float UBTZContinuumSubsystem::GetAgentNearestPlayerDistSq(
	const FBTZContinuumAgentRecord& Record,
	const TArray<FVector>& PlayerLocations) const
{
	float DistSq = TNumericLimits<float>::Max();
	int32 PlayerIndex = 0;
	GetAgentNearestPlayerDistSq(Record.WorldLocation, PlayerLocations, DistSq, PlayerIndex);
	return DistSq;
}

bool UBTZContinuumSubsystem::ShouldBeOnline(
	const FBTZContinuumAgentRecord& Record,
	const float DistSq,
	const float OnlineSq,
	const float OfflineSq) const
{
	if (Record.Presence == EBTZContinuumPresence::Online)
	{
		return DistSq <= OfflineSq;
	}
	return DistSq <= OnlineSq;
}

bool UBTZContinuumSubsystem::ShouldGroupBeOnline(
	const TArray<int32>& MemberAgentIds,
	const TMap<int32, float>& DistSqByAgent,
	const float OnlineSq,
	const float OfflineSq) const
{
	if (MemberAgentIds.Num() == 0)
	{
		return false;
	}

	bool bAnyOnline = false;
	float MinDistSq = TNumericLimits<float>::Max();
	for (const int32 AgentId : MemberAgentIds)
	{
		MinDistSq = FMath::Min(MinDistSq, DistSqByAgent.FindRef(AgentId));
		if (const FBTZContinuumAgentRecord* Record = Agents.Find(AgentId))
		{
			if (Record->Presence == EBTZContinuumPresence::Online && Record->OnlinePawn.IsValid())
			{
				bAnyOnline = true;
			}
		}
	}

	if (bAnyOnline)
	{
		return MinDistSq <= OfflineSq;
	}
	return MinDistSq <= OnlineSq;
}

void UBTZContinuumSubsystem::EvaluatePresenceSwitch()
{
	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	if (!Settings)
	{
		return;
	}

	TArray<FVector> PlayerFocusLocs;
	if (!CollectPlayerFocusLocations(PlayerFocusLocs))
	{
		return;
	}

	const float OnlineSq = FMath::Square(Settings->OnlineRadiusCm);
	const float OfflineSq = FMath::Square(Settings->OnlineRadiusCm + Settings->OnlineHysteresisCm);

	struct FCandidate
	{
		int32 AgentId = 0;
		/** Мин. дистанция до любого игрока (OR-presence). */
		float MinDistAnyPlayerSq = 0.f;
		int32 NearestPlayerIndex = 0;
		bool bCurrentlyOnline = false;
	};

	TArray<FCandidate> Candidates;
	Candidates.Reserve(Agents.Num());

	for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		const FBTZContinuumAgentRecord& R = Pair.Value;
		if (R.Presence == EBTZContinuumPresence::Dead || !CanRecordMaterializeOnCurrentMap(GetWorld(), R))
		{
			continue;
		}

		FCandidate C;
		C.AgentId = Pair.Key;
		if (R.PendingTravelSpawnZoneId != 0)
		{
			// Arrival override: treat as next to the player so MaxOnline budget still includes them.
			C.MinDistAnyPlayerSq = 0.f;
			C.NearestPlayerIndex = 0;
		}
		else
		{
			GetAgentNearestPlayerDistSq(
				R.WorldLocation,
				PlayerFocusLocs,
				C.MinDistAnyPlayerSq,
				C.NearestPlayerIndex);
		}
		C.bCurrentlyOnline = R.Presence == EBTZContinuumPresence::Online && R.OnlinePawn.IsValid();
		Candidates.Add(C);
	}

	TMap<int32, float> DistSqByAgent;
	TMap<int32, TArray<int32>> AgentsBySquad;
	TArray<int32> SoloAgentIds;
	for (const FCandidate& C : Candidates)
	{
		DistSqByAgent.Add(C.AgentId, C.MinDistAnyPlayerSq);
		const int32 SquadId = Agents[C.AgentId].SquadId;
		if (SquadId != 0)
		{
			AgentsBySquad.FindOrAdd(SquadId).Add(C.AgentId);
		}
		else
		{
			SoloAgentIds.Add(C.AgentId);
		}
	}

	struct FDesiredGroup
	{
		TArray<int32> AgentIds;
		float MinDistAnyPlayerSq = TNumericLimits<float>::Max();
	};

	auto GetGroupMinDistSqToPlayer = [this, &PlayerFocusLocs](const TArray<int32>& AgentIds, const int32 PlayerIndex)
	{
		float MinSq = TNumericLimits<float>::Max();
		if (!PlayerFocusLocs.IsValidIndex(PlayerIndex))
		{
			return MinSq;
		}
		const FVector PlayerLoc = PlayerFocusLocs[PlayerIndex];
		for (const int32 AgentId : AgentIds)
		{
			if (const FBTZContinuumAgentRecord* Record = Agents.Find(AgentId))
			{
				MinSq = FMath::Min(MinSq, FVector::DistSquared2D(Record->WorldLocation, PlayerLoc));
			}
		}
		return MinSq;
	};

	auto IsGroupInOnlineRangeForPlayer = [&](const FDesiredGroup& Group, const int32 PlayerIndex)
	{
		const float DistSq = GetGroupMinDistSqToPlayer(Group.AgentIds, PlayerIndex);
		bool bAnyOnline = false;
		for (const int32 AgentId : Group.AgentIds)
		{
			if (const FBTZContinuumAgentRecord* Record = Agents.Find(AgentId))
			{
				if (Record->Presence == EBTZContinuumPresence::Online && Record->OnlinePawn.IsValid())
				{
					bAnyOnline = true;
					break;
				}
			}
		}
		return DistSq <= (bAnyOnline ? OfflineSq : OnlineSq);
	};

	TArray<FDesiredGroup> QualifyingGroups;
	QualifyingGroups.Reserve(AgentsBySquad.Num() + SoloAgentIds.Num());

	for (const TPair<int32, TArray<int32>>& SquadPair : AgentsBySquad)
	{
		if (!ShouldGroupBeOnline(SquadPair.Value, DistSqByAgent, OnlineSq, OfflineSq))
		{
			continue;
		}

		FDesiredGroup Group;
		Group.AgentIds = SquadPair.Value;
		for (const int32 AgentId : Group.AgentIds)
		{
			Group.MinDistAnyPlayerSq = FMath::Min(Group.MinDistAnyPlayerSq, DistSqByAgent.FindRef(AgentId));
		}
		QualifyingGroups.Add(MoveTemp(Group));
	}

	for (const int32 SoloId : SoloAgentIds)
	{
		const FBTZContinuumAgentRecord& R = Agents[SoloId];
		const float DistSq = DistSqByAgent.FindRef(SoloId);
		if (!ShouldBeOnline(R, DistSq, OnlineSq, OfflineSq))
		{
			continue;
		}

		FDesiredGroup Group;
		Group.AgentIds.Add(SoloId);
		Group.MinDistAnyPlayerSq = DistSq;
		QualifyingGroups.Add(MoveTemp(Group));
	}

	QualifyingGroups.Sort([](const FDesiredGroup& A, const FDesiredGroup& B)
	{
		return A.MinDistAnyPlayerSq < B.MinDistAnyPlayerSq;
	});

	const int32 GlobalMaxOnline = Settings->MaxOnlineAgents > 0 ? Settings->MaxOnlineAgents : MAX_int32;
	const int32 PerPlayerMaxOnline = Settings->MaxOnlineAgentsPerPlayer > 0
		? Settings->MaxOnlineAgentsPerPlayer
		: MAX_int32;
	const bool bPerPlayerBudget = Settings->bUsePerPlayerOnlineBudget && PlayerFocusLocs.Num() > 0;

	TSet<int32> DesiredSet;

	if (bPerPlayerBudget)
	{
		// Union: каждый игрок подтягивает своих ближайших ботов; online-набор общий для всех клиентов.
		for (int32 PlayerIndex = 0; PlayerIndex < PlayerFocusLocs.Num(); ++PlayerIndex)
		{
			struct FPlayerGroupPick
			{
				const FDesiredGroup* Group = nullptr;
				float DistSqToPlayer = 0.f;
			};

			TArray<FPlayerGroupPick> Picks;
			Picks.Reserve(QualifyingGroups.Num());
			for (const FDesiredGroup& Group : QualifyingGroups)
			{
				if (!IsGroupInOnlineRangeForPlayer(Group, PlayerIndex))
				{
					continue;
				}
				FPlayerGroupPick Pick;
				Pick.Group = &Group;
				Pick.DistSqToPlayer = GetGroupMinDistSqToPlayer(Group.AgentIds, PlayerIndex);
				Picks.Add(Pick);
			}

			Picks.Sort([](const FPlayerGroupPick& A, const FPlayerGroupPick& B)
			{
				return A.DistSqToPlayer < B.DistSqToPlayer;
			});

			int32 PlayerOnlineCount = 0;
			for (const FPlayerGroupPick& Pick : Picks)
			{
				if (!Pick.Group)
				{
					continue;
				}
				const int32 GroupSize = Pick.Group->AgentIds.Num();
				if (GroupSize <= 0)
				{
					continue;
				}
				if (PerPlayerMaxOnline > 0 && PlayerOnlineCount + GroupSize > PerPlayerMaxOnline)
				{
					continue;
				}

				for (const int32 AgentId : Pick.Group->AgentIds)
				{
					DesiredSet.Add(AgentId);
				}
				PlayerOnlineCount += GroupSize;
			}
		}
	}
	else
	{
		int32 GlobalOnlineCount = 0;
		for (const FDesiredGroup& Group : QualifyingGroups)
		{
			const int32 GroupSize = Group.AgentIds.Num();
			if (GroupSize <= 0)
			{
				continue;
			}
			if (GlobalMaxOnline > 0 && GlobalOnlineCount + GroupSize > GlobalMaxOnline)
			{
				continue;
			}
			for (const int32 AgentId : Group.AgentIds)
			{
				DesiredSet.Add(AgentId);
			}
			GlobalOnlineCount += GroupSize;
		}
	}

	if (GlobalMaxOnline > 0 && DesiredSet.Num() > GlobalMaxOnline)
	{
		TArray<const FDesiredGroup*> ActiveGroups;
		ActiveGroups.Reserve(QualifyingGroups.Num());
		for (const FDesiredGroup& Group : QualifyingGroups)
		{
			bool bAllInDesired = true;
			for (const int32 AgentId : Group.AgentIds)
			{
				if (!DesiredSet.Contains(AgentId))
				{
					bAllInDesired = false;
					break;
				}
			}
			if (bAllInDesired)
			{
				ActiveGroups.Add(&Group);
			}
		}

		ActiveGroups.Sort([](const FDesiredGroup& A, const FDesiredGroup& B)
		{
			return A.MinDistAnyPlayerSq > B.MinDistAnyPlayerSq;
		});

		int32 Count = DesiredSet.Num();
		for (const FDesiredGroup* Group : ActiveGroups)
		{
			if (Count <= GlobalMaxOnline)
			{
				break;
			}
			for (const int32 AgentId : Group->AgentIds)
			{
				if (DesiredSet.Remove(AgentId) > 0)
				{
					--Count;
				}
			}
		}
	}

	const int32 MaxTransitions = Settings->MaxPresenceTransitionsPerSwitch > 0
		? Settings->MaxPresenceTransitionsPerSwitch
		: MAX_int32;
	int32 TransitionCount = 0;

	TArray<FCandidate> SuspendCandidates;
	TArray<int32> WakeAgentIds;
	SuspendCandidates.Reserve(Candidates.Num());
	WakeAgentIds.Reserve(DesiredSet.Num());

	for (const FCandidate& C : Candidates)
	{
		if (C.bCurrentlyOnline && !DesiredSet.Contains(C.AgentId))
		{
			SuspendCandidates.Add(C);
		}
	}
	for (const int32 AgentId : DesiredSet)
	{
		const FBTZContinuumAgentRecord& R = Agents[AgentId];
		if (R.Presence == EBTZContinuumPresence::Offline)
		{
			WakeAgentIds.Add(AgentId);
		}
	}

	SuspendCandidates.Sort([](const FCandidate& A, const FCandidate& B)
	{
		return A.MinDistAnyPlayerSq > B.MinDistAnyPlayerSq;
	});
	WakeAgentIds.Sort([&DistSqByAgent](const int32 A, const int32 B)
	{
		return DistSqByAgent.FindRef(A) < DistSqByAgent.FindRef(B);
	});

	for (const FCandidate& C : SuspendCandidates)
	{
		if (TransitionCount >= MaxTransitions)
		{
			break;
		}
		AuthoritySuspendAgent(C.AgentId);
		++TransitionCount;
	}

	for (const int32 AgentId : WakeAgentIds)
	{
		if (TransitionCount >= MaxTransitions)
		{
			break;
		}
		AuthorityWakeAgent(AgentId);
		++TransitionCount;
	}
}

void UBTZContinuumSubsystem::EvaluateDeadCorpsePresence()
{
	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	if (!Settings || !Settings->bSpawnDeadAgentCorpses)
	{
		return;
	}

	TArray<FVector> PlayerFocusLocs;
	if (!CollectPlayerFocusLocations(PlayerFocusLocs))
	{
		return;
	}

	const float OnlineSq = FMath::Square(Settings->OnlineRadiusCm);
	const float OfflineSq = FMath::Square(Settings->OnlineRadiusCm + Settings->OnlineHysteresisCm);

	struct FCorpseCandidate
	{
		int32 AgentId = 0;
		float MinDistAnyPlayerSq = 0.f;
		bool bCorpseVisible = false;
	};

	TArray<FCorpseCandidate> Candidates;
	Candidates.Reserve(Agents.Num());
	for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		if (Pair.Value.Presence != EBTZContinuumPresence::Dead)
		{
			continue;
		}
		if (!CanRecordMaterializeOnCurrentMap(GetWorld(), Pair.Value))
		{
			continue;
		}

		FCorpseCandidate C;
		C.AgentId = Pair.Key;
		int32 NearestPlayerIndex = 0;
		GetAgentNearestPlayerDistSq(
			Pair.Value.WorldLocation,
			PlayerFocusLocs,
			C.MinDistAnyPlayerSq,
			NearestPlayerIndex);
		if (ABTZBotCharacter* Corpse = Pair.Value.OnlinePawn.Get())
		{
			C.bCorpseVisible = IsValid(Corpse) && Corpse->IsDead();
		}
		Candidates.Add(C);
	}

	Candidates.Sort([](const FCorpseCandidate& A, const FCorpseCandidate& B)
	{
		return A.MinDistAnyPlayerSq < B.MinDistAnyPlayerSq;
	});

	const int32 MaxCorpses = Settings->MaxVisibleDeadCorpses > 0
		? Settings->MaxVisibleDeadCorpses
		: MAX_int32;
	TSet<int32> DesiredCorpseSet;
	int32 VisibleCorpseCount = 0;
	for (const FCorpseCandidate& C : Candidates)
	{
		if (C.MinDistAnyPlayerSq > OnlineSq)
		{
			continue;
		}
		if (VisibleCorpseCount >= MaxCorpses)
		{
			continue;
		}
		DesiredCorpseSet.Add(C.AgentId);
		++VisibleCorpseCount;
	}

	for (const FCorpseCandidate& C : Candidates)
	{
		FBTZContinuumAgentRecord* Record = Agents.Find(C.AgentId);
		if (!Record)
		{
			continue;
		}

		const bool bWantCorpse = DesiredCorpseSet.Contains(C.AgentId);
		const bool bCurrentlyVisible = C.bCorpseVisible;

		if (bWantCorpse && !bCurrentlyVisible)
		{
			AuthoritySpawnCorpseFromRecord(*Record);
		}
		else if (!bWantCorpse && bCurrentlyVisible)
		{
			if (C.MinDistAnyPlayerSq > OfflineSq)
			{
				AuthorityDespawnCorpseForRecord(*Record);
			}
		}
		else if (bWantCorpse && bCurrentlyVisible)
		{
			if (ABTZBotCharacter* Corpse = Record->OnlinePawn.Get())
			{
				Corpse->SetActorHiddenInGame(false);
				Corpse->SetActorLocation(Record->WorldLocation, false, nullptr, ETeleportType::TeleportPhysics);
				if (const UBTZContinuumSettings* EconomySettings = UBTZContinuumSettings::Get();
					!EconomySettings || EconomySettings->bEnableOfflineEconomy)
				{
					UBTZContinuumOfflineEconomy::AuthoritySyncRecordLootFromPawn(*Record, Corpse);
				}
			}
		}
	}
}

ABTZBotSquad* UBTZContinuumSubsystem::FindSquadById(const int32 SquadId) const
{
	if (SquadId == 0)
	{
		return nullptr;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<ABTZBotSquad> It(World); It; ++It)
	{
		if (It->GetSquadId() == SquadId)
		{
			return *It;
		}
	}
	return nullptr;
}

ABTZBotSquad* UBTZContinuumSubsystem::AuthorityEnsureSquadForRecord(FBTZContinuumAgentRecord& Record)
{
	if (Record.SquadId == 0)
	{
		return nullptr;
	}

	if (ABTZBotSquad* Existing = Record.BoundSquad.Get())
	{
		if (IsValid(Existing))
		{
			return Existing;
		}
	}

	if (ABTZBotSquad* Found = FindSquadById(Record.SquadId))
	{
		Record.BoundSquad = Found;
		return Found;
	}

	UWorld* World = GetWorld();
	if (!World || !World->GetAuthGameMode())
	{
		return nullptr;
	}

	int32 ExpectedMembers = 0;
	for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		const FBTZContinuumAgentRecord& Other = Pair.Value;
		if (Other.SquadId == Record.SquadId && Other.Presence != EBTZContinuumPresence::Dead)
		{
			++ExpectedMembers;
		}
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ABTZBotSquad* Squad = World->SpawnActor<ABTZBotSquad>(
		ABTZBotSquad::StaticClass(),
		Record.WorldLocation,
		FRotator::ZeroRotator,
		Params);
	if (!IsValid(Squad))
	{
		return nullptr;
	}

	Squad->InitializeSquad(
		Record.SquadId,
		Record.SquadId,
		Record.WorldLocation,
		FMath::Max(1, ExpectedMembers),
		Record.FactionId);

	const EBTZBotLongTermGoal Goal = Record.ActiveLongTermGoal != EBTZBotLongTermGoal::None
		? Record.ActiveLongTermGoal
		: Record.SpawnLongTermGoal;
	if (Goal != EBTZBotLongTermGoal::None)
	{
		Squad->AuthoritySetSquadLongTermGoal(Goal);
	}

	Record.BoundSquad = Squad;
	UE_LOG(LogTemp, Log,
		TEXT("[Continuum] Recreated squad actor id=%d for agent %d on map arrival"),
		Record.SquadId,
		Record.AgentId.Value);
	return Squad;
}

void UBTZContinuumSubsystem::AuthorityDespawnPawnForRecord(FBTZContinuumAgentRecord& Record)
{
	ABTZBotCharacter* Bot = Record.OnlinePawn.Get();
	if (!IsValid(Bot) || Bot->IsDead())
	{
		Record.OnlinePawn = nullptr;
		return;
	}

	ABTZBotSquad* Squad = Record.BoundSquad.Get();
	if (!Squad && Record.SquadId != 0)
	{
		Squad = FindSquadById(Record.SquadId);
		if (Squad)
		{
			Record.BoundSquad = Squad;
		}
	}

	if (Squad)
	{
		Squad->AuthorityContinuumDetachMember(Bot);
	}

	Record.OnlinePawn = nullptr;
	Bot->Destroy();
}

FVector UBTZContinuumSubsystem::ResolveStandingSpawnLocation(
	UWorld* World,
	FVector DesiredLocation,
	const float CapsuleHalfHeight,
	const int32 SpreadSeed,
	const float SpreadRadiusCm)
{
	FVector Loc = DesiredLocation;
	if (!World)
	{
		return Loc;
	}

	if (SpreadRadiusCm > KINDA_SMALL_NUMBER)
	{
		const uint32 Hash = static_cast<uint32>(SpreadSeed) * 2654435761u;
		const float AngleDeg = static_cast<float>(Hash % 360u);
		const float AngleRad = FMath::DegreesToRadians(AngleDeg);
		const float T = static_cast<float>((Hash >> 9) % 1000u) / 1000.f;
		const float Radius = SpreadRadiusCm * FMath::Lerp(0.3f, 1.f, T);
		Loc.X += FMath::Cos(AngleRad) * Radius;
		Loc.Y += FMath::Sin(AngleRad) * Radius;
	}

	bool bHaveFloorZ = false;
	float FloorZ = Loc.Z;
	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
	{
		FNavLocation NavLoc;
		if (Nav->ProjectPointToNavigation(Loc, NavLoc, FVector(600.f, 600.f, 400.f)))
		{
			Loc.X = NavLoc.Location.X;
			Loc.Y = NavLoc.Location.Y;
			FloorZ = NavLoc.Location.Z;
			bHaveFloorZ = true;
		}
	}

	const float HalfH = FMath::Max(10.f, CapsuleHalfHeight);
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BTZContinuumStandingSpawn), false);
	// Trace from high above so both floor-ish and capsule-center inputs work.
	const FVector TraceStart(Loc.X, Loc.Y, Loc.Z + 500.f);
	const FVector TraceEnd(Loc.X, Loc.Y, Loc.Z - 1000.f);
	if (World->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ECC_Visibility, Params))
	{
		FloorZ = Hit.ImpactPoint.Z;
		bHaveFloorZ = true;
	}

	if (bHaveFloorZ)
	{
		Loc.Z = FloorZ + HalfH + 2.f;
	}
	return Loc;
}

void UBTZContinuumSubsystem::AuthorityTeleportBotToStandingLocation(
	ABTZBotCharacter* Bot,
	const FVector DesiredLocation)
{
	if (!IsValid(Bot))
	{
		return;
	}

	float HalfH = 88.f;
	if (const UCapsuleComponent* Cap = Bot->GetCapsuleComponent())
	{
		HalfH = Cap->GetScaledCapsuleHalfHeight();
	}

	const FVector Standing = ResolveStandingSpawnLocation(
		Bot->GetWorld(),
		DesiredLocation,
		HalfH,
		0,
		0.f);
	Bot->SetActorLocation(Standing, false, nullptr, ETeleportType::TeleportPhysics);
}

ABTZBotCharacter* UBTZContinuumSubsystem::AuthoritySpawnPawnFromRecord(FBTZContinuumAgentRecord& Record)
{
	UWorld* World = GetWorld();
	if (!World || !World->GetAuthGameMode() || Record.Presence == EBTZContinuumPresence::Dead)
	{
		return nullptr;
	}
	if (!CanRecordMaterializeOnCurrentMap(World, Record))
	{
		return nullptr;
	}

	if (ABTZBotCharacter* Existing = Record.OnlinePawn.Get())
	{
		if (IsValid(Existing) && !Existing->IsDead())
		{
			return Existing;
		}
	}

	TSubclassOf<ABTZBotCharacter> ClassToSpawn = Record.BotClass;
	if (!ClassToSpawn)
	{
		if (const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get())
		{
			if (!Settings->DefaultRespawnBotClass.IsNull())
			{
				ClassToSpawn = Settings->DefaultRespawnBotClass.LoadSynchronous();
			}
		}
	}
	if (!ClassToSpawn)
	{
		ClassToSpawn = ABTZBotCharacter::StaticClass();
	}

	FVector SpawnLoc = Record.WorldLocation;
	float SpawnYaw = Record.SpawnYawDegrees;

	// Bootstrap / pending anchor resolve: take coordinates from Continuum anchor on this map.
	if (Record.bResolveLocationFromAnchor && Record.AnchorId > 0)
	{
		if (const ABTZContinuumAnchor* Anchor = FindAnchorById(Record.AnchorId))
		{
			const FVector RelativeOffset = Record.WorldLocation;
			SpawnLoc = Anchor->GetActorLocation() + RelativeOffset;
			SpawnYaw = Anchor->GetActorRotation().Yaw;
			Record.WorldLocation = SpawnLoc;
			Record.SpawnYawDegrees = SpawnYaw;
			Record.BoundAnchor = const_cast<ABTZContinuumAnchor*>(Anchor);
			Record.bResolveLocationFromAnchor = false;
		}
	}
	else if (Record.PendingTravelSpawnZoneId == 0 && Record.AnchorId > 0 && Record.WorldLocation.IsNearlyZero())
	{
		if (const ABTZContinuumAnchor* Anchor = FindAnchorById(Record.AnchorId))
		{
			SpawnLoc = Anchor->GetActorLocation();
			SpawnYaw = Anchor->GetActorRotation().Yaw;
			Record.WorldLocation = SpawnLoc;
			Record.SpawnYawDegrees = SpawnYaw;
			Record.BoundAnchor = const_cast<ABTZContinuumAnchor*>(Anchor);
		}
	}

	// Wake on an assigned Job Point: materialize exactly at the current work destination.
	if (Record.PendingTravelSpawnZoneId == 0
		&& Record.AssignedJobId.IsValid()
		&& Record.PendingAnchorTravelId <= 0)
	{
		FVector JobDest;
		float JobYaw = SpawnYaw;
		if (FBTZContinuumJobAssignment::TryGetJobDestination(*this, Record, JobDest, JobYaw))
		{
			SpawnLoc = JobDest;
			SpawnYaw = JobYaw;
			Record.WorldLocation = JobDest;
			Record.SpawnYawDegrees = JobYaw;
			Record.OfflineMoveGoal = JobDest;
		}
	}

	// PendingTravelSpawnZoneId: >0 exact zone, <0 "any TravelSpawnZone", 0 = no inter-map arrival spawn.
	float TravelSpreadRadiusCm = 0.f;
	if (Record.PendingTravelSpawnZoneId != 0)
	{
		const int32 PreferredZoneId =
			Record.PendingTravelSpawnZoneId > 0 ? Record.PendingTravelSpawnZoneId : 0;
		if (ABTZTravelSpawnZone* Zone = ABTZTravelSpawnZone::ResolveZone(World, PreferredZoneId))
		{
			const FTransform TravelSpawnTransform = Zone->GetSpawnTransform();
			SpawnLoc = TravelSpawnTransform.GetLocation();
			SpawnYaw = TravelSpawnTransform.Rotator().Yaw;
			TravelSpreadRadiusCm = Zone->GetSpawnRadiusCm();
		}
		else
		{
			UE_LOG(LogTemp, Warning,
				TEXT("[Continuum] No TravelSpawnZone on map for agent %d (preferred id=%d); using WorldLocation"),
				Record.AgentId.Value,
				Record.PendingTravelSpawnZoneId);
		}
	}

	float CapsuleHalfHeight = 88.f;
	if (const ABTZBotCharacter* CDO = ClassToSpawn->GetDefaultObject<ABTZBotCharacter>())
	{
		if (const UCapsuleComponent* Cap = CDO->GetCapsuleComponent())
		{
			CapsuleHalfHeight = Cap->GetScaledCapsuleHalfHeight();
		}
	}

	// Squad mates must not share one floor point (collision Adjust leaves extras waist-deep).
	// Assigned Job Point workers stay at their work spot — no formation jitter.
	const float SpreadRadius = TravelSpreadRadiusCm > KINDA_SMALL_NUMBER
		? TravelSpreadRadiusCm
		: ((Record.AssignedJobId.IsValid() || Record.SquadId == 0) ? 0.f : 140.f);
	SpawnLoc = ResolveStandingSpawnLocation(
		World,
		SpawnLoc,
		CapsuleHalfHeight,
		Record.AgentId.Value,
		SpreadRadius);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ABTZBotCharacter* Bot = World->SpawnActor<ABTZBotCharacter>(
		ClassToSpawn,
		SpawnLoc,
		FRotator(0.f, SpawnYaw, 0.f),
		Params);
	if (!IsValid(Bot))
	{
		return nullptr;
	}

	// Re-snap from feet hint: AdjustIfPossible can leave later squadmates waist-deep.
	{
		FVector FloorHint = Bot->GetActorLocation();
		if (const UCapsuleComponent* Cap = Bot->GetCapsuleComponent())
		{
			FloorHint.Z -= Cap->GetScaledCapsuleHalfHeight();
		}
		AuthorityTeleportBotToStandingLocation(Bot, FloorHint);
	}

	Bot->Faction = Record.FactionId;
	Bot->Species = Record.SpeciesId;
	Bot->BotRank = Record.BotRank;
	Bot->LoadoutRandomSeed = Record.LoadoutRandomSeed;
	Bot->bApplyLoadoutOnSpawn = Record.bApplyLoadoutOnSpawn;
	Bot->BehaviorArchetypeOverride = Record.BehaviorArchetypeOverride;
	Bot->SetSquadRole(Record.SquadRole);
	Bot->AuthoritySetContinuumAgentId(Record.AgentId);
	Bot->AuthoritySetContinuumSuspended(false);

	if (UBTZHealthComponent* Health = Bot->HealthComponent)
	{
		Health->AuthorityResetToDefaults();
		const float Ratio = FMath::Clamp(Record.HealthRatio, 0.f, 1.f);
		if (Ratio < 0.999f)
		{
			const float MaxH = Health->GetMaxTotalHealth();
			const float Damage = MaxH * (1.f - Ratio);
			if (Damage > KINDA_SMALL_NUMBER)
			{
				FBTZDamageSpec Spec;
				Spec.DamageHuman = Damage;
				Health->AuthorityApplyDamage(EBTZBodyPart::Thorax, Spec, nullptr);
			}
		}
	}

	ABTZBotSquad* Squad = AuthorityEnsureSquadForRecord(Record);
	if (Squad)
	{
		Squad->AuthorityContinuumReattachMember(Bot, Record.SquadRole);
	}

	Record.OnlinePawn = Bot;
	Record.PendingTravelSpawnZoneId = 0;
	Record.WorldLocation = Bot->GetActorLocation();
	Record.SpawnYawDegrees = Bot->GetActorRotation().Yaw;

	if (UBTZBotMotivationComponent* Mot = Bot->FindComponentByClass<UBTZBotMotivationComponent>())
	{
		const EBTZBotLongTermGoal Goal = Record.ActiveLongTermGoal != EBTZBotLongTermGoal::None
			? Record.ActiveLongTermGoal
			: Record.SpawnLongTermGoal;
		if (Goal != EBTZBotLongTermGoal::None)
		{
			Mot->ApplySquadLongTermGoal(Goal);
		}
	}

	if (Squad)
	{
		UBTZBotSquadBehaviorApplicator::ApplyMemberModifiers(Bot, Squad);
	}

	if (const UBTZContinuumSettings* EconomySettings = UBTZContinuumSettings::Get();
		!EconomySettings || EconomySettings->bEnableOfflineEconomy)
	{
		UBTZContinuumOfflineEconomy::AuthorityApplyRecordLootToPawn(Record, Bot);
	}

	if (const UBTZContinuumSettings* TradeSettings = UBTZContinuumSettings::Get();
		!TradeSettings || TradeSettings->bEnableBotTrade)
	{
		UBTZContinuumOfflineTrade::AuthorityApplyPendingTradeToPawn(Record, Bot);
	}

	return Bot;
}

ABTZBotCharacter* UBTZContinuumSubsystem::AuthoritySpawnCorpseFromRecord(FBTZContinuumAgentRecord& Record)
{
	if (Record.Presence != EBTZContinuumPresence::Dead)
	{
		return nullptr;
	}

	if (ABTZBotCharacter* Existing = Record.OnlinePawn.Get())
	{
		if (IsValid(Existing) && Existing->IsDead())
		{
			Existing->SetActorHiddenInGame(false);
			return Existing;
		}
	}

	UWorld* World = GetWorld();
	if (!World || !World->GetAuthGameMode())
	{
		return nullptr;
	}

	TSubclassOf<ABTZBotCharacter> ClassToSpawn = Record.BotClass;
	if (!ClassToSpawn)
	{
		if (const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get())
		{
			if (!Settings->DefaultRespawnBotClass.IsNull())
			{
				ClassToSpawn = Settings->DefaultRespawnBotClass.LoadSynchronous();
			}
		}
	}
	if (!ClassToSpawn)
	{
		ClassToSpawn = ABTZBotCharacter::StaticClass();
	}

	FVector SpawnLoc = Record.WorldLocation;
	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
	{
		FNavLocation NavLoc;
		if (Nav->ProjectPointToNavigation(SpawnLoc, NavLoc, FVector(500.f, 500.f, 300.f)))
		{
			SpawnLoc = NavLoc.Location;
		}
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ABTZBotCharacter* Corpse = World->SpawnActor<ABTZBotCharacter>(
		ClassToSpawn,
		SpawnLoc,
		FRotator(0.f, Record.SpawnYawDegrees, 0.f),
		Params);
	if (!IsValid(Corpse))
	{
		return nullptr;
	}

	Corpse->Faction = Record.FactionId;
	Corpse->Species = Record.SpeciesId;
	Corpse->BotRank = Record.BotRank;
	Corpse->LoadoutRandomSeed = Record.LoadoutRandomSeed;
	Corpse->bApplyLoadoutOnSpawn = Record.bCorpseFullyLooted ? false : Record.bApplyLoadoutOnSpawn;
	Corpse->BehaviorArchetypeOverride = Record.BehaviorArchetypeOverride;
	Corpse->AuthoritySetContinuumAgentId(Record.AgentId);
	Corpse->AuthoritySetContinuumSuspended(false);

	if (ABTZAIController* AIC = Cast<ABTZAIController>(Corpse->GetController()))
	{
		AIC->AuthorityDeactivateBot();
	}

	Corpse->AuthorityInitializeAsCorpse();

	if (const UBTZContinuumSettings* EconomySettings = UBTZContinuumSettings::Get();
		!EconomySettings || EconomySettings->bEnableOfflineEconomy)
	{
		UBTZContinuumOfflineEconomy::AuthorityApplyRecordLootToPawn(Record, Corpse);
	}

	Corpse->SyncCorpseLootReplication();

	Record.OnlinePawn = Corpse;
	Record.WorldLocation = Corpse->GetActorLocation();
	return Corpse;
}

void UBTZContinuumSubsystem::AuthorityDespawnCorpseForRecord(FBTZContinuumAgentRecord& Record)
{
	if (Record.Presence != EBTZContinuumPresence::Dead)
	{
		return;
	}

	ABTZBotCharacter* Corpse = Record.OnlinePawn.Get();
	if (IsValid(Corpse))
	{
		if (const UBTZContinuumSettings* EconomySettings = UBTZContinuumSettings::Get();
			!EconomySettings || EconomySettings->bEnableOfflineEconomy)
		{
			UBTZContinuumOfflineEconomy::AuthoritySyncRecordLootFromPawn(Record, Corpse);
		}
		Corpse->Destroy();
	}
	Record.OnlinePawn = nullptr;
}

void UBTZContinuumSubsystem::AuthoritySuspendAgent(const int32 AgentId)
{
	FBTZContinuumAgentRecord* Record = Agents.Find(AgentId);
	if (!Record || Record->Presence != EBTZContinuumPresence::Online)
	{
		return;
	}

	ABTZBotCharacter* Bot = Record->OnlinePawn.Get();
	if (!IsValid(Bot) || Bot->IsDead())
	{
		return;
	}

	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	const bool bDespawn = Settings && Settings->bDespawnPawnWhenOffline;

	SnapshotFromBot(*Record, Bot, Record->SquadId);

	if (ABTZAIController* AIC = Cast<ABTZAIController>(Bot->GetController()))
	{
		AIC->AuthorityDeactivateBot();
	}

	Record->Presence = EBTZContinuumPresence::Offline;

	if (bDespawn)
	{
		AuthorityDespawnPawnForRecord(*Record);
	}
	else
	{
		Bot->AuthoritySetContinuumSuspended(true);
		Record->OnlinePawn = Bot;
	}

	AuthorityResolveAgentZone(*Record);

	ABTZContinuumAnchor* Anchor = FindAnchorById(Record->AnchorId);
	EBTZContinuumAnchorJobHint JobHint = EBTZContinuumAnchorJobHint::Patrol;
	if (Anchor && Settings)
	{
		JobHint = UBTZContinuumAnchorMotivation::GetEffectiveJobHint(*Anchor, GetWorld(), *Settings);
	}
	UBTZContinuumOfflineStep::AuthorityInitOfflineState(*Record, Anchor, JobHint, this);
	if (!bDespawn)
	{
		UBTZContinuumOfflineStep::AuthoritySyncHiddenPawnFromRecord(*Record);
	}
}

bool UBTZContinuumSubsystem::AuthorityApplyPendingTravelSpawnLocation(FBTZContinuumAgentRecord& Record)
{
	if (Record.PendingTravelSpawnZoneId == 0)
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const int32 PreferredZoneId =
		Record.PendingTravelSpawnZoneId > 0 ? Record.PendingTravelSpawnZoneId : 0;
	ABTZTravelSpawnZone* Zone = ABTZTravelSpawnZone::ResolveZone(World, PreferredZoneId);
	if (!Zone)
	{
		return false;
	}

	const FTransform TravelSpawnTransform = Zone->GetSpawnTransform();
	Record.SpawnYawDegrees = TravelSpawnTransform.Rotator().Yaw;

	// Capsule-safe standing point with per-agent spread (squad must not stack).
	constexpr float DefaultHalfHeight = 88.f;
	Record.WorldLocation = ResolveStandingSpawnLocation(
		World,
		TravelSpawnTransform.GetLocation(),
		DefaultHalfHeight,
		Record.AgentId.Value,
		Zone->GetSpawnRadiusCm());
	return true;
}

void UBTZContinuumSubsystem::AuthorityMaterializePendingTravelArrivals()
{
	UWorld* World = GetWorld();
	if (!World || !World->GetAuthGameMode())
	{
		return;
	}

	TArray<int32, TInlineAllocator<16>> ToWake;
	for (TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		FBTZContinuumAgentRecord& Record = Pair.Value;
		if (Record.Presence != EBTZContinuumPresence::Offline
			|| Record.PendingTravelSpawnZoneId == 0
			|| !CanRecordMaterializeOnCurrentMap(World, Record))
		{
			continue;
		}

		const bool bResolved = AuthorityApplyPendingTravelSpawnLocation(Record);
		if (!bResolved && World->GetTimeSeconds() < 3.f)
		{
			// TravelSpawnZone actors register in BeginPlay after Continuum restore — retry briefly.
			continue;
		}

		ToWake.Add(Pair.Key);
	}

	for (const int32 AgentId : ToWake)
	{
		AuthorityWakeAgent(AgentId);
	}
}

void UBTZContinuumSubsystem::AuthorityWakeAgent(const int32 AgentId)
{
	FBTZContinuumAgentRecord* Record = Agents.Find(AgentId);
	if (!Record || Record->Presence != EBTZContinuumPresence::Offline)
	{
		return;
	}
	if (!CanRecordMaterializeOnCurrentMap(GetWorld(), *Record))
	{
		return;
	}

	if (Record->PendingTravelSpawnZoneId != 0)
	{
		AuthorityApplyPendingTravelSpawnLocation(*Record);
	}

	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	const bool bDespawn = Settings && Settings->bDespawnPawnWhenOffline;

	ABTZBotCharacter* Bot = Record->OnlinePawn.Get();
	if (!IsValid(Bot) || Bot->IsDead())
	{
		if (bDespawn)
		{
			Bot = AuthoritySpawnPawnFromRecord(*Record);
		}
	}

	if (!IsValid(Bot) || Bot->IsDead())
	{
		return;
	}

	if (!bDespawn)
		{
			UBTZContinuumOfflineStep::AuthoritySyncHiddenPawnFromRecord(*Record);
		}
		else
		{
			Bot->SetActorRotation(FRotator(0.f, Record->SpawnYawDegrees, 0.f));
			FVector FloorHint = Record->WorldLocation;
			if (const UCapsuleComponent* Cap = Bot->GetCapsuleComponent())
			{
				// WorldLocation after travel apply/spawn is capsule center — convert to floor hint.
				FloorHint.Z -= Cap->GetScaledCapsuleHalfHeight();
			}
			AuthorityTeleportBotToStandingLocation(Bot, FloorHint);
			Record->WorldLocation = Bot->GetActorLocation();
		}

	Record->OfflineMoveGoal = FVector::ZeroVector;
	Record->TargetZoneId = 0;
	Record->OfflineZoneTravelRemainingSec = 0.f;

	Bot->AuthoritySetContinuumSuspended(false);

	if (UCharacterMovementComponent* Move = Bot->GetCharacterMovement())
	{
		Move->SetMovementMode(MOVE_Walking);
	}

	// Inter-map arrival may materialize the bot on a different map, so rebuild
	// local zone/anchor context before the controller refreshes its current job.
	AuthorityResolveAgentZone(*Record);
	if (Record->AnchorId > 0 && !Record->BoundAnchor.IsValid())
	{
		if (ABTZContinuumAnchor* Anchor = FindAnchorById(Record->AnchorId))
		{
			Record->BoundAnchor = Anchor;
		}
	}
	AuthorityBindAgentToBestAnchor(Bot);

	if (UBTZBotSquadMemberComponent* MC = Bot->GetSquadMemberComponent())
	{
		ABTZBotSquad* Squad = MC->GetSquad();
		if (!Squad)
		{
			Squad = AuthorityEnsureSquadForRecord(*Record);
			if (Squad)
			{
				Squad->AuthorityContinuumReattachMember(Bot, Record->SquadRole);
			}
		}
		if (Squad)
		{
			UBTZBotSquadBehaviorApplicator::ApplyMemberModifiers(Bot, Squad);
			if (UBTZBotMotivationComponent* Mot = Bot->FindComponentByClass<UBTZBotMotivationComponent>())
			{
				const EBTZBotLongTermGoal SquadGoal = Squad->GetSquadLongTermGoal();
				if (SquadGoal != EBTZBotLongTermGoal::None)
				{
					Mot->ApplySquadLongTermGoal(SquadGoal);
				}
				else if (Record->ActiveLongTermGoal != EBTZBotLongTermGoal::None)
				{
					Mot->ApplySquadLongTermGoal(Record->ActiveLongTermGoal);
				}
			}
		}
	}
	else if (Record->ActiveLongTermGoal != EBTZBotLongTermGoal::None)
	{
		if (UBTZBotMotivationComponent* Mot = Bot->FindComponentByClass<UBTZBotMotivationComponent>())
		{
			Mot->ApplySquadLongTermGoal(Record->ActiveLongTermGoal);
		}
	}

	Record->Presence = EBTZContinuumPresence::Online;
	Record->OnlinePawn = Bot;
	SnapshotFromBot(*Record, Bot, Record->SquadId);

	if (ABTZAIController* AIC = Cast<ABTZAIController>(Bot->GetController()))
	{
		AIC->AuthorityActivateBot();
	}
}

bool UBTZContinuumSubsystem::AuthorityTransferAgentToMap(
	const FBTZContinuumAgentId AgentId,
	const FName TargetMapId,
	const int32 TravelSpawnZoneId,
	const bool bBypassCapacityCheck)
{
	FBTZContinuumAgentRecord* Record = Agents.Find(AgentId.Value);
	if (!Record || !TargetMapId.IsValid() || Record->Presence == EBTZContinuumPresence::Dead)
	{
		return false;
	}

	if (Record->CurrentMapId == TargetMapId && Record->InterMapTravelRemainingSec <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	if (Record->InterMapTravelDestinationMapId == TargetMapId
		&& Record->InterMapTravelRemainingSec > KINDA_SMALL_NUMBER
		&& ((TravelSpawnZoneId > 0 && Record->PendingTravelSpawnZoneId == TravelSpawnZoneId)
			|| (TravelSpawnZoneId <= 0 && Record->PendingTravelSpawnZoneId != 0)))
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (!bBypassCapacityCheck)
	{
		if (UGameInstance* GI = World ? World->GetGameInstance() : nullptr)
		{
			if (const UBTZGlobalContinuumSubsystem* Global = GI->GetSubsystem<UBTZGlobalContinuumSubsystem>())
			{
				if (!Global->CanMapAcceptIncomingSquad(TargetMapId, Record->bStoryCritical))
				{
					return false;
				}
			}
		}
	}

	if (ABTZBotCharacter* Bot = Record->OnlinePawn.Get())
	{
		if (IsValid(Bot) && !Bot->IsDead())
		{
			SnapshotFromBot(*Record, Bot, Record->SquadId);
			AuthorityDespawnPawnForRecord(*Record);
		}
	}

	Record->Presence = EBTZContinuumPresence::Offline;
	Record->InterMapTravelOriginMapId = Record->CurrentMapId;
	Record->InterMapTravelDestinationMapId = TargetMapId;
	const float InterMapTravelCostSec =
		(World && World->GetGameInstance() && World->GetGameInstance()->GetSubsystem<UBTZGlobalContinuumSubsystem>())
		? World->GetGameInstance()->GetSubsystem<UBTZGlobalContinuumSubsystem>()->ResolveInterMapTravelCost(Record->CurrentMapId, TargetMapId)
		: 30.f;
	Record->PendingTravelSpawnZoneId = TravelSpawnZoneId > 0 ? TravelSpawnZoneId : -1;
	Record->InterMapTravelRemainingSec = InterMapTravelCostSec;
	Record->InterMapTravelTotalSec = InterMapTravelCostSec;
	if (InterMapTravelCostSec <= KINDA_SMALL_NUMBER)
	{
		Record->CurrentMapId = TargetMapId;
		Record->InterMapTravelOriginMapId = NAME_None;
		Record->InterMapTravelDestinationMapId = NAME_None;
	}
	Record->CurrentZoneId = 0;
	Record->TargetZoneId = 0;
	Record->OfflineZoneTravelRemainingSec = 0.f;
	Record->OfflineZoneTravelTotalSec = 0.f;
	Record->OfflineZoneTravelOrigin = FVector::ZeroVector;
	Record->OfflineZoneTravelArrivalLocation = FVector::ZeroVector;
	Record->OfflineMoveGoal = FVector::ZeroVector;
	Record->PendingAnchorTravelId = 0;
	Record->AssignedJobId = NAME_None;
	Record->JobTimeAccumGameMinutes = 0.f;
	Record->JobPathNodeId = NAME_None;
	Record->JobPathLookIndex = 0;
	Record->JobPathDwellRemainingSec = 0.f;
	Record->JobPathDirection = 1;
	Record->bJobInterrupted = false;
	Record->bJobEnteredWork = false;
	Record->AnchorId = 0;
	Record->BoundAnchor = nullptr;
	MarkRuntimeSnapshotDirty();
	SyncGlobalRuntimeSnapshotIfNeeded();
	return true;
}

int32 UBTZContinuumSubsystem::AuthorityTransferSquadToMap(
	const int32 SquadId,
	const FName TargetMapId,
	const int32 TravelSpawnZoneId)
{
	if (SquadId == 0 || !TargetMapId.IsValid())
	{
		return 0;
	}

	bool bSquadStoryCritical = false;
	for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		if (Pair.Value.SquadId == SquadId
			&& Pair.Value.Presence != EBTZContinuumPresence::Dead
			&& Pair.Value.bStoryCritical)
		{
			bSquadStoryCritical = true;
			break;
		}
	}

	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GI = World->GetGameInstance())
		{
			if (const UBTZGlobalContinuumSubsystem* Global = GI->GetSubsystem<UBTZGlobalContinuumSubsystem>())
			{
				if (!Global->CanMapAcceptIncomingSquad(TargetMapId, bSquadStoryCritical))
				{
					return 0;
				}
			}
		}
	}

	int32 MovedCount = 0;
	for (TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		if (Pair.Value.SquadId != SquadId || Pair.Value.Presence == EBTZContinuumPresence::Dead)
		{
			continue;
		}

		// Capacity already reserved for the whole squad — bypass per-member re-check.
		if (AuthorityTransferAgentToMap(Pair.Value.AgentId, TargetMapId, TravelSpawnZoneId, true))
		{
			++MovedCount;
		}
	}

	if (MovedCount > 0)
	{
		MarkRuntimeSnapshotDirty();
		SyncGlobalRuntimeSnapshotIfNeeded();
	}

	return MovedCount;
}

FBTZContinuumAgentId UBTZContinuumSubsystem::AuthorityRegisterOnlineAgent(ABTZBotCharacter* Bot, const int32 SquadId)
{
	FBTZContinuumAgentId Result;
	if (!Bot || !Bot->HasAuthority())
	{
		return Result;
	}

	UWorld* World = Bot->GetWorld();
	if (!World || !World->GetAuthGameMode())
	{
		return Result;
	}

	if (FBTZContinuumAgentRecord* Existing = FindLoadedRecordForSquadMember(
		SquadId,
		Bot->GetSquadRole(),
		GetContinuumCurrentMapId(World)))
	{
		Result = Existing->AgentId;
		Existing->OnlinePawn = Bot;
		Existing->Presence = EBTZContinuumPresence::Online;
		SnapshotFromBot(*Existing, Bot, SquadId);
		Existing->WorldLocation = Bot->GetActorLocation();
		Bot->AuthoritySetContinuumAgentId(Result);
		Bot->AuthoritySetContinuumSuspended(false);
		AuthorityResolveAgentZone(*Existing);
		AuthorityBindAgentToBestAnchor(Bot);
		if (ABTZBotSquad* Squad = AuthorityEnsureSquadForRecord(*Existing))
		{
			if (UBTZBotSquadMemberComponent* MC = Bot->GetSquadMemberComponent())
			{
				if (!MC->GetSquad())
				{
					Squad->AuthorityContinuumReattachMember(Bot, Existing->SquadRole);
				}
			}
			UBTZBotSquadBehaviorApplicator::ApplyMemberModifiers(Bot, Squad);
		}
		if (ABTZAIController* AIC = Cast<ABTZAIController>(Bot->GetController()))
		{
			AIC->AuthorityActivateBot();
		}
		MarkRuntimeSnapshotDirty();
		SyncGlobalRuntimeSnapshotIfNeeded();
		return Result;
	}

	const int32 NewId = AllocateAgentId();
	Result.Value = NewId;

	FBTZContinuumAgentRecord Record;
	Record.AgentId = Result;
	SnapshotFromBot(Record, Bot, SquadId);
	Agents.Add(NewId, Record);

	Bot->AuthoritySetContinuumAgentId(Result);
	Bot->AuthoritySetContinuumSuspended(false);
	AuthorityBindAgentToBestAnchor(Bot);
	if (ABTZAIController* AIC = Cast<ABTZAIController>(Bot->GetController()))
	{
		AIC->AuthorityActivateBot();
	}
	MarkRuntimeSnapshotDirty();
	SyncGlobalRuntimeSnapshotIfNeeded();
	return Result;
}

void UBTZContinuumSubsystem::AuthorityRegisterSquadMembers(ABTZBotSquad* Squad, const TArray<ABTZBotCharacter*>& Bots)
{
	if (!Squad || !Squad->HasAuthority())
	{
		return;
	}

	const int32 SquadId = Squad->GetSquadId();
	for (ABTZBotCharacter* Bot : Bots)
	{
		if (!IsValid(Bot) || Bot->IsDead())
		{
			continue;
		}

		if (Bot->GetContinuumAgentId().IsValid())
		{
			if (FBTZContinuumAgentRecord* Existing = Agents.Find(Bot->GetContinuumAgentId().Value))
			{
				SnapshotFromBot(*Existing, Bot, SquadId);
			}
			continue;
		}

		AuthorityRegisterOnlineAgent(Bot, SquadId);
	}
}

void UBTZContinuumSubsystem::AuthorityFreezeDeadAgentRecord(
	FBTZContinuumAgentRecord& Record,
	const FVector& DeathWorldLocation)
{
	Record.WorldLocation = DeathWorldLocation;
	Record.Presence = EBTZContinuumPresence::Dead;
	Record.HealthRatio = 0.f;
	Record.TargetZoneId = 0;
	Record.OfflineZoneTravelRemainingSec = 0.f;
	Record.OfflineZoneTravelTotalSec = 0.f;
	Record.OfflineZoneTravelOrigin = FVector::ZeroVector;
	Record.OfflineZoneTravelArrivalLocation = FVector::ZeroVector;
	Record.OfflineMoveGoal = FVector::ZeroVector;
	FBTZContinuumJobAssignment::AuthorityClearJobProgress(Record);
}

void UBTZContinuumSubsystem::AuthorityApplyOfflineCombatDeath(const int32 AgentId)
{
	FBTZContinuumAgentRecord* Record = Agents.Find(AgentId);
	if (!Record || Record->Presence == EBTZContinuumPresence::Dead)
	{
		return;
	}

	const FVector PinnedDeathLocation = Record->WorldLocation;
	const int32 SquadId = Record->SquadId;

	if (ABTZBotCharacter* Bot = Record->OnlinePawn.Get())
	{
		if (IsValid(Bot) && !Bot->IsDead())
		{
			Bot->SetActorLocation(PinnedDeathLocation, false, nullptr, ETeleportType::TeleportPhysics);
			Bot->AuthorityDie(nullptr);
		}
	}

	if (Record->Presence != EBTZContinuumPresence::Dead)
	{
		AuthorityFreezeDeadAgentRecord(*Record, PinnedDeathLocation);

		if (ABTZBotCharacter* Bot = Record->OnlinePawn.Get())
		{
			if (IsValid(Bot))
			{
				Bot->SetActorLocation(PinnedDeathLocation, false, nullptr, ETeleportType::TeleportPhysics);
				if (Bot->IsContinuumSuspended())
				{
					Bot->Destroy();
					Record->OnlinePawn = nullptr;
				}
			}
			else
			{
				Record->OnlinePawn = nullptr;
			}
		}

		if (SquadId != 0)
		{
			if (ABTZBotSquad* Squad = FindSquadById(SquadId))
			{
				Squad->AuthorityOnContinuumOfflineMemberDied();
			}
		}
	}
}

void UBTZContinuumSubsystem::AuthorityNotifyOfflineCombatResolved(
	const FVector& Location,
	const EBTZFactionId FactionA,
	const EBTZFactionId FactionB,
	const bool bSideAWon)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	LastOfflineCombatLocation = Location;
	LastOfflineCombatDebugTime = World->GetTimeSeconds();

	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	if (!Settings || !Settings->bDrawContinuumDebug)
	{
		return;
	}

	const FString Label = FString::Printf(
		TEXT("Offline combat %s vs %s (%s)"),
		*UEnum::GetValueAsString(FactionA),
		*UEnum::GetValueAsString(FactionB),
		bSideAWon ? TEXT("A wins") : TEXT("B wins"));
	DrawDebugSphere(World, Location, 90.f, 10, FColor::Red, false, 2.5f, 0, 3.f);
	DrawDebugString(World, Location + FVector(0.f, 0.f, 120.f), Label, nullptr, FColor::Orange, 2.5f);
}

void UBTZContinuumSubsystem::AuthorityOnAgentDied(ABTZBotCharacter* Bot)
{
	if (!Bot || !Bot->HasAuthority())
	{
		return;
	}

	const FBTZContinuumAgentId AgentId = Bot->GetContinuumAgentId();
	if (!AgentId.IsValid())
	{
		return;
	}

	FBTZContinuumAgentRecord* Record = Agents.Find(AgentId.Value);
	if (!Record)
	{
		return;
	}

	const bool bWasSuspended = Bot->IsContinuumSuspended();
	Bot->AuthoritySetContinuumSuspended(false);

	if (const UBTZContinuumSettings* EconomySettings = UBTZContinuumSettings::Get();
		!EconomySettings || EconomySettings->bEnableOfflineEconomy)
	{
		UBTZContinuumOfflineEconomy::AuthoritySyncRecordLootFromPawn(*Record, Bot);
	}

	AuthorityFreezeDeadAgentRecord(*Record, Bot->GetActorLocation());

	if (bWasSuspended)
	{
		Bot->Destroy();
		Record->OnlinePawn = nullptr;
	}
	else
	{
		Bot->SetActorHiddenInGame(false);
		Record->OnlinePawn = Bot;
	}

	MarkRuntimeSnapshotDirty();
	SyncGlobalRuntimeSnapshotIfNeeded();
}

ABTZBotCharacter* UBTZContinuumSubsystem::GetOnlinePawn(const FBTZContinuumAgentId AgentId) const
{
	if (!AgentId.IsValid())
	{
		return nullptr;
	}
	if (const FBTZContinuumAgentRecord* Record = Agents.Find(AgentId.Value))
	{
		if (Record->Presence == EBTZContinuumPresence::Online)
		{
			return Record->OnlinePawn.Get();
		}
	}
	return nullptr;
}
