// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UBTZDialogueAsset;
class UBTZDialogueGraph;
class UEdGraph;
class UEdGraphNode;
class UEdGraphPin;

struct FBTZDialogueNodeTemplateResult
{
	TArray<UEdGraphNode*> CreatedNodes;
	UEdGraphNode* HeadNode = nullptr;
	UEdGraphNode* TailNode = nullptr;
};

namespace BTZDialogueGraphTemplates
{
	FBTZDialogueNodeTemplateResult SpawnNpcLineTemplate(UBTZDialogueAsset* Asset, UBTZDialogueGraph* Graph, const FVector2D Location);
	FBTZDialogueNodeTemplateResult SpawnPlayerChoiceTemplate(UBTZDialogueAsset* Asset, UBTZDialogueGraph* Graph, const FVector2D Location);
	FBTZDialogueNodeTemplateResult SpawnLineChoiceBlockTemplate(UBTZDialogueAsset* Asset, UBTZDialogueGraph* Graph, const FVector2D Location);
	void ConnectOutputToInput(UEdGraphNode* FromNode, UEdGraphNode* ToNode);
	void ConnectFromPin(UEdGraphPin* FromPin, UEdGraphNode* ToNode);
}
