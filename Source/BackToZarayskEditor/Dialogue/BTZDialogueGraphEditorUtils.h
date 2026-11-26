// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"

class UBTZDialogueGraph;
struct FBTZDialogueGraphValidationResult;

namespace BTZDialogueGraphEditorUtils
{
	UBTZDialogueGraph* EnsureEditorGraph(UBTZDialogueAsset* Asset);
	void EnsureGraphNodesHavePins(UBTZDialogueGraph* Graph);
	void CreateDefaultGraph(UBTZDialogueAsset* Asset);
	bool TryCompileAsset(UBTZDialogueAsset* Asset, FBTZDialogueGraphValidationResult* OutResult = nullptr);
	bool TryRebuildFromFlat(UBTZDialogueAsset* Asset, FBTZDialogueGraphValidationResult* OutResult = nullptr);
	bool CanSaveDialogueAsset(const UBTZDialogueAsset* Asset, FBTZDialogueGraphValidationResult& OutResult);
	void ShowValidationFeedback(const FText& Title, const FBTZDialogueGraphValidationResult& Result);
	void ApplyValidationHighlights(
		UBTZDialogueGraph* Graph,
		const FBTZDialogueGraphValidationResult& Result,
		bool bHighlightWarnings = true);
}
