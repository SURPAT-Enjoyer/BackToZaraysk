// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphCompileDiff.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/SListView.h"

class SBTZDialogueCompileDiffPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SBTZDialogueCompileDiffPanel) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void SetDiffResult(const FBTZDialogueCompileDiffResult& InResult);

private:
	TSharedRef<ITableRow> OnGenerateRow(TSharedPtr<FBTZDialogueCompileDiffEntry> Item, const TSharedRef<STableViewBase>& OwnerTable);
	void RebuildEntryList();

	FBTZDialogueCompileDiffResult CachedResult;
	TArray<TSharedPtr<FBTZDialogueCompileDiffEntry>> VisibleEntries;
	TSharedPtr<SListView<TSharedPtr<FBTZDialogueCompileDiffEntry>>> EntryListView;
};
