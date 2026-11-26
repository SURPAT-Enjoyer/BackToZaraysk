// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UBTZDialogueGraph;
class UEdGraphNode;

enum class EBTZDialogueLocalizationKeyKind : uint8
{
	LineId,
	ChoiceTextKey
};

enum class EBTZDialogueLocalizationKeyStatus : uint8
{
	Ok,
	Missing,
	FallbackOnly,
	Empty,
	TableNotConfigured
};

enum class EBTZDialogueVoStatus : uint8
{
	NotApplicable,
	Ok,
	Missing,
	TableNotConfigured
};

struct FBTZDialogueLocalizationKeyEntry
{
	FName Key;
	EBTZDialogueLocalizationKeyKind Kind = EBTZDialogueLocalizationKeyKind::LineId;
	FName NodeId;
	int32 ChoiceIndex = INDEX_NONE;
	FString FallbackText;
	FString SourceText;
	EBTZDialogueLocalizationKeyStatus Status = EBTZDialogueLocalizationKeyStatus::Empty;
	EBTZDialogueVoStatus VoStatus = EBTZDialogueVoStatus::NotApplicable;
	TWeakObjectPtr<UEdGraphNode> GraphNode;

	bool CanFocusGraphNode() const { return GraphNode.IsValid(); }
	bool IsMissing() const { return Status == EBTZDialogueLocalizationKeyStatus::Missing; }
	bool IsVoMissing() const { return VoStatus == EBTZDialogueVoStatus::Missing; }
};

struct FBTZDialogueLocalizationStubResult
{
	int32 AddedCount = 0;
	int32 SkippedExistingCount = 0;
	int32 UpdatedCount = 0;
	FString ErrorMessage;

	bool Succeeded() const { return ErrorMessage.IsEmpty(); }
};

struct FBTZDialogueLocalizationImportResult
{
	int32 AddedCount = 0;
	int32 UpdatedCount = 0;
	int32 SkippedCount = 0;
	int32 UnknownKeyCount = 0;
	FString ErrorMessage;

	bool Succeeded() const { return ErrorMessage.IsEmpty(); }
};

struct FBTZDialogueLocalizationReport
{
	TArray<FBTZDialogueLocalizationKeyEntry> Entries;
	bool bStringTableConfigured = false;
	bool bVoTableConfigured = false;

	int32 GetMissingCount() const;
	int32 GetFallbackOnlyCount() const;
	int32 GetMissingVoCount() const;
	FString BuildCsv(bool bMissingOnly) const;
	FString BuildMissingKeysPlain() const;
};

namespace BTZDialogueGraphLocalization
{
	void BuildReport(const UBTZDialogueGraph* Graph, FBTZDialogueLocalizationReport& OutReport);
	bool AddMissingKeysToStringTable(const FBTZDialogueLocalizationReport& Report, FBTZDialogueLocalizationStubResult& OutResult);
	bool SyncChangedFallbackToStringTable(const FBTZDialogueLocalizationReport& Report, FBTZDialogueLocalizationStubResult& OutResult);
	bool ImportCsvToStringTable(const FBTZDialogueLocalizationReport& Report, FBTZDialogueLocalizationImportResult& OutResult);
	bool CopyTextToClipboard(const FString& Text);
	bool ExportCsvToFile(const FString& CsvText, const FString& DefaultFileName);
	bool ImportCsvFromFile(FString& OutCsvText, const FString& DefaultFileName = TEXT("DialogueLocalization.csv"));
	void ClearChoicePinHighlights(class UBTZDialogueGraph* Graph);
}
