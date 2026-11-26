// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

namespace BTZDialogueGraphPin
{
	static const FName Category = TEXT("BTZDialogue");
	static const FName In = TEXT("In");
	static const FName Out = TEXT("Out");
	static const FName ChoicePrefix = TEXT("Choice");
}

enum class EBTZDialogueGraphIssueSeverity : uint8
{
	Error,
	Warning
};

enum class EBTZDialogueGraphIssueCategory : uint8
{
	Structure,
	Localization,
	Audio,
	Gesture,
	Narrative
};
