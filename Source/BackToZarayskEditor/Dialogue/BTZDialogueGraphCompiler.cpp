// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphCompiler.h"

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphCompileDiff.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphEditorUtils.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphLayout.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphValidator.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraph.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Choice.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Line.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Start.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphSchema.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphTypes.h"

#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueStartSelection.h"

#include "EdGraph/EdGraphPin.h"

namespace
{
FBTZDialogueNodeId MakeNodeId(const FName NodeId)
{
	FBTZDialogueNodeId Result;
	Result.Value = NodeId;
	return Result;
}

FBTZDialogueLineId MakeLineId(const FName LineId)
{
	FBTZDialogueLineId Result;
	Result.Value = LineId;
	return Result;
}

const UEdGraphPin* GetFirstLinkedInputPin(const UEdGraphPin* OutputPin)
{
	if (!OutputPin)
	{
		return nullptr;
	}
	for (const UEdGraphPin* Linked : OutputPin->LinkedTo)
	{
		if (Linked && Linked->Direction == EGPD_Input)
		{
			return Linked;
		}
	}
	return nullptr;
}

FBTZDialogueNodeId ResolveOutputTargetNodeId(const UEdGraphPin* OutputPin)
{
	const UEdGraphPin* InputPin = GetFirstLinkedInputPin(OutputPin);
	if (!InputPin)
	{
		return FBTZDialogueNodeId();
	}

	if (const UBTZDialogueGraphNode* TargetNode = Cast<UBTZDialogueGraphNode>(InputPin->GetOwningNode()))
	{
		return MakeNodeId(TargetNode->NodeId);
	}
	return FBTZDialogueNodeId();
}

bool ConnectOutputToInput(UBTZDialogueGraphNode* FromNode, const FName& OutputPinName, UBTZDialogueGraphNode* ToNode)
{
	if (!FromNode || !ToNode)
	{
		return false;
	}

	UEdGraphPin* OutPin = FromNode->FindPin(OutputPinName, EEdGraphPinDirection::EGPD_Output);
	UEdGraphPin* InPin = ToNode->FindPin(BTZDialogueGraphPin::In, EEdGraphPinDirection::EGPD_Input);
	if (!OutPin || !InPin)
	{
		return false;
	}

	OutPin->MakeLinkTo(InPin);
	return true;
}
}

