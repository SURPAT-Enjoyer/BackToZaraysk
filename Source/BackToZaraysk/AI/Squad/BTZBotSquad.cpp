#include "BTZBotSquad.h"

#include "BTZBotSquadAwareness.h"
#include "BTZBotSquadBehaviorApplicator.h"
#include "BTZBotSquadMemberComponent.h"
#include "BTZBotSquadMergeSubsystem.h"
#include "BTZBotSquadSettings.h"
#include "DrawDebugHelpers.h"
#include "BackToZaraysk/AI/BTZAIController.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/AI/BTZBotMindComponent.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BackToZaraysk/Health/BTZHealthComponent.h"
#include "BackToZaraysk/Health/BTZKnockdownSettings.h"

namespace
{
	static int32 GNextSquadId = 1;

	static const EBTZBotSquadRole GNonLeaderRolePool[] = {
		EBTZBotSquadRole::Assault,
		EBTZBotSquadRole::Sniper,
		EBTZBotSquadRole::Support,
		EBTZBotSquadRole::Heavy,
		EBTZBotSquadRole::Medic,
		EBTZBotSquadRole::Engineer,
	};
}

ABTZBotSquad::ABTZBotSquad()
{
	PrimaryActorTick.bCanEverTick = true;
	SetReplicates(false);
}

void ABTZBotSquad::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		if (UBTZBotSquadMergeSubsystem* MergeSys = GetWorld()->GetSubsystem<UBTZBotSquadMergeSubsystem>())
		{
			MergeSys->RegisterSquad(this);
		}
	}
}

void ABTZBotSquad::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		AuthorityCancelMerge();
		if (UWorld* World = GetWorld())
		{
			if (UBTZBotSquadMergeSubsystem* MergeSys = World->GetSubsystem<UBTZBotSquadMergeSubsystem>())
			{
				MergeSys->UnregisterSquad(this);
			}
		}
	}
	Super::EndPlay(EndPlayReason);
}

void ABTZBotSquad::InitializeSquad(
	const int32 InSquadId,
	const int32 InSquadSeed,
	const FVector& InRallyPoint,
	const int32 InInitialMemberCount,
	const EBTZFactionId InFactionId)
{
	SquadId = InSquadId;
	SquadSeed = InSquadSeed;
	RallyPoint = InRallyPoint;
	InitialMemberCount = FMath::Max(0, InInitialMemberCount);
	FactionId = InFactionId;
	Blackboard.RallyPoint = InRallyPoint;
}

bool ABTZBotSquad::IsIncomplete() const
{
	if (InitialMemberCount <= 0)
	{
		return false;
	}
	return GetAliveMemberCount() + ContinuumOfflineMemberCount < InitialMemberCount;
}

bool ABTZBotSquad::CanParticipateInMerge() const
{
	if (!HasAuthority() || bMergeInProgress || GetAliveMemberCount() <= 0)
	{
		return false;
	}

	if (const UWorld* World = GetWorld())
	{
		if (World->GetTimeSeconds() < MergeCooldownUntilTime)
		{
			return false;
		}
	}

	if (const ABTZBotCharacter* L = GetLeader())
	{
		if (L->IsContinuumSuspended())
		{
			return false;
		}
	}

	return IsIncomplete() && IsValidLivingMember(GetLeader());
}

EBTZBotSquadRole ABTZBotSquad::PickRandomNonLeaderRole(const int32 Seed)
{
	const int32 SafeSeed = Seed != 0 ? Seed : FMath::Rand();
	FRandomStream Rng(SafeSeed);
	return GNonLeaderRolePool[Rng.RandRange(0, UE_ARRAY_COUNT(GNonLeaderRolePool) - 1)];
}

bool ABTZBotSquad::IsValidLivingMember(const ABTZBotCharacter* Bot)
{
	return IsValid(Bot) && Bot->HasAuthority() && !Bot->IsDead();
}

int32 ABTZBotSquad::GetAliveMemberCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<ABTZBotCharacter>& M : Members)
	{
		if (IsValidLivingMember(M.Get()))
		{
			++Count;
		}
	}
	return Count;
}

ABTZBotCharacter* ABTZBotSquad::GetLeader() const
{
	return Leader.Get();
}

void ABTZBotSquad::AuthorityRegisterMember(ABTZBotCharacter* Bot, const EBTZBotSquadRole InitialRole)
{
	if (!HasAuthority() || !IsValidLivingMember(Bot))
	{
		return;
	}

	Members.AddUnique(Bot);
	if (UBTZBotSquadMemberComponent* MC = Bot->GetSquadMemberComponent())
	{
		MC->AuthorityBindSquad(this, InitialRole);
	}
	if (InitialRole == EBTZBotSquadRole::Leader)
	{
		Leader = Bot;
	}
}

