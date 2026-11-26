// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UBTZQuestDefinition;

enum class EBTZQuestIssueSeverity : uint8
{
	Error,
	Warning,
};

enum class EBTZQuestIssueCategory : uint8
{
	Identity,
	Objectives,
	Conditions,
	Effects,
	Registration,
	References,
};

struct FBTZQuestValidationIssue
{
	EBTZQuestIssueSeverity Severity = EBTZQuestIssueSeverity::Error;
	EBTZQuestIssueCategory Category = EBTZQuestIssueCategory::Identity;
	FString Message;
};

struct FBTZQuestValidationResult
{
	TArray<FBTZQuestValidationIssue> Issues;

	void Reset() { Issues.Reset(); }

	void AddIssue(
		EBTZQuestIssueSeverity Severity,
		EBTZQuestIssueCategory Category,
		const FString& Message);

	bool HasErrors() const;
	bool HasWarnings() const;
	bool IsValid() const { return !HasErrors(); }

	int32 GetErrorCount() const;
	int32 GetWarningCount() const;
};

namespace BTZQuestValidator
{
	void Validate(const UBTZQuestDefinition* Quest, FBTZQuestValidationResult& OutResult);
}
