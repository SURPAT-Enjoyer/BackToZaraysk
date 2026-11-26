// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphLocalization.h"

#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraph.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Choice.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Line.h"

#include "BackToZaraysk/Narrative/BTZDialogueContentTypes.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSettings.h"

#include "DesktopPlatformModule.h"
#include "Engine/DataTable.h"
#include "HAL/PlatformApplicationMisc.h"
#include "IDesktopPlatform.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableCore.h"
#include "Internationalization/TextKey.h"
#include "Misc/FileHelper.h"

namespace
{
bool HasStringTableEntry(const FName Key)
{
	if (Key.IsNone())
	{
		return false;
	}

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	if (!Settings || Settings->DialogueStringTable.IsNull())
	{
		return false;
	}

	const UStringTable* StringTable = Settings->DialogueStringTable.LoadSynchronous();
	if (!StringTable)
	{
		return false;
	}

	const FStringTableConstRef Table = StringTable->GetStringTable();
	FString SourceString;
	return Table->GetSourceString(FTextKey(Key.ToString()), SourceString) && !SourceString.IsEmpty();
}

bool TryGetSourceString(const FName Key, FString& OutSourceString)
{
	OutSourceString.Reset();
	if (Key.IsNone())
	{
		return false;
	}

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	if (!Settings || Settings->DialogueStringTable.IsNull())
	{
		return false;
	}

	const UStringTable* StringTable = Settings->DialogueStringTable.LoadSynchronous();
	if (!StringTable)
	{
		return false;
	}

	const FStringTableConstRef Table = StringTable->GetStringTable();
	return Table->GetSourceString(FTextKey(Key.ToString()), OutSourceString) && !OutSourceString.IsEmpty();
}

FString CsvEscape(const FString& Value)
{
	FString Escaped = Value;
	Escaped.ReplaceInline(TEXT("\""), TEXT("\"\""));
	if (Escaped.Contains(TEXT(",")) || Escaped.Contains(TEXT("\"")) || Escaped.Contains(TEXT("\n")))
	{
		return FString::Printf(TEXT("\"%s\""), *Escaped);
	}
	return Escaped;
}

FString KindToString(const EBTZDialogueLocalizationKeyKind Kind)
{
	return Kind == EBTZDialogueLocalizationKeyKind::LineId ? TEXT("LineId") : TEXT("ChoiceTextKey");
}

FString StatusToString(const EBTZDialogueLocalizationKeyStatus Status)
{
	switch (Status)
	{
	case EBTZDialogueLocalizationKeyStatus::Ok: return TEXT("Ok");
	case EBTZDialogueLocalizationKeyStatus::Missing: return TEXT("Missing");
	case EBTZDialogueLocalizationKeyStatus::FallbackOnly: return TEXT("FallbackOnly");
	case EBTZDialogueLocalizationKeyStatus::Empty: return TEXT("Empty");
	case EBTZDialogueLocalizationKeyStatus::TableNotConfigured: return TEXT("TableNotConfigured");
	default: return TEXT("Unknown");
	}
}

FString VoStatusToString(const EBTZDialogueVoStatus Status)
{
	switch (Status)
	{
	case EBTZDialogueVoStatus::NotApplicable: return TEXT("NotApplicable");
	case EBTZDialogueVoStatus::Ok: return TEXT("Ok");
	case EBTZDialogueVoStatus::Missing: return TEXT("Missing");
	case EBTZDialogueVoStatus::TableNotConfigured: return TEXT("TableNotConfigured");
	default: return TEXT("Unknown");
	}
}

bool HasVoTableRow(const FName LineId)
{
	if (LineId.IsNone())
	{
		return false;
	}

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	if (!Settings || Settings->DialogueVODataTable.IsNull())
	{
		return false;
	}

	const UDataTable* DataTable = Cast<UDataTable>(Settings->DialogueVODataTable.TryLoad());
	return DataTable && DataTable->FindRow<FBTZDialogueVORow>(LineId, TEXT("BTZDialogueGraphLocalization"), false) != nullptr;
}

void ResolveVoStatus(FBTZDialogueLocalizationKeyEntry& Entry, const FBTZDialogueLocalizationReport& Report)
{
	if (Entry.Kind != EBTZDialogueLocalizationKeyKind::LineId || Entry.Key.IsNone())
	{
		Entry.VoStatus = EBTZDialogueVoStatus::NotApplicable;
		return;
	}

	if (!Report.bVoTableConfigured)
	{
		Entry.VoStatus = EBTZDialogueVoStatus::TableNotConfigured;
		return;
	}

	Entry.VoStatus = HasVoTableRow(Entry.Key)
		? EBTZDialogueVoStatus::Ok
		: EBTZDialogueVoStatus::Missing;
}

void AddEntry(
	FBTZDialogueLocalizationReport& Report,
	const FName Key,
	const EBTZDialogueLocalizationKeyKind Kind,
	UEdGraphNode* GraphNode,
	const FName NodeId,
	const int32 ChoiceIndex,
	const FString& FallbackText)
{
	FBTZDialogueLocalizationKeyEntry Entry;
	Entry.Key = Key;
	Entry.Kind = Kind;
	Entry.NodeId = NodeId;
	Entry.ChoiceIndex = ChoiceIndex;
	Entry.FallbackText = FallbackText;
	Entry.GraphNode = GraphNode;

	const bool bHasKey = !Key.IsNone();
	const bool bHasFallback = !FallbackText.IsEmpty();

	if (!bHasKey && !bHasFallback)
	{
		Entry.Status = EBTZDialogueLocalizationKeyStatus::Empty;
	}
	else if (!bHasKey && bHasFallback)
	{
		Entry.Status = EBTZDialogueLocalizationKeyStatus::FallbackOnly;
	}
	else if (!Report.bStringTableConfigured)
	{
		Entry.Status = EBTZDialogueLocalizationKeyStatus::TableNotConfigured;
	}
	else if (HasStringTableEntry(Key))
	{
		Entry.Status = EBTZDialogueLocalizationKeyStatus::Ok;
		TryGetSourceString(Key, Entry.SourceText);
	}
	else
	{
		Entry.Status = EBTZDialogueLocalizationKeyStatus::Missing;
	}

	ResolveVoStatus(Entry, Report);

	Report.Entries.Add(MoveTemp(Entry));
}
}