void ABTZBotSquad::AuthorityFinalizeSquad()
{
	if (!HasAuthority())
	{
		return;
	}

	// Гарантируем ровно одного лидера: если нет — случайный живой член.
	TArray<ABTZBotCharacter*> Living;
	for (const TWeakObjectPtr<ABTZBotCharacter>& M : Members)
	{
		if (ABTZBotCharacter* B = M.Get(); IsValidLivingMember(B))
		{
			Living.Add(B);
		}
	}
	if (Living.Num() == 0)
	{
		return;
	}

	bool bHasLeader = false;
	for (ABTZBotCharacter* B : Living)
	{
		if (B->GetSquadRole() == EBTZBotSquadRole::Leader)
		{
			Leader = B;
			bHasLeader = true;
			break;
		}
	}

	if (!bHasLeader)
	{
		const int32 SafeSeed = SquadSeed != 0 ? SquadSeed : FMath::Rand();
		FRandomStream Rng(SafeSeed ^ 0x7F4A1C3Du);
		ABTZBotCharacter* Pick = Living[Rng.RandRange(0, Living.Num() - 1)];
		if (UBTZBotSquadMemberComponent* MC = Pick->GetSquadMemberComponent())
		{
			MC->AuthoritySetSquadRole(EBTZBotSquadRole::Leader);
		}
		Leader = Pick;
	}

	AuthorityRefreshAllMemberModifiers();
	if (ABTZBotCharacter* L = Leader.Get())
	{
		AuthoritySyncLongTermGoalFromLeader(L);
	}
	UpdateBlackboard();
}

void ABTZBotSquad::AuthorityRefreshAllMemberModifiers()
{
	for (const TWeakObjectPtr<ABTZBotCharacter>& M : Members)
	{
		if (ABTZBotCharacter* B = M.Get(); IsValidLivingMember(B))
		{
			UBTZBotSquadBehaviorApplicator::ApplyMemberModifiers(B, this);
		}
	}
}

void ABTZBotSquad::AuthorityContinuumDetachMember(ABTZBotCharacter* Bot)
{
	if (!HasAuthority() || !Bot)
	{
		return;
	}

	const bool bWasLeader = Leader.Get() == Bot;
	Members.RemoveAll([Bot](const TWeakObjectPtr<ABTZBotCharacter>& M)
	{
		return M.Get() == Bot;
	});

	if (UBTZBotSquadMemberComponent* MC = Bot->GetSquadMemberComponent())
	{
		MC->AuthorityUnbindSquad();
	}

	if (bWasLeader)
	{
		Leader = nullptr;
	}

	++ContinuumOfflineMemberCount;
	UpdateBlackboard();
}

void ABTZBotSquad::AuthorityContinuumReattachMember(ABTZBotCharacter* Bot, const EBTZBotSquadRole InRole)
{
	if (!HasAuthority() || !IsValidLivingMember(Bot))
	{
		return;
	}

	Bot->SetSquadRole(InRole);
	AuthorityRegisterMember(Bot, InRole);
	ContinuumOfflineMemberCount = FMath::Max(0, ContinuumOfflineMemberCount - 1);
	AuthorityRefreshAllMemberModifiers();
	if (InRole == EBTZBotSquadRole::Leader)
	{
		AuthoritySyncLongTermGoalFromLeader(Bot);
	}
	UpdateBlackboard();
}

void ABTZBotSquad::AuthorityOnContinuumOfflineMemberDied()
{
	if (!HasAuthority())
	{
		return;
	}

	ContinuumOfflineMemberCount = FMath::Max(0, ContinuumOfflineMemberCount - 1);
	if (GetAliveMemberCount() <= 0 && ContinuumOfflineMemberCount <= 0)
	{
		Leader = nullptr;
		SetLifeSpan(2.f);
	}
}

void ABTZBotSquad::AuthorityOnMemberDied(ABTZBotCharacter* Bot)
{
	if (!HasAuthority() || !Bot)
	{
		return;
	}

	if (bMergeInProgress)
	{
		AuthorityCancelMerge();
	}

	const bool bWasLeader = Leader.Get() == Bot;
	Members.RemoveAll([Bot](const TWeakObjectPtr<ABTZBotCharacter>& M)
	{
		return M.Get() == Bot;
	});

	if (UBTZBotSquadMemberComponent* MC = Bot->GetSquadMemberComponent())
	{
		MC->AuthorityUnbindSquad();
	}

	if (GetAliveMemberCount() <= 0)
	{
		Leader = nullptr;
		SetLifeSpan(2.f);
		return;
	}

	if (bWasLeader)
	{
		AuthorityOnLeaderEliminated();
	}
	else
	{
		AuthorityRefreshAllMemberModifiers();
		UpdateBlackboard();
	}
}

