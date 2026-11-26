// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/AssetEditor/SBTZDialogueCompileDiffPanel.h"

#include "Styling/AppStyle.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SBTZDialogueCompileDiffPanel"

void SBTZDialogueCompileDiffPanel::Construct(const FArguments& InArgs)
{
	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
		[
			SNew(STextBlock)
			.Text_Lambda([this]()
			{
				if (!CachedResult.HasChanges())
				{
					return LOCTEXT("NoChanges", "No compile changes yet. Press Compile (F7) to compare runtime data.");
				}
				return FText::Format(
					LOCTEXT("Summary", "{0} changes: {1} added, {2} removed, {3} modified"),
					FText::AsNumber(CachedResult.Entries.Num()),
					FText::AsNumber(CachedResult.GetAddedCount()),
					FText::AsNumber(CachedResult.GetRemovedCount()),
					FText::AsNumber(CachedResult.GetChangedCount()));
			})
			.AutoWrapText(true)
		]
		+ SVerticalBox::Slot().FillHeight(1.f).Padding(4.f)
		[
			SAssignNew(EntryListView, SListView<TSharedPtr<FBTZDialogueCompileDiffEntry>>)
			.ListItemsSource(&VisibleEntries)
			.OnGenerateRow(this, &SBTZDialogueCompileDiffPanel::OnGenerateRow)
			.SelectionMode(ESelectionMode::None)
		]
	];
}

void SBTZDialogueCompileDiffPanel::SetDiffResult(const FBTZDialogueCompileDiffResult& InResult)
{
	CachedResult = InResult;
	RebuildEntryList();
}

void SBTZDialogueCompileDiffPanel::RebuildEntryList()
{
	VisibleEntries.Reset();
	for (const FBTZDialogueCompileDiffEntry& Entry : CachedResult.Entries)
	{
		VisibleEntries.Add(MakeShared<FBTZDialogueCompileDiffEntry>(Entry));
	}

	if (EntryListView.IsValid())
	{
		EntryListView->RequestListRefresh();
	}
}

TSharedRef<ITableRow> SBTZDialogueCompileDiffPanel::OnGenerateRow(
	TSharedPtr<FBTZDialogueCompileDiffEntry> Item,
	const TSharedRef<STableViewBase>& OwnerTable)
{
	check(Item.IsValid());

	const FLinearColor LineColor = Item->bIsRemoval
		? FLinearColor(1.f, 0.35f, 0.35f, 1.f)
		: (Item->Message.StartsWith(TEXT("~"))
			? FLinearColor(1.f, 0.85f, 0.3f, 1.f)
			: FLinearColor(0.55f, 1.f, 0.55f, 1.f));

	return SNew(STableRow<TSharedPtr<FBTZDialogueCompileDiffEntry>>, OwnerTable)
		[
			SNew(STextBlock)
			.Text(FText::FromString(Item->Message))
			.ColorAndOpacity(LineColor)
			.AutoWrapText(true)
		];
}

#undef LOCTEXT_NAMESPACE