bool BTZDialogueGraphCompiler::BuildCompiledSnapshot(
	const UBTZDialogueGraph* Graph,
	FBTZDialogueCompileSnapshot& OutSnapshot,
	FBTZDialogueGraphValidationResult& OutResult)
{
	OutSnapshot = FBTZDialogueCompileSnapshot();
	OutResult.Reset();

	if (!Graph)
	{
		OutResult.AddIssue(EBTZDialogueGraphIssueSeverity::Error, EBTZDialogueGraphIssueCategory::Structure, TEXT("Editor graph is missing."));
		return false;
	}

	BTZDialogueGraphValidator::ValidateAll(Graph, OutResult);
	if (OutResult.HasErrors())
	{
		return false;
	}

	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (const UBTZDialogueGraphNode_Start* StartNode = Cast<UBTZDialogueGraphNode_Start>(Node))
		{
			const UEdGraphPin* OutPin = StartNode->FindPin(BTZDialogueGraphPin::Out, EEdGraphPinDirection::EGPD_Output);
			const FBTZDialogueNodeId TargetId = ResolveOutputTargetNodeId(OutPin);
			if (!TargetId.IsValid())
			{
				continue;
			}

			FBTZDialogueStartCandidate Candidate;
			Candidate.StartNodeId = TargetId;
			Candidate.Priority = StartNode->Priority;
			Candidate.Conditions = StartNode->Conditions;
			OutSnapshot.StartNodeCandidates.Add(Candidate);
			continue;
		}

		if (const UBTZDialogueGraphNode_Line* LineNode = Cast<UBTZDialogueGraphNode_Line>(Node))
		{
			FBTZDialogueNode RuntimeNode;
			RuntimeNode.NodeId = MakeNodeId(LineNode->NodeId);
			RuntimeNode.SpeakerTag = LineNode->SpeakerTag;
			RuntimeNode.SpeakerDisplayName = LineNode->SpeakerDisplayName;
			RuntimeNode.LineText = LineNode->LineText;
			RuntimeNode.LineId = MakeLineId(LineNode->LineId);
			RuntimeNode.GestureTag = LineNode->GestureTag;
			RuntimeNode.MinDisplaySec = LineNode->MinDisplaySec;
			RuntimeNode.EnterConditions = LineNode->EnterConditions;
			RuntimeNode.OnEnterEffects = LineNode->OnEnterEffects;
			RuntimeNode.bIsChoiceNode = false;
			RuntimeNode.bEndsDialogue = LineNode->bEndsDialogue;

			if (!LineNode->bEndsDialogue)
			{
				const UEdGraphPin* OutPin = LineNode->FindPin(BTZDialogueGraphPin::Out, EEdGraphPinDirection::EGPD_Output);
				RuntimeNode.NextNodeId = ResolveOutputTargetNodeId(OutPin);
			}

			OutSnapshot.Nodes.Add(RuntimeNode);
			continue;
		}

		if (const UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(Node))
		{
			FBTZDialogueNode RuntimeNode;
			RuntimeNode.NodeId = MakeNodeId(ChoiceNode->NodeId);
			RuntimeNode.SpeakerTag = ChoiceNode->SpeakerTag;
			RuntimeNode.SpeakerDisplayName = ChoiceNode->SpeakerDisplayName;
			RuntimeNode.bIsChoiceNode = true;
			RuntimeNode.bIsHubNode = ChoiceNode->bIsHubNode;
			RuntimeNode.bRequirePartyVote = ChoiceNode->bRequirePartyVote;
			RuntimeNode.Choices = ChoiceNode->Choices;

			for (int32 ChoiceIndex = 0; ChoiceIndex < RuntimeNode.Choices.Num(); ++ChoiceIndex)
			{
				const FName PinName = UBTZDialogueGraphNode_Choice::MakeChoicePinName(ChoiceIndex);
				const UEdGraphPin* OutPin = ChoiceNode->FindPin(PinName, EEdGraphPinDirection::EGPD_Output);
				RuntimeNode.Choices[ChoiceIndex].TargetNodeId = ResolveOutputTargetNodeId(OutPin);
			}

			OutSnapshot.Nodes.Add(RuntimeNode);
		}
	}

	BTZDialogueStartSelection::SortStartCandidates(OutSnapshot.StartNodeCandidates);

	FBTZDialogueGraphValidationResult ContentResult;
	BTZDialogueGraphValidator::ValidateContent(Graph, ContentResult);
	OutResult.Issues.Append(ContentResult.Issues);

	return true;
}

bool BTZDialogueGraphCompiler::DoesGraphMatchFlat(const UBTZDialogueAsset* Asset)
{
	if (!Asset)
	{
		return true;
	}

	const UBTZDialogueGraph* Graph = Cast<UBTZDialogueGraph>(Asset->EditorGraph);
	if (!Graph || Graph->Nodes.Num() == 0)
	{
		return true;
	}

	if (Asset->Nodes.Num() == 0)
	{
		return false;
	}

	FBTZDialogueCompileSnapshot GraphSnapshot;
	FBTZDialogueGraphValidationResult ValidationResult;
	if (!BuildCompiledSnapshot(Graph, GraphSnapshot, ValidationResult))
	{
		return false;
	}

	const FBTZDialogueCompileSnapshot FlatSnapshot = FBTZDialogueCompileSnapshot::FromAsset(Asset);
	FBTZDialogueCompileDiffResult DiffResult;
	BTZDialogueGraphCompileDiff::ComputeDiff(FlatSnapshot, GraphSnapshot, DiffResult);
	return !DiffResult.HasChanges();
}

