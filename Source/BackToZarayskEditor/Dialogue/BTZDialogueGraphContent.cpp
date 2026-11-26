// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphContent.h"

#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraph.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Line.h"

#include "BackToZaraysk/Narrative/BTZDialogueContentTypes.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSettings.h"

#include "Editor.h"
#include "Engine/DataTable.h"
#include "Internationalization/StringTable.h"
#include "Subsystems/AssetEditorSubsystem.h"

namespace
{
bool HasGestureTableRow(const FName GestureTag)
{
	if (GestureTag.IsNone())
	{
		return false;
	}

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	if (!Settings || Settings->DialogueGestureDataTable.IsNull())
	{
		return false;
	}

	const UDataTable* DataTable = Cast<UDataTable>(Settings->DialogueGestureDataTable.TryLoad());
	return DataTable && DataTable->FindRow<FBTZDialogueGestureRow>(GestureTag, TEXT("BTZDialogueGraphContent"), false) != nullptr;
}
}

int32 FBTZDialogueContentReport::GetMissingGestureCount() const
{
	int32 Count = 0;
	for (const FBTZDialogueGestureEntry& Entry : Gestures)
	{
		if (Entry.bMissing)
		{
			++Count;
		}
	}
	return Count;
}

void BTZDialogueGraphContent::BuildGestureReport(const UBTZDialogueGraph* Graph, FBTZDialogueContentReport& OutReport)
{
	OutReport = FBTZDialogueContentReport();

	if (!Graph)
	{
		return;
	}

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	OutReport.bVoTableConfigured = Settings && !Settings->DialogueVODataTable.IsNull();
	OutReport.bGestureTableConfigured = Settings && !Settings->DialogueGestureDataTable.IsNull();

	TSet<FName> SeenTags;
	for (UEdGraphNode* Node : Graph->Nodes)
	{
		UBTZDialogueGraphNode_Line* LineNode = Cast<UBTZDialogueGraphNode_Line>(Node);
		if (!LineNode || LineNode->GestureTag.IsNone() || SeenTags.Contains(LineNode->GestureTag))
		{
			continue;
		}

		SeenTags.Add(LineNode->GestureTag);

		FBTZDialogueGestureEntry Entry;
		Entry.GestureTag = LineNode->GestureTag;
		Entry.NodeId = LineNode->NodeId;
		Entry.GraphNode = LineNode;

		if (!OutReport.bGestureTableConfigured)
		{
			Entry.bMissing = false;
		}
		else
		{
			Entry.bMissing = !HasGestureTableRow(LineNode->GestureTag);
		}

		OutReport.Gestures.Add(MoveTemp(Entry));
	}

	OutReport.Gestures.Sort([](const FBTZDialogueGestureEntry& A, const FBTZDialogueGestureEntry& B)
	{
		if (A.bMissing != B.bMissing)
		{
			return A.bMissing;
		}
		return A.GestureTag.ToString() < B.GestureTag.ToString();
	});
}

bool BTZDialogueGraphContent::AddMissingVoRows(
	const FBTZDialogueLocalizationReport& LocalizationReport,
	FBTZDialogueLocalizationStubResult& OutResult)
{
	OutResult = FBTZDialogueLocalizationStubResult();

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	if (!Settings || Settings->DialogueVODataTable.IsNull())
	{
		OutResult.ErrorMessage = TEXT("Dialogue VO Data Table is not configured in Project Settings.");
		return false;
	}

	UDataTable* DataTable = Cast<UDataTable>(Settings->DialogueVODataTable.TryLoad());
	if (!DataTable)
	{
		OutResult.ErrorMessage = TEXT("Failed to load Dialogue VO Data Table.");
		return false;
	}

	DataTable->Modify();

	for (const FBTZDialogueLocalizationKeyEntry& Entry : LocalizationReport.Entries)
	{
		if (Entry.Kind != EBTZDialogueLocalizationKeyKind::LineId || !Entry.IsVoMissing() || Entry.Key.IsNone())
		{
			continue;
		}

		if (DataTable->FindRow<FBTZDialogueVORow>(Entry.Key, TEXT("BTZDialogueGraphContent"), false))
		{
			++OutResult.SkippedExistingCount;
			continue;
		}

		FBTZDialogueVORow NewRow;
		NewRow.DurationSec = 0.f;
		DataTable->AddRow(Entry.Key, NewRow);
		++OutResult.AddedCount;
	}

	if (OutResult.AddedCount > 0)
	{
		DataTable->MarkPackageDirty();
	}

	return true;
}

