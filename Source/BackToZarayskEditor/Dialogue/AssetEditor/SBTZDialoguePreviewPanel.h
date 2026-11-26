// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphPreview.h"
#include "Widgets/SCompoundWidget.h"

class UBTZDialogueAsset;

DECLARE_DELEGATE_OneParam(FOnBTZDialoguePreviewNodeFocused, FName);
DECLARE_DELEGATE(FOnBTZDialoguePreviewCompileRequested);
DECLARE_DELEGATE(FOnBTZDialoguePreviewStartFromSelectionRequested);

class SBTZDialoguePreviewPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SBTZDialoguePreviewPanel) {}
		SLATE_EVENT(FOnBTZDialoguePreviewNodeFocused, OnNodeFocused)
		SLATE_EVENT(FOnBTZDialoguePreviewCompileRequested, OnCompileRequested)
		SLATE_EVENT(FOnBTZDialoguePreviewStartFromSelectionRequested, OnStartFromSelectionRequested)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void SetDialogueAsset(UBTZDialogueAsset* InAsset);
	void NotifyAssetCompiled();
	bool StartFromResolvedStart();
	bool TryStartFromNode(const FBTZDialogueNodeId& NodeId);
	bool AdvancePreview();

private:
	void RefreshContent();
	void FocusCurrentNode();
	FText GetPhaseText() const;
	FReply HandleAdvance();
	FReply HandleChoice(int32 ChoiceIndex);

	TSharedPtr<class SVerticalBox> ChoiceButtonsBox;
	TSharedPtr<class SVerticalBox> EffectLogBox;
	TSharedPtr<class STextBlock> StatusTextBlock;
	TSharedPtr<class STextBlock> SpeakerTextBlock;
	TSharedPtr<class STextBlock> LineTextBlock;
	TSharedPtr<class STextBlock> MetaTextBlock;

	FOnBTZDialoguePreviewNodeFocused OnNodeFocused;
	FOnBTZDialoguePreviewCompileRequested OnCompileRequested;
	FOnBTZDialoguePreviewStartFromSelectionRequested OnStartFromSelectionRequested;
	TObjectPtr<UBTZDialogueAsset> DialogueAsset = nullptr;
	FBTZDialoguePreviewSimulator Simulator;
};