bool BTZDialogueGraphCompiler::Compile(UBTZDialogueAsset* Asset, FBTZDialogueGraphValidationResult& OutResult)
{
	OutResult.Reset();

	if (!Asset)
	{
		OutResult.AddIssue(EBTZDialogueGraphIssueSeverity::Error, EBTZDialogueGraphIssueCategory::Structure, TEXT("Asset is null."));
		return false;
	}

	UBTZDialogueGraph* Graph = Cast<UBTZDialogueGraph>(Asset->EditorGraph);
	if (!Graph)
	{
		OutResult.AddIssue(EBTZDialogueGraphIssueSeverity::Error, EBTZDialogueGraphIssueCategory::Structure, TEXT("Editor graph is missing."));
		Asset->bGraphCompiled = false;
		return false;
	}

	FBTZDialogueCompileSnapshot Snapshot;
	if (!BuildCompiledSnapshot(Graph, Snapshot, OutResult))
	{
		Asset->bGraphCompiled = false;
		return false;
	}

	Asset->Modify();
	Asset->StartNodeCandidates = MoveTemp(Snapshot.StartNodeCandidates);
	Asset->Nodes = MoveTemp(Snapshot.Nodes);
	Asset->bGraphCompiled = true;
	Asset->MarkPackageDirty();

	return true;
}

