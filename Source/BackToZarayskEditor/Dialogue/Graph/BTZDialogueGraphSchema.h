// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "EdGraph/EdGraphSchema.h"
#include "BTZDialogueGraphSchema.generated.h"

class UBTZDialogueGraphNode_Start;
class UBTZDialogueGraphNode_Line;
class UBTZDialogueGraphNode_Choice;

UCLASS()
class BACKTOZARAYSKEDITOR_API UBTZDialogueGraphSchema : public UEdGraphSchema
{
	GENERATED_BODY()

public:
	static const FName PC_BTZDialogue;

	virtual void GetGraphContextActions(FGraphContextMenuBuilder& ContextMenuBuilder) const override;
	virtual void GetContextMenuActions(class UToolMenu* Menu, class UGraphNodeContextMenuContext* Context) const override;
	virtual const FPinConnectionResponse CanCreateConnection(const UEdGraphPin* A, const UEdGraphPin* B) const override;
	virtual FLinearColor GetPinTypeColor(const FEdGraphPinType& PinType) const override;
	virtual FLinearColor GetPinColor(const UEdGraphPin* InPin) const override;
	virtual bool TryCreateConnection(UEdGraphPin* A, UEdGraphPin* B) const override;
	virtual bool SafeDeleteNodeFromGraph(UEdGraph* Graph, UEdGraphNode* NodeToDelete) const override;

	static UBTZDialogueGraphNode_Start* SpawnStartNode(UEdGraph* Graph, const FVector2D Location);
	static UBTZDialogueGraphNode_Line* SpawnLineNode(UEdGraph* Graph, const FVector2D Location);
	static UBTZDialogueGraphNode_Choice* SpawnChoiceNode(UEdGraph* Graph, const FVector2D Location);
};