int32 FBTZDialogueLocalizationReport::GetMissingCount() const
{
	int32 Count = 0;
	for (const FBTZDialogueLocalizationKeyEntry& Entry : Entries)
	{
		if (Entry.IsMissing())
		{
			++Count;
		}
	}
	return Count;
}

int32 FBTZDialogueLocalizationReport::GetFallbackOnlyCount() const
{
	int32 Count = 0;
	for (const FBTZDialogueLocalizationKeyEntry& Entry : Entries)
	{
		if (Entry.Status == EBTZDialogueLocalizationKeyStatus::FallbackOnly)
		{
			++Count;
		}
	}
	return Count;
}

int32 FBTZDialogueLocalizationReport::GetMissingVoCount() const
{
	int32 Count = 0;
	for (const FBTZDialogueLocalizationKeyEntry& Entry : Entries)
	{
		if (Entry.IsVoMissing())
		{
			++Count;
		}
	}
	return Count;
}

FString FBTZDialogueLocalizationReport::BuildCsv(const bool bMissingOnly) const
{
	FString Csv = TEXT("Key,Kind,NodeId,ChoiceIndex,Status,VoStatus,SourceText,FallbackText,NewTranslation\n");
	for (const FBTZDialogueLocalizationKeyEntry& Entry : Entries)
	{
		if (bMissingOnly && !Entry.IsMissing())
		{
			continue;
		}

		Csv += FString::Printf(
			TEXT("%s,%s,%s,%d,%s,%s,%s,%s,\n"),
			*CsvEscape(Entry.Key.ToString()),
			*CsvEscape(KindToString(Entry.Kind)),
			*CsvEscape(Entry.NodeId.ToString()),
			Entry.ChoiceIndex,
			*CsvEscape(StatusToString(Entry.Status)),
			*CsvEscape(VoStatusToString(Entry.VoStatus)),
			*CsvEscape(Entry.SourceText),
			*CsvEscape(Entry.FallbackText));
	}
	return Csv;
}

FString FBTZDialogueLocalizationReport::BuildMissingKeysPlain() const
{
	FString Plain;
	for (const FBTZDialogueLocalizationKeyEntry& Entry : Entries)
	{
		if (!Entry.IsMissing())
		{
			continue;
		}
		Plain += Entry.Key.ToString();
		Plain += LINE_TERMINATOR;
	}
	return Plain;
}

