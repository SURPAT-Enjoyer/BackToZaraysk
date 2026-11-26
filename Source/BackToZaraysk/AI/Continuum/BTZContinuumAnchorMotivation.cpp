#include "BTZContinuumAnchorMotivation.h"

#include "BTZContinuumAnchor.h"
#include "BTZContinuumOfflineStep.h"
#include "BTZContinuumSettings.h"
#include "BTZContinuumSubsystem.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquad.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadMemberComponent.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadTypes.h"
#include "BackToZaraysk/Time/BTZTimeLibrary.h"

float UBTZContinuumAnchorMotivation::GetSimulatedHourOfDay(
	const UWorld* World,
	const UBTZContinuumSettings& Settings)
{
	(void)Settings;
	return UBTZTimeLibrary::GetHourOfDay(World);
}

EBTZContinuumAnchorJobHint UBTZContinuumAnchorMotivation::GetEffectiveJobHint(
	const ABTZContinuumAnchor& Anchor,
	const UWorld* World,
	const UBTZContinuumSettings& Settings)
{
	return Anchor.GetEffectiveJobHint(GetSimulatedHourOfDay(World, Settings));
}

ABTZContinuumAnchor* UBTZContinuumAnchorMotivation::FindBestAnchorAtLocation(
	const UBTZContinuumSubsystem& Subsystem,
	const FVector& WorldLocation,
	const EBTZFactionId FactionId,
	const int32 IgnoreAgentIdForOccupancy,
	const EBTZBotLongTermGoal Goal,
	const EBTZSpeciesId SpeciesId)
{
	return Subsystem.FindBestAnchorAtLocation(WorldLocation, FactionId, IgnoreAgentIdForOccupancy, Goal, SpeciesId);
}

bool UBTZContinuumAnchorMotivation::AuthorityTryRebindRecordAnchor(
	UBTZContinuumSubsystem& Subsystem,
	FBTZContinuumAgentRecord& Record,
	const UBTZContinuumSettings& Settings)
{
	if (!Settings.bEnableAnchorMotivation || !Settings.bEnableDynamicAnchorRebind)
	{
		return false;
	}

	if (Record.Presence == EBTZContinuumPresence::Dead
		|| Record.HealthRatio <= KINDA_SMALL_NUMBER
		|| Record.PendingAnchorTravelId > 0
		|| Record.TargetZoneId > 0)
	{
		return false;
	}

	const EBTZBotLongTermGoal Goal = Record.ActiveLongTermGoal != EBTZBotLongTermGoal::None
		? Record.ActiveLongTermGoal
		: Record.SpawnLongTermGoal;

	ABTZContinuumAnchor* Best = FindBestAnchorAtLocation(
		Subsystem,
		Record.WorldLocation,
		Record.FactionId,
		Record.AgentId.Value,
		Goal,
		Record.SpeciesId);
	if (!Best || Best->GetAnchorId() == Record.AnchorId)
	{
		return false;
	}

	const float DistanceBias = FMath::Max(0.f, Settings.AnchorGoalValueDistanceBias);
	const float NewScore = [&]()
	{
		const float DistCm = FVector::Dist2D(Record.WorldLocation, Best->GetAnchorCenter());
		const float DistTerm = DistanceBias / (1.f + DistCm);
		return Goal == EBTZBotLongTermGoal::None ? DistTerm : Best->GetGoalValue(Goal) + DistTerm;
	}();

	if (Record.AnchorId > 0)
	{
		if (const ABTZContinuumAnchor* Current = Subsystem.FindAnchorById(Record.AnchorId))
		{
			const float CurrentDistCm = FVector::Dist2D(Record.WorldLocation, Current->GetAnchorCenter());
			const float CurrentDistTerm = DistanceBias / (1.f + CurrentDistCm);
			const float CurrentScore = Goal == EBTZBotLongTermGoal::None
				? CurrentDistTerm
				: Current->GetGoalValue(Goal) + CurrentDistTerm;

			// Translate distance improvement threshold into score epsilon.
			const float MinImproveCm = FMath::Max(0.f, Settings.AnchorRebindMinDistanceImprovementCm);
			const float Epsilon = DistanceBias / (1.f + CurrentDistCm)
				- DistanceBias / (1.f + CurrentDistCm + MinImproveCm);
			if (NewScore <= CurrentScore + Epsilon)
			{
				return false;
			}
		}
	}

	Subsystem.AuthorityAssignAgentAnchor(Record.AgentId, Best);
	AuthorityApplyAnchorSuggestedGoal(Subsystem, Record, *Best, Settings);

	if (Record.Presence == EBTZContinuumPresence::Offline)
	{
		const EBTZContinuumAnchorJobHint JobHint = GetEffectiveJobHint(*Best, Subsystem.GetWorld(), Settings);
		UBTZContinuumOfflineStep::AuthorityInitOfflineState(Record, Best, JobHint, &Subsystem);
	}

	return true;
}

void UBTZContinuumAnchorMotivation::AuthorityApplyAnchorSuggestedGoal(
	UBTZContinuumSubsystem& Subsystem,
	FBTZContinuumAgentRecord& Record,
	const ABTZContinuumAnchor& Anchor,
	const UBTZContinuumSettings& Settings)
{
	if (!Settings.bEnableAnchorMotivation || !Settings.bApplyAnchorSuggestedLongTermGoal)
	{
		return;
	}

	const EBTZBotLongTermGoal Suggested = Anchor.SuggestedLongTermGoal;
	if (Suggested == EBTZBotLongTermGoal::None)
	{
		return;
	}

	if (Record.SquadId != 0 && Record.SquadRole != EBTZBotSquadRole::Leader)
	{
		return;
	}

	Record.ActiveLongTermGoal = Suggested;

	ABTZBotCharacter* Bot = Record.OnlinePawn.Get();
	if (!IsValid(Bot) || Bot->IsDead() || Bot->IsContinuumSuspended())
	{
		return;
	}

	if (Record.SquadId != 0)
	{
		if (ABTZBotSquad* Squad = Subsystem.FindSquadById(Record.SquadId))
		{
			Squad->AuthoritySetSquadLongTermGoal(Suggested);
		}
		return;
	}

	if (UBTZBotMotivationComponent* Mot = Bot->FindComponentByClass<UBTZBotMotivationComponent>())
	{
		Mot->ApplySquadLongTermGoal(Suggested);
	}
}
