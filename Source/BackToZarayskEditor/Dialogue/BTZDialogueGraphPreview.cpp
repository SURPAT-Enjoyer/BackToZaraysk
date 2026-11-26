// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphPreview.h"

#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BackToZaraysk/Narrative/BTZNarrativePresentationLibrary.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTextLibrary.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueStartSelection.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphNarrativeValidation.h"

void FBTZDialoguePreviewNarrativeState::Reset()
{
	ActiveFacts.Reset();
	QuestStates.Reset();
	QuestCounters.Reset();
	Reputation.Reset();
}

void FBTZDialoguePreviewSimulator::ResetSession()
{
	DialogueAsset = nullptr;
	SessionId = FGuid();
	CurrentNodeId = FBTZDialogueNodeId();
	Phase = EBTZDialoguePhase::None;
	ActiveChoices.Reset();
	CachedView = FBTZDialogueClientView();
	StatusMessage.Reset();
}

void FBTZDialoguePreviewSimulator::ResetNarrativeState()
{
	NarrativeState.Reset();
	EffectLog.Reset();
}

uint64 FBTZDialoguePreviewSimulator::MakeQuestCounterKey(const FName QuestId, const FName CounterId)
{
	return HashCombine(GetTypeHash(QuestId), GetTypeHash(CounterId));
}

bool FBTZDialoguePreviewSimulator::IsCompiledAssetReady(const UBTZDialogueAsset* InAsset, FString& OutReason) const
{
	if (!InAsset)
	{
		OutReason = TEXT("No dialogue asset.");
		return false;
	}

	if (!InAsset->bGraphCompiled || InAsset->Nodes.Num() == 0)
	{
		OutReason = TEXT("Graph is not compiled. Press F7 (Compile) before preview.");
		return false;
	}

	if (InAsset->StartNodeCandidates.Num() == 0)
	{
		OutReason = TEXT("No Start node candidates in compiled data.");
		return false;
	}

	return true;
}

bool FBTZDialoguePreviewSimulator::EvaluateConditions(const TArray<FBTZNarrativeCondition>& Conditions) const
{
	if (Conditions.Num() == 0)
	{
		return true;
	}

	for (const FBTZNarrativeCondition& Condition : Conditions)
	{
		bool bResult = true;

		switch (Condition.Type)
		{
		case EBTZNarrativeConditionType::Always:
		case EBTZNarrativeConditionType::CustomTag:
			bResult = true;
			break;

		case EBTZNarrativeConditionType::HasFact:
			bResult = NarrativeState.ActiveFacts.Contains(Condition.ParamA);
			break;

		case EBTZNarrativeConditionType::QuestStateEquals:
		{
			const EBTZQuestState* State = NarrativeState.QuestStates.Find(Condition.ParamA);
			const EBTZQuestState Actual = State ? *State : EBTZQuestState::Inactive;
			bResult = static_cast<int32>(Actual) == Condition.IntParam;
			break;
		}

		case EBTZNarrativeConditionType::QuestCounterAtLeast:
		{
			const uint64 Key = MakeQuestCounterKey(Condition.ParamA, Condition.ParamB);
			const int32 Value = NarrativeState.QuestCounters.FindRef(Key);
			bResult = Value >= Condition.IntParam;
			break;
		}

		case EBTZNarrativeConditionType::ReputationAtLeast:
		{
			const int32 Value = NarrativeState.Reputation.FindRef(Condition.IntParam);
			bResult = Value >= FCString::Atoi(*Condition.ParamA.ToString());
			break;
		}

		case EBTZNarrativeConditionType::FactionAttitude:
		case EBTZNarrativeConditionType::WorldActorDead:
			bResult = NarrativeState.bAssumeWorldConditionsPass;
			break;

		default:
			bResult = true;
			break;
		}

		if (Condition.bInvert)
		{
			bResult = !bResult;
		}

		if (!bResult)
		{
			return false;
		}
	}

	return true;
}

TArray<FBTZDialogueChoice> FBTZDialoguePreviewSimulator::FilterChoices(const FBTZDialogueNode& Node) const
{
	TArray<FBTZDialogueChoice> Result;
	for (const FBTZDialogueChoice& Choice : Node.Choices)
	{
		if (EvaluateConditions(Choice.ShowConditions))
		{
			Result.Add(Choice);
		}
	}
	return Result;
}