void ABTZBotSquad::AuthorityOnLeaderEliminated()
{
	Leader = nullptr;
	Blackboard.bLeaderChangedRecently = true;
	if (UWorld* W = GetWorld())
	{
		LeaderChangedUntilTime = W->GetTimeSeconds() + 3.f;
	}
	Blackboard.Doctrine = EBTZSquadDoctrine::Regroup;
	AuthorityPromoteRandomMemberToLeader();
}

void ABTZBotSquad::AuthorityPromoteRandomMemberToLeader()
{
	TArray<ABTZBotCharacter*> Living;
	for (const TWeakObjectPtr<ABTZBotCharacter>& M : Members)
	{
		if (ABTZBotCharacter* B = M.Get(); IsValidLivingMember(B))
		{
			Living.Add(B);
		}
	}
	if (Living.Num() == 0)
	{
		SetLifeSpan(2.f);
		return;
	}

	const int32 SafeSeed = (SquadSeed ^ GetAliveMemberCount() ^ Living.Num());
	FRandomStream Rng(SafeSeed != 0 ? SafeSeed : FMath::Rand());
	ABTZBotCharacter* NewLeader = Living[Rng.RandRange(0, Living.Num() - 1)];

	for (ABTZBotCharacter* B : Living)
	{
		if (UBTZBotSquadMemberComponent* MC = B->GetSquadMemberComponent())
		{
			if (B == NewLeader)
			{
				MC->AuthoritySetSquadRole(EBTZBotSquadRole::Leader);
			}
			else if (MC->GetSquadRole() == EBTZBotSquadRole::Leader)
			{
				MC->AuthoritySetSquadRole(EBTZBotSquadRole::Assault);
			}
		}
	}

	Leader = NewLeader;
	AuthoritySyncLongTermGoalFromLeader(NewLeader);
	AuthorityRefreshAllMemberModifiers();
	UpdateBlackboard();
}

void ABTZBotSquad::AuthoritySetSquadLongTermGoal(const EBTZBotLongTermGoal NewGoal)
{
	if (!HasAuthority() || NewGoal == EBTZBotLongTermGoal::None)
	{
		return;
	}

	SquadLongTermGoal = NewGoal;
	Blackboard.SquadLongTermGoal = NewGoal;

	for (const TWeakObjectPtr<ABTZBotCharacter>& M : Members)
	{
		ABTZBotCharacter* Bot = M.Get();
		if (!IsValidLivingMember(Bot))
		{
			continue;
		}
		if (UBTZBotMotivationComponent* Mot = Bot->FindComponentByClass<UBTZBotMotivationComponent>())
		{
			Mot->ApplySquadLongTermGoal(NewGoal);
		}
	}
}

void ABTZBotSquad::AuthoritySyncLongTermGoalFromLeader(ABTZBotCharacter* LeaderBot)
{
	if (!HasAuthority() || !IsValidLivingMember(LeaderBot))
	{
		return;
	}

	UBTZBotMotivationComponent* LeaderMot = LeaderBot->FindComponentByClass<UBTZBotMotivationComponent>();
	if (!LeaderMot)
	{
		return;
	}

	EBTZBotLongTermGoal NewGoal = LeaderMot->GetSpawnLongTermGoal();
	if (NewGoal == EBTZBotLongTermGoal::None)
	{
		NewGoal = LeaderMot->GetLongTermGoal();
	}
	if (NewGoal == EBTZBotLongTermGoal::None)
	{
		return;
	}

	AuthoritySetSquadLongTermGoal(NewGoal);
}

void ABTZBotSquad::AuthorityDetachMember(ABTZBotCharacter* Bot)
{
	if (!HasAuthority() || !Bot)
	{
		return;
	}

	Members.RemoveAll([Bot](const TWeakObjectPtr<ABTZBotCharacter>& M)
	{
		return M.Get() == Bot;
	});
	if (Leader.Get() == Bot)
	{
		Leader = nullptr;
	}
}

void ABTZBotSquad::AuthorityBeginMergeWith(ABTZBotSquad* Partner)
{
	if (!HasAuthority() || !Partner || Partner == this)
	{
		return;
	}
	if (bMergeInProgress || !CanParticipateInMerge() || !Partner->CanParticipateInMerge())
	{
		return;
	}

	MergePartner = Partner;
	bMergeInProgress = true;
	Blackboard.Doctrine = EBTZSquadDoctrine::Merge;
	AssignSquadOrders();
}

