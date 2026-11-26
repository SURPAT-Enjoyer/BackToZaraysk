// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphValidator.h"
#include "Widgets/SCompoundWidget.h"

DECLARE_DELEGATE_OneParam(FOnBTZDialogueValidationIssueFocused, const FBTZDialogueGraphValidationIssue&);

class SBTZDialogueValidationPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SBTZDialogueValidationPanel) {}
		SLATE_EVENT(FSimpleDelegate, OnRefreshRequested)
		SLATE_EVENT(FOnBTZDialogueValidationIssueFocused, OnIssueFocused)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void SetValidationResult(const FBTZDialogueGraphValidationResult& InResult);

private:
	enum class EIssueFilter : uint8
	{
		All,
		Errors,
		Warnings,
		Localization,
		Narrative
	};

	void RebuildMessageList();
	bool PassesFilter(const FBTZDialogueGraphValidationIssue& Issue) const;
	FText GetFilterLabel(EIssueFilter Filter) const;

	TSharedPtr<class SVerticalBox> MessageListBox;
	FSimpleDelegate OnRefreshRequested;
	FOnBTZDialogueValidationIssueFocused OnIssueFocused;
	FBTZDialogueGraphValidationResult CachedResult;
	EIssueFilter ActiveFilter = EIssueFilter::All;
};
