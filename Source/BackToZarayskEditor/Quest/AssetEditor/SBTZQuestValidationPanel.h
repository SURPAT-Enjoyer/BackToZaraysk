// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BackToZarayskEditor/Quest/BTZQuestValidator.h"
#include "Widgets/SCompoundWidget.h"

class SBTZQuestValidationPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SBTZQuestValidationPanel) {}
		SLATE_EVENT(FSimpleDelegate, OnRefreshRequested)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void SetValidationResult(const FBTZQuestValidationResult& InResult);

private:
	enum class EIssueFilter : uint8
	{
		All,
		Errors,
		Warnings
	};

	void RebuildMessageList();
	bool PassesFilter(const FBTZQuestValidationIssue& Issue) const;
	FText GetFilterLabel(EIssueFilter Filter) const;

	TSharedPtr<class SVerticalBox> MessageListBox;
	FSimpleDelegate OnRefreshRequested;
	FBTZQuestValidationResult CachedResult;
	EIssueFilter ActiveFilter = EIssueFilter::All;
};
