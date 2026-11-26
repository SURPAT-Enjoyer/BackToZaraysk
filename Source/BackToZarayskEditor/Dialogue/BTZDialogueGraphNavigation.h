// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UBTZDialogueGraph;
class UBTZDialogueGraphNode;
class UEdGraphNode;

struct FBTZDialogueGraphSearchMatch
{
	TWeakObjectPtr<UEdGraphNode> GraphNode;
	FString MatchLabel;

	bool IsValid() const { return GraphNode.IsValid(); }
};

namespace BTZDialogueGraphNavigation
{
	void SearchGraph(const UBTZDialogueGraph* Graph, const FString& Query, TArray<FBTZDialogueGraphSearchMatch>& OutMatches);

	bool FindShortestPathFromStart(
		const UBTZDialogueGraph* Graph,
		const UBTZDialogueGraphNode* TargetNode,
		TArray<UBTZDialogueGraphNode*>& OutPathNodes,
		TArray<int32>& OutChoicePinIndices);

	void ClearPathHighlights(UBTZDialogueGraph* Graph);
	void ApplyPathHighlight(UBTZDialogueGraph* Graph, const TArray<UBTZDialogueGraphNode*>& PathNodes, const TArray<int32>& ChoicePinIndices);
}
