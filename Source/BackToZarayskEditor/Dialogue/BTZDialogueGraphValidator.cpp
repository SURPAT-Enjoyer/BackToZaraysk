// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphValidator.h"

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphNarrativeValidation.h"

#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraph.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Choice.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Line.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Start.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphTypes.h"

#include "BackToZaraysk/Narrative/BTZDialogueContentTypes.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSettings.h"

#include "EdGraph/EdGraphPin.h"
#include "Engine/DataTable.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableCore.h"
#include "Internationalization/TextKey.h"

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

const UBTZDialogueGraphNode* GetLinkedDialogueNode(const UEdGraphPin* OutputPin)
{
	const UEdGraphPin* InputPin = GetFirstLinkedInputPin(OutputPin);
	if (!InputPin)
	{
		return nullptr;
	}
	return Cast<UBTZDialogueGraphNode>(InputPin->GetOwningNode());
}

int32 CountLinkedInputPins(const UEdGraphPin* OutputPin)
{
	if (!OutputPin)
	{
		return 0;
	}

	int32 Count = 0;
	for (const UEdGraphPin* Linked : OutputPin->LinkedTo)
	{
		if (Linked && Linked->Direction == EGPD_Input)
		{
			++Count;
		}
	}
	return Count;
}

void WarnIfMultipleOutputLinks(
	const UEdGraphPin* OutputPin,
	const UBTZDialogueGraphNode* SourceNode,
	const FString& PinLabel,
	FBTZDialogueGraphValidationResult& OutResult)
{
	if (!OutputPin || !SourceNode)
	{
		return;
	}

	const int32 LinkCount = CountLinkedInputPins(OutputPin);
	if (LinkCount > 1)
	{
		OutResult.AddIssue(
			EBTZDialogueGraphIssueSeverity::Warning,
			EBTZDialogueGraphIssueCategory::Structure,
			FString::Printf(
				TEXT("Node '%s': output pin '%s' has %d connections; only the first is used."),
				*SourceNode->NodeId.ToString(),
				*PinLabel,
				LinkCount),
			SourceNode);
	}
}

void CollectReachableNodeIds(
	const UBTZDialogueGraph* Graph,
	const TMap<FName, UBTZDialogueGraphNode*>& RuntimeNodesById,
	TSet<FName>& OutReachable)
{
	if (!Graph)
	{
		return;
	}

	TArray<const UBTZDialogueGraphNode*> Queue;

	for (UEdGraphNode* Node : Graph->Nodes)
	{
		const UBTZDialogueGraphNode_Start* StartNode = Cast<UBTZDialogueGraphNode_Start>(Node);
		if (!StartNode)
		{
			continue;
		}

		const UEdGraphPin* OutPin = StartNode->FindPin(BTZDialogueGraphPin::Out, EEdGraphPinDirection::EGPD_Output);
		if (const UBTZDialogueGraphNode* Target = GetLinkedDialogueNode(OutPin))
		{
			if (!Target->NodeId.IsNone() && !OutReachable.Contains(Target->NodeId))
			{
				OutReachable.Add(Target->NodeId);
				Queue.Add(Target);
			}
		}
	}

	while (Queue.Num() > 0)
	{
		const UBTZDialogueGraphNode* Current = Queue[0];
		Queue.RemoveAt(0);

		if (const UBTZDialogueGraphNode_Line* LineNode = Cast<UBTZDialogueGraphNode_Line>(Current))
		{
			if (LineNode->bEndsDialogue)
			{
				continue;
			}

			const UEdGraphPin* OutPin = LineNode->FindPin(BTZDialogueGraphPin::Out, EEdGraphPinDirection::EGPD_Output);
			if (const UBTZDialogueGraphNode* Target = GetLinkedDialogueNode(OutPin))
			{
				if (!Target->NodeId.IsNone() && !OutReachable.Contains(Target->NodeId))
				{
					OutReachable.Add(Target->NodeId);
					Queue.Add(Target);
				}
			}
		}
		else if (const UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(Current))
		{
			for (const UEdGraphPin* Pin : ChoiceNode->Pins)
			{
				if (!Pin || Pin->Direction != EGPD_Output)
				{
					continue;
				}

				if (const UBTZDialogueGraphNode* Target = GetLinkedDialogueNode(Pin))
				{
					if (!Target->NodeId.IsNone() && !OutReachable.Contains(Target->NodeId))
					{
						OutReachable.Add(Target->NodeId);
						Queue.Add(Target);
					}
				}
			}
		}
	}
}