void ABTZBotSquad::AuthorityCancelMerge()
{
	if (!HasAuthority())
	{
		return;
	}

	if (ABTZBotSquad* Partner = MergePartner.Get())
	{
		if (Partner->MergePartner.Get() == this)
		{
			Partner->MergePartner = nullptr;
			Partner->bMergeInProgress = false;
			if (Partner->GetAliveMemberCount() > 0)
			{
				Partner->UpdateBlackboard();
				Partner->AssignSquadOrders();
			}
		}
	}

	MergePartner = nullptr;
	bMergeInProgress = false;
	if (GetAliveMemberCount() > 0)
	{
		UpdateBlackboard();
		AssignSquadOrders();
	}
}

void ABTZBotSquad::AuthorityCompleteMergeWith(ABTZBotSquad* Guest)
{
	if (!HasAuthority() || !Guest || Guest == this)
	{
		return;
	}
	if (!bMergeInProgress || MergePartner.Get() != Guest || Guest->MergePartner.Get() != this)
	{
		return;
	}

	ABTZBotCharacter* LeaderA = GetLeader();
	ABTZBotCharacter* LeaderB = Guest->GetLeader();
	if (!IsValidLivingMember(LeaderA) || !IsValidLivingMember(LeaderB))
	{
		AuthorityCancelMerge();
		Guest->AuthorityCancelMerge();
		return;
	}

	const int32 MergeSeed = SquadSeed ^ Guest->SquadSeed ^ GetAliveMemberCount() ^ Guest->GetAliveMemberCount();
	FRandomStream Rng(MergeSeed != 0 ? MergeSeed : FMath::Rand());
	ABTZBotCharacter* WinningLeader = Rng.RandRange(0, 1) == 0 ? LeaderA : LeaderB;
	ABTZBotCharacter* LosingLeader = WinningLeader == LeaderA ? LeaderB : LeaderA;

	AuthorityAbsorbSquad(Guest, WinningLeader, LosingLeader);
	Guest->AuthorityCancelMerge();
	AuthorityCancelMerge();
}

void ABTZBotSquad::AuthorityAbsorbSquad(
	ABTZBotSquad* Guest,
	ABTZBotCharacter* WinningLeader,
	ABTZBotCharacter* LosingLeader)
{
	if (!HasAuthority() || !Guest || !IsValidLivingMember(WinningLeader) || !IsValidLivingMember(LosingLeader))
	{
		return;
	}

	InitialMemberCount += Guest->InitialMemberCount;

	TArray<ABTZBotCharacter*> ToTransfer;
	for (const TWeakObjectPtr<ABTZBotCharacter>& M : Guest->Members)
	{
		if (ABTZBotCharacter* B = M.Get(); IsValidLivingMember(B))
		{
			ToTransfer.Add(B);
		}
	}

	for (ABTZBotCharacter* Bot : ToTransfer)
	{
		Guest->AuthorityDetachMember(Bot);
		const EBTZBotSquadRole ExistingRole = Bot->GetSquadRole();
		AuthorityRegisterMember(Bot, ExistingRole);
	}

	for (const TWeakObjectPtr<ABTZBotCharacter>& M : Members)
	{
		ABTZBotCharacter* Bot = M.Get();
		if (!IsValidLivingMember(Bot))
		{
			continue;
		}
		if (UBTZBotSquadMemberComponent* MC = Bot->GetSquadMemberComponent())
		{
			if (Bot == WinningLeader)
			{
				MC->AuthoritySetSquadRole(EBTZBotSquadRole::Leader);
			}
			else if (Bot == LosingLeader)
			{
				MC->AuthoritySetSquadRole(PickRandomNonLeaderRole(SquadSeed ^ Bot->LoadoutRandomSeed));
			}
			else if (MC->GetSquadRole() == EBTZBotSquadRole::Leader)
			{
				MC->AuthoritySetSquadRole(EBTZBotSquadRole::Assault);
			}
		}
	}

	Leader = WinningLeader;
	Guest->Members.Reset();
	Guest->Leader = nullptr;
	Guest->SetLifeSpan(2.f);

	AuthorityApplyPostMergeState();
	AuthorityStartMergeCooldown();
	AuthoritySyncLongTermGoalFromLeader(WinningLeader);
	AuthorityRefreshAllMemberModifiers();
	UpdateBlackboard();
	AssignSquadOrders();
}

