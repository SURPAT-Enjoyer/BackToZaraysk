// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/AssetEditor/SBTZDialogueLocalizationPanel.h"

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphLocalization.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueNarrativeSettingsEditorUtils.h"

#include "Engine/DataTable.h"
#include "Framework/Notifications/NotificationManager.h"
#include "Internationalization/StringTable.h"
#include "Misc/MessageDialog.h"
#include "PropertyCustomizationHelpers.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Notifications/SNotificationList.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SBTZDialogueLocalizationPanel"

void SBTZDialogueLocalizationPanel::Construct(const FArguments& InArgs)
{
	OnRefreshRequested = InArgs._OnRefreshRequested;
	OnAddStubsRequested = InArgs._OnAddStubsRequested;
	OnAddVoStubsRequested = InArgs._OnAddVoStubsRequested;
	OnAddGestureStubsRequested = InArgs._OnAddGestureStubsRequested;
	OnOpenStringTableRequested = InArgs._OnOpenStringTableRequested;
	OnOpenVoTableRequested = InArgs._OnOpenVoTableRequested;
	OnOpenGestureTableRequested = InArgs._OnOpenGestureTableRequested;
	OnEntryFocused = InArgs._OnEntryFocused;

	auto MakeFilterButton = [this](const EEntryFilter Filter, const FText& Label)
	{
		return SNew(SCheckBox)
			.Style(FAppStyle::Get(), "RadioButton")
			.IsChecked_Lambda([this, Filter]() { return ActiveFilter == Filter ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([this, Filter](const ECheckBoxState State)
			{
				if (State == ECheckBoxState::Checked)
				{
					ActiveFilter = Filter;
					RebuildEntryList();
				}
			})
			[
				SNew(STextBlock).Text(Label)
			];
	};

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 4.f, 4.f, 0.f)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("TablesHeader", "Dialogue content tables"))
			.Font(FAppStyle::GetFontStyle("DetailsView.CategoryFontStyle"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 2.f)
		[
			MakeTablePickerRow(
				LOCTEXT("StringTableLabel", "String Table"),
				UStringTable::StaticClass(),
				[]() { return BTZDialogueNarrativeSettingsEditorUtils::GetDialogueStringTablePath(); },
				[this](const FAssetData& AssetData)
				{
					BTZDialogueNarrativeSettingsEditorUtils::SetDialogueStringTable(Cast<UStringTable>(AssetData.GetAsset()));
					OnRefreshRequested.ExecuteIfBound();
				})
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 2.f)
		[
			MakeTablePickerRow(
				LOCTEXT("VoTableLabel", "VO Data Table"),
				UDataTable::StaticClass(),
				[]() { return BTZDialogueNarrativeSettingsEditorUtils::GetDialogueVODataTablePath(); },
				[this](const FAssetData& AssetData)
				{
					BTZDialogueNarrativeSettingsEditorUtils::SetDialogueVODataTable(Cast<UDataTable>(AssetData.GetAsset()));
					OnRefreshRequested.ExecuteIfBound();
				})
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 2.f, 4.f, 4.f)
		[
			MakeTablePickerRow(
				LOCTEXT("GestureTableLabel", "Gesture Data Table"),
				UDataTable::StaticClass(),
				[]() { return BTZDialogueNarrativeSettingsEditorUtils::GetDialogueGestureDataTablePath(); },
				[this](const FAssetData& AssetData)
				{
					BTZDialogueNarrativeSettingsEditorUtils::SetDialogueGestureDataTable(Cast<UDataTable>(AssetData.GetAsset()));
					OnRefreshRequested.ExecuteIfBound();
				})
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
		[
			SNew(STextBlock)
			.Text_Lambda([this]()
			{
				if (!CachedReport.bStringTableConfigured)
				{
					return LOCTEXT("NoStringTable", "Assign a String Table above to enable localization checks.");
				}
				return FText::Format(
					LOCTEXT("Summary", "{0} entries, {1} missing keys, {2} fallback-only, {3} missing VO, {4} missing gestures"),
					FText::AsNumber(CachedReport.Entries.Num()),
					FText::AsNumber(CachedReport.GetMissingCount()),
					FText::AsNumber(CachedReport.GetFallbackOnlyCount()),
					FText::AsNumber(CachedReport.GetMissingVoCount()),
					FText::AsNumber(CachedContentReport.GetMissingGestureCount()));
			})
			.AutoWrapText(true)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f) [ MakeFilterButton(EEntryFilter::All, LOCTEXT("FilterAll", "All")) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f) [ MakeFilterButton(EEntryFilter::Missing, LOCTEXT("FilterMissing", "Missing")) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f) [ MakeFilterButton(EEntryFilter::FallbackOnly, LOCTEXT("FilterFallback", "Fallback")) ]
			+ SHorizontalBox::Slot().AutoWidth() [ MakeFilterButton(EEntryFilter::MissingVO, LOCTEXT("FilterMissingVO", "Missing VO")) ]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(SButton)
				.Text(LOCTEXT("Refresh", "Refresh"))
				.OnClicked_Lambda([this]()
				{
					OnRefreshRequested.ExecuteIfBound();
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(SButton)
				.Text(LOCTEXT("AddStubs", "Add Stubs to String Table"))
				.IsEnabled_Lambda([this]()
				{
					return CachedReport.bStringTableConfigured && CachedReport.GetMissingCount() > 0;
				})
				.OnClicked_Lambda([this]()
				{
					OnAddStubsRequested.ExecuteIfBound();
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(SButton)
				.Text(LOCTEXT("CopyMissing", "Copy Missing Keys"))
				.OnClicked_Lambda([this]()
				{
					CopyMissingKeys();
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(SButton)
				.Text(LOCTEXT("ExportMissing", "Export Missing CSV"))
				.OnClicked_Lambda([this]()
				{
					ExportCsv(true);
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(SButton)
				.Text(LOCTEXT("ExportAll", "Export All CSV"))
				.OnClicked_Lambda([this]()
				{
					ExportCsv(false);
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(SButton)
				.Text(LOCTEXT("ImportCsv", "Import CSV"))
				.IsEnabled_Lambda([this]() { return CachedReport.bStringTableConfigured; })
				.OnClicked_Lambda([this]()
				{
					ImportCsv();
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SButton)
				.Text(LOCTEXT("SyncFallback", "Sync Fallback to Table"))
				.IsEnabled_Lambda([this]() { return CachedReport.bStringTableConfigured; })
				.OnClicked_Lambda([this]()
				{
					SyncFallbackToTable();
					return FReply::Handled();
				})
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(SButton)
				.Text(LOCTEXT("OpenStringTable", "Open String Table"))
				.IsEnabled_Lambda([this]() { return CachedReport.bStringTableConfigured; })
				.OnClicked_Lambda([this]()
				{
					OnOpenStringTableRequested.ExecuteIfBound();
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(SButton)
				.Text(LOCTEXT("OpenVoTable", "Open VO Table"))
				.IsEnabled_Lambda([this]() { return CachedContentReport.bVoTableConfigured; })
				.OnClicked_Lambda([this]()
				{
					OnOpenVoTableRequested.ExecuteIfBound();
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(SButton)
				.Text(LOCTEXT("OpenGestureTable", "Open Gestures"))
				.IsEnabled_Lambda([this]() { return CachedContentReport.bGestureTableConfigured; })
				.OnClicked_Lambda([this]()
				{
					OnOpenGestureTableRequested.ExecuteIfBound();
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(SButton)
				.Text(LOCTEXT("AddVoStubs", "Add VO Stubs"))
				.IsEnabled_Lambda([this]()
				{
					return CachedContentReport.bVoTableConfigured && CachedReport.GetMissingVoCount() > 0;
				})
				.OnClicked_Lambda([this]()
				{
					OnAddVoStubsRequested.ExecuteIfBound();
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SButton)
				.Text(LOCTEXT("AddGestureStubs", "Add Gesture Stubs"))
				.IsEnabled_Lambda([this]()
				{
					return CachedContentReport.bGestureTableConfigured && CachedContentReport.GetMissingGestureCount() > 0;
				})
				.OnClicked_Lambda([this]()
				{
					OnAddGestureStubsRequested.ExecuteIfBound();
					return FReply::Handled();
				})
			]
		]
		+ SVerticalBox::Slot().FillHeight(1.f).Padding(4.f)
		[
			SAssignNew(EntryListView, SListView<TSharedPtr<FBTZDialogueLocalizationKeyEntry>>)
			.ListItemsSource(&VisibleEntries)
			.OnGenerateRow(this, &SBTZDialogueLocalizationPanel::OnGenerateRow)
			.SelectionMode(ESelectionMode::Single)
		]
	];
}

void SBTZDialogueLocalizationPanel::SetReport(const FBTZDialogueLocalizationReport& InReport)
{
	CachedReport = InReport;
	RebuildEntryList();
}

void SBTZDialogueLocalizationPanel::SetContentReport(const FBTZDialogueContentReport& InContentReport)
{
	CachedContentReport = InContentReport;
}

bool SBTZDialogueLocalizationPanel::PassesFilter(const FBTZDialogueLocalizationKeyEntry& Entry) const
{
	switch (ActiveFilter)
	{
	case EEntryFilter::All:
		return true;
	case EEntryFilter::Missing:
		return Entry.IsMissing();
	case EEntryFilter::FallbackOnly:
		return Entry.Status == EBTZDialogueLocalizationKeyStatus::FallbackOnly;
	case EEntryFilter::MissingVO:
		return Entry.IsVoMissing();
	default:
		return true;
	}
}

void SBTZDialogueLocalizationPanel::RebuildEntryList()
{
	VisibleEntries.Reset();
	for (const FBTZDialogueLocalizationKeyEntry& Entry : CachedReport.Entries)
	{
		if (!PassesFilter(Entry))
		{
			continue;
		}
		VisibleEntries.Add(MakeShared<FBTZDialogueLocalizationKeyEntry>(Entry));
	}

	if (EntryListView.IsValid())
	{
		EntryListView->RequestListRefresh();
	}
}

TSharedRef<ITableRow> SBTZDialogueLocalizationPanel::OnGenerateRow(
	TSharedPtr<FBTZDialogueLocalizationKeyEntry> Item,
	const TSharedRef<STableViewBase>& OwnerTable)
{
	check(Item.IsValid());

	const FLinearColor StatusColor = Item->IsMissing()
		? FLinearColor(1.f, 0.35f, 0.35f, 1.f)
		: (Item->IsVoMissing()
			? FLinearColor(1.f, 0.55f, 0.2f, 1.f)
			: (Item->Status == EBTZDialogueLocalizationKeyStatus::FallbackOnly
				? FLinearColor(1.f, 0.85f, 0.3f, 1.f)
				: FLinearColor(0.85f, 0.85f, 0.85f, 1.f)));

	const FString KindLabel = Item->Kind == EBTZDialogueLocalizationKeyKind::LineId ? TEXT("Line") : TEXT("Choice");
	const FString ChoiceSuffix = Item->ChoiceIndex == INDEX_NONE
		? FString()
		: FString::Printf(TEXT(" [%d]"), Item->ChoiceIndex);
	const FString VoSuffix = Item->IsVoMissing() ? TEXT(" | Missing VO") : FString();

	const FText RowText = FText::FromString(FString::Printf(
		TEXT("%s%s | %s | %s%s"),
		*Item->Key.ToString(),
		*ChoiceSuffix,
		*KindLabel,
		*Item->NodeId.ToString(),
		*VoSuffix));

	const TSharedPtr<FBTZDialogueLocalizationKeyEntry> ItemCopy = Item;

	return SNew(STableRow<TSharedPtr<FBTZDialogueLocalizationKeyEntry>>, OwnerTable)
		[
			SNew(SButton)
			.ButtonStyle(FAppStyle::Get(), "SimpleButton")
			.IsEnabled(Item->CanFocusGraphNode())
			.ContentPadding(FMargin(4.f, 2.f))
			.OnClicked_Lambda([this, ItemCopy]()
			{
				if (ItemCopy.IsValid())
				{
					OnEntryFocused.ExecuteIfBound(*ItemCopy);
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.ColorAndOpacity(StatusColor)
				.Text(RowText)
				.ToolTipText_Lambda([ItemCopy]()
				{
					if (!ItemCopy.IsValid())
					{
						return FText::GetEmpty();
					}

					if (!ItemCopy->SourceText.IsEmpty())
					{
						return FText::Format(
							LOCTEXT("EntryTooltipWithSource", "Table: {0}\nFallback: {1}"),
							FText::FromString(ItemCopy->SourceText),
							FText::FromString(ItemCopy->FallbackText));
					}
					return FText::FromString(ItemCopy->FallbackText);
				})
			]
		];
}

void SBTZDialogueLocalizationPanel::CopyMissingKeys()
{
	const FString Plain = CachedReport.BuildMissingKeysPlain();
	if (!BTZDialogueGraphLocalization::CopyTextToClipboard(Plain))
	{
		FNotificationInfo Info(LOCTEXT("CopyEmpty", "No missing keys to copy."));
		Info.ExpireDuration = 3.f;
		FSlateNotificationManager::Get().AddNotification(Info);
		return;
	}

	FNotificationInfo Info(FText::Format(
		LOCTEXT("CopyDone", "Copied {0} missing key(s) to clipboard."),
		FText::AsNumber(CachedReport.GetMissingCount())));
	Info.ExpireDuration = 3.f;
	FSlateNotificationManager::Get().AddNotification(Info);
}

void SBTZDialogueLocalizationPanel::ExportCsv(const bool bMissingOnly)
{
	const FString Csv = CachedReport.BuildCsv(bMissingOnly);
	const FString FileName = bMissingOnly ? TEXT("DialogueMissingKeys.csv") : TEXT("DialogueLocalization.csv");
	if (!BTZDialogueGraphLocalization::ExportCsvToFile(Csv, FileName))
	{
		return;
	}

	FNotificationInfo Info(FText::Format(
		LOCTEXT("ExportDone", "Exported localization CSV ({0} rows)."),
		FText::AsNumber(bMissingOnly ? CachedReport.GetMissingCount() : CachedReport.Entries.Num())));
	Info.ExpireDuration = 4.f;
	FSlateNotificationManager::Get().AddNotification(Info);
}

TSharedRef<SWidget> SBTZDialogueLocalizationPanel::MakeTablePickerRow(
	const FText& Label,
	UClass* AllowedClass,
	TFunction<FSoftObjectPath()> GetPath,
	TFunction<void(const FAssetData&)> OnAssetChanged)
{
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)
		[
			SNew(SBox)
			.WidthOverride(120.f)
			[
				SNew(STextBlock).Text(Label)
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
		[
			SNew(SObjectPropertyEntryBox)
			.AllowedClass(AllowedClass)
			.AllowClear(true)
			.DisplayUseSelected(true)
			.DisplayBrowse(true)
			.ObjectPath_Lambda([GetPath]()
			{
				return GetPath().ToString();
			})
			.OnObjectChanged_Lambda([OnAssetChanged](const FAssetData& AssetData)
			{
				OnAssetChanged(AssetData);
			})
		];
}

void SBTZDialogueLocalizationPanel::ImportCsv()
{
	FBTZDialogueLocalizationImportResult Result;
	if (!BTZDialogueGraphLocalization::ImportCsvToStringTable(CachedReport, Result))
	{
		if (!Result.ErrorMessage.IsEmpty())
		{
			FNotificationInfo Info(FText::FromString(Result.ErrorMessage));
			Info.ExpireDuration = 4.f;
			FSlateNotificationManager::Get().AddNotification(Info);
		}
		return;
	}

	OnRefreshRequested.ExecuteIfBound();

	FNotificationInfo Info(FText::Format(
		LOCTEXT("ImportDone", "Imported CSV: added {0}, updated {1}, skipped {2}, unknown keys {3}."),
		FText::AsNumber(Result.AddedCount),
		FText::AsNumber(Result.UpdatedCount),
		FText::AsNumber(Result.SkippedCount),
		FText::AsNumber(Result.UnknownKeyCount)));
	Info.ExpireDuration = 5.f;
	FSlateNotificationManager::Get().AddNotification(Info);
}

void SBTZDialogueLocalizationPanel::SyncFallbackToTable()
{
	const EAppReturnType::Type ConfirmResult = FMessageDialog::Open(
		EAppMsgType::YesNo,
		LOCTEXT(
			"SyncFallbackConfirm",
			"Sync Fallback to Table will overwrite source strings in the Dialogue String Table "
			"where they differ from fallback text in the graph.\n\n"
			"This can affect localized content. Continue?"));

	if (ConfirmResult != EAppReturnType::Yes)
	{
		return;
	}

	FBTZDialogueLocalizationStubResult Result;
	if (!BTZDialogueGraphLocalization::SyncChangedFallbackToStringTable(CachedReport, Result))
	{
		if (!Result.ErrorMessage.IsEmpty())
		{
			FNotificationInfo Info(FText::FromString(Result.ErrorMessage));
			Info.ExpireDuration = 4.f;
			FSlateNotificationManager::Get().AddNotification(Info);
		}
		return;
	}

	OnRefreshRequested.ExecuteIfBound();

	if (Result.UpdatedCount == 0)
	{
		FNotificationInfo Info(LOCTEXT("SyncFallbackNone", "No changed fallback text to sync."));
		Info.ExpireDuration = 3.f;
		FSlateNotificationManager::Get().AddNotification(Info);
		return;
	}

	FNotificationInfo Info(FText::Format(
		LOCTEXT("SyncFallbackDone", "Synced {0} fallback text change(s) to String Table."),
		FText::AsNumber(Result.UpdatedCount)));
	Info.ExpireDuration = 4.f;
	FSlateNotificationManager::Get().AddNotification(Info);
}

#undef LOCTEXT_NAMESPACE