void BuildRuntimeAdjacency(
	const TMap<FName, UBTZDialogueGraphNode*>& RuntimeNodesById,
	TMap<FName, TArray<FName>>& OutAdjacency)
{
	OutAdjacency.Reset();

	for (const TPair<FName, UBTZDialogueGraphNode*>& Pair : RuntimeNodesById)
	{
		OutAdjacency.FindOrAdd(Pair.Key);
	}

	for (const TPair<FName, UBTZDialogueGraphNode*>& Pair : RuntimeNodesById)
	{
		UBTZDialogueGraphNode* DialogueNode = Pair.Value;
		if (UBTZDialogueGraphNode_Line* LineNode = Cast<UBTZDialogueGraphNode_Line>(DialogueNode))
		{
			if (LineNode->bEndsDialogue)
			{
				continue;
			}

			const UEdGraphPin* OutPin = LineNode->FindPin(BTZDialogueGraphPin::Out, EEdGraphPinDirection::EGPD_Output);
			if (const UBTZDialogueGraphNode* Target = GetLinkedDialogueNode(OutPin))
			{
				if (!Target->NodeId.IsNone())
				{
					OutAdjacency.FindOrAdd(Pair.Key).AddUnique(Target->NodeId);
				}
			}
		}
		else if (UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(DialogueNode))
		{
			for (int32 ChoiceIndex = 0; ChoiceIndex < ChoiceNode->Choices.Num(); ++ChoiceIndex)
			{
				const FName PinName = UBTZDialogueGraphNode_Choice::MakeChoicePinName(ChoiceIndex);
				const UEdGraphPin* OutPin = ChoiceNode->FindPin(PinName, EEdGraphPinDirection::EGPD_Output);
				if (const UBTZDialogueGraphNode* Target = GetLinkedDialogueNode(OutPin))
				{
					if (!Target->NodeId.IsNone())
					{
						OutAdjacency.FindOrAdd(Pair.Key).AddUnique(Target->NodeId);
					}
				}
			}
		}
	}
}

bool IsHubChoiceNode(const FName NodeId, const TMap<FName, UBTZDialogueGraphNode*>& RuntimeNodesById)
{
	const UBTZDialogueGraphNode* const* NodePtr = RuntimeNodesById.Find(NodeId);
	if (!NodePtr || !*NodePtr)
	{
		return false;
	}

	const UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(*NodePtr);
	return ChoiceNode && ChoiceNode->bIsHubNode;
}

bool CycleContainsHubNode(
	const TArray<FName>& CyclePath,
	const TMap<FName, UBTZDialogueGraphNode*>& RuntimeNodesById)
{
	for (const FName NodeId : CyclePath)
	{
		if (IsHubChoiceNode(NodeId, RuntimeNodesById))
		{
			return true;
		}
	}
	return false;
}

FString BuildCycleLabel(const TArray<FName>& CyclePath)
{
	FString CycleLabel;
	for (const FName NodeId : CyclePath)
	{
		if (!CycleLabel.IsEmpty())
		{
			CycleLabel += TEXT(" -> ");
		}
		CycleLabel += NodeId.ToString();
	}
	return CycleLabel;
}

void CollectCyclesFromNode(
	const FName NodeId,
	const TMap<FName, TArray<FName>>& Adjacency,
	TArray<FName>& Stack,
	TSet<FName>& StackSet,
	TArray<TArray<FName>>& OutCycles,
	TSet<FName>& Visited)
{
	Stack.Add(NodeId);
	StackSet.Add(NodeId);

	if (const TArray<FName>* Neighbors = Adjacency.Find(NodeId))
	{
		for (const FName NeighborId : *Neighbors)
		{
			if (StackSet.Contains(NeighborId))
			{
				const int32 StartIndex = Stack.IndexOfByKey(NeighborId);
				if (StartIndex != INDEX_NONE)
				{
					TArray<FName> CyclePath;
					for (int32 Index = StartIndex; Index < Stack.Num(); ++Index)
					{
						CyclePath.Add(Stack[Index]);
					}
					OutCycles.Add(MoveTemp(CyclePath));
				}
			}
			else if (!Visited.Contains(NeighborId))
			{
				CollectCyclesFromNode(NeighborId, Adjacency, Stack, StackSet, OutCycles, Visited);
			}
		}
	}

	Stack.Pop();
	StackSet.Remove(NodeId);
	Visited.Add(NodeId);
}

