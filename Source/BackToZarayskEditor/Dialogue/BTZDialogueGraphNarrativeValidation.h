// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"

class UBTZDialogueGraph;
struct FBTZDialogueGraphValidationResult;

namespace BTZDialogueGraphNarrativeValidation
{
	FString FormatConditionSummary(const FBTZNarrativeCondition& Condition);
	FString FormatEffectSummary(const FBTZNarrativeEffect& Effect);

	bool ValidateCondition(const FBTZNarrativeCondition& Condition, FString& OutMessage, bool& bOutIsWarning);
	bool ValidateEffect(const FBTZNarrativeEffect& Effect, FString& OutMessage, bool& bOutIsWarning);

	FString BuildConditionEffectBadge(int32 ConditionCount, int32 EffectCount);
	int32 CountChoicesWithConditions(const TArray<FBTZDialogueChoice>& Choices);
	bool ChoiceEndsDialogue(const FBTZDialogueChoice& Choice);

	void ValidateGraph(const UBTZDialogueGraph* Graph, FBTZDialogueGraphValidationResult& OutResult);
}
