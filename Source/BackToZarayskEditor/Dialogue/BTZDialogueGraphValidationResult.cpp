// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphValidator.h"

void FBTZDialogueGraphValidationResult::AddIssue(
	const EBTZDialogueGraphIssueSeverity Severity,
	const EBTZDialogueGraphIssueCategory Category,
	const FString& Message,
	const UEdGraphNode* GraphNode)
{
	FBTZDialogueGraphValidationIssue Issue;
	Issue.Severity = Severity;
	Issue.Category = Category;
	Issue.Message = Message;
	Issue.GraphNode = const_cast<UEdGraphNode*>(GraphNode);
	Issues.Add(MoveTemp(Issue));
}

bool FBTZDialogueGraphValidationResult::HasErrors() const
{
	return Issues.ContainsByPredicate([](const FBTZDialogueGraphValidationIssue& Issue)
	{
		return Issue.Severity == EBTZDialogueGraphIssueSeverity::Error;
	});
}

bool FBTZDialogueGraphValidationResult::HasWarnings() const
{
	return Issues.ContainsByPredicate([](const FBTZDialogueGraphValidationIssue& Issue)
	{
		return Issue.Severity == EBTZDialogueGraphIssueSeverity::Warning;
	});
}

int32 FBTZDialogueGraphValidationResult::GetErrorCount() const
{
	int32 Count = 0;
	for (const FBTZDialogueGraphValidationIssue& Issue : Issues)
	{
		if (Issue.Severity == EBTZDialogueGraphIssueSeverity::Error)
		{
			++Count;
		}
	}
	return Count;
}

int32 FBTZDialogueGraphValidationResult::GetWarningCount() const
{
	int32 Count = 0;
	for (const FBTZDialogueGraphValidationIssue& Issue : Issues)
	{
		if (Issue.Severity == EBTZDialogueGraphIssueSeverity::Warning)
		{
			++Count;
		}
	}
	return Count;
}