void DetectCycles(
	const TMap<FName, UBTZDialogueGraphNode*>& RuntimeNodesById,
	FBTZDialogueGraphValidationResult& OutResult)
{
	TMap<FName, TArray<FName>> Adjacency;
	BuildRuntimeAdjacency(RuntimeNodesById, Adjacency);

	TArray<TArray<FName>> Cycles;
	TSet<FName> Visited;

	for (const TPair<FName, TArray<FName>>& Pair : Adjacency)
	{
		if (Visited.Contains(Pair.Key))
		{
			continue;
		}

		TArray<FName> Stack;
		TSet<FName> StackSet;
		CollectCyclesFromNode(Pair.Key, Adjacency, Stack, StackSet, Cycles, Visited);
	}

	TSet<FString> ReportedCycles;
	for (const TArray<FName>& CyclePath : Cycles)
	{
		if (CyclePath.Num() == 0)
		{
			continue;
		}

		const FString CycleLabel = BuildCycleLabel(CyclePath);
		if (ReportedCycles.Contains(CycleLabel))
		{
			continue;
		}
		ReportedCycles.Add(CycleLabel);

		UEdGraphNode* CycleNode = nullptr;
		if (UBTZDialogueGraphNode* const* NodePtr = RuntimeNodesById.Find(CyclePath[0]))
		{
			CycleNode = *NodePtr;
		}

		const bool bHubCycle = CycleContainsHubNode(CyclePath, RuntimeNodesById);
		if (bHubCycle)
		{
			OutResult.AddIssue(
				EBTZDialogueGraphIssueSeverity::Warning,
				EBTZDialogueGraphIssueCategory::Structure,
				FString::Printf(
					TEXT("Dialogue graph contains a hub cycle (allowed): %s"),
					*CycleLabel),
				CycleNode);
		}
		else
		{
			OutResult.AddIssue(
				EBTZDialogueGraphIssueSeverity::Error,
				EBTZDialogueGraphIssueCategory::Structure,
				FString::Printf(
					TEXT("Dialogue graph contains a cycle without a Hub Choice node: %s. Mark the menu Choice as Hub or remove the back-edge."),
					*CycleLabel),
				CycleNode);
		}
	}
}

bool HasStringTableEntry(const FName Key)
{
	if (Key.IsNone())
	{
		return false;
	}

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	if (!Settings || Settings->DialogueStringTable.IsNull())
	{
		return false;
	}

	const UStringTable* StringTable = Settings->DialogueStringTable.LoadSynchronous();
	if (!StringTable)
	{
		return false;
	}

	const FStringTableConstRef Table = StringTable->GetStringTable();
	FString SourceString;
	return Table->GetSourceString(FTextKey(Key.ToString()), SourceString) && !SourceString.IsEmpty();
}

template<typename TRow>
bool HasDataTableRow(const FSoftObjectPath& TablePath, const FName RowName)
{
	if (RowName.IsNone() || TablePath.IsNull())
	{
		return false;
	}

	const UDataTable* DataTable = Cast<UDataTable>(TablePath.TryLoad());
	return DataTable && DataTable->FindRow<TRow>(RowName, TEXT("BTZDialogueGraphValidator"), false) != nullptr;
}

EBTZDialogueGraphIssueSeverity ConnectionIssueSeverity(const bool bStrictConnections)
{
	return bStrictConnections
		? EBTZDialogueGraphIssueSeverity::Error
		: EBTZDialogueGraphIssueSeverity::Warning;
}
}

