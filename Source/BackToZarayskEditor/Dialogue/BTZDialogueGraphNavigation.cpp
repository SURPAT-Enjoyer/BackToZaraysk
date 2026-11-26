// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphNavigation.h"

#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraph.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Choice.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Line.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Start.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphTypes.h"

#include "EdGraph/EdGraphPin.h"

namespace
{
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

UBTZDialogueGraphNode* GetLinkedDialogueNode(const UEdGraphPin* OutputPin)
{
	const UEdGraphPin* InputPin = GetFirstLinkedInputPin(OutputPin);
	if (!InputPin)
	{
		return nullptr;
	}
	return Cast<UBTZDialogueGraphNode>(InputPin->GetOwningNode());
}

void CollectOutgoingNeighbors(
	const UBTZDialogueGraphNode* Node,
	TArray<TPair<UBTZDialogueGraphNode*, int32>>& OutNeighbors)
{
	if (!Node)
	{
		return;
	}

	if (const UBTZDialogueGraphNode_Start* StartNode = Cast<UBTZDialogueGraphNode_Start>(Node))
	{
		if (UBTZDialogueGraphNode* Target = GetLinkedDialogueNode(
			StartNode->FindPin(BTZDialogueGraphPin::Out, EEdGraphPinDirection::EGPD_Output)))
		{
			OutNeighbors.Add(TPair<UBTZDialogueGraphNode*, int32>(Target, INDEX_NONE));
		}
		return;
	}

	if (const UBTZDialogueGraphNode_Line* LineNode = Cast<UBTZDialogueGraphNode_Line>(Node))
	{
		if (!LineNode->bEndsDialogue)
		{
			if (UBTZDialogueGraphNode* Target = GetLinkedDialogueNode(
				LineNode->FindPin(BTZDialogueGraphPin::Out, EEdGraphPinDirection::EGPD_Output)))
			{
				OutNeighbors.Add(TPair<UBTZDialogueGraphNode*, int32>(Target, INDEX_NONE));
			}
		}
		return;
	}

	if (const UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(Node))
	{
		for (UEdGraphPin* Pin : ChoiceNode->Pins)
		{
			if (!Pin || Pin->Direction != EGPD_Output)
			{
				continue;
			}

			const int32 ChoiceIndex = UBTZDialogueGraphNode_Choice::ParseChoicePinIndex(Pin->PinName);
			if (UBTZDialogueGraphNode* Target = GetLinkedDialogueNode(Pin))
			{
				OutNeighbors.Add(TPair<UBTZDialogueGraphNode*, int32>(Target, ChoiceIndex));
			}
		}
	}
}

bool ContainsIgnoreCase(const FString& Haystack, const FString& Needle)
{
	return !Needle.IsEmpty() && Haystack.Contains(Needle, ESearchCase::IgnoreCase, ESearchDir::FromStart);
}

void TryAddMatch(
	TArray<FBTZDialogueGraphSearchMatch>& OutMatches,
	UEdGraphNode* Node,
	const FString& Label)
{
	FBTZDialogueGraphSearchMatch Match;
	Match.GraphNode = Node;
	Match.MatchLabel = Label;
	OutMatches.Add(MoveTemp(Match));
}
}

void BTZDialogueGraphNavigation::SearchGraph(
	const UBTZDialogueGraph* Graph,
	const FString& Query,
	TArray<FBTZDialogueGraphSearchMatch>& OutMatches)
{
	OutMatches.Reset();

	const FString TrimmedQuery = Query.TrimStartAndEnd();
	if (!Graph || TrimmedQuery.IsEmpty())
	{
		return;
	}

	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (UBTZDialogueGraphNode* DialogueNode = Cast<UBTZDialogueGraphNode>(Node))
		{
			if (ContainsIgnoreCase(DialogueNode->NodeId.ToString(), TrimmedQuery))
			{
				TryAddMatch(OutMatches, DialogueNode, FString::Printf(TEXT("NodeId: %s"), *DialogueNode->NodeId.ToString()));
			}

			if (ContainsIgnoreCase(DialogueNode->EditorComment, TrimmedQuery))
			{
				TryAddMatch(OutMatches, DialogueNode, FString::Printf(TEXT("Comment on %s"), *DialogueNode->NodeId.ToString()));
			}
		}

		if (UBTZDialogueGraphNode_Line* LineNode = Cast<UBTZDialogueGraphNode_Line>(Node))
		{
			if (!LineNode->LineId.IsNone() && ContainsIgnoreCase(LineNode->LineId.ToString(), TrimmedQuery))
			{
				TryAddMatch(OutMatches, LineNode, FString::Printf(TEXT("LineId: %s"), *LineNode->LineId.ToString()));
			}

			if (!LineNode->LineText.IsEmpty() && ContainsIgnoreCase(LineNode->LineText.ToString(), TrimmedQuery))
			{
				TryAddMatch(OutMatches, LineNode, FString::Printf(TEXT("LineText on %s"), *LineNode->NodeId.ToString()));
			}
		}
		else if (UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(Node))
		{
			for (int32 ChoiceIndex = 0; ChoiceIndex < ChoiceNode->Choices.Num(); ++ChoiceIndex)
			{
				const FBTZDialogueChoice& Choice = ChoiceNode->Choices[ChoiceIndex];
				if (!Choice.ChoiceTextKey.IsNone() && ContainsIgnoreCase(Choice.ChoiceTextKey.ToString(), TrimmedQuery))
				{
					TryAddMatch(
						OutMatches,
						ChoiceNode,
						FString::Printf(TEXT("ChoiceTextKey [%d]: %s"), ChoiceIndex, *Choice.ChoiceTextKey.ToString()));
				}

				if (!Choice.ChoiceText.IsEmpty() && ContainsIgnoreCase(Choice.ChoiceText.ToString(), TrimmedQuery))
				{
					TryAddMatch(
						OutMatches,
						ChoiceNode,
						FString::Printf(TEXT("ChoiceText [%d] on %s"), ChoiceIndex, *ChoiceNode->NodeId.ToString()));
				}
			}
		}
	}
}

