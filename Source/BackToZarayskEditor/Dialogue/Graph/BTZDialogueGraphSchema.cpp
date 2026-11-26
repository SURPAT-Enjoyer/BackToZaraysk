// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphSchema.h"

#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraph.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Choice.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Line.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Start.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphTypes.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphTemplates.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphKeyGeneration.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "Framework/Commands/GenericCommands.h"
#include "ScopedTransaction.h"
#include "ToolMenu.h"

#define LOCTEXT_NAMESPACE "BTZDialogueGraphSchema"

const FName UBTZDialogueGraphSchema::PC_BTZDialogue = BTZDialogueGraphPin::Category;

namespace
{
bool TryConnectPinsViaSchema(UEdGraph* Graph, UEdGraphPin* FromPin, UEdGraphPin* ToPin)
{
	if (!Graph || !FromPin || !ToPin || FromPin == ToPin)
	{
		return false;
	}

	const UBTZDialogueGraphSchema* Schema = Cast<UBTZDialogueGraphSchema>(Graph->GetSchema());
	if (!Schema)
	{
		return false;
	}

	return Schema->TryCreateConnection(FromPin, ToPin);
}

UEdGraphPin* FindAutowireTargetPin(UEdGraphNode* NewNode, const UEdGraphPin* FromPin)
{
	if (!NewNode || !FromPin)
	{
		return nullptr;
	}

	if (FromPin->Direction == EGPD_Output)
	{
		return NewNode->FindPin(BTZDialogueGraphPin::In, EEdGraphPinDirection::EGPD_Input);
	}

	if (FromPin->Direction == EGPD_Input)
	{
		if (UEdGraphPin* OutPin = NewNode->FindPin(BTZDialogueGraphPin::Out, EEdGraphPinDirection::EGPD_Output))
		{
			return OutPin;
		}

		if (const UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(NewNode))
		{
			return ChoiceNode->FindPin(UBTZDialogueGraphNode_Choice::MakeChoicePinName(0), EEdGraphPinDirection::EGPD_Output);
		}
	}

	return nullptr;
}

bool IsHubInputPin(const UEdGraphPin* InputPin)
{
	if (!InputPin || InputPin->Direction != EGPD_Input)
	{
		return false;
	}

	const UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(InputPin->GetOwningNode());
	return ChoiceNode
		&& ChoiceNode->bIsHubNode
		&& InputPin->PinName == BTZDialogueGraphPin::In;
}

template<typename TNode>
TNode* SpawnNode(UEdGraph* Graph, const FVector2D Location, TFunctionRef<void(TNode*)> InitBeforeAdd)
{
	if (!Graph)
	{
		return nullptr;
	}

	const FScopedTransaction Transaction(NSLOCTEXT("BTZDialogueGraphSchema", "AddDialogueNode", "Add Dialogue Node"));
	Graph->Modify();
	if (UBTZDialogueAsset* Asset = Cast<UBTZDialogueAsset>(Graph->GetOuter()))
	{
		Asset->Modify();
	}

	TNode* Node = NewObject<TNode>(Graph, NAME_None, RF_Transactional);
	Node->SetFlags(RF_Transactional);
	Node->Modify();
	Node->NodePosX = Location.X;
	Node->NodePosY = Location.Y;
	InitBeforeAdd(Node);

	Graph->AddNode(Node, true, false);
	Node->CreateNewGuid();
	Node->PostPlacedNewNode();
	Node->AllocateDefaultPins();

	if (UBTZDialogueAsset* Asset = Cast<UBTZDialogueAsset>(Graph->GetOuter()))
	{
		Asset->MarkPackageDirty();
	}

	Graph->NotifyGraphChanged();
	return Node;
}

class FBTZDialogueSchemaAction_NewNode : public FEdGraphSchemaAction
{
public:
	using FSpawnFunc = TFunction<UEdGraphNode*(UEdGraph*, const FVector2D)>;

	FBTZDialogueSchemaAction_NewNode(const FText& InNodeCategory, const FText& InMenuDesc, const FText& InToolTip, const int32 InGrouping, FSpawnFunc InSpawnFunc)
		: FEdGraphSchemaAction(InNodeCategory, InMenuDesc, InToolTip, InGrouping)
		, SpawnFunc(MoveTemp(InSpawnFunc))
	{
	}