void ABTZBotSquad::UpdateDoctrineFromGoalAndThreat()
{
	const bool bEnemyKnown = Blackboard.SharedEnemy.IsValid();
	const bool bSquadFighting = UBTZBotSquadAwareness::SquadAnyMemberInActiveCombat(this);

	switch (SquadLongTermGoal)
	{
	case EBTZBotLongTermGoal::KillTarget:
		if (bEnemyKnown)
		{
			if (Blackboard.bLeaderChangedRecently)
			{
				Blackboard.Doctrine = EBTZSquadDoctrine::Regroup;
			}
			else if (Blackboard.Doctrine == EBTZSquadDoctrine::Regroup)
			{
				Blackboard.Doctrine = EBTZSquadDoctrine::Engage;
			}
			else if (Blackboard.Doctrine != EBTZSquadDoctrine::Retreat)
			{
				Blackboard.Doctrine = EBTZSquadDoctrine::Engage;
			}
		}
		else if (Blackboard.Doctrine == EBTZSquadDoctrine::Engage
			|| Blackboard.Doctrine == EBTZSquadDoctrine::Regroup)
		{
			Blackboard.Doctrine = EBTZSquadDoctrine::Patrol;
		}
		break;

	case EBTZBotLongTermGoal::Survive:
		if (bEnemyKnown)
		{
			if (bSquadFighting)
			{
				if (Blackboard.bLeaderChangedRecently)
				{
					Blackboard.Doctrine = EBTZSquadDoctrine::Regroup;
				}
				else if (Blackboard.Doctrine == EBTZSquadDoctrine::Regroup)
				{
					Blackboard.Doctrine = EBTZSquadDoctrine::Hold;
				}
				else if (Blackboard.Doctrine != EBTZSquadDoctrine::Retreat)
				{
					Blackboard.Doctrine = EBTZSquadDoctrine::Hold;
				}
			}
			else
			{
				Blackboard.Doctrine = EBTZSquadDoctrine::Retreat;
			}
		}
		else if (Blackboard.Doctrine == EBTZSquadDoctrine::Engage
			|| Blackboard.Doctrine == EBTZSquadDoctrine::Regroup
			|| Blackboard.Doctrine == EBTZSquadDoctrine::Hold)
		{
			Blackboard.Doctrine = EBTZSquadDoctrine::Patrol;
		}
		break;

	case EBTZBotLongTermGoal::Money:
	case EBTZBotLongTermGoal::Trade:
	case EBTZBotLongTermGoal::RevealZone:
	case EBTZBotLongTermGoal::Migration:
	default:
		if (bEnemyKnown && bSquadFighting)
		{
			if (Blackboard.bLeaderChangedRecently)
			{
				Blackboard.Doctrine = EBTZSquadDoctrine::Regroup;
			}
			else if (Blackboard.Doctrine == EBTZSquadDoctrine::Regroup)
			{
				Blackboard.Doctrine = EBTZSquadDoctrine::Engage;
			}
			else if (Blackboard.Doctrine != EBTZSquadDoctrine::Retreat)
			{
				Blackboard.Doctrine = EBTZSquadDoctrine::Engage;
			}
		}
		else if (bEnemyKnown)
		{
			if (Blackboard.Doctrine == EBTZSquadDoctrine::Engage
				|| Blackboard.Doctrine == EBTZSquadDoctrine::Regroup)
			{
				Blackboard.Doctrine = EBTZSquadDoctrine::Patrol;
			}
			else if (Blackboard.Doctrine != EBTZSquadDoctrine::Retreat)
			{
				Blackboard.Doctrine = EBTZSquadDoctrine::Patrol;
			}
		}
		else if (Blackboard.Doctrine == EBTZSquadDoctrine::Engage
			|| Blackboard.Doctrine == EBTZSquadDoctrine::Regroup)
		{
			Blackboard.Doctrine = EBTZSquadDoctrine::Patrol;
		}
		break;
	}

	if (!bEnemyKnown && !bSquadFighting
		&& Blackboard.Doctrine == EBTZSquadDoctrine::Idle)
	{
		Blackboard.Doctrine = EBTZSquadDoctrine::Patrol;
	}
}

void ABTZBotSquad::AuthorityApplyPostMergeState()
{
	const int32 Alive = GetAliveMemberCount();
	const UBTZBotSquadSettings* Settings = UBTZBotSquadSettings::Get();
	const int32 FullThreshold = Settings ? FMath::Max(1, Settings->MergeFullSquadMinAlive) : 5;

	if (Alive >= FullThreshold)
	{
		InitialMemberCount = FullThreshold;
	}
}

void ABTZBotSquad::AuthorityStartMergeCooldown()
{
	const UBTZBotSquadSettings* Settings = UBTZBotSquadSettings::Get();
	if (!Settings || Settings->MergeCooldownSec <= 0.f)
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		MergeCooldownUntilTime = World->GetTimeSeconds() + Settings->MergeCooldownSec;
	}
}