bool BTZDialogueGraphContent::AddMissingGestureRows(
	const FBTZDialogueContentReport& ContentReport,
	FBTZDialogueLocalizationStubResult& OutResult)
{
	OutResult = FBTZDialogueLocalizationStubResult();

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	if (!Settings || Settings->DialogueGestureDataTable.IsNull())
	{
		OutResult.ErrorMessage = TEXT("Dialogue Gesture Data Table is not configured in Project Settings.");
		return false;
	}

	UDataTable* DataTable = Cast<UDataTable>(Settings->DialogueGestureDataTable.TryLoad());
	if (!DataTable)
	{
		OutResult.ErrorMessage = TEXT("Failed to load Dialogue Gesture Data Table.");
		return false;
	}

	DataTable->Modify();

	for (const FBTZDialogueGestureEntry& Entry : ContentReport.Gestures)
	{
		if (!Entry.bMissing || Entry.GestureTag.IsNone())
		{
			continue;
		}

		if (DataTable->FindRow<FBTZDialogueGestureRow>(Entry.GestureTag, TEXT("BTZDialogueGraphContent"), false))
		{
			++OutResult.SkippedExistingCount;
			continue;
		}

		FBTZDialogueGestureRow NewRow;
		DataTable->AddRow(Entry.GestureTag, NewRow);
		++OutResult.AddedCount;
	}

	if (OutResult.AddedCount > 0)
	{
		DataTable->MarkPackageDirty();
	}

	return true;
}

bool BTZDialogueGraphContent::OpenNarrativeContentAsset(const EBTZNarrativeContentAssetKind AssetKind, FString& OutErrorMessage)
{
	OutErrorMessage.Reset();

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	if (!Settings)
	{
		OutErrorMessage = TEXT("BTZ Narrative Settings are not available.");
		return false;
	}

	UObject* AssetToOpen = nullptr;
	switch (AssetKind)
	{
	case EBTZNarrativeContentAssetKind::StringTable:
		if (Settings->DialogueStringTable.IsNull())
		{
			OutErrorMessage = TEXT("Dialogue String Table is not configured in Project Settings.");
			return false;
		}
		AssetToOpen = Settings->DialogueStringTable.LoadSynchronous();
		break;
	case EBTZNarrativeContentAssetKind::VoDataTable:
		if (Settings->DialogueVODataTable.IsNull())
		{
			OutErrorMessage = TEXT("Dialogue VO Data Table is not configured in Project Settings.");
			return false;
		}
		AssetToOpen = Settings->DialogueVODataTable.TryLoad();
		break;
	case EBTZNarrativeContentAssetKind::GestureDataTable:
		if (Settings->DialogueGestureDataTable.IsNull())
		{
			OutErrorMessage = TEXT("Dialogue Gesture Data Table is not configured in Project Settings.");
			return false;
		}
		AssetToOpen = Settings->DialogueGestureDataTable.TryLoad();
		break;
	default:
		OutErrorMessage = TEXT("Unknown narrative content asset kind.");
		return false;
	}

	if (!AssetToOpen)
	{
		OutErrorMessage = TEXT("Failed to load narrative content asset.");
		return false;
	}

	if (!GEditor)
	{
		OutErrorMessage = TEXT("Editor is not available.");
		return false;
	}

	UAssetEditorSubsystem* AssetEditorSubsystem = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>();
	if (!AssetEditorSubsystem)
	{
		OutErrorMessage = TEXT("Asset Editor Subsystem is not available.");
		return false;
	}

	AssetEditorSubsystem->OpenEditorForAsset(AssetToOpen);
	return true;
}
