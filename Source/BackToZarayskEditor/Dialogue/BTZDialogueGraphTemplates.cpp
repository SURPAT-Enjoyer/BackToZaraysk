// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphTemplates.h"

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphKeyGeneration.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraph.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Choice.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Line.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphSchema.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphTypes.h"

#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"
#include "EdGraph/EdGraphPin.h"

namespace
{
constexpr float TemplateNodeSpacingX = 280.f;

void RegisterCreatedNode(FBTZDialogueNodeTemplateResult& Result, UEdGraphNode* Node)
{
	if (!Node)
	{
		return;
	}

	Result.CreatedNodes.Add(Node);
	if (!Result.HeadNode)
	{
		Result.HeadNode = Node;
	}
	Result.TailNode = Node;
}
}

void BTZDialogueGraphTemplates::ConnectOutputToInput(UEdGraphNode* FromNode, UEdGraphNode* ToNode)
{
	if (!FromNode || !ToNode)
	{
		return;
	}

	UEdGraphPin* OutputPin = FromNode->FindPin(BTZDialogueGraphPin::Out, EEdGraphPinDirection::EGPD_Output);
	if (!OutputPin)
	{
		if (UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(FromNode))
		{
			OutputPin = ChoiceNode->FindPin(UBTZDialogueGraphNode_Choice::MakeChoicePinName(0), EEdGraphPinDirection::EGPD_Output);
		}
	}

	UEdGraphPin* InputPin = ToNode->FindPin(BTZDialogueGraphPin::In, EEdGraphPinDirection::EGPD_Input);
	if (OutputPin && InputPin)
	{
		OutputPin->MakeLinkTo(InputPin);
	}
}

void BTZDialogueGraphTemplates::ConnectFromPin(UEdGraphPin* FromPin, UEdGraphNode* ToNode)
{
	if (!FromPin || !ToNode)
	{
		return;
	}

	if (UEdGraphPin* InputPin = ToNode->FindPin(BTZDialogueGraphPin::In, EEdGraphPinDirection::EGPD_Input))
	{
		FromPin->MakeLinkTo(InputPin);
	}
}

FBTZDialogueNodeTemplateResult BTZDialogueGraphTemplates::SpawnNpcLineTemplate(
	UBTZDialogueAsset* Asset,
	UBTZDialogueGraph* Graph,
	const FVector2D Location)
{
	FBTZDialogueNodeTemplateResult Result;
	if (!Graph)
	{
		return Result;
	}

	Graph->Modify();

	UBTZDialogueGraphNode_Line* LineNode = UBTZDialogueGraphSchema::SpawnLineNode(Graph, Location);
	if (!LineNode)
	{
		return Result;
	}

	LineNode->NodeId = BTZDialogueGraphKeyGeneration::MakeUniqueGraphNodeId(Graph, TEXT("line"));
	LineNode->SpeakerTag = TEXT("NPC");
	LineNode->LineText = FText::FromString(TEXT("NPC line..."));

	RegisterCreatedNode(Result, LineNode);

	if (Asset)
	{
		FBTZDialogueKeyAssignResult KeyResult;
		BTZDialogueGraphKeyGeneration::AssignMissingLocalizationKeys(Asset, Graph, KeyResult);
	}

	Graph->NotifyGraphChanged();
	if (Asset)
	{
		Asset->MarkPackageDirty();
	}
	return Result;
}

FBTZDialogueNodeTemplateResult BTZDialogueGraphTemplates::SpawnPlayerChoiceTemplate(
	UBTZDialogueAsset* Asset,
	UBTZDialogueGraph* Graph,
	const FVector2D Location)
{
	FBTZDialogueNodeTemplateResult Result;
	if (!Graph)
	{
		return Result;
	}

	Graph->Modify();

	UBTZDialogueGraphNode_Choice* ChoiceNode = UBTZDialogueGraphSchema::SpawnChoiceNode(Graph, Location);
	if (!ChoiceNode)
	{
		return Result;
	}

	ChoiceNode->NodeId = BTZDialogueGraphKeyGeneration::MakeUniqueGraphNodeId(Graph, TEXT("choice"));
	ChoiceNode->SpeakerTag = TEXT("Player");

	RegisterCreatedNode(Result, ChoiceNode);

	if (Asset)
	{
		FBTZDialogueKeyAssignResult KeyResult;
		BTZDialogueGraphKeyGeneration::AssignMissingLocalizationKeys(Asset, Graph, KeyResult);
	}

	Graph->NotifyGraphChanged();
	if (Asset)
	{
		Asset->MarkPackageDirty();
	}
	return Result;
}

FBTZDialogueNodeTemplateResult BTZDialogueGraphTemplates::SpawnLineChoiceBlockTemplate(
	UBTZDialogueAsset* Asset,
	UBTZDialogueGraph* Graph,
	const FVector2D Location)
{
	FBTZDialogueNodeTemplateResult Result;
	if (!Graph)
	{
		return Result;
	}

	Graph->Modify();

	UBTZDialogueGraphNode_Line* LineNode = UBTZDialogueGraphSchema::SpawnLineNode(Graph, Location);
	UBTZDialogueGraphNode_Choice* ChoiceNode = UBTZDialogueGraphSchema::SpawnChoiceNode(
		Graph,
		Location + FVector2D(TemplateNodeSpacingX, 0.f));

	if (!LineNode || !ChoiceNode)
	{
		return Result;
	}

	LineNode->NodeId = BTZDialogueGraphKeyGeneration::MakeUniqueGraphNodeId(Graph, TEXT("line"));
	LineNode->SpeakerTag = TEXT("NPC");
	LineNode->LineText = FText::FromString(TEXT("NPC line..."));

	ChoiceNode->NodeId = BTZDialogueGraphKeyGeneration::MakeUniqueGraphNodeId(Graph, TEXT("choice"));
	ChoiceNode->SpeakerTag = TEXT("Player");

	ConnectOutputToInput(LineNode, ChoiceNode);

	RegisterCreatedNode(Result, LineNode);
	RegisterCreatedNode(Result, ChoiceNode);

	if (Asset)
	{
		FBTZDialogueKeyAssignResult KeyResult;
		BTZDialogueGraphKeyGeneration::AssignMissingLocalizationKeys(Asset, Graph, KeyResult);
	}

	Graph->NotifyGraphChanged();
	if (Asset)
	{
		Asset->MarkPackageDirty();
	}
	return Result;
}