void ABTZBotSquad::CollectMemberSnapshot(
	ABTZBotCharacter* Bot,
	UBTZBotSquadMemberComponent* MemberComp,
	FBTZSquadMemberSnapshot& OutSnap) const
{
	if (!Bot || !MemberComp)
	{
		return;
	}

	OutSnap.Member = Bot;
	OutSnap.Role = MemberComp->GetSquadRole();
	OutSnap.Location = Bot->GetActorLocation();
	OutSnap.SquadOrder = MemberComp->GetSquadOrder();
	OutSnap.bIsDead = Bot->IsDead();
	OutSnap.bIsKnockedDown = Bot->IsKnockedDown();

	if (const UBTZHealthComponent* Health = Bot->HealthComponent)
	{
		const float MaxH = Health->GetMaxTotalHealth();
		OutSnap.HealthRatio = MaxH > KINDA_SMALL_NUMBER ? Health->GetTotalHealth() / MaxH : 0.f;
	}

	if (AActor* ReportedTarget = MemberComp->GetReportedCombatTarget())
	{
		OutSnap.CombatTarget = ReportedTarget;
		OutSnap.LastKnownEnemyLocation = MemberComp->GetReportedLastKnownEnemy();
	}
	else if (const ABTZAIController* AIC = Cast<ABTZAIController>(Bot->GetController()))
	{
		if (AActor* Target = AIC->GetTrackedCombatTarget())
		{
			OutSnap.CombatTarget = Target;
			OutSnap.LastKnownEnemyLocation = AIC->GetLastKnownTargetLocation();
		}
	}
	OutSnap.CoverLocation = MemberComp->GetReportedCoverLocation();
	OutSnap.bInCover = MemberComp->GetReportedInCover();
}

void ABTZBotSquad::UpdateBlackboard()
{
	Blackboard.Members.Reset();
	Blackboard.AliveCount = 0;
	Blackboard.Leader = Leader;

	AActor* BestEnemy = nullptr;
	float BestEnemyDistSq = TNumericLimits<float>::Max();

	for (const TWeakObjectPtr<ABTZBotCharacter>& M : Members)
	{
		ABTZBotCharacter* Bot = M.Get();
		if (!IsValid(Bot))
		{
			continue;
		}
		UBTZBotSquadMemberComponent* MC = Bot->GetSquadMemberComponent();
		if (!MC)
		{
			continue;
		}

		FBTZSquadMemberSnapshot Snap;
		CollectMemberSnapshot(Bot, MC, Snap);
		Blackboard.Members.Add(Snap);

		if (!Snap.bIsDead)
		{
			++Blackboard.AliveCount;
			if (AActor* T = Snap.CombatTarget.Get())
			{
				const float DistSq = Leader.IsValid()
					? FVector::DistSquared(Leader->GetActorLocation(), T->GetActorLocation())
					: FVector::DistSquared(Snap.Location, T->GetActorLocation());
				if (DistSq < BestEnemyDistSq)
				{
					BestEnemyDistSq = DistSq;
					BestEnemy = T;
					Blackboard.SharedEnemyLastKnown = Snap.LastKnownEnemyLocation;
				}
			}
		}
	}

	Blackboard.SharedEnemy = BestEnemy;
	const UBTZBotSquadSettings* Settings = UBTZBotSquadSettings::Get();
	const float AggMul = Settings ? Settings->GetAggressionMultiplierForAliveCount(Blackboard.AliveCount) : 1.f;
	Blackboard.SquadStrength = FMath::Clamp(static_cast<float>(Blackboard.AliveCount) / 5.f * AggMul, 0.f, 2.f);

	if (ABTZBotCharacter* L = Leader.Get())
	{
		RallyPoint = L->GetActorLocation();
		Blackboard.RallyPoint = RallyPoint;
	}

	if (UWorld* W = GetWorld())
	{
		if (Blackboard.bLeaderChangedRecently && W->GetTimeSeconds() >= LeaderChangedUntilTime)
		{
			Blackboard.bLeaderChangedRecently = false;
		}
	}
}

