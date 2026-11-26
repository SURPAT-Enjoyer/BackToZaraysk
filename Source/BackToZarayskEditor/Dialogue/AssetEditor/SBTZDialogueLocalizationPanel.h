// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphLocalization.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphContent.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/SListView.h"

DECLARE_DELEGATE_OneParam(FOnBTZDialogueLocalizationEntryFocused, const FBTZDialogueLocalizationKeyEntry&);

class SBTZDialogueLocalizationPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SBTZDialogueLocalizationPanel) {}
		SLATE_EVENT(FSimpleDelegate, OnRefreshRequested)
		SLATE_EVENT(FSimpleDelegate, OnAddStubsRequested)
		SLATE_EVENT(FSimpleDelegate, OnAddVoStubsRequested)
		SLATE_EVENT(FSimpleDelegate, OnAddGestureStubsRequested)
		SLATE_EVENT(FSimpleDelegate, OnOpenStringTableRequested)
		SLATE_EVENT(FSimpleDelegate, OnOpenVoTableRequested)
		SLATE_EVENT(FSimpleDelegate, OnOpenGestureTableRequested)
		SLATE_EVENT(FOnBTZDialogueLocalizationEntryFocused, OnEntryFocused)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void SetReport(const FBTZDialogueLocalizationReport& InReport);
	void SetContentReport(const FBTZDialogueContentReport& InContentReport);

private:
	enum class EEntryFilter : uint8
	{
		All,
		Missing,
		FallbackOnly,
		MissingVO
	};

	TSharedRef<ITableRow> OnGenerateRow(TSharedPtr<FBTZDialogueLocalizationKeyEntry> Item, const TSharedRef<STableViewBase>& OwnerTable);
	void RebuildEntryList();
	bool PassesFilter(const FBTZDialogueLocalizationKeyEntry& Entry) const;
	void CopyMissingKeys();
	void ExportCsv(bool bMissingOnly);
	void ImportCsv();
	void SyncFallbackToTable();
	TSharedRef<SWidget> MakeTablePickerRow(const FText& Label, UClass* AllowedClass, TFunction<FSoftObjectPath()> GetPath, TFunction<void(const FAssetData&)> OnAssetChanged);

	FSimpleDelegate OnRefreshRequested;
	FSimpleDelegate OnAddStubsRequested;
	FSimpleDelegate OnAddVoStubsRequested;
	FSimpleDelegate OnAddGestureStubsRequested;
	FSimpleDelegate OnOpenStringTableRequested;
	FSimpleDelegate OnOpenVoTableRequested;
	FSimpleDelegate OnOpenGestureTableRequested;
	FOnBTZDialogueLocalizationEntryFocused OnEntryFocused;
	FBTZDialogueLocalizationReport CachedReport;
	FBTZDialogueContentReport CachedContentReport;
	EEntryFilter ActiveFilter = EEntryFilter::All;

	TArray<TSharedPtr<FBTZDialogueLocalizationKeyEntry>> VisibleEntries;
	TSharedPtr<SListView<TSharedPtr<FBTZDialogueLocalizationKeyEntry>>> EntryListView;
};
