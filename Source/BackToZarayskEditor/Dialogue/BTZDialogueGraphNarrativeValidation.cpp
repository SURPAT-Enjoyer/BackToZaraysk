// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphNarrativeValidation.h"

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphValidator.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraph.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Choice.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Line.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Start.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphTypes.h"

#include "BackToZaraysk/Narrative/Quest/BTZQuestRegistry.h"

namespace
{
const TCHAR* QuestStateName(const int32 StateValue)
{
	switch (static_cast<EBTZQuestState>(StateValue))
	{
	case EBTZQuestState::Inactive: return TEXT("Inactive");
	case EBTZQuestState::Active: return TEXT("Active");
	case EBTZQuestState::Completed: return TEXT("Completed");
	case EBTZQuestState::Failed: return TEXT("Failed");
	default: return TEXT("Invalid");
	}
}

void AddNarrativeIssue(
	FBTZDialogueGraphValidationResult& OutResult,
	const bool bIsWarning,
	const FString& Message,
	const UEdGraphNode* GraphNode)
{
	OutResult.AddIssue(
		bIsWarning ? EBTZDialogueGraphIssueSeverity::Warning : EBTZDialogueGraphIssueSeverity::Error,
		EBTZDialogueGraphIssueCategory::Narrative,
		Message,
		GraphNode);
}

void ValidateConditionList(
	FBTZDialogueGraphValidationResult& OutResult,
	const TArray<FBTZNarrativeCondition>& Conditions,
	const FString& ContextLabel,
	const UEdGraphNode* GraphNode)
{
	for (int32 Index = 0; Index < Conditions.Num(); ++Index)
	{
		FString Message;
		bool bIsWarning = false;
		if (!BTZDialogueGraphNarrativeValidation::ValidateCondition(Conditions[Index], Message, bIsWarning))
		{
			AddNarrativeIssue(
				OutResult,
				bIsWarning,
				FString::Printf(TEXT("%s condition %d: %s"), *ContextLabel, Index, *Message),
				GraphNode);
		}
	}
}

void ValidateEffectList(
	FBTZDialogueGraphValidationResult& OutResult,
	const TArray<FBTZNarrativeEffect>& Effects,
	const FString& ContextLabel,
	const UEdGraphNode* GraphNode)
{
	for (int32 Index = 0; Index < Effects.Num(); ++Index)
	{
		FString Message;
		bool bIsWarning = false;
		if (!BTZDialogueGraphNarrativeValidation::ValidateEffect(Effects[Index], Message, bIsWarning))
		{
			AddNarrativeIssue(
				OutResult,
				bIsWarning,
				FString::Printf(TEXT("%s effect %d: %s"), *ContextLabel, Index, *Message),
				GraphNode);
		}
	}
}
}

FString BTZDialogueGraphNarrativeValidation::FormatConditionSummary(const FBTZNarrativeCondition& Condition)
{
	FString Summary;
	switch (Condition.Type)
	{
	case EBTZNarrativeConditionType::Always:
		Summary = TEXT("Always");
		break;
	case EBTZNarrativeConditionType::HasFact:
		Summary = FString::Printf(TEXT("Has Fact: %s"), *Condition.ParamA.ToString());
		break;
	case EBTZNarrativeConditionType::QuestStateEquals:
		Summary = FString::Printf(
			TEXT("Quest '%s' state = %s"),
			*Condition.ParamA.ToString(),
			QuestStateName(Condition.IntParam));
		break;
	case EBTZNarrativeConditionType::QuestCounterAtLeast:
		Summary = FString::Printf(
			TEXT("Quest '%s' counter '%s' >= %d"),
			*Condition.ParamA.ToString(),
			*Condition.ParamB.ToString(),
			Condition.IntParam);
		break;
	case EBTZNarrativeConditionType::ReputationAtLeast:
		Summary = FString::Printf(
			TEXT("Reputation faction %d >= %s"),
			Condition.IntParam,
			*Condition.ParamA.ToString());
		break;
	case EBTZNarrativeConditionType::FactionAttitude:
		Summary = FString::Printf(TEXT("Faction attitude = %s"), *Condition.ParamA.ToString());
		break;
	case EBTZNarrativeConditionType::WorldActorDead:
		Summary = TEXT("Dialogue target is dead");
		break;
	case EBTZNarrativeConditionType::CustomTag:
		Summary = FString::Printf(TEXT("Custom tag: %s"), *Condition.ParamA.ToString());
		break;
	default:
		Summary = TEXT("Unknown condition");
		break;
	}

	if (Condition.bInvert)
	{
		Summary = FString::Printf(TEXT("NOT (%s)"), *Summary);
	}
	return Summary;
}