void ABTZBotSquad::AssignSquadOrders()
{
	ABTZBotCharacter* L = Leader.Get();
	if (!IsValidLivingMember(L))
	{
		return;
	}

	if (bMergeInProgress && MergePartner.IsValid())
	{
		for (const TWeakObjectPtr<ABTZBotCharacter>& M : Members)
		{
			ABTZBotCharacter* Bot = M.Get();
			if (!IsValidLivingMember(Bot))
			{
				continue;
			}
			UBTZBotSquadMemberComponent* MC = Bot->GetSquadMemberComponent();
			if (!MC)
			{
				continue;
			}

			MC->AuthoritySetAssistTarget(nullptr);
			if (Bot == L)
			{
				MC->AuthoritySetSquadOrder(EBTZSquadOrder::MergeMeetLeader);
			}
			else
			{
				MC->AuthoritySetSquadOrder(EBTZSquadOrder::FollowLeader);
			}
		}
		return;
	}

	const UBTZBotSquadSettings* Settings = UBTZBotSquadSettings::Get();
	const float MedicThreshold = Settings ? Settings->MedicAssistHealthRatio : 0.45f;
	const UBTZKnockdownSettings* KnockdownSettings = GetDefault<UBTZKnockdownSettings>();
	const float MedicSearchRadius = KnockdownSettings ? KnockdownSettings->MedicKnockdownSearchRadiusCm : 2500.f;

	ABTZBotCharacter* KnockedDownAlly = UBTZBotSquadAwareness::FindKnockedDownAllyNeedingRevive(this);
	ABTZBotCharacter* WoundedAlly = UBTZBotSquadAwareness::FindWoundedAllyNeedingAssist(this, MedicThreshold);

	bool bFlankLeftTaken = UBTZBotSquadAwareness::IsFlankOrderTaken(this, EBTZSquadOrder::FlankLeft, nullptr);
	bool bFlankRightTaken = UBTZBotSquadAwareness::IsFlankOrderTaken(this, EBTZSquadOrder::FlankRight, nullptr);

	for (const TWeakObjectPtr<ABTZBotCharacter>& M : Members)
	{
		ABTZBotCharacter* Bot = M.Get();
		if (!IsValidLivingMember(Bot))
		{
			continue;
		}
		UBTZBotSquadMemberComponent* MC = Bot->GetSquadMemberComponent();
		if (!MC)
		{
			continue;
		}

		const EBTZBotSquadRole MemberRole = MC->GetSquadRole();

		if (Blackboard.Doctrine == EBTZSquadDoctrine::Retreat
			|| Blackboard.Doctrine == EBTZSquadDoctrine::Regroup)
		{
			MC->AuthoritySetAssistTarget(nullptr);
			MC->AuthoritySetSquadOrder(EBTZSquadOrder::RetreatToRally);
			continue;
		}

		if (MemberRole == EBTZBotSquadRole::Medic)
		{
			ABTZBaseCharacter* ReviveTarget = nullptr;
			if (IsValid(KnockedDownAlly))
			{
				ReviveTarget = KnockedDownAlly;
			}
			else if (ABTZBaseCharacter* Nearby = UBTZBotSquadAwareness::FindKnockedDownCharacterNearMedic(Bot, MedicSearchRadius))
			{
				ReviveTarget = Nearby;
			}
			else if (IsValid(WoundedAlly))
			{
				ReviveTarget = WoundedAlly;
			}

			if (IsValid(ReviveTarget))
			{
				MC->AuthoritySetAssistTarget(ReviveTarget);
				MC->AuthoritySetSquadOrder(EBTZSquadOrder::AssistWounded);
				continue;
			}
		}
		MC->AuthoritySetAssistTarget(nullptr);

		if (Bot == L)
		{
			MC->AuthoritySetSquadOrder(
				Blackboard.Doctrine == EBTZSquadDoctrine::Engage
					? EBTZSquadOrder::HoldPosition
					: EBTZSquadOrder::FollowLeader);
			continue;
		}

		if (Blackboard.Doctrine == EBTZSquadDoctrine::Hold)
		{
			MC->AuthoritySetSquadOrder(EBTZSquadOrder::HoldPosition);
			continue;
		}

		if (Blackboard.Doctrine != EBTZSquadDoctrine::Engage)
		{
			MC->AuthoritySetSquadOrder(EBTZSquadOrder::FollowLeader);
			continue;
		}

		switch (MemberRole)
		{
		case EBTZBotSquadRole::Sniper:
		case EBTZBotSquadRole::Heavy:
		case EBTZBotSquadRole::Support:
			MC->AuthoritySetSquadOrder(EBTZSquadOrder::SuppressFire);
			break;
		case EBTZBotSquadRole::Assault:
			if (!bFlankLeftTaken)
			{
				MC->AuthoritySetSquadOrder(EBTZSquadOrder::FlankLeft);
				bFlankLeftTaken = true;
			}
			else if (!bFlankRightTaken)
			{
				MC->AuthoritySetSquadOrder(EBTZSquadOrder::FlankRight);
				bFlankRightTaken = true;
			}
			else
			{
				MC->AuthoritySetSquadOrder(EBTZSquadOrder::AdvanceWithSquad);
			}
			break;
		case EBTZBotSquadRole::Engineer:
			MC->AuthoritySetSquadOrder(EBTZSquadOrder::FollowLeader);
			break;
		case EBTZBotSquadRole::Medic:
			MC->AuthoritySetSquadOrder(EBTZSquadOrder::FollowLeader);
			break;
		default:
			if (!bFlankRightTaken)
			{
				MC->AuthoritySetSquadOrder(EBTZSquadOrder::FlankRight);
				bFlankRightTaken = true;
			}
			else
			{
				MC->AuthoritySetSquadOrder(EBTZSquadOrder::AdvanceWithSquad);
			}
			break;
		}
	}
}