void BTZDialogueGraphValidator::Validate(
	const UBTZDialogueGraph* Graph,
	FBTZDialogueGraphValidationResult& OutResult,
	const bool bIncludeReachability,
	const bool bStrictConnections)
{
	OutResult.Reset();

	if (!Graph)
	{
		OutResult.AddIssue(EBTZDialogueGraphIssueSeverity::Error, EBTZDialogueGraphIssueCategory::Structure, TEXT("Dialogue graph is missing."));
		return;
	}

	TArray<UBTZDialogueGraphNode_Start*> StartNodes;
	TMap<FName, UBTZDialogueGraphNode*> RuntimeNodesById;

	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (UBTZDialogueGraphNode_Start* StartNode = Cast<UBTZDialogueGraphNode_Start>(Node))
		{
			StartNodes.Add(StartNode);
			continue;
		}

		UBTZDialogueGraphNode* DialogueNode = Cast<UBTZDialogueGraphNode>(Node);
		if (!DialogueNode)
		{
			continue;
		}

		if (DialogueNode->NodeId.IsNone())
		{
			OutResult.AddIssue(
				EBTZDialogueGraphIssueSeverity::Error,
				EBTZDialogueGraphIssueCategory::Structure,
				FString::Printf(TEXT("Node '%s' has empty NodeId."), *DialogueNode->GetNodeTitle(ENodeTitleType::ListView).ToString()),
				DialogueNode);
			continue;
		}

		if (UBTZDialogueGraphNode* const* Existing = RuntimeNodesById.Find(DialogueNode->NodeId))
		{
			OutResult.AddIssue(
				EBTZDialogueGraphIssueSeverity::Error,
				EBTZDialogueGraphIssueCategory::Structure,
				FString::Printf(
					TEXT("Duplicate NodeId '%s' on nodes '%s' and '%s'."),
					*DialogueNode->NodeId.ToString(),
					*(*Existing)->GetNodeTitle(ENodeTitleType::ListView).ToString(),
					*DialogueNode->GetNodeTitle(ENodeTitleType::ListView).ToString()),
				DialogueNode);
			OutResult.AddIssue(
				EBTZDialogueGraphIssueSeverity::Error,
				EBTZDialogueGraphIssueCategory::Structure,
				FString::Printf(TEXT("Duplicate NodeId '%s'."), *DialogueNode->NodeId.ToString()),
				*Existing);
		}
		else
		{
			RuntimeNodesById.Add(DialogueNode->NodeId, DialogueNode);
		}
	}

	if (StartNodes.Num() == 0)
	{
		OutResult.AddIssue(
			EBTZDialogueGraphIssueSeverity::Error,
			EBTZDialogueGraphIssueCategory::Structure,
			TEXT("Dialogue graph needs at least one Start node."));
	}

	for (UBTZDialogueGraphNode_Start* StartNode : StartNodes)
	{
		const UEdGraphPin* OutPin = StartNode->FindPin(BTZDialogueGraphPin::Out, EEdGraphPinDirection::EGPD_Output);
		WarnIfMultipleOutputLinks(OutPin, StartNode, BTZDialogueGraphPin::Out.ToString(), OutResult);
		const UBTZDialogueGraphNode* Target = GetLinkedDialogueNode(OutPin);
		if (!Target)
		{
			OutResult.AddIssue(
				ConnectionIssueSeverity(bStrictConnections),
				EBTZDialogueGraphIssueCategory::Structure,
				FString::Printf(TEXT("Start node (P=%d) is not connected to a Line or Choice node."), StartNode->Priority),
				StartNode);
			continue;
		}

		if (Cast<UBTZDialogueGraphNode_Start>(Target))
		{
			OutResult.AddIssue(
				EBTZDialogueGraphIssueSeverity::Error,
				EBTZDialogueGraphIssueCategory::Structure,
				TEXT("Start node cannot connect to another Start node."),
				StartNode);
		}
		else if (Target->NodeId.IsNone())
		{
			OutResult.AddIssue(
				EBTZDialogueGraphIssueSeverity::Error,
				EBTZDialogueGraphIssueCategory::Structure,
				TEXT("Start node connects to a node with empty NodeId."),
				StartNode);
		}
	}

	for (const TPair<FName, UBTZDialogueGraphNode*>& Pair : RuntimeNodesById)
	{
		UBTZDialogueGraphNode* DialogueNode = Pair.Value;
		if (UBTZDialogueGraphNode_Line* LineNode = Cast<UBTZDialogueGraphNode_Line>(DialogueNode))
		{
			if (LineNode->bEndsDialogue)
			{
				const UEdGraphPin* OutPin = LineNode->FindPin(BTZDialogueGraphPin::Out, EEdGraphPinDirection::EGPD_Output);
				if (OutPin)
				{
					if (CountLinkedInputPins(OutPin) > 0)
					{
						OutResult.AddIssue(
							EBTZDialogueGraphIssueSeverity::Warning,
							EBTZDialogueGraphIssueCategory::Structure,
							FString::Printf(
								TEXT("Line node '%s' ends dialogue but still has outgoing connection(s)."),
								*LineNode->NodeId.ToString()),
							LineNode);
					}
					else
					{
						OutResult.AddIssue(
							EBTZDialogueGraphIssueSeverity::Warning,
							EBTZDialogueGraphIssueCategory::Structure,
							FString::Printf(
								TEXT("Line node '%s' ends dialogue but still has an output pin."),
								*LineNode->NodeId.ToString()),
							LineNode);
					}
				}
				continue;
			}

			const UEdGraphPin* OutPin = LineNode->FindPin(BTZDialogueGraphPin::Out, EEdGraphPinDirection::EGPD_Output);
			WarnIfMultipleOutputLinks(OutPin, LineNode, BTZDialogueGraphPin::Out.ToString(), OutResult);
			const UBTZDialogueGraphNode* Target = GetLinkedDialogueNode(OutPin);
			if (!Target)
			{
				OutResult.AddIssue(
					ConnectionIssueSeverity(bStrictConnections),
					EBTZDialogueGraphIssueCategory::Structure,
					FString::Printf(TEXT("Line node '%s' has no outgoing connection."), *LineNode->NodeId.ToString()),
					LineNode);
			}
			else if (Target->NodeId.IsNone())
			{
				OutResult.AddIssue(
					EBTZDialogueGraphIssueSeverity::Error,
					EBTZDialogueGraphIssueCategory::Structure,
					FString::Printf(TEXT("Line node '%s' connects to a node with empty NodeId."), *LineNode->NodeId.ToString()),
					LineNode);
			}
		}
		else if (UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(DialogueNode))
		{
			if (ChoiceNode->Choices.Num() == 0)
			{
				OutResult.AddIssue(
					EBTZDialogueGraphIssueSeverity::Error,
					EBTZDialogueGraphIssueCategory::Structure,
					FString::Printf(TEXT("Choice node '%s' has no choices."), *ChoiceNode->NodeId.ToString()),
					ChoiceNode);
				continue;
			}

			for (int32 ChoiceIndex = 0; ChoiceIndex < ChoiceNode->Choices.Num(); ++ChoiceIndex)
			{
				const FBTZDialogueChoice& Choice = ChoiceNode->Choices[ChoiceIndex];
				const bool bEndsDialogue = BTZDialogueGraphNarrativeValidation::ChoiceEndsDialogue(Choice);
				const FName PinName = UBTZDialogueGraphNode_Choice::MakeChoicePinName(ChoiceIndex);
				const UEdGraphPin* OutPin = ChoiceNode->FindPin(PinName, EEdGraphPinDirection::EGPD_Output);
				WarnIfMultipleOutputLinks(
					OutPin,
					ChoiceNode,
					FString::Printf(TEXT("%s (%d)"), *PinName.ToString(), ChoiceIndex),
					OutResult);
				const UBTZDialogueGraphNode* Target = GetLinkedDialogueNode(OutPin);
				if (bEndsDialogue)
				{
					if (Target)
					{
						OutResult.AddIssue(
							EBTZDialogueGraphIssueSeverity::Warning,
							EBTZDialogueGraphIssueCategory::Structure,
							FString::Printf(
								TEXT("Choice node '%s': option %d ends dialogue but still has a target connection."),
								*ChoiceNode->NodeId.ToString(),
								ChoiceIndex),
							ChoiceNode);
					}
					continue;
				}

				if (!Target)
				{
					OutResult.AddIssue(
						ConnectionIssueSeverity(bStrictConnections),
						EBTZDialogueGraphIssueCategory::Structure,
						FString::Printf(TEXT("Choice node '%s': option %d has no target connection."), *ChoiceNode->NodeId.ToString(), ChoiceIndex),
						ChoiceNode);
				}
				else if (Target->NodeId.IsNone())
				{
					OutResult.AddIssue(
						EBTZDialogueGraphIssueSeverity::Error,
						EBTZDialogueGraphIssueCategory::Structure,
						FString::Printf(TEXT("Choice node '%s': option %d connects to a node with empty NodeId."), *ChoiceNode->NodeId.ToString(), ChoiceIndex),
						ChoiceNode);
				}
			}
		}
	}

	DetectCycles(RuntimeNodesById, OutResult);

	if (bIncludeReachability)
	{
		TSet<FName> ReachableIds;
		CollectReachableNodeIds(Graph, RuntimeNodesById, ReachableIds);

		for (const TPair<FName, UBTZDialogueGraphNode*>& Pair : RuntimeNodesById)
		{
			if (!ReachableIds.Contains(Pair.Key))
			{
				OutResult.AddIssue(
					EBTZDialogueGraphIssueSeverity::Warning,
					EBTZDialogueGraphIssueCategory::Structure,
					FString::Printf(TEXT("Node '%s' is not reachable from any Start node."), *Pair.Key.ToString()),
					Pair.Value);
			}
		}
	}
}