void FBTZDialoguePreviewSimulator::ApplyEffects(const TArray<FBTZNarrativeEffect>& Effects, const TCHAR* SourceLabel)
{
	for (const FBTZNarrativeEffect& Effect : Effects)
	{
		const FString Summary = BTZDialogueGraphNarrativeValidation::FormatEffectSummary(Effect);

		switch (Effect.Type)
		{
		case EBTZNarrativeEffectType::SetFact:
			if (Effect.bBoolParam)
			{
				NarrativeState.ActiveFacts.Add(Effect.ParamA);
			}
			else
			{
				NarrativeState.ActiveFacts.Remove(Effect.ParamA);
			}
			break;

		case EBTZNarrativeEffectType::ClearFact:
			NarrativeState.ActiveFacts.Remove(Effect.ParamA);
			break;

		case EBTZNarrativeEffectType::StartQuest:
			NarrativeState.QuestStates.Add(Effect.ParamA, EBTZQuestState::Active);
			break;

		case EBTZNarrativeEffectType::AdvanceQuest:
		{
			const uint64 Key = MakeQuestCounterKey(Effect.ParamA, Effect.ParamB);
			NarrativeState.QuestCounters.FindOrAdd(Key) += 1;
			if (!NarrativeState.QuestStates.Contains(Effect.ParamA))
			{
				NarrativeState.QuestStates.Add(Effect.ParamA, EBTZQuestState::Active);
			}
			break;
		}

		case EBTZNarrativeEffectType::CompleteQuest:
			NarrativeState.QuestStates.Add(Effect.ParamA, EBTZQuestState::Completed);
			break;

		case EBTZNarrativeEffectType::FailQuest:
			NarrativeState.QuestStates.Add(Effect.ParamA, EBTZQuestState::Failed);
			break;

		case EBTZNarrativeEffectType::AddReputation:
		{
			int32& Value = NarrativeState.Reputation.FindOrAdd(Effect.IntParam);
			Value += FCString::Atoi(*Effect.ParamA.ToString());
			break;
		}

		case EBTZNarrativeEffectType::EndDialogue:
			EndSession(TEXT("EndDialogue effect"));
			EffectLog.Add(FString::Printf(TEXT("[%s] %s"), SourceLabel, *Summary));
			return;

		case EBTZNarrativeEffectType::OpenShop:
			EffectLog.Add(FString::Printf(TEXT("[%s] %s (shop not opened in preview)"), SourceLabel, *Summary));
			continue;

		case EBTZNarrativeEffectType::GiveReward:
			EffectLog.Add(FString::Printf(TEXT("[%s] %s (items not granted in preview)"), SourceLabel, *Summary));
			continue;

		default:
			break;
		}

		EffectLog.Add(FString::Printf(TEXT("[%s] %s"), SourceLabel, *Summary));
	}
}

void FBTZDialoguePreviewSimulator::RebuildView()
{
	CachedView = FBTZDialogueClientView();
	CachedView.SessionId = SessionId;
	CachedView.bSessionActive = IsActive();

	if (!DialogueAsset || !IsActive())
	{
		return;
	}

	const FBTZDialogueNode* Node = DialogueAsset->FindNode(CurrentNodeId);
	if (!Node)
	{
		return;
	}

	CachedView.SpeakerName = Node->SpeakerDisplayName.IsEmpty()
		? DialogueAsset->DefaultSpeakerName
		: Node->SpeakerDisplayName;
	CachedView.LineText = UBTZNarrativeTextLibrary::ResolveNodeLineText(*Node);
	CachedView.CurrentLineId = Node->LineId.Value;
	CachedView.MinDisplayDurationSec = Node->MinDisplaySec;
	if (CachedView.MinDisplayDurationSec <= 0.f && !CachedView.CurrentLineId.IsNone())
	{
		CachedView.MinDisplayDurationSec = UBTZNarrativePresentationLibrary::ResolveLineDisplayDuration(CachedView.CurrentLineId, 0.f);
	}
	CachedView.bIsChoiceNode = Node->bIsChoiceNode;
	CachedView.bCanAdvance = !Node->bIsChoiceNode && Phase == EBTZDialoguePhase::Line;

	if (Node->bIsChoiceNode)
	{
		for (const FBTZDialogueChoice& Choice : ActiveChoices)
		{
			CachedView.ChoiceTexts.Add(UBTZNarrativeTextLibrary::ResolveChoiceText(Choice));
		}
	}
}