bool BTZDialogueGraphCompiler::RebuildGraphFromFlat(UBTZDialogueAsset* Asset, FBTZDialogueGraphValidationResult& OutResult)
{
	OutResult.Reset();

	if (!Asset)
	{
		OutResult.AddIssue(EBTZDialogueGraphIssueSeverity::Error, EBTZDialogueGraphIssueCategory::Structure, TEXT("Asset is null."));
		return false;
	}

	if (Asset->Nodes.Num() == 0)
	{
		OutResult.AddIssue(EBTZDialogueGraphIssueSeverity::Error, EBTZDialogueGraphIssueCategory::Structure, TEXT("No flat dialogue nodes to import."));
		return false;
	}

	UBTZDialogueGraph* Graph = BTZDialogueGraphEditorUtils::EnsureEditorGraph(Asset);
	if (!Graph)
	{
		OutResult.AddIssue(EBTZDialogueGraphIssueSeverity::Error, EBTZDialogueGraphIssueCategory::Structure, TEXT("Failed to create editor graph."));
		return false;
	}

	Graph->Modify();
	Graph->Nodes.Empty();

	TMap<FName, UBTZDialogueGraphNode*> GraphNodesById;

	for (const FBTZDialogueNode& RuntimeNode : Asset->Nodes)
	{
		if (RuntimeNode.NodeId.Value.IsNone())
		{
			OutResult.AddIssue(
				EBTZDialogueGraphIssueSeverity::Warning,
				EBTZDialogueGraphIssueCategory::Structure,
				TEXT("Skipped runtime node with empty NodeId."));
			continue;
		}

		if (RuntimeNode.bIsChoiceNode)
		{
			if (GraphNodesById.Contains(RuntimeNode.NodeId.Value))
			{
				OutResult.AddIssue(
					EBTZDialogueGraphIssueSeverity::Error,
					EBTZDialogueGraphIssueCategory::Structure,
					FString::Printf(TEXT("Duplicate NodeId '%s' in flat dialogue data."), *RuntimeNode.NodeId.Value.ToString()));
				continue;
			}

			UBTZDialogueGraphNode_Choice* ChoiceNode = UBTZDialogueGraphSchema::SpawnChoiceNode(Graph, FVector2D::ZeroVector);
			ChoiceNode->NodeId = RuntimeNode.NodeId.Value;
			ChoiceNode->SpeakerTag = RuntimeNode.SpeakerTag;
			ChoiceNode->SpeakerDisplayName = RuntimeNode.SpeakerDisplayName;
			ChoiceNode->bIsHubNode = RuntimeNode.bIsHubNode;
			ChoiceNode->bRequirePartyVote = RuntimeNode.bRequirePartyVote;
			ChoiceNode->Choices = RuntimeNode.Choices;
			ChoiceNode->RefreshChoicePins();
			GraphNodesById.Add(ChoiceNode->NodeId, ChoiceNode);
		}
		else
		{
			if (GraphNodesById.Contains(RuntimeNode.NodeId.Value))
			{
				OutResult.AddIssue(
					EBTZDialogueGraphIssueSeverity::Error,
					EBTZDialogueGraphIssueCategory::Structure,
					FString::Printf(TEXT("Duplicate NodeId '%s' in flat dialogue data."), *RuntimeNode.NodeId.Value.ToString()));
				continue;
			}

			UBTZDialogueGraphNode_Line* LineNode = UBTZDialogueGraphSchema::SpawnLineNode(Graph, FVector2D::ZeroVector);
			LineNode->NodeId = RuntimeNode.NodeId.Value;
			LineNode->SpeakerTag = RuntimeNode.SpeakerTag;
			LineNode->SpeakerDisplayName = RuntimeNode.SpeakerDisplayName;
			LineNode->LineText = RuntimeNode.LineText;
			LineNode->LineId = RuntimeNode.LineId.Value;
			LineNode->GestureTag = RuntimeNode.GestureTag;
			LineNode->MinDisplaySec = RuntimeNode.MinDisplaySec;
			LineNode->EnterConditions = RuntimeNode.EnterConditions;
			LineNode->OnEnterEffects = RuntimeNode.OnEnterEffects;
			LineNode->bEndsDialogue = RuntimeNode.bEndsDialogue;
			if (RuntimeNode.bEndsDialogue)
			{
				LineNode->ReconstructNode();
			}
			GraphNodesById.Add(LineNode->NodeId, LineNode);
		}
	}

	for (const FBTZDialogueNode& RuntimeNode : Asset->Nodes)
	{
		UBTZDialogueGraphNode* const* SourcePtr = GraphNodesById.Find(RuntimeNode.NodeId.Value);
		if (!SourcePtr || !*SourcePtr)
		{
			continue;
		}

		UBTZDialogueGraphNode* SourceNode = *SourcePtr;

		if (RuntimeNode.bIsChoiceNode)
		{
			UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(SourceNode);
			if (!ChoiceNode)
			{
				continue;
			}

			for (int32 ChoiceIndex = 0; ChoiceIndex < RuntimeNode.Choices.Num(); ++ChoiceIndex)
			{
				const FName TargetId = RuntimeNode.Choices[ChoiceIndex].TargetNodeId.Value;
				if (TargetId.IsNone())
				{
					continue;
				}

				UBTZDialogueGraphNode* const* TargetPtr = GraphNodesById.Find(TargetId);
				if (TargetPtr && *TargetPtr)
				{
					ConnectOutputToInput(
						ChoiceNode,
						UBTZDialogueGraphNode_Choice::MakeChoicePinName(ChoiceIndex),
						*TargetPtr);
				}
			}
		}
		else if (!RuntimeNode.bEndsDialogue && RuntimeNode.NextNodeId.IsValid())
		{
			UBTZDialogueGraphNode* const* TargetPtr = GraphNodesById.Find(RuntimeNode.NextNodeId.Value);
			if (TargetPtr && *TargetPtr)
			{
				ConnectOutputToInput(SourceNode, BTZDialogueGraphPin::Out, *TargetPtr);
			}
		}
	}

	for (int32 StartIndex = 0; StartIndex < Asset->StartNodeCandidates.Num(); ++StartIndex)
	{
		const FBTZDialogueStartCandidate& Candidate = Asset->StartNodeCandidates[StartIndex];
		if (!Candidate.StartNodeId.IsValid())
		{
			continue;
		}

		UBTZDialogueGraphNode* const* TargetPtr = GraphNodesById.Find(Candidate.StartNodeId.Value);
		if (!TargetPtr || !*TargetPtr)
		{
			OutResult.AddIssue(
				EBTZDialogueGraphIssueSeverity::Warning,
				EBTZDialogueGraphIssueCategory::Structure,
				FString::Printf(
					TEXT("Start candidate points to missing node '%s'."),
					*Candidate.StartNodeId.Value.ToString()));
			continue;
		}

		UBTZDialogueGraphNode_Start* StartNode = UBTZDialogueGraphSchema::SpawnStartNode(
			Graph,
			FVector2D(-280.f, StartIndex * 120.f));
		StartNode->Priority = Candidate.Priority;
		StartNode->Conditions = Candidate.Conditions;
		ConnectOutputToInput(StartNode, BTZDialogueGraphPin::Out, *TargetPtr);
	}

	BTZDialogueGraphLayout::AutoLayout(Graph);
	Graph->NotifyGraphChanged();

	Asset->bGraphCompiled = false;
	Asset->MarkPackageDirty();

	return !OutResult.HasErrors();
}