	virtual UEdGraphNode* PerformAction(UEdGraph* ParentGraph, UEdGraphPin* FromPin, const FVector2D Location, bool bSelectNewNode = true) override
	{
		if (!ParentGraph || !SpawnFunc)
		{
			return nullptr;
		}

		UEdGraphNode* const NewNode = SpawnFunc(ParentGraph, Location);
		if (NewNode && FromPin)
		{
			if (UEdGraphPin* TargetPin = FindAutowireTargetPin(NewNode, FromPin))
			{
				if (FromPin->Direction == EGPD_Output)
				{
					TryConnectPinsViaSchema(ParentGraph, FromPin, TargetPin);
				}
				else
				{
					TryConnectPinsViaSchema(ParentGraph, TargetPin, FromPin);
				}
			}
		}
		return NewNode;
	}

private:
	FSpawnFunc SpawnFunc;
};

class FBTZDialogueSchemaAction_NewTemplate : public FEdGraphSchemaAction
{
public:
	using FTemplateFunc = TFunction<FBTZDialogueNodeTemplateResult(UBTZDialogueAsset*, UBTZDialogueGraph*, const FVector2D)>;

	FBTZDialogueSchemaAction_NewTemplate(
		const FText& InNodeCategory,
		const FText& InMenuDesc,
		const FText& InToolTip,
		const int32 InGrouping,
		FTemplateFunc InTemplateFunc)
		: FEdGraphSchemaAction(InNodeCategory, InMenuDesc, InToolTip, InGrouping)
		, TemplateFunc(MoveTemp(InTemplateFunc))
	{
	}

	virtual UEdGraphNode* PerformAction(UEdGraph* ParentGraph, UEdGraphPin* FromPin, const FVector2D Location, bool bSelectNewNode = true) override
	{
		if (!ParentGraph || !TemplateFunc)
		{
			return nullptr;
		}

		UBTZDialogueGraph* DialogueGraph = Cast<UBTZDialogueGraph>(ParentGraph);
		UBTZDialogueAsset* DialogueAsset = Cast<UBTZDialogueAsset>(ParentGraph->GetOuter());
		const FBTZDialogueNodeTemplateResult Result = TemplateFunc(DialogueAsset, DialogueGraph, Location);
		if (FromPin && Result.HeadNode)
		{
			BTZDialogueGraphTemplates::ConnectFromPin(FromPin, Result.HeadNode);
			ParentGraph->NotifyGraphChanged();
		}

		return Result.TailNode ? Result.TailNode : Result.HeadNode;
	}

private:
	FTemplateFunc TemplateFunc;
};
}

UBTZDialogueGraphNode_Start* UBTZDialogueGraphSchema::SpawnStartNode(UEdGraph* Graph, const FVector2D Location)
{
	return SpawnNode<UBTZDialogueGraphNode_Start>(Graph, Location, [](UBTZDialogueGraphNode_Start* StartNode)
	{
	});
}

UBTZDialogueGraphNode_Line* UBTZDialogueGraphSchema::SpawnLineNode(UEdGraph* Graph, const FVector2D Location)
{
	return SpawnNode<UBTZDialogueGraphNode_Line>(Graph, Location, [Graph](UBTZDialogueGraphNode_Line* LineNode)
	{
		LineNode->NodeId = BTZDialogueGraphKeyGeneration::MakeUniqueGraphNodeId(
			Cast<UBTZDialogueGraph>(Graph),
			TEXT("line"));
	});
}

UBTZDialogueGraphNode_Choice* UBTZDialogueGraphSchema::SpawnChoiceNode(UEdGraph* Graph, const FVector2D Location)
{
	return SpawnNode<UBTZDialogueGraphNode_Choice>(Graph, Location, [Graph](UBTZDialogueGraphNode_Choice* ChoiceNode)
	{
		ChoiceNode->NodeId = BTZDialogueGraphKeyGeneration::MakeUniqueGraphNodeId(
			Cast<UBTZDialogueGraph>(Graph),
			TEXT("choice"));
	});
}