FString BTZDialogueGraphNarrativeValidation::FormatEffectSummary(const FBTZNarrativeEffect& Effect)
{
	switch (Effect.Type)
	{
	case EBTZNarrativeEffectType::SetFact:
		return FString::Printf(
			TEXT("Set Fact '%s' = %s (int %d)"),
			*Effect.ParamA.ToString(),
			Effect.bBoolParam ? TEXT("true") : TEXT("false"),
			Effect.IntParam);
	case EBTZNarrativeEffectType::ClearFact:
		return FString::Printf(TEXT("Clear Fact '%s'"), *Effect.ParamA.ToString());
	case EBTZNarrativeEffectType::StartQuest:
		return FString::Printf(TEXT("Start Quest '%s'"), *Effect.ParamA.ToString());
	case EBTZNarrativeEffectType::AdvanceQuest:
		return FString::Printf(
			TEXT("Advance Quest '%s' stage %d counter '%s'"),
			*Effect.ParamA.ToString(),
			Effect.IntParam,
			*Effect.ParamB.ToString());
	case EBTZNarrativeEffectType::CompleteQuest:
		return FString::Printf(TEXT("Complete Quest '%s'"), *Effect.ParamA.ToString());
	case EBTZNarrativeEffectType::FailQuest:
		return FString::Printf(TEXT("Fail Quest '%s'"), *Effect.ParamA.ToString());
	case EBTZNarrativeEffectType::AddReputation:
		return FString::Printf(
			TEXT("Add reputation faction %d += %s"),
			Effect.IntParam,
			*Effect.ParamA.ToString());
	case EBTZNarrativeEffectType::EndDialogue:
		return TEXT("End dialogue");
	case EBTZNarrativeEffectType::OpenShop:
		return TEXT("Open shop");
	case EBTZNarrativeEffectType::GiveReward:
	{
		if (Effect.RewardItems.Num() == 0)
		{
			return TEXT("Give Reward (empty)");
		}
		FString Summary = FString::Printf(TEXT("Give Reward (%d):"), Effect.RewardItems.Num());
		const int32 MaxShow = FMath::Min(Effect.RewardItems.Num(), 3);
		for (int32 Index = 0; Index < MaxShow; ++Index)
		{
			const FBTZQuestRewardItem& Entry = Effect.RewardItems[Index];
			const FString ItemName = Entry.PickupBlueprintClass
				? Entry.PickupBlueprintClass->GetName()
				: TEXT("(none)");
			Summary += FString::Printf(TEXT(" %sx%d"), *ItemName, Entry.Quantity);
		}
		if (Effect.RewardItems.Num() > MaxShow)
		{
			Summary += TEXT(" …");
		}
		return Summary;
	}
	default:
		return TEXT("Unknown effect");
	}
}

