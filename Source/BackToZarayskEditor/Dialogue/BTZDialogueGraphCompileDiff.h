// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"

class UBTZDialogueAsset;

struct FBTZDialogueCompileDiffEntry
{
	FString Message;
	bool bIsRemoval = false;
};

struct FBTZDialogueCompileDiffResult
{
	TArray<FBTZDialogueCompileDiffEntry> Entries;

	bool HasChanges() const { return Entries.Num() > 0; }
	int32 GetAddedCount() const;
	int32 GetRemovedCount() const;
	int32 GetChangedCount() const;
};

struct FBTZDialogueCompileSnapshot
{
	TArray<FBTZDialogueNode> Nodes;
	TArray<FBTZDialogueStartCandidate> StartNodeCandidates;

	static FBTZDialogueCompileSnapshot FromAsset(const UBTZDialogueAsset* Asset);
};

namespace BTZDialogueGraphCompileDiff
{
	void ComputeDiff(
		const FBTZDialogueCompileSnapshot& Before,
		const FBTZDialogueCompileSnapshot& After,
		FBTZDialogueCompileDiffResult& OutResult);
}
