#include "BTZBotSquadMergeSubsystem.h"

#include "BTZBotSquad.h"
#include "BTZBotSquadSettings.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"

void UBTZBotSquadMergeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	EvaluationAccum = 0.f;
}

void UBTZBotSquadMergeSubsystem::Deinitialize()
{
	ActiveSquads.Reset();
	Super::Deinitialize();
}

TStatId UBTZBotSquadMergeSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBTZBotSquadMergeSubsystem, STATGROUP_Tickables);
}

bool UBTZBotSquadMergeSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UBTZBotSquadMergeSubsystem::RegisterSquad(ABTZBotSquad* Squad)
{
	if (!Squad)
	{
		return;
	}
	ActiveSquads.AddUnique(Squad);
}

void UBTZBotSquadMergeSubsystem::UnregisterSquad(ABTZBotSquad* Squad)
{
	if (!Squad)
	{
		return;
	}
	ActiveSquads.RemoveAll([Squad](const TWeakObjectPtr<ABTZBotSquad>& S)
	{
		return S.Get() == Squad;
	});
}

void UBTZBotSquadMergeSubsystem::Tick(const float DeltaTime)
{
	const UBTZBotSquadSettings* Settings = UBTZBotSquadSettings::Get();
	if (!Settings || !Settings->bEnableSquadMerge)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World || !World->GetAuthGameMode())
	{
		return;
	}

	ActiveSquads.RemoveAll([](const TWeakObjectPtr<ABTZBotSquad>& S)
	{
		return !S.IsValid();
	});

	CheckActiveMergeMeetings();

	EvaluationAccum += DeltaTime;
	if (EvaluationAccum < Settings->MergeEvaluationIntervalSec)
	{
		return;
	}
	EvaluationAccum = 0.f;
	EvaluateMergeCandidates();
}

void UBTZBotSquadMergeSubsystem::EvaluateMergeCandidates()
{
	const UBTZBotSquadSettings* Settings = UBTZBotSquadSettings::Get();
	if (!Settings)
	{
		return;
	}

	const float DiscoveryRadiusSq = FMath::Square(Settings->MergeDiscoveryRadiusCm);

	for (const TWeakObjectPtr<ABTZBotSquad>& HostPtr : ActiveSquads)
	{
		ABTZBotSquad* Host = HostPtr.Get();
		if (!Host || !Host->CanParticipateInMerge())
		{
			continue;
		}

		ABTZBotSquad* Guest = FindBestMergePartner(Host);
		if (!Guest || Guest == Host)
		{
			continue;
		}

		if (Host->GetSquadId() >= Guest->GetSquadId())
		{
			continue;
		}

		const ABTZBotCharacter* HostLeader = Host->GetLeader();
		const ABTZBotCharacter* GuestLeader = Guest->GetLeader();
		if (!HostLeader || !GuestLeader)
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(HostLeader->GetActorLocation(), GuestLeader->GetActorLocation());
		if (DistSq > DiscoveryRadiusSq)
		{
			continue;
		}

		const int32 RollSeed = Host->GetSquadSeed() ^ Guest->GetSquadSeed()
			^ Host->GetAliveMemberCount() ^ Guest->GetAliveMemberCount();
		FRandomStream Rng(RollSeed != 0 ? RollSeed : FMath::Rand());
		if (Rng.FRand() > Settings->MergeChance)
		{
			continue;
		}

		TryBeginMerge(Host, Guest);
	}
}

ABTZBotSquad* UBTZBotSquadMergeSubsystem::FindBestMergePartner(const ABTZBotSquad* Host) const
{
	const UBTZBotSquadSettings* Settings = UBTZBotSquadSettings::Get();
	if (!Host || !Settings)
	{
		return nullptr;
	}

	const ABTZBotCharacter* HostLeader = Host->GetLeader();
	if (!HostLeader)
	{
		return nullptr;
	}

	const float DiscoveryRadiusSq = FMath::Square(Settings->MergeDiscoveryRadiusCm);
	const FVector HostLoc = HostLeader->GetActorLocation();

	ABTZBotSquad* Best = nullptr;
	float BestDistSq = DiscoveryRadiusSq;

	for (const TWeakObjectPtr<ABTZBotSquad>& CandidatePtr : ActiveSquads)
	{
		ABTZBotSquad* Candidate = CandidatePtr.Get();
		if (!Candidate || Candidate == Host || !Candidate->CanParticipateInMerge())
		{
			continue;
		}
		if (Candidate->GetFactionId() != Host->GetFactionId())
		{
			continue;
		}

		const ABTZBotCharacter* CandidateLeader = Candidate->GetLeader();
		if (!CandidateLeader)
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(HostLoc, CandidateLeader->GetActorLocation());
		if (DistSq <= BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Candidate;
		}
	}

	return Best;
}

bool UBTZBotSquadMergeSubsystem::TryBeginMerge(ABTZBotSquad* Host, ABTZBotSquad* Guest)
{
	if (!Host || !Guest || Host == Guest)
	{
		return false;
	}
	if (!Host->CanParticipateInMerge() || !Guest->CanParticipateInMerge())
	{
		return false;
	}
	if (Host->GetFactionId() != Guest->GetFactionId())
	{
		return false;
	}

	Host->AuthorityBeginMergeWith(Guest);
	Guest->AuthorityBeginMergeWith(Host);
	return true;
}

void UBTZBotSquadMergeSubsystem::CheckActiveMergeMeetings()
{
	const UBTZBotSquadSettings* Settings = UBTZBotSquadSettings::Get();
	if (!Settings)
	{
		return;
	}

	const float MeetRadiusSq = FMath::Square(Settings->MergeMeetCompleteRadiusCm);

	for (const TWeakObjectPtr<ABTZBotSquad>& HostPtr : ActiveSquads)
	{
		ABTZBotSquad* Host = HostPtr.Get();
		if (!Host || !Host->IsMergeInProgress())
		{
			continue;
		}

		ABTZBotSquad* Guest = Host->GetMergePartner();
		if (!Guest || !Guest->IsMergeInProgress() || Guest->GetMergePartner() != Host)
		{
			Host->AuthorityCancelMerge();
			continue;
		}

		if (Host->GetSquadId() >= Guest->GetSquadId())
		{
			continue;
		}

		if (!Host->CanParticipateInMerge() || !Guest->CanParticipateInMerge())
		{
			Host->AuthorityCancelMerge();
			Guest->AuthorityCancelMerge();
			continue;
		}

		const ABTZBotCharacter* LeaderA = Host->GetLeader();
		const ABTZBotCharacter* LeaderB = Guest->GetLeader();
		if (!LeaderA || !LeaderB)
		{
			Host->AuthorityCancelMerge();
			Guest->AuthorityCancelMerge();
			continue;
		}

		const float DistSq = FVector::DistSquared(LeaderA->GetActorLocation(), LeaderB->GetActorLocation());
		if (DistSq <= MeetRadiusSq)
		{
			Host->AuthorityCompleteMergeWith(Guest);
		}
	}
}
