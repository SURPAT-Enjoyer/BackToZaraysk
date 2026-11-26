// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Quest/AssetEditor/SBTZQuestValidationPanel.h"

#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SBTZQuestValidationPanel"

void SBTZQuestValidationPanel::Construct(const FArguments& InArgs)
{
	OnRefreshRequested = InArgs._OnRefreshRequested;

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
			+ SHorizontalBox::Slot().AutoWidth() [ MakeFilterButton(EIssueFilter::Warnings) ]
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

void SBTZQuestValidationPanel::SetValidationResult(const FBTZQuestValidationResult& InResult)
{
	CachedResult = InResult;
	RebuildMessageList();
}

bool SBTZQuestValidationPanel::PassesFilter(const FBTZQuestValidationIssue& Issue) const
{
	switch (ActiveFilter)
	{
	case EIssueFilter::All:
		return true;
	case EIssueFilter::Errors:
		return Issue.Severity == EBTZQuestIssueSeverity::Error;
	case EIssueFilter::Warnings:
		return Issue.Severity == EBTZQuestIssueSeverity::Warning;
	default:
		return true;
	}
}

FText SBTZQuestValidationPanel::GetFilterLabel(const EIssueFilter Filter) const
{
	switch (Filter)
	{
	case EIssueFilter::Errors:
		return LOCTEXT("FilterErrors", "Errors");
	case EIssueFilter::Warnings:
		return LOCTEXT("FilterWarnings", "Warnings");
	default:
		return LOCTEXT("FilterAll", "All");
	}
}

void SBTZQuestValidationPanel::RebuildMessageList()
{
	if (!MessageListBox.IsValid())
	{
		return;
	}

	MessageListBox->ClearChildren();
	for (const FBTZQuestValidationIssue& Issue : CachedResult.Issues)
	{
		if (!PassesFilter(Issue))
		{
			continue;
		}

		const FLinearColor Color = Issue.Severity == EBTZQuestIssueSeverity::Error
			? FLinearColor(1.f, 0.35f, 0.35f)
			: FLinearColor(1.f, 0.85f, 0.35f);

		MessageListBox->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(STextBlock)
			.ColorAndOpacity(Color)
			.AutoWrapText(true)
			.Text(FText::FromString(Issue.Message))
		];
	}

	if (MessageListBox->NumSlots() == 0)
	{
		MessageListBox->AddSlot().AutoHeight()
		[
			SNew(STextBlock).Text(LOCTEXT("Empty", "No issues in this filter."))
		];
	}
}

#undef LOCTEXT_NAMESPACE
