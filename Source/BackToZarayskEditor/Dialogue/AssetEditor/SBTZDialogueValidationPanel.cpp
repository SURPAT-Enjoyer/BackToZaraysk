// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/AssetEditor/SBTZDialogueValidationPanel.h"

#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SBTZDialogueValidationPanel"

void SBTZDialogueValidationPanel::Construct(const FArguments& InArgs)
{
	OnRefreshRequested = InArgs._OnRefreshRequested;
	OnIssueFocused = InArgs._OnIssueFocused;

	auto MakeFilterButton = [this](const EIssueFilter Filter)
	{
		return SNew(SCheckBox)
			.Style(FAppStyle::Get(), "RadioButton")
			.IsChecked_Lambda([this, Filter]() { return ActiveFilter == Filter ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([this, Filter](const ECheckBoxState State)
			{
				if (State == ECheckBoxState::Checked)
				{
					ActiveFilter = Filter;
					RebuildMessageList();
				}
			})
			[
				SNew(STextBlock).Text(GetFilterLabel(Filter))
			];
	};

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text_Lambda([this]()
				{
					if (CachedResult.HasErrors())
					{
						return FText::Format(
							LOCTEXT("SummaryErrors", "{0} errors, {1} warnings"),
							FText::AsNumber(CachedResult.GetErrorCount()),
							FText::AsNumber(CachedResult.GetWarningCount()));
					}
					if (CachedResult.HasWarnings())
					{
						return FText::Format(
							LOCTEXT("SummaryWarnings", "{0} warnings"),
							FText::AsNumber(CachedResult.GetWarningCount()));
					}
					return LOCTEXT("SummaryOk", "No issues found");
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)
			[
				SNew(SButton)
				.Text(LOCTEXT("Refresh", "Refresh"))
				.OnClicked_Lambda([this]()
				{
					OnRefreshRequested.ExecuteIfBound();
					return FReply::Handled();
				})
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f) [ MakeFilterButton(EIssueFilter::All) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f) [ MakeFilterButton(EIssueFilter::Errors) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f) [ MakeFilterButton(EIssueFilter::Warnings) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f) [ MakeFilterButton(EIssueFilter::Localization) ]
			+ SHorizontalBox::Slot().AutoWidth() [ MakeFilterButton(EIssueFilter::Narrative) ]
		]
		+ SVerticalBox::Slot().FillHeight(1.f).Padding(4.f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				SAssignNew(MessageListBox, SVerticalBox)
			]
		]
	];
}

void SBTZDialogueValidationPanel::SetValidationResult(const FBTZDialogueGraphValidationResult& InResult)
{
	CachedResult = InResult;
	RebuildMessageList();
}

bool SBTZDialogueValidationPanel::PassesFilter(const FBTZDialogueGraphValidationIssue& Issue) const
{
	switch (ActiveFilter)
	{
	case EIssueFilter::All:
		return true;
	case EIssueFilter::Errors:
		return Issue.Severity == EBTZDialogueGraphIssueSeverity::Error;
	case EIssueFilter::Warnings:
		return Issue.Severity == EBTZDialogueGraphIssueSeverity::Warning;
	case EIssueFilter::Localization:
		return Issue.Category == EBTZDialogueGraphIssueCategory::Localization
			|| Issue.Category == EBTZDialogueGraphIssueCategory::Audio
			|| Issue.Category == EBTZDialogueGraphIssueCategory::Gesture;
	case EIssueFilter::Narrative:
		return Issue.Category == EBTZDialogueGraphIssueCategory::Narrative;
	default:
		return true;
	}
}

FText SBTZDialogueValidationPanel::GetFilterLabel(const EIssueFilter Filter) const
{
	switch (Filter)
	{
	case EIssueFilter::All: return LOCTEXT("FilterAll", "All");
	case EIssueFilter::Errors: return LOCTEXT("FilterErrors", "Errors");
	case EIssueFilter::Warnings: return LOCTEXT("FilterWarnings", "Warnings");
	case EIssueFilter::Localization: return LOCTEXT("FilterContent", "Content");
	case EIssueFilter::Narrative: return LOCTEXT("FilterNarrative", "Narrative");
	default: return FText::GetEmpty();
	}
}

void SBTZDialogueValidationPanel::RebuildMessageList()
{
	if (!MessageListBox.IsValid())
	{
		return;
	}

	MessageListBox->ClearChildren();

	int32 VisibleCount = 0;
	for (const FBTZDialogueGraphValidationIssue& Issue : CachedResult.Issues)
	{
		if (!PassesFilter(Issue))
		{
			continue;
		}
		++VisibleCount;

		const bool bIsError = Issue.Severity == EBTZDialogueGraphIssueSeverity::Error;
		const FLinearColor Color = bIsError
			? FLinearColor(1.f, 0.35f, 0.35f, 1.f)
			: FLinearColor(1.f, 0.85f, 0.3f, 1.f);
		const FText Prefix = bIsError ? LOCTEXT("ErrorPrefix", "Error:") : LOCTEXT("WarningPrefix", "Warning:");
		const FText MessageText = FText::Format(FText::FromString(TEXT("{0} {1}")), Prefix, FText::FromString(Issue.Message));

		if (Issue.CanFocusGraphNode())
		{
			const FBTZDialogueGraphValidationIssue IssueCopy = Issue;
			MessageListBox->AddSlot().AutoHeight().Padding(0.f, 2.f)
			[
				SNew(SButton)
				.ButtonStyle(FAppStyle::Get(), "SimpleButton")
				.ContentPadding(FMargin(4.f, 2.f))
				.OnClicked_Lambda([this, IssueCopy]()
				{
					OnIssueFocused.ExecuteIfBound(IssueCopy);
					return FReply::Handled();
				})
				[
					SNew(STextBlock)
					.AutoWrapText(true)
					.ColorAndOpacity(Color)
					.Text(MessageText)
				]
			];
		}
		else
		{
			MessageListBox->AddSlot().AutoHeight().Padding(0.f, 2.f)
			[
				SNew(STextBlock)
				.AutoWrapText(true)
				.ColorAndOpacity(Color)
				.Text(MessageText)
			];
		}
	}

	if (VisibleCount == 0)
	{
		MessageListBox->AddSlot().AutoHeight()
		[
			SNew(STextBlock)
			.Text(ActiveFilter == EIssueFilter::All
				? LOCTEXT("AllGood", "Graph structure and content look good.")
				: LOCTEXT("NoFilteredIssues", "No issues for the selected filter."))
			.ColorAndOpacity(FLinearColor(0.5f, 0.8f, 0.5f))
		];
	}
}

#undef LOCTEXT_NAMESPACE
