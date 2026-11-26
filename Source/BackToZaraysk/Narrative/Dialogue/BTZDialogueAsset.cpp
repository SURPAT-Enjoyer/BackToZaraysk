#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"

#include "BackToZaraysk/Narrative/BTZNarrativeConditions.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueStartSelection.h"

const FBTZDialogueNode* UBTZDialogueAsset::FindNode(const FBTZDialogueNodeId& NodeId) const
{
	if (!NodeId.IsValid())
	{
		return nullptr;
	}

	for (const FBTZDialogueNode& Node : Nodes)
	{
		if (Node.NodeId.Value == NodeId.Value)
		{
			return &Node;
		}
	}
	return nullptr;
}

bool UBTZDialogueAsset::ResolveStartNode(const FBTZNarrativeContext& Context, FBTZDialogueNodeId& OutNodeId) const
{
	int32 BestPriority = MIN_int32;
	FBTZDialogueNodeId BestNode;

	for (const FBTZDialogueStartCandidate& Candidate : StartNodeCandidates)
	{
		if (!UBTZNarrativeConditionLibrary::EvaluateAll(Context, Candidate.Conditions))
		{
			continue;
		}

		if (BTZDialogueStartSelection::IsBetterStartCandidate(Candidate, BestPriority, BestNode))
		{
			BestPriority = Candidate.Priority;
			BestNode = Candidate.StartNodeId;
		}
	}

	if (BestNode.IsValid())
	{
		OutNodeId = BestNode;
		return true;
	}
	return false;
}

UBTZDialogueAsset* UBTZDialogueAsset::CreateBuiltinGymTestDialogue(UObject* Outer)
{
	UBTZDialogueAsset* Asset = NewObject<UBTZDialogueAsset>(Outer, NAME_None, RF_Transient);
	if (!Asset)
	{
		return nullptr;
	}

	Asset->DialogueId = TEXT("DLG_Gym_Test");
	Asset->DefaultSpeakerName = FText::FromString(TEXT("Сталкер"));

	FBTZDialogueStartCandidate Start;
	Start.StartNodeId.Value = TEXT("intro");
	Start.Priority = 0;
	Asset->StartNodeCandidates.Add(Start);

	FBTZDialogueNode Intro;
	Intro.NodeId.Value = TEXT("intro");
	Intro.SpeakerTag = TEXT("NPC");
	Intro.SpeakerDisplayName = Asset->DefaultSpeakerName;
	Intro.LineId.Value = TEXT("DLG_GYM_INTRO");
	Intro.LineText = FText::FromString(TEXT("Эй, новичок. В Зарайске не шути — здесь каждый шаг на вес золота."));
	Intro.NextNodeId.Value = TEXT("choice_1");
	Asset->Nodes.Add(Intro);

	FBTZDialogueNode ChoiceNode;
	ChoiceNode.NodeId.Value = TEXT("choice_1");
	ChoiceNode.SpeakerTag = TEXT("Player");
	ChoiceNode.bIsChoiceNode = true;

	FBTZDialogueChoice ChoiceA;
	ChoiceA.ChoiceTextKey = TEXT("DLG_GYM_CHOICE_INFO");
	ChoiceA.ChoiceText = FText::FromString(TEXT("Расскажи, что здесь происходит."));
	ChoiceA.TargetNodeId.Value = TEXT("info");
	ChoiceNode.Choices.Add(ChoiceA);

	FBTZDialogueChoice ChoiceB;
	ChoiceB.ChoiceTextKey = TEXT("DLG_GYM_CHOICE_BYE");
	ChoiceB.ChoiceText = FText::FromString(TEXT("Понял, удачи."));
	ChoiceB.TargetNodeId.Value = TEXT("bye");
	ChoiceNode.Choices.Add(ChoiceB);

	Asset->Nodes.Add(ChoiceNode);

	FBTZDialogueNode Info;
	Info.NodeId.Value = TEXT("info");
	Info.SpeakerTag = TEXT("NPC");
	Info.SpeakerDisplayName = Asset->DefaultSpeakerName;
	Info.LineId.Value = TEXT("DLG_GYM_INFO");
	Info.LineText = FText::FromString(TEXT("Военные патрулируют север, бандиты держат тропы. Держись тени."));
	Info.NextNodeId.Value = TEXT("bye");
	Asset->Nodes.Add(Info);

	FBTZDialogueNode Bye;
	Bye.NodeId.Value = TEXT("bye");
	Bye.SpeakerTag = TEXT("NPC");
	Bye.SpeakerDisplayName = Asset->DefaultSpeakerName;
	Bye.LineId.Value = TEXT("DLG_GYM_BYE");
	Bye.LineText = FText::FromString(TEXT("Береги себя."));
	Bye.bEndsDialogue = true;
	Asset->Nodes.Add(Bye);

	return Asset;
}