void ABTZBotSquad::DrawSquadDebug() const
{
	const UBTZBotSquadSettings* Settings = UBTZBotSquadSettings::Get();
	if (!Settings || !Settings->bDrawSquadDebug)
	{
		return;
	}
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}

	const FVector Rally = Blackboard.RallyPoint;
	ABTZBotCharacter* const LeaderChar = Leader.Get();
	if (LeaderChar)
	{
		DrawDebugSphere(W, LeaderChar->GetActorLocation(), 45.f, 8, FColor::Yellow, false, BlackboardUpdateInterval, 0, 2.f);
	}
	if (!Rally.IsNearlyZero())
	{
		DrawDebugSphere(W, Rally, 55.f, 8, FColor::Orange, false, BlackboardUpdateInterval, 0, 1.5f);
	}
	if (AActor* Enemy = Blackboard.SharedEnemy.Get())
	{
		DrawDebugSphere(W, Blackboard.SharedEnemyLastKnown, 60.f, 10, FColor::Red, false, BlackboardUpdateInterval, 0, 2.f);
		if (LeaderChar)
		{
			DrawDebugLine(W, LeaderChar->GetActorLocation(), Blackboard.SharedEnemyLastKnown, FColor::Red, false, BlackboardUpdateInterval, 0, 2.f);
		}
	}

	if (bMergeInProgress)
	{
		if (ABTZBotSquad* Partner = MergePartner.Get())
		{
			if (ABTZBotCharacter* PartnerLeader = Partner->GetLeader())
			{
				if (LeaderChar)
				{
					DrawDebugLine(W, LeaderChar->GetActorLocation(), PartnerLeader->GetActorLocation(), FColor::Cyan, false, BlackboardUpdateInterval, 0, 3.f);
				}
			}
		}
	}

	for (const FBTZSquadMemberSnapshot& Snap : Blackboard.Members)
	{
		ABTZBotCharacter* Bot = Snap.Member.Get();
		if (!IsValid(Bot))
		{
			continue;
		}
		const FVector Loc = Snap.Location;
		FColor Col = FColor::Cyan;
		if (Snap.Role == EBTZBotSquadRole::Leader)
		{
			Col = FColor::Yellow;
		}
		else if (Snap.SquadOrder == EBTZSquadOrder::FlankLeft || Snap.SquadOrder == EBTZSquadOrder::FlankRight)
		{
			Col = FColor::Green;
		}
		else if (Snap.SquadOrder == EBTZSquadOrder::SuppressFire)
		{
			Col = FColor::Purple;
		}
		else if (Snap.SquadOrder == EBTZSquadOrder::AssistWounded)
		{
			Col = FColor::Magenta;
		}

		DrawDebugSphere(W, Loc, 38.f, 6, Col, false, BlackboardUpdateInterval, 0, 1.5f);
		if (LeaderChar && Bot != LeaderChar)
		{
			DrawDebugLine(W, LeaderChar->GetActorLocation(), Loc, FColor::Silver, false, BlackboardUpdateInterval, 0, 1.f);
		}
		if (Snap.bInCover && !Snap.CoverLocation.IsNearlyZero())
		{
			DrawDebugLine(W, Loc, Snap.CoverLocation, FColor::Blue, false, BlackboardUpdateInterval, 0, 2.f);
		}
		if (Snap.SquadOrder == EBTZSquadOrder::FlankLeft || Snap.SquadOrder == EBTZSquadOrder::FlankRight)
		{
			FVector FlankGoal;
			const bool bLeft = Snap.SquadOrder == EBTZSquadOrder::FlankLeft;
			if (UBTZBotSquadAwareness::ComputeFlankGoal(Bot, this, bLeft, FlankGoal))
			{
				DrawDebugLine(W, Loc, FlankGoal, FColor::Green, false, BlackboardUpdateInterval, 0, 2.5f);
				DrawDebugSphere(W, FlankGoal, 40.f, 6, FColor::Green, false, BlackboardUpdateInterval, 0, 1.5f);
			}
		}
	}
}

void ABTZBotSquad::Tick(const float DeltaSeconds)
{
	if (!HasAuthority())
	{
		return;
	}

	BlackboardAccum += DeltaSeconds;
	if (BlackboardAccum < BlackboardUpdateInterval)
	{
		return;
	}
	BlackboardAccum = 0.f;

	if (bMergeInProgress)
	{
		UpdateBlackboard();
		AssignSquadOrders();
		DrawSquadDebug();
		return;
	}

	if (Blackboard.AliveCount <= 1)
	{
		Blackboard.Doctrine = EBTZSquadDoctrine::Retreat;
	}
	else
	{
		UpdateDoctrineFromGoalAndThreat();
	}

	UpdateBlackboard();
	AssignSquadOrders();
	DrawSquadDebug();
}