bool BTZDialogueGraphNarrativeValidation::ValidateCondition(
	const FBTZNarrativeCondition& Condition,
	FString& OutMessage,
	bool& bOutIsWarning)
{
	bOutIsWarning = false;
	OutMessage.Reset();

	switch (Condition.Type)
	{
	case EBTZNarrativeConditionType::Always:
		return true;

	case EBTZNarrativeConditionType::HasFact:
		if (Condition.ParamA.IsNone())
		{
			OutMessage = TEXT("HasFact requires ParamA (FactId).");
			return false;
		}
		return true;

	case EBTZNarrativeConditionType::QuestStateEquals:
		if (Condition.ParamA.IsNone())
		{
			OutMessage = TEXT("QuestStateEquals requires ParamA (QuestId).");
			return false;
		}
		if (Condition.IntParam < 0 || Condition.IntParam > static_cast<int32>(EBTZQuestState::Failed))
		{
			OutMessage = TEXT("QuestStateEquals IntParam must be a valid quest state (0..3).");
			return false;
		}
		if (!BTZQuestRegistry::FindDefinition(Condition.ParamA))
		{
			OutMessage = FString::Printf(TEXT("Quest '%s' is not registered in Project Settings."), *Condition.ParamA.ToString());
			bOutIsWarning = true;
			return false;
		}
		return true;

	case EBTZNarrativeConditionType::QuestCounterAtLeast:
		if (Condition.ParamA.IsNone())
		{
			OutMessage = TEXT("QuestCounterAtLeast requires ParamA (QuestId).");
			return false;
		}
		if (Condition.ParamB.IsNone())
		{
			OutMessage = TEXT("QuestCounterAtLeast requires ParamB (counter name).");
			return false;
		}
		if (!BTZQuestRegistry::FindDefinition(Condition.ParamA))
		{
			OutMessage = FString::Printf(TEXT("Quest '%s' is not registered in Project Settings."), *Condition.ParamA.ToString());
			bOutIsWarning = true;
			return false;
		}
		return true;

	case EBTZNarrativeConditionType::ReputationAtLeast:
		if (Condition.ParamA.IsNone())
		{
			OutMessage = TEXT("ReputationAtLeast requires ParamA (minimum reputation as number).");
			return false;
		}
		return true;

	case EBTZNarrativeConditionType::FactionAttitude:
		if (Condition.ParamA.IsNone())
		{
			OutMessage = TEXT("FactionAttitude requires ParamA (attitude value).");
			return false;
		}
		return true;

	case EBTZNarrativeConditionType::WorldActorDead:
		return true;

	case EBTZNarrativeConditionType::CustomTag:
		if (Condition.ParamA.IsNone())
		{
			OutMessage = TEXT("CustomTag has empty ParamA.");
			bOutIsWarning = true;
			return false;
		}
		return true;

	default:
		OutMessage = TEXT("Unknown condition type.");
		bOutIsWarning = true;
		return false;
	}
}

bool BTZDialogueGraphNarrativeValidation::ValidateEffect(
	const FBTZNarrativeEffect& Effect,
	FString& OutMessage,
	bool& bOutIsWarning)
{
	bOutIsWarning = false;
	OutMessage.Reset();

	switch (Effect.Type)
	{
	case EBTZNarrativeEffectType::SetFact:
	case EBTZNarrativeEffectType::ClearFact:
		if (Effect.ParamA.IsNone())
		{
			OutMessage = TEXT("Fact effect requires ParamA (FactId).");
			return false;
		}
		return true;

	case EBTZNarrativeEffectType::StartQuest:
	case EBTZNarrativeEffectType::CompleteQuest:
	case EBTZNarrativeEffectType::FailQuest:
		if (Effect.ParamA.IsNone())
		{
			OutMessage = TEXT("Quest effect requires ParamA (QuestId).");
			return false;
		}
		if (!BTZQuestRegistry::FindDefinition(Effect.ParamA))
		{
			OutMessage = FString::Printf(TEXT("Quest '%s' is not registered in Project Settings."), *Effect.ParamA.ToString());
			bOutIsWarning = true;
			return false;
		}
		return true;

	case EBTZNarrativeEffectType::AdvanceQuest:
		if (Effect.ParamA.IsNone())
		{
			OutMessage = TEXT("AdvanceQuest requires ParamA (QuestId).");
			return false;
		}
		if (!BTZQuestRegistry::FindDefinition(Effect.ParamA))
		{
			OutMessage = FString::Printf(TEXT("Quest '%s' is not registered in Project Settings."), *Effect.ParamA.ToString());
			bOutIsWarning = true;
			return false;
		}
		return true;

	case EBTZNarrativeEffectType::AddReputation:
		if (Effect.ParamA.IsNone())
		{
			OutMessage = TEXT("AddReputation requires ParamA (amount as number).");
			return false;
		}
		return true;

	case EBTZNarrativeEffectType::EndDialogue:
	case EBTZNarrativeEffectType::OpenShop:
		return true;

	case EBTZNarrativeEffectType::GiveReward:
		if (Effect.RewardItems.Num() == 0)
		{
			OutMessage = TEXT("GiveReward has empty RewardItems.");
			return false;
		}
		for (int32 Index = 0; Index < Effect.RewardItems.Num(); ++Index)
		{
			const FBTZQuestRewardItem& Entry = Effect.RewardItems[Index];
			if (!Entry.PickupBlueprintClass)
			{
				OutMessage = FString::Printf(TEXT("GiveReward RewardItems[%d] has no PickupBlueprintClass."), Index);
				return false;
			}
			if (Entry.Quantity <= 0)
			{
				OutMessage = FString::Printf(TEXT("GiveReward RewardItems[%d] Quantity must be >= 1."), Index);
				return false;
			}
		}
		return true;

	default:
		OutMessage = TEXT("Unknown effect type.");
		bOutIsWarning = true;
		return false;
	}
}

