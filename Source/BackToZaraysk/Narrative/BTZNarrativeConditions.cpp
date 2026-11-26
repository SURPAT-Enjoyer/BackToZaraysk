#include "BackToZaraysk/Narrative/BTZNarrativeConditions.h"

#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Faction/BTZFactionLibrary.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSubsystem.h"

bool UBTZNarrativeConditionLibrary::EvaluateAll(
	const FBTZNarrativeContext& Context,
	const TArray<FBTZNarrativeCondition>& Conditions)
{
	if (Conditions.Num() == 0)
	{
		return true;
	}

	for (const FBTZNarrativeCondition& Condition : Conditions)
	{
		if (!Evaluate(Context, Condition))
		{
			return false;
		}
	}
	return true;
}

bool UBTZNarrativeConditionLibrary::Evaluate(
	const FBTZNarrativeContext& Context,
	const FBTZNarrativeCondition& Condition)
{
	bool bResult = false;

	switch (Condition.Type)
	{
	case EBTZNarrativeConditionType::Always:
		bResult = true;
		break;

	case EBTZNarrativeConditionType::HasFact:
	{
		if (!Context.Narrative)
		{
			bResult = false;
			break;
		}
		FBTZFactId FactId;
		FactId.Value = Condition.ParamA;
		bResult = Context.Narrative->AuthorityHasFact(FactId);
		break;
	}

	case EBTZNarrativeConditionType::QuestStateEquals:
	{
		if (!Context.Narrative)
		{
			bResult = false;
			break;
		}
		FBTZQuestId QuestId;
		QuestId.Value = Condition.ParamA;
		const EBTZQuestState State = Context.Narrative->AuthorityGetQuestState(QuestId);
		bResult = static_cast<int32>(State) == Condition.IntParam;
		break;
	}

	case EBTZNarrativeConditionType::QuestCounterAtLeast:
	{
		if (!Context.Narrative)
		{
			bResult = false;
			break;
		}
		FBTZQuestId QuestId;
		QuestId.Value = Condition.ParamA;
		bResult = Context.Narrative->AuthorityGetQuestCounter(QuestId, Condition.ParamB) >= Condition.IntParam;
		break;
	}

	case EBTZNarrativeConditionType::ReputationAtLeast:
	{
		if (!Context.Narrative)
		{
			bResult = false;
			break;
		}
		const EBTZFactionId Faction = static_cast<EBTZFactionId>(Condition.IntParam);
		bResult = Context.Narrative->AuthorityGetReputation(Faction) >= FCString::Atoi(*Condition.ParamA.ToString());
		break;
	}

	case EBTZNarrativeConditionType::FactionAttitude:
	{
		if (!Context.InstigatorPlayer || !Context.DialogueTarget)
		{
			bResult = false;
			break;
		}
		const EBTZAttitude Attitude = UBTZFactionLibrary::QueryAttitude(Context.DialogueTarget, Context.InstigatorPlayer);
		const int32 Desired = FCString::Atoi(*Condition.ParamA.ToString());
		bResult = static_cast<int32>(Attitude) == Desired;
		break;
	}

	case EBTZNarrativeConditionType::WorldActorDead:
	{
		if (const ABTZBaseCharacter* Character = Cast<ABTZBaseCharacter>(Context.DialogueTarget))
		{
			bResult = Character->IsDead();
		}
		else
		{
			bResult = false;
		}
		break;
	}

	case EBTZNarrativeConditionType::CustomTag:
	default:
		bResult = true;
		break;
	}

	return Condition.bInvert ? !bResult : bResult;
}