void UBTZDialogueGraphSchema::GetGraphContextActions(FGraphContextMenuBuilder& ContextMenuBuilder) const
{
	const UEdGraph* Graph = ContextMenuBuilder.CurrentGraph;
	if (!Graph)
	{
		return;
	}

	const FText Category = LOCTEXT("DialogueCategory", "BTZ Dialogue");

	auto AddAction = [&](const FText& Label, auto SpawnLambda)
	{
		TSharedPtr<FBTZDialogueSchemaAction_NewNode> Action = MakeShared<FBTZDialogueSchemaAction_NewNode>(
			Category,
			Label,
			LOCTEXT("AddNodeTooltip", "Add dialogue graph node"),
			0,
			SpawnLambda);
		ContextMenuBuilder.AddAction(Action);
	};

	AddAction(LOCTEXT("AddStart", "Start"), [](UEdGraph* G, const FVector2D Loc) -> UEdGraphNode*
	{
		return UBTZDialogueGraphSchema::SpawnStartNode(G, Loc);
	});
	AddAction(LOCTEXT("AddLine", "Line"), [](UEdGraph* G, const FVector2D Loc) -> UEdGraphNode*
	{
		return UBTZDialogueGraphSchema::SpawnLineNode(G, Loc);
	});
	AddAction(LOCTEXT("AddChoice", "Choice"), [](UEdGraph* G, const FVector2D Loc) -> UEdGraphNode*
	{
		return UBTZDialogueGraphSchema::SpawnChoiceNode(G, Loc);
	});

	const FText TemplateCategory = LOCTEXT("TemplateCategory", "BTZ Dialogue|Templates");

	auto AddTemplateAction = [&](const FText& Label, const FText& ToolTip, FBTZDialogueNodeTemplateResult (*SpawnFunc)(
		UBTZDialogueAsset*,
		UBTZDialogueGraph*,
		const FVector2D))
	{
		TSharedPtr<FBTZDialogueSchemaAction_NewTemplate> Action = MakeShared<FBTZDialogueSchemaAction_NewTemplate>(
			TemplateCategory,
			Label,
			ToolTip,
			0,
			[SpawnFunc](UBTZDialogueAsset* Asset, UBTZDialogueGraph* Graph, const FVector2D Loc) -> FBTZDialogueNodeTemplateResult
			{
				return SpawnFunc(Asset, Graph, Loc);
			});
		ContextMenuBuilder.AddAction(Action);
	};

	AddTemplateAction(
		LOCTEXT("TemplateNpcLine", "NPC Line"),
		LOCTEXT("TemplateNpcLineTip", "Insert an NPC line node with placeholder text and localization key"),
		&BTZDialogueGraphTemplates::SpawnNpcLineTemplate);
	AddTemplateAction(
		LOCTEXT("TemplatePlayerChoice", "Player Choice"),
		LOCTEXT("TemplatePlayerChoiceTip", "Insert a player choice node with two default options"),
		&BTZDialogueGraphTemplates::SpawnPlayerChoiceTemplate);
	AddTemplateAction(
		LOCTEXT("TemplateLineChoice", "Line + Choice"),
		LOCTEXT("TemplateLineChoiceTip", "Insert an NPC line connected to a player choice node"),
		&BTZDialogueGraphTemplates::SpawnLineChoiceBlockTemplate);
}

void UBTZDialogueGraphSchema::GetContextMenuActions(UToolMenu* Menu, UGraphNodeContextMenuContext* Context) const
{
	if (Context && Context->Node && Context->Node->CanUserDeleteNode())
	{
		FToolMenuSection& Section = Menu->AddSection(
			"BTZDialogueNodeActions",
			LOCTEXT("NodeActionsSection", "Node Actions"));
		Section.AddMenuEntry(FGenericCommands::Get().Delete);
	}

	Super::GetContextMenuActions(Menu, Context);
}