bool BTZDialogueGraphNavigation::FindShortestPathFromStart(
	const UBTZDialogueGraph* Graph,
	const UBTZDialogueGraphNode* TargetNode,
	TArray<UBTZDialogueGraphNode*>& OutPathNodes,
	TArray<int32>& OutChoicePinIndices)
{
	OutPathNodes.Reset();
	OutChoicePinIndices.Reset();

	if (!Graph || !TargetNode)
	{
		return false;
	}

	TArray<UBTZDialogueGraphNode_Start*> StartNodes;
	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (UBTZDialogueGraphNode_Start* StartNode = Cast<UBTZDialogueGraphNode_Start>(Node))
		{
			StartNodes.Add(StartNode);
		}
	}

	if (StartNodes.Num() == 0)
	{
		return false;
	}

	if (Cast<UBTZDialogueGraphNode_Start>(TargetNode))
	{
		OutPathNodes.Add(const_cast<UBTZDialogueGraphNode*>(TargetNode));
		OutChoicePinIndices.Add(INDEX_NONE);
		return true;
	}

	TMap<UBTZDialogueGraphNode*, UBTZDialogueGraphNode*> CameFrom;
	TMap<UBTZDialogueGraphNode*, int32> CameFromChoiceIndex;
	TArray<UBTZDialogueGraphNode*> Queue;
	TSet<UBTZDialogueGraphNode*> Visited;

	for (UBTZDialogueGraphNode_Start* StartNode : StartNodes)
	{
		Queue.Add(StartNode);
		Visited.Add(StartNode);
	}

	while (Queue.Num() > 0)
	{
		UBTZDialogueGraphNode* Current = Queue[0];
		Queue.RemoveAt(0);

		if (Current == TargetNode)
		{
			for (UBTZDialogueGraphNode* Step = const_cast<UBTZDialogueGraphNode*>(TargetNode); Step != nullptr;)
			{
				OutPathNodes.Insert(Step, 0);
				const int32 ChoiceIndex = CameFromChoiceIndex.FindRef(Step);
				OutChoicePinIndices.Insert(ChoiceIndex, 0);

				UBTZDialogueGraphNode* const* ParentPtr = CameFrom.Find(Step);
				Step = ParentPtr ? *ParentPtr : nullptr;
			}
			return OutPathNodes.Num() > 0;
		}

		TArray<TPair<UBTZDialogueGraphNode*, int32>> Neighbors;
		CollectOutgoingNeighbors(Current, Neighbors);
		for (const TPair<UBTZDialogueGraphNode*, int32>& Neighbor : Neighbors)
		{
			UBTZDialogueGraphNode* NextNode = Neighbor.Key;
			if (!NextNode || Visited.Contains(NextNode))
			{
				continue;
			}

			Visited.Add(NextNode);
			CameFrom.Add(NextNode, Current);
			CameFromChoiceIndex.Add(NextNode, Neighbor.Value);
			Queue.Add(NextNode);
		}
	}

	return false;
}

void BTZDialogueGraphNavigation::ClearPathHighlights(UBTZDialogueGraph* Graph)
{
	if (!Graph)
	{
		return;
	}

	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (UBTZDialogueGraphNode* DialogueNode = Cast<UBTZDialogueGraphNode>(Node))
		{
			DialogueNode->ClearPathHighlight();
		}
	}
}

void BTZDialogueGraphNavigation::ApplyPathHighlight(
	UBTZDialogueGraph* Graph,
	const TArray<UBTZDialogueGraphNode*>& PathNodes,
	const TArray<int32>& ChoicePinIndices)
{
	ClearPathHighlights(Graph);

	for (int32 Index = 0; Index < PathNodes.Num(); ++Index)
	{
		UBTZDialogueGraphNode* Node = PathNodes[Index];
		if (!Node)
		{
			continue;
		}

		Node->SetPathHighlight(true);

		if (UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(Node))
		{
			const int32 ChoiceIndex = ChoicePinIndices.IsValidIndex(Index) ? ChoicePinIndices[Index] : INDEX_NONE;
			if (ChoiceIndex != INDEX_NONE)
			{
				ChoiceNode->SetPathHighlightedChoiceIndex(ChoiceIndex);
			}
		}
	}
}
