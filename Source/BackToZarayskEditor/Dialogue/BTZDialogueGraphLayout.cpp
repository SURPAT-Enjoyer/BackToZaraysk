// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphLayout.h"

#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraph.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Choice.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Line.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Start.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphTypes.h"

#include "EdGraph/EdGraphPin.h"

#include "Math/UnrealMathUtility.h"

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
}

void BTZDialogueGraphLayout::AutoLayout(UBTZDialogueGraph* Graph)
{
	if (!Graph)
	{
		return;
	}

	TArray<UBTZDialogueGraphNode_Start*> StartNodes;

	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (UBTZDialogueGraphNode_Start* StartNode = Cast<UBTZDialogueGraphNode_Start>(Node))
		{
			StartNodes.Add(StartNode);
		}
	}

	TSet<FName> Placed;
	TArray<TPair<UBTZDialogueGraphNode*, int32>> Queue;

	const float ColumnWidth = 280.f;
	const float RowHeight = 120.f;

	for (int32 StartIndex = 0; StartIndex < StartNodes.Num(); ++StartIndex)
	{
		UBTZDialogueGraphNode_Start* StartNode = StartNodes[StartIndex];
		StartNode->NodePosX = -ColumnWidth;
		StartNode->NodePosY = StartIndex * RowHeight;

		const UEdGraphPin* OutPin = StartNode->FindPin(BTZDialogueGraphPin::Out, EEdGraphPinDirection::EGPD_Output);
		const UEdGraphPin* InputPin = GetFirstLinkedInputPin(OutPin);
		if (!InputPin)
		{
			continue;
		}

		if (UBTZDialogueGraphNode* Target = Cast<UBTZDialogueGraphNode>(InputPin->GetOwningNode()))
		{
			if (!Target->NodeId.IsNone() && !Placed.Contains(Target->NodeId))
			{
				Placed.Add(Target->NodeId);
				Queue.Add(TPair<UBTZDialogueGraphNode*, int32>(Target, 1));
			}
		}
	}

	TMap<int32, int32> DepthRowCounter;

	while (Queue.Num() > 0)
	{
		const TPair<UBTZDialogueGraphNode*, int32> Item = Queue[0];
		Queue.RemoveAt(0);

		UBTZDialogueGraphNode* Node = Item.Key;
		const int32 Depth = Item.Value;
		if (!Node)
		{
			continue;
		}

		const int32 Row = DepthRowCounter.FindOrAdd(Depth);
		DepthRowCounter[Depth] = Row + 1;

		Node->NodePosX = Depth * ColumnWidth;
		Node->NodePosY = Row * RowHeight;

		if (UBTZDialogueGraphNode_Line* LineNode = Cast<UBTZDialogueGraphNode_Line>(Node))
		{
			if (LineNode->bEndsDialogue)
			{
				continue;
			}

			const UEdGraphPin* OutPin = LineNode->FindPin(BTZDialogueGraphPin::Out, EEdGraphPinDirection::EGPD_Output);
			const UEdGraphPin* InputPin = GetFirstLinkedInputPin(OutPin);
			if (!InputPin)
			{
				continue;
			}

			if (UBTZDialogueGraphNode* Target = Cast<UBTZDialogueGraphNode>(InputPin->GetOwningNode()))
			{
				if (!Target->NodeId.IsNone() && !Placed.Contains(Target->NodeId))
				{
					Placed.Add(Target->NodeId);
					Queue.Add(TPair<UBTZDialogueGraphNode*, int32>(Target, Depth + 1));
				}
			}
		}
		else if (UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(Node))
		{
			for (const UEdGraphPin* Pin : ChoiceNode->Pins)
			{
				if (!Pin || Pin->Direction != EGPD_Output)
				{
					continue;
				}

				const UEdGraphPin* InputPin = GetFirstLinkedInputPin(Pin);
				if (!InputPin)
				{
					continue;
				}

				if (UBTZDialogueGraphNode* Target = Cast<UBTZDialogueGraphNode>(InputPin->GetOwningNode()))
				{
					if (!Target->NodeId.IsNone() && !Placed.Contains(Target->NodeId))
					{
						Placed.Add(Target->NodeId);
						Queue.Add(TPair<UBTZDialogueGraphNode*, int32>(Target, Depth + 1));
					}
				}
			}
		}
	}

	int32 MaxDepth = 0;
	for (const TPair<int32, int32>& DepthPair : DepthRowCounter)
	{
		MaxDepth = FMath::Max(MaxDepth, DepthPair.Key);
	}

	const float OrphanColumnX = (MaxDepth + 2) * ColumnWidth;
	int32 OrphanRow = 0;

	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (Cast<UBTZDialogueGraphNode_Start>(Node))
		{
			continue;
		}

		UBTZDialogueGraphNode* DialogueNode = Cast<UBTZDialogueGraphNode>(Node);
		if (!DialogueNode)
		{
			continue;
		}

		if (!DialogueNode->NodeId.IsNone() && Placed.Contains(DialogueNode->NodeId))
		{
			continue;
		}

		DialogueNode->NodePosX = OrphanColumnX;
		DialogueNode->NodePosY = OrphanRow * RowHeight;
		++OrphanRow;

		if (!DialogueNode->NodeId.IsNone())
		{
			Placed.Add(DialogueNode->NodeId);
		}
	}

	Graph->NotifyGraphChanged();
}
