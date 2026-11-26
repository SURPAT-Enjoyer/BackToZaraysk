// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphLocalization.h"

class UBTZDialogueGraph;
class UEdGraphNode;

struct FBTZDialogueGestureEntry
{
	FName GestureTag;
	FName NodeId;
	bool bMissing = false;
	TWeakObjectPtr<UEdGraphNode> GraphNode;

	bool CanFocusGraphNode() const { return GraphNode.IsValid(); }
};

struct FBTZDialogueContentReport
{
	bool bVoTableConfigured = false;
	bool bGestureTableConfigured = false;
	TArray<FBTZDialogueGestureEntry> Gestures;

	int32 GetMissingGestureCount() const;
};

enum class EBTZNarrativeContentAssetKind : uint8
{
	StringTable,
	VoDataTable,
	GestureDataTable
};

namespace BTZDialogueGraphContent
{
	void BuildGestureReport(const UBTZDialogueGraph* Graph, FBTZDialogueContentReport& OutReport);
	bool AddMissingVoRows(const FBTZDialogueLocalizationReport& LocalizationReport, FBTZDialogueLocalizationStubResult& OutResult);
	bool AddMissingGestureRows(const FBTZDialogueContentReport& ContentReport, FBTZDialogueLocalizationStubResult& OutResult);
	bool OpenNarrativeContentAsset(EBTZNarrativeContentAssetKind AssetKind, FString& OutErrorMessage);
}