const FPinConnectionResponse UBTZDialogueGraphSchema::CanCreateConnection(const UEdGraphPin* A, const UEdGraphPin* B) const
{
	if (!A || !B || A == B)
	{
		return FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW, LOCTEXT("InvalidPins", "Invalid pins"));
	}

	if (A->GetOwningNode() == B->GetOwningNode())
	{
		return FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW, LOCTEXT("SameNode", "Cannot connect a node to itself"));
	}

	const UEdGraphPin* InputPin = nullptr;
	const UEdGraphPin* OutputPin = nullptr;
	if (!CategorizePinsByDirection(A, B, InputPin, OutputPin))
	{
		return FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW, LOCTEXT("DirectionMismatch", "Output must connect to input"));
	}

	if (OutputPin->PinType.PinCategory != PC_BTZDialogue || InputPin->PinType.PinCategory != PC_BTZDialogue)
	{
		return FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW, LOCTEXT("CategoryMismatch", "Pin type mismatch"));
	}

	if (OutputPin->LinkedTo.Num() > 0)
	{
		return FPinConnectionResponse(CONNECT_RESPONSE_BREAK_OTHERS_A, LOCTEXT("ReplaceConnection", "Replace existing connection"));
	}

	if (InputPin->LinkedTo.Num() > 0 && !IsHubInputPin(InputPin))
	{
		return FPinConnectionResponse(CONNECT_RESPONSE_BREAK_OTHERS_B, LOCTEXT("ReplaceInput", "Replace existing input connection"));
	}

	if (InputPin->LinkedTo.Num() > 0 && IsHubInputPin(InputPin))
	{
		return FPinConnectionResponse(
			CONNECT_RESPONSE_MAKE,
			LOCTEXT("HubMergeInput", "Add another return path to Hub"));
	}

	return FPinConnectionResponse(CONNECT_RESPONSE_MAKE, LOCTEXT("Connect", "Connect"));
}

FLinearColor UBTZDialogueGraphSchema::GetPinTypeColor(const FEdGraphPinType& PinType) const
{
	return FLinearColor(0.85f, 0.75f, 0.2f, 1.f);
}

FLinearColor UBTZDialogueGraphSchema::GetPinColor(const UEdGraphPin* InPin) const
{
	if (InPin && InPin->Direction == EGPD_Output)
	{
		if (const UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(InPin->GetOwningNode()))
		{
			const int32 PinIndex = UBTZDialogueGraphNode_Choice::ParseChoicePinIndex(InPin->PinName);
			if (PinIndex != INDEX_NONE && PinIndex == ChoiceNode->GetPathHighlightedChoiceIndex())
			{
				return FLinearColor(0.2f, 0.85f, 1.f, 1.f);
			}
			if (PinIndex != INDEX_NONE && PinIndex == ChoiceNode->GetHighlightedChoiceIndex())
			{
				return FLinearColor(1.f, 0.92f, 0.15f, 1.f);
			}
		}
	}

	return Super::GetPinColor(InPin);
}

bool UBTZDialogueGraphSchema::TryCreateConnection(UEdGraphPin* A, UEdGraphPin* B) const
{
	if (!A || !B)
	{
		return false;
	}

	UEdGraph* Graph = A->GetOwningNode() ? A->GetOwningNode()->GetGraph() : nullptr;
	if (!Graph)
	{
		return false;
	}

	const FScopedTransaction Transaction(NSLOCTEXT("BTZDialogueGraphSchema", "ConnectNodes", "Connect Dialogue Nodes"));
	Graph->Modify();
	if (UBTZDialogueAsset* Asset = Cast<UBTZDialogueAsset>(Graph->GetOuter()))
	{
		Asset->Modify();
	}
	if (UEdGraphNode* NodeA = A->GetOwningNode())
	{
		NodeA->Modify();
	}
	if (UEdGraphNode* NodeB = B->GetOwningNode())
	{
		NodeB->Modify();
	}

	const bool bConnected = Super::TryCreateConnection(A, B);
	if (bConnected)
	{
		if (UBTZDialogueAsset* Asset = Cast<UBTZDialogueAsset>(Graph->GetOuter()))
		{
			Asset->MarkPackageDirty();
		}
	}

	return bConnected;
}

bool UBTZDialogueGraphSchema::SafeDeleteNodeFromGraph(UEdGraph* Graph, UEdGraphNode* NodeToDelete) const
{
	if (!Graph || !NodeToDelete || NodeToDelete->GetGraph() != Graph || !NodeToDelete->CanUserDeleteNode())
	{
		return false;
	}

	Graph->Modify();
	NodeToDelete->Modify();
	NodeToDelete->BreakAllNodeLinks();
	Graph->RemoveNode(NodeToDelete);
	return true;
}

#undef LOCTEXT_NAMESPACE
