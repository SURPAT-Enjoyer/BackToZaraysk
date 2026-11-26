// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BackToZarayskEditor/Quest/BTZQuestEditorUtils.h"
#include "Widgets/SCompoundWidget.h"

class SBTZQuestReferencesPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SBTZQuestReferencesPanel) {}
		SLATE_EVENT(FSimpleDelegate, OnRefreshRequested)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void SetReferences(const TArray<FBTZQuestReferenceHit>& InHits);

private:
	void RebuildList();

	TSharedPtr<class SVerticalBox> ListBox;
	FSimpleDelegate OnRefreshRequested;
	TArray<FBTZQuestReferenceHit> CachedHits;
};