FString BTZDialogueGraphNarrativeValidation::BuildConditionEffectBadge(const int32 ConditionCount, const int32 EffectCount)
{
	if (ConditionCount <= 0 && EffectCount <= 0)
	{
		return FString();
	}

	FString Badge = TEXT(" [");
	if (ConditionCount > 0)
	{
		Badge += FString::Printf(TEXT("C:%d"), ConditionCount);
	}
	if (EffectCount > 0)
	{
		if (ConditionCount > 0)
		{
			Badge += TEXT(" ");
		}
		Badge += FString::Printf(TEXT("E:%d"), EffectCount);
	}
	Badge += TEXT("]");
	return Badge;
}

int32 BTZDialogueGraphNarrativeValidation::CountChoicesWithConditions(const TArray<FBTZDialogueChoice>& Choices)
{
	int32 Count = 0;
	for (const FBTZDialogueChoice& Choice : Choices)
	{
		if (Choice.ShowConditions.Num() > 0)
		{
			++Count;
		}
	}
	return Count;
}

bool BTZDialogueGraphNarrativeValidation::ChoiceEndsDialogue(const FBTZDialogueChoice& Choice)
{
	for (const FBTZNarrativeEffect& Effect : Choice.OnPickEffects)
	{
		if (Effect.Type == EBTZNarrativeEffectType::EndDialogue)
		{
			return true;
		}
	}
	return false;
}

void BTZDialogueGraphNarrativeValidation::ValidateGraph(const UBTZDialogueGraph* Graph, FBTZDialogueGraphValidationResult& OutResult)
{
	if (!Graph)
	{
		return;
	}

	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (UBTZDialogueGraphNode_Start* StartNode = Cast<UBTZDialogueGraphNode_Start>(Node))
		{
			ValidateConditionList(
				OutResult,
				StartNode->Conditions,
				TEXT("Start"),
				StartNode);
		}
		else if (UBTZDialogueGraphNode_Line* LineNode = Cast<UBTZDialogueGraphNode_Line>(Node))
		{
			const FString Context = FString::Printf(TEXT("Line '%s'"), *LineNode->NodeId.ToString());
			ValidateConditionList(OutResult, LineNode->EnterConditions, Context, LineNode);
			ValidateEffectList(OutResult, LineNode->OnEnterEffects, Context, LineNode);
		}
		else if (UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(Node))
		{
			for (int32 ChoiceIndex = 0; ChoiceIndex < ChoiceNode->Choices.Num(); ++ChoiceIndex)
			{
				const FBTZDialogueChoice& Choice = ChoiceNode->Choices[ChoiceIndex];
				const FString Context = FString::Printf(
					TEXT("Choice '%s' option %d"),
					*ChoiceNode->NodeId.ToString(),
					ChoiceIndex);
				ValidateConditionList(OutResult, Choice.ShowConditions, Context, ChoiceNode);
				ValidateEffectList(OutResult, Choice.OnPickEffects, Context, ChoiceNode);
			}
		}
	}
}