bool FBTZDialoguePreviewSimulator::StartFromResolvedStart(UBTZDialogueAsset* InAsset)
{
	FString ReadyReason;
	if (!IsCompiledAssetReady(InAsset, ReadyReason))
	{
		StatusMessage = ReadyReason;
		return false;
	}

	ResetSession();
	NarrativeState.Reset();
	EffectLog.Reset();
	DialogueAsset = InAsset;
	SessionId = FGuid::NewGuid();

	int32 BestPriority = MIN_int32;
	FBTZDialogueNodeId BestNode;

	for (const FBTZDialogueStartCandidate& Candidate : DialogueAsset->StartNodeCandidates)
	{
		if (!EvaluateConditions(Candidate.Conditions))
		{
			continue;
		}

		if (BTZDialogueStartSelection::IsBetterStartCandidate(Candidate, BestPriority, BestNode))
		{
			BestPriority = Candidate.Priority;
			BestNode = Candidate.StartNodeId;
		}
	}

	if (!BestNode.IsValid())
	{
		StatusMessage = TEXT("No Start candidate passed preview conditions.");
		ResetSession();
		return false;
	}

	StatusMessage = FString::Printf(TEXT("Started at %s"), *BestNode.Value.ToString());
	return EnterNode(BestNode);
}

bool FBTZDialoguePreviewSimulator::StartFromNode(UBTZDialogueAsset* InAsset, const FBTZDialogueNodeId& StartNodeId)
{
	FString ReadyReason;
	if (!IsCompiledAssetReady(InAsset, ReadyReason))
	{
		StatusMessage = ReadyReason;
		return false;
	}

	if (!StartNodeId.IsValid())
	{
		StatusMessage = TEXT("Invalid start node.");
		return false;
	}

	ResetSession();
	NarrativeState.Reset();
	EffectLog.Reset();
	DialogueAsset = InAsset;
	SessionId = FGuid::NewGuid();

	StatusMessage = FString::Printf(TEXT("Started at %s"), *StartNodeId.Value.ToString());
	return EnterNode(StartNodeId);
}

bool FBTZDialoguePreviewSimulator::EnterNode(const FBTZDialogueNodeId& NodeId)
{
	if (!DialogueAsset || !NodeId.IsValid())
	{
		EndSession(TEXT("Invalid node id"));
		return false;
	}

	const FBTZDialogueNode* Node = DialogueAsset->FindNode(NodeId);
	if (!Node)
	{
		EndSession(FString::Printf(TEXT("Node not found: %s"), *NodeId.Value.ToString()));
		return false;
	}

	CurrentNodeId = NodeId;
	ActiveChoices.Reset();

	if (!EvaluateConditions(Node->EnterConditions))
	{
		EndSession(FString::Printf(TEXT("Enter conditions failed on %s"), *NodeId.Value.ToString()));
		return false;
	}

	ApplyEffects(Node->OnEnterEffects, TEXT("OnEnter"));
	if (!IsActive())
	{
		return false;
	}

	if (Node->bIsChoiceNode)
	{
		ActiveChoices = FilterChoices(*Node);
		if (ActiveChoices.Num() == 0)
		{
			EndSession(FString::Printf(TEXT("No visible choices on %s"), *NodeId.Value.ToString()));
			return false;
		}

		Phase = EBTZDialoguePhase::Choice;
	}
	else
	{
		Phase = EBTZDialoguePhase::Line;
	}

	RebuildView();
	return true;
}

bool FBTZDialoguePreviewSimulator::AdvanceLine()
{
	if (!IsActive() || Phase != EBTZDialoguePhase::Line || !DialogueAsset)
	{
		return false;
	}

	const FBTZDialogueNode* Node = DialogueAsset->FindNode(CurrentNodeId);
	if (!Node || Node->bIsChoiceNode)
	{
		return false;
	}

	if (Node->bEndsDialogue)
	{
		EndSession(TEXT("Line ends dialogue"));
		return true;
	}

	if (Node->NextNodeId.IsValid())
	{
		return EnterNode(Node->NextNodeId);
	}

	EndSession(TEXT("Line has no next node"));
	return true;
}

bool FBTZDialoguePreviewSimulator::SubmitChoice(const int32 ChoiceIndex)
{
	if (!IsActive() || Phase != EBTZDialoguePhase::Choice || !ActiveChoices.IsValidIndex(ChoiceIndex))
	{
		return false;
	}

	const FBTZDialogueChoice& Picked = ActiveChoices[ChoiceIndex];
	ApplyEffects(Picked.OnPickEffects, TEXT("OnPick"));
	if (!IsActive())
	{
		return true;
	}

	if (Picked.TargetNodeId.IsValid())
	{
		return EnterNode(Picked.TargetNodeId);
	}

	EndSession(TEXT("Choice has no target node"));
	return true;
}

void FBTZDialoguePreviewSimulator::Stop()
{
	EndSession(TEXT("Stopped"));
}

void FBTZDialoguePreviewSimulator::EndSession(const FString& Reason)
{
	Phase = EBTZDialoguePhase::Ended;
	ActiveChoices.Reset();
	StatusMessage = Reason;
	RebuildView();
}

bool FBTZDialoguePreviewSimulator::IsActive() const
{
	return Phase != EBTZDialoguePhase::Ended && Phase != EBTZDialoguePhase::None;
}
