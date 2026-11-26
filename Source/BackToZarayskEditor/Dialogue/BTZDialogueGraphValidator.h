// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphTypes.h"

class UEdGraphNode;

struct FBTZDialogueGraphValidationIssue
{
	EBTZDialogueGraphIssueSeverity Severity = EBTZDialogueGraphIssueSeverity::Error;
	EBTZDialogueGraphIssueCategory Category = EBTZDialogueGraphIssueCategory::Structure;
	FString Message;
	TWeakObjectPtr<UEdGraphNode> GraphNode;

	bool CanFocusGraphNode() const { return GraphNode.IsValid(); }
};

struct FBTZDialogueGraphValidationResult
{
	TArray<FBTZDialogueGraphValidationIssue> Issues;

	void Reset() { Issues.Reset(); }

	void AddIssue(
		EBTZDialogueGraphIssueSeverity Severity,
		EBTZDialogueGraphIssueCategory Category,
		const FString& Message,
		const UEdGraphNode* GraphNode = nullptr);

	bool HasErrors() const;
	bool HasWarnings() const;
	bool IsValid() const { return !HasErrors(); }

	int32 GetErrorCount() const;
	int32 GetWarningCount() const;
};

class UBTZDialogueGraph;

namespace BTZDialogueGraphValidator
{
	void Validate(
		const UBTZDialogueGraph* Graph,
		FBTZDialogueGraphValidationResult& OutResult,
		bool bIncludeReachability = true,
		bool bStrictConnections = true);
	void ValidateContent(const UBTZDialogueGraph* Graph, FBTZDialogueGraphValidationResult& OutResult);
	void ValidateAll(
		const UBTZDialogueGraph* Graph,
		FBTZDialogueGraphValidationResult& OutResult,
		bool bIncludeReachability = true,
		bool bStrictConnections = true);
}