void BTZDialogueGraphLocalization::BuildReport(const UBTZDialogueGraph* Graph, FBTZDialogueLocalizationReport& OutReport)
{
	OutReport = FBTZDialogueLocalizationReport();

	if (!Graph)
	{
		return;
	}

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	OutReport.bStringTableConfigured = Settings && !Settings->DialogueStringTable.IsNull();
	OutReport.bVoTableConfigured = Settings && !Settings->DialogueVODataTable.IsNull();

	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (UBTZDialogueGraphNode_Line* LineNode = Cast<UBTZDialogueGraphNode_Line>(Node))
		{
			AddEntry(
				OutReport,
				LineNode->LineId,
				EBTZDialogueLocalizationKeyKind::LineId,
				LineNode,
				LineNode->NodeId,
				INDEX_NONE,
				LineNode->LineText.ToString());
		}
		else if (UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(Node))
		{
			for (int32 ChoiceIndex = 0; ChoiceIndex < ChoiceNode->Choices.Num(); ++ChoiceIndex)
			{
				const FBTZDialogueChoice& Choice = ChoiceNode->Choices[ChoiceIndex];
				AddEntry(
					OutReport,
					Choice.ChoiceTextKey,
					EBTZDialogueLocalizationKeyKind::ChoiceTextKey,
					ChoiceNode,
					ChoiceNode->NodeId,
					ChoiceIndex,
					Choice.ChoiceText.ToString());
			}
		}
	}

	OutReport.Entries.Sort([](const FBTZDialogueLocalizationKeyEntry& A, const FBTZDialogueLocalizationKeyEntry& B)
	{
		if (A.Status != B.Status)
		{
			return static_cast<uint8>(A.Status) > static_cast<uint8>(B.Status);
		}
		const int32 KeyCompare = A.Key.ToString().Compare(B.Key.ToString());
		if (KeyCompare != 0)
		{
			return KeyCompare < 0;
		}
		return A.NodeId.ToString() < B.NodeId.ToString();
	});
}

bool BTZDialogueGraphLocalization::CopyTextToClipboard(const FString& Text)
{
	if (Text.IsEmpty())
	{
		return false;
	}
	FPlatformApplicationMisc::ClipboardCopy(*Text);
	return true;
}

bool BTZDialogueGraphLocalization::ExportCsvToFile(const FString& CsvText, const FString& DefaultFileName)
{
	if (CsvText.IsEmpty())
	{
		return false;
	}

	IDesktopPlatform* DesktopPlatform = FDesktopPlatformModule::Get();
	if (!DesktopPlatform)
	{
		return false;
	}

	TArray<FString> SaveFilenames;
	const bool bSaved = DesktopPlatform->SaveFileDialog(
		nullptr,
		TEXT("Export Localization CSV"),
		FPaths::ProjectSavedDir(),
		DefaultFileName,
		TEXT("CSV files (*.csv)|*.csv"),
		EFileDialogFlags::None,
		SaveFilenames);

	if (!bSaved || SaveFilenames.Num() == 0)
	{
		return false;
	}

	return FFileHelper::SaveStringToFile(CsvText, *SaveFilenames[0], FFileHelper::EEncodingOptions::ForceUTF8);
}

bool BTZDialogueGraphLocalization::AddMissingKeysToStringTable(
	const FBTZDialogueLocalizationReport& Report,
	FBTZDialogueLocalizationStubResult& OutResult)
{
	OutResult = FBTZDialogueLocalizationStubResult();

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	if (!Settings || Settings->DialogueStringTable.IsNull())
	{
		OutResult.ErrorMessage = TEXT("Dialogue String Table is not configured in Project Settings.");
		return false;
	}

	UStringTable* StringTable = Settings->DialogueStringTable.LoadSynchronous();
	if (!StringTable)
	{
		OutResult.ErrorMessage = TEXT("Failed to load Dialogue String Table.");
		return false;
	}

	StringTable->Modify();
	const FStringTableRef MutableTable = StringTable->GetMutableStringTable();

	for (const FBTZDialogueLocalizationKeyEntry& Entry : Report.Entries)
	{
		if (!Entry.IsMissing() || Entry.Key.IsNone())
		{
			continue;
		}

		const FTextKey TextKey(Entry.Key.ToString());
		FString ExistingSource;
		if (MutableTable->GetSourceString(TextKey, ExistingSource) && !ExistingSource.IsEmpty())
		{
			++OutResult.SkippedExistingCount;
			continue;
		}

		const FString SourceString = Entry.FallbackText.IsEmpty() ? Entry.Key.ToString() : Entry.FallbackText;
		MutableTable->SetSourceString(TextKey, SourceString);
		++OutResult.AddedCount;
	}

	if (OutResult.AddedCount > 0)
	{
		StringTable->MarkPackageDirty();
	}

	return true;
}