void BTZDialogueGraphValidator::ValidateContent(const UBTZDialogueGraph* Graph, FBTZDialogueGraphValidationResult& OutResult)
{
	if (!Graph)
	{
		return;
	}

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	const bool bHasStringTable = Settings && !Settings->DialogueStringTable.IsNull();
	const bool bHasVOTable = Settings && !Settings->DialogueVODataTable.IsNull();
	const bool bHasGestureTable = Settings && !Settings->DialogueGestureDataTable.IsNull();

	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (UBTZDialogueGraphNode_Line* LineNode = Cast<UBTZDialogueGraphNode_Line>(Node))
		{
			const bool bHasFallbackText = !LineNode->LineText.IsEmpty();
			const bool bHasLineId = !LineNode->LineId.IsNone();

			if (!bHasFallbackText && !bHasLineId)
			{
				OutResult.AddIssue(
					EBTZDialogueGraphIssueSeverity::Warning,
					EBTZDialogueGraphIssueCategory::Localization,
					FString::Printf(TEXT("Line '%s' has no LineText and no LineId."), *LineNode->NodeId.ToString()),
					LineNode);
			}
			else if (bHasLineId && !bHasFallbackText && bHasStringTable && !HasStringTableEntry(LineNode->LineId))
			{
				OutResult.AddIssue(
					EBTZDialogueGraphIssueSeverity::Warning,
					EBTZDialogueGraphIssueCategory::Localization,
					FString::Printf(TEXT("Line '%s': LineId '%s' not found in Dialogue String Table."), *LineNode->NodeId.ToString(), *LineNode->LineId.ToString()),
					LineNode);
			}

			if (bHasLineId && bHasVOTable && !HasDataTableRow<FBTZDialogueVORow>(Settings->DialogueVODataTable, LineNode->LineId))
			{
				OutResult.AddIssue(
					EBTZDialogueGraphIssueSeverity::Warning,
					EBTZDialogueGraphIssueCategory::Audio,
					FString::Printf(TEXT("Line '%s': no VO row for LineId '%s'."), *LineNode->NodeId.ToString(), *LineNode->LineId.ToString()),
					LineNode);
			}

			if (!LineNode->GestureTag.IsNone() && bHasGestureTable
				&& !HasDataTableRow<FBTZDialogueGestureRow>(Settings->DialogueGestureDataTable, LineNode->GestureTag))
			{
				OutResult.AddIssue(
					EBTZDialogueGraphIssueSeverity::Warning,
					EBTZDialogueGraphIssueCategory::Gesture,
					FString::Printf(TEXT("Line '%s': GestureTag '%s' not found in gesture data table."), *LineNode->NodeId.ToString(), *LineNode->GestureTag.ToString()),
					LineNode);
			}
		}
		else if (UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(Node))
		{
			for (int32 ChoiceIndex = 0; ChoiceIndex < ChoiceNode->Choices.Num(); ++ChoiceIndex)
			{
				const FBTZDialogueChoice& Choice = ChoiceNode->Choices[ChoiceIndex];
				const bool bHasFallbackText = !Choice.ChoiceText.IsEmpty();
				const bool bHasKey = !Choice.ChoiceTextKey.IsNone();

				if (!bHasFallbackText && !bHasKey)
				{
					OutResult.AddIssue(
						EBTZDialogueGraphIssueSeverity::Warning,
						EBTZDialogueGraphIssueCategory::Localization,
						FString::Printf(TEXT("Choice '%s' option %d has no ChoiceText and no ChoiceTextKey."), *ChoiceNode->NodeId.ToString(), ChoiceIndex),
						ChoiceNode);
				}
				else if (bHasKey && !bHasFallbackText && bHasStringTable && !HasStringTableEntry(Choice.ChoiceTextKey))
				{
					OutResult.AddIssue(
						EBTZDialogueGraphIssueSeverity::Warning,
						EBTZDialogueGraphIssueCategory::Localization,
						FString::Printf(TEXT("Choice '%s' option %d: key '%s' not found in Dialogue String Table."), *ChoiceNode->NodeId.ToString(), ChoiceIndex, *Choice.ChoiceTextKey.ToString()),
						ChoiceNode);
				}
			}
		}
	}
}

void BTZDialogueGraphValidator::ValidateAll(
	const UBTZDialogueGraph* Graph,
	FBTZDialogueGraphValidationResult& OutResult,
	const bool bIncludeReachability,
	const bool bStrictConnections)
{
	Validate(Graph, OutResult, bIncludeReachability, bStrictConnections);
	ValidateContent(Graph, OutResult);
	BTZDialogueGraphNarrativeValidation::ValidateGraph(Graph, OutResult);
}
