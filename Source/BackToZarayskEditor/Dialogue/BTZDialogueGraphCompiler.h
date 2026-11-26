// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphCompileDiff.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphValidator.h"

class UBTZDialogueAsset;
class UBTZDialogueGraph;

namespace BTZDialogueGraphCompiler
{
	/** Graph -> snapshot without modifying the asset. Returns false if validation errors exist. */
	bool BuildCompiledSnapshot(
		const UBTZDialogueGraph* Graph,
		FBTZDialogueCompileSnapshot& OutSnapshot,
		FBTZDialogueGraphValidationResult& OutResult);

	/** True when the editor graph would compile to the asset's current flat runtime data. */
	bool DoesGraphMatchFlat(const UBTZDialogueAsset* Asset);

	/** Graph -> Nodes[] / StartNodeCandidates. Returns false if validation errors exist. */
	bool Compile(UBTZDialogueAsset* Asset, FBTZDialogueGraphValidationResult& OutResult);

	/** Flat runtime data -> authoring graph (legacy migration). */
	bool RebuildGraphFromFlat(UBTZDialogueAsset* Asset, FBTZDialogueGraphValidationResult& OutResult);
}