bool BTZDialogueGraphLocalization::ImportCsvFromFile(FString& OutCsvText, const FString& DefaultFileName)
{
	OutCsvText.Reset();

	IDesktopPlatform* DesktopPlatform = FDesktopPlatformModule::Get();
	if (!DesktopPlatform)
	{
		return false;
	}

	TArray<FString> OpenFilenames;
	const bool bOpened = DesktopPlatform->OpenFileDialog(
		nullptr,
		TEXT("Import Localization CSV"),
		FPaths::ProjectSavedDir(),
		DefaultFileName,
		TEXT("CSV files (*.csv)|*.csv"),
		EFileDialogFlags::None,
		OpenFilenames);

	if (!bOpened || OpenFilenames.Num() == 0)
	{
		return false;
	}

	return FFileHelper::LoadFileToString(OutCsvText, *OpenFilenames[0]);
}

namespace
{
TArray<FString> ParseCsvRow(const FString& Line)
{
	TArray<FString> Fields;
	FString CurrentField;
	bool bInQuotes = false;

	for (int32 Index = 0; Index < Line.Len(); ++Index)
	{
		const TCHAR Character = Line[Index];
		if (Character == TEXT('"'))
		{
			if (bInQuotes && Index + 1 < Line.Len() && Line[Index + 1] == TEXT('"'))
			{
				CurrentField.AppendChar(TEXT('"'));
				++Index;
			}
			else
			{
				bInQuotes = !bInQuotes;
			}
		}
		else if (Character == TEXT(',') && !bInQuotes)
		{
			Fields.Add(CurrentField);
			CurrentField.Reset();
		}
		else
		{
			CurrentField.AppendChar(Character);
		}
	}

	Fields.Add(CurrentField);
	return Fields;
}

int32 FindColumnIndex(const TArray<FString>& Headers, const TCHAR* ColumnName)
{
	for (int32 Index = 0; Index < Headers.Num(); ++Index)
	{
		if (Headers[Index].Equals(ColumnName, ESearchCase::IgnoreCase))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}
}

bool BTZDialogueGraphLocalization::ImportCsvToStringTable(
	const FBTZDialogueLocalizationReport& Report,
	FBTZDialogueLocalizationImportResult& OutResult)
{
	OutResult = FBTZDialogueLocalizationImportResult();

	FString CsvText;
	if (!ImportCsvFromFile(CsvText))
	{
		return false;
	}

	if (CsvText.IsEmpty())
	{
		OutResult.ErrorMessage = TEXT("Selected CSV file is empty.");
		return false;
	}

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	if (!Settings || Settings->DialogueStringTable.IsNull())
	{
		OutResult.ErrorMessage = TEXT("Dialogue String Table is not configured.");
		return false;
	}

	UStringTable* StringTable = Settings->DialogueStringTable.LoadSynchronous();
	if (!StringTable)
	{
		OutResult.ErrorMessage = TEXT("Failed to load Dialogue String Table.");
		return false;
	}

	TArray<FString> Lines;
	CsvText.ParseIntoArrayLines(Lines, false);
	if (Lines.Num() < 2)
	{
		OutResult.ErrorMessage = TEXT("CSV must contain a header row and at least one data row.");
		return false;
	}

	const TArray<FString> Headers = ParseCsvRow(Lines[0]);
	const int32 KeyColumn = FindColumnIndex(Headers, TEXT("Key"));
	const int32 NewTranslationColumn = FindColumnIndex(Headers, TEXT("NewTranslation"));
	const int32 TranslationColumn = FindColumnIndex(Headers, TEXT("Translation"));
	const int32 SourceTextColumn = FindColumnIndex(Headers, TEXT("SourceText"));
	const int32 TextColumn = FindColumnIndex(Headers, TEXT("Text"));

	if (KeyColumn == INDEX_NONE)
	{
		OutResult.ErrorMessage = TEXT("CSV is missing required Key column.");
		return false;
	}

	const int32 ValueColumn = NewTranslationColumn != INDEX_NONE ? NewTranslationColumn
		: (TranslationColumn != INDEX_NONE ? TranslationColumn
		: (SourceTextColumn != INDEX_NONE ? SourceTextColumn
		: TextColumn));

	if (ValueColumn == INDEX_NONE)
	{
		OutResult.ErrorMessage = TEXT("CSV must include NewTranslation, Translation, SourceText, or Text column.");
		return false;
	}

	TSet<FName> KnownKeys;
	for (const FBTZDialogueLocalizationKeyEntry& Entry : Report.Entries)
	{
		if (!Entry.Key.IsNone())
		{
			KnownKeys.Add(Entry.Key);
		}
	}

	StringTable->Modify();
	const FStringTableRef MutableTable = StringTable->GetMutableStringTable();

	for (int32 LineIndex = 1; LineIndex < Lines.Num(); ++LineIndex)
	{
		const FString& Line = Lines[LineIndex];
		if (Line.TrimStartAndEnd().IsEmpty())
		{
			continue;
		}

		const TArray<FString> Fields = ParseCsvRow(Line);
		if (!Fields.IsValidIndex(KeyColumn))
		{
			++OutResult.SkippedCount;
			continue;
		}

		const FString KeyString = Fields[KeyColumn].TrimStartAndEnd();
		if (KeyString.IsEmpty())
		{
			++OutResult.SkippedCount;
			continue;
		}

		const FName Key(*KeyString);
		if (!KnownKeys.Contains(Key))
		{
			++OutResult.UnknownKeyCount;
			continue;
		}

		if (!Fields.IsValidIndex(ValueColumn))
		{
			++OutResult.SkippedCount;
			continue;
		}

		const FString NewValue = Fields[ValueColumn].TrimStartAndEnd();
		if (NewValue.IsEmpty())
		{
			++OutResult.SkippedCount;
			continue;
		}

		const FTextKey TextKey(KeyString);
		FString ExistingSource;
		const bool bExists = MutableTable->GetSourceString(TextKey, ExistingSource) && !ExistingSource.IsEmpty();
		if (bExists && ExistingSource == NewValue)
		{
			++OutResult.SkippedCount;
			continue;
		}

		MutableTable->SetSourceString(TextKey, NewValue);
		if (bExists)
		{
			++OutResult.UpdatedCount;
		}
		else
		{
			++OutResult.AddedCount;
		}
	}

	if (OutResult.AddedCount > 0 || OutResult.UpdatedCount > 0)
	{
		StringTable->MarkPackageDirty();
	}

	return true;
}

bool BTZDialogueGraphLocalization::SyncChangedFallbackToStringTable(
	const FBTZDialogueLocalizationReport& Report,
	FBTZDialogueLocalizationStubResult& OutResult)
{
	OutResult = FBTZDialogueLocalizationStubResult();

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	if (!Settings || Settings->DialogueStringTable.IsNull())
	{
		OutResult.ErrorMessage = TEXT("Dialogue String Table is not configured in Project Settings.");
		return false;
	}

	UStringTable* StringTable = Settings->DialogueStringTable.LoadSynchronous();
	if (!StringTable)
	{
		OutResult.ErrorMessage = TEXT("Failed to load Dialogue String Table.");
		return false;
	}

	StringTable->Modify();
	const FStringTableRef MutableTable = StringTable->GetMutableStringTable();

	for (const FBTZDialogueLocalizationKeyEntry& Entry : Report.Entries)
	{
		if (Entry.Key.IsNone() || Entry.FallbackText.IsEmpty())
		{
			continue;
		}

		const FTextKey TextKey(Entry.Key.ToString());
		FString ExistingSource;
		if (!MutableTable->GetSourceString(TextKey, ExistingSource) || ExistingSource.IsEmpty())
		{
			continue;
		}

		if (ExistingSource == Entry.FallbackText)
		{
			++OutResult.SkippedExistingCount;
			continue;
		}

		MutableTable->SetSourceString(TextKey, Entry.FallbackText);
		++OutResult.UpdatedCount;
	}

	if (OutResult.UpdatedCount > 0)
	{
		StringTable->MarkPackageDirty();
	}

	return true;
}

void BTZDialogueGraphLocalization::ClearChoicePinHighlights(UBTZDialogueGraph* Graph)
{
	if (!Graph)
	{
		return;
	}

	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(Node))
		{
			ChoiceNode->ClearPinHighlight();
		}
	}
}
