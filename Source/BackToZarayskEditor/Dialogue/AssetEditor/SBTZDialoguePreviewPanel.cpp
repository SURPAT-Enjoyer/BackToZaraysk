// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/AssetEditor/SBTZDialoguePreviewPanel.h"

#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Start.h"

#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SBTZDialoguePreviewPanel"

void SBTZDialoguePreviewPanel::Construct(const FArguments& InArgs)
{
	OnNodeFocused = InArgs._OnNodeFocused;
	OnCompileRequested = InArgs._OnCompileRequested;
	OnStartFromSelectionRequested = InArgs._OnStartFromSelectionRequested;

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(SButton)
				.Text(LOCTEXT("Start", "Start"))
				.ToolTipText(LOCTEXT("StartTooltip", "Start preview from highest-priority Start node"))
				.OnClicked_Lambda([this]()
				{
					StartFromResolvedStart();
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(SButton)
				.Text(LOCTEXT("StartSelection", "From Selection"))
				.ToolTipText(LOCTEXT("StartSelectionTooltip", "Start preview from the selected graph node"))
				.OnClicked_Lambda([this]()
				{
					OnStartFromSelectionRequested.ExecuteIfBound();
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(SButton)
				.Text(LOCTEXT("Restart", "Restart"))
				.OnClicked_Lambda([this]()
				{
					StartFromResolvedStart();
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(SButton)
				.Text(LOCTEXT("Advance", "Advance"))
				.OnClicked(FOnClicked::CreateSP(this, &SBTZDialoguePreviewPanel::HandleAdvance))
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(SButton)
				.Text(LOCTEXT("Stop", "Stop"))
				.OnClicked_Lambda([this]()
				{
					Simulator.Stop();
					RefreshContent();
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
			[
				SNew(SButton)
				.Text(LOCTEXT("Compile", "Compile"))
				.ToolTipText(LOCTEXT("CompileTooltip", "Compile graph (F7) and refresh preview"))
				.OnClicked_Lambda([this]()
				{
					OnCompileRequested.ExecuteIfBound();
					return FReply::Handled();
				})
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)
			[
				SNew(SCheckBox)
				.IsChecked_Lambda([this]()
				{
					return Simulator.GetNarrativeState().bAssumeWorldConditionsPass
						? ECheckBoxState::Checked
						: ECheckBoxState::Unchecked;
				})
				.OnCheckStateChanged_Lambda([this](const ECheckBoxState State)
				{
					Simulator.GetMutableNarrativeState().bAssumeWorldConditionsPass = State == ECheckBoxState::Checked;
				})
				[
					SNew(STextBlock).Text(LOCTEXT("AssumeWorld", "Assume world conditions pass"))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SButton)
				.Text(LOCTEXT("ResetState", "Reset Narrative State"))
				.OnClicked_Lambda([this]()
				{
					Simulator.ResetNarrativeState();
					RefreshContent();
					return FReply::Handled();
				})
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f)
		[
			SAssignNew(StatusTextBlock, STextBlock)
			.AutoWrapText(true)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
		[
			SNew(SBorder)
			.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
			.Padding(8.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SAssignNew(SpeakerTextBlock, STextBlock)
					.Font(FAppStyle::GetFontStyle("DetailsView.CategoryFontStyle"))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
				[
					SAssignNew(LineTextBlock, STextBlock)
					.AutoWrapText(true)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
				[
					SAssignNew(MetaTextBlock, STextBlock)
					.ColorAndOpacity(FSlateColor::UseSubduedForeground())
					.AutoWrapText(true)
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f)
		[
			SAssignNew(ChoiceButtonsBox, SVerticalBox)
		]
		+ SVerticalBox::Slot().FillHeight(1.f).Padding(4.f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				SAssignNew(EffectLogBox, SVerticalBox)
			]
		]
	];

	RefreshContent();
}

void SBTZDialoguePreviewPanel::SetDialogueAsset(UBTZDialogueAsset* InAsset)
{
	DialogueAsset = InAsset;
	RefreshContent();
}

void SBTZDialoguePreviewPanel::NotifyAssetCompiled()
{
	RefreshContent();
}

bool SBTZDialoguePreviewPanel::StartFromResolvedStart()
{
	if (!DialogueAsset)
	{
		RefreshContent();
		return false;
	}

	const bool bStarted = Simulator.StartFromResolvedStart(DialogueAsset);
	RefreshContent();
	if (bStarted)
	{
		FocusCurrentNode();
	}
	return bStarted;
}

bool SBTZDialoguePreviewPanel::TryStartFromNode(const FBTZDialogueNodeId& NodeId)
{
	if (!DialogueAsset)
	{
		RefreshContent();
		return false;
	}

	const bool bStarted = Simulator.StartFromNode(DialogueAsset, NodeId);
	RefreshContent();
	if (bStarted)
	{
		FocusCurrentNode();
	}
	return bStarted;
}

void SBTZDialoguePreviewPanel::FocusCurrentNode()
{
	const FBTZDialogueNodeId CurrentId = Simulator.GetCurrentNodeId();
	if (CurrentId.IsValid())
	{
		OnNodeFocused.ExecuteIfBound(CurrentId.Value);
	}
}

FText SBTZDialoguePreviewPanel::GetPhaseText() const
{
	switch (Simulator.GetPhase())
	{
	case EBTZDialoguePhase::Line:
		return LOCTEXT("PhaseLine", "Line");
	case EBTZDialoguePhase::Choice:
		return LOCTEXT("PhaseChoice", "Choice");
	case EBTZDialoguePhase::Ended:
		return LOCTEXT("PhaseEnded", "Ended");
	default:
		return LOCTEXT("PhaseNone", "Idle");
	}
}

FReply SBTZDialoguePreviewPanel::HandleAdvance()
{
	return AdvancePreview() ? FReply::Handled() : FReply::Handled();
}

bool SBTZDialoguePreviewPanel::AdvancePreview()
{
	if (Simulator.AdvanceLine())
	{
		RefreshContent();
		FocusCurrentNode();
		return true;
	}
	return false;
}

FReply SBTZDialoguePreviewPanel::HandleChoice(const int32 ChoiceIndex)
{
	if (Simulator.SubmitChoice(ChoiceIndex))
	{
		RefreshContent();
		FocusCurrentNode();
	}
	return FReply::Handled();
}

void SBTZDialoguePreviewPanel::RefreshContent()
{
	FString ReadyReason;
	const bool bReady = DialogueAsset && Simulator.IsCompiledAssetReady(DialogueAsset, ReadyReason);

	if (StatusTextBlock.IsValid())
	{
		if (!DialogueAsset)
		{
			StatusTextBlock->SetText(LOCTEXT("NoAssetStatus", "No dialogue asset loaded."));
		}
		else if (!bReady)
		{
			StatusTextBlock->SetText(FText::FromString(ReadyReason));
		}
		else
		{
			const FBTZDialogueNodeId CurrentId = Simulator.GetCurrentNodeId();
			StatusTextBlock->SetText(FText::Format(
				LOCTEXT("RunningStatus", "{0} | Node: {1} | {2}"),
				GetPhaseText(),
				CurrentId.IsValid() ? FText::FromName(CurrentId.Value) : LOCTEXT("NoNode", "(none)"),
				FText::FromString(Simulator.GetStatusMessage())));
		}
	}

	const FBTZDialogueClientView& View = Simulator.GetView();

	if (SpeakerTextBlock.IsValid())
	{
		SpeakerTextBlock->SetText(View.bSessionActive ? View.SpeakerName : FText::GetEmpty());
	}

	if (LineTextBlock.IsValid())
	{
		LineTextBlock->SetText(View.bSessionActive ? View.LineText : FText::GetEmpty());
	}

	if (MetaTextBlock.IsValid())
	{
		if (View.bSessionActive && !View.CurrentLineId.IsNone())
		{
			MetaTextBlock->SetText(FText::Format(
				LOCTEXT("LineMeta", "LineId: {0} | Min display: {1}s"),
				FText::FromName(View.CurrentLineId),
				FText::AsNumber(View.MinDisplayDurationSec)));
		}
		else
		{
			MetaTextBlock->SetText(FText::GetEmpty());
		}
	}

	if (ChoiceButtonsBox.IsValid())
	{
		ChoiceButtonsBox->ClearChildren();

		if (View.bSessionActive && View.bIsChoiceNode)
		{
			for (int32 Index = 0; Index < View.ChoiceTexts.Num(); ++Index)
			{
				const int32 ChoiceIndex = Index;
				ChoiceButtonsBox->AddSlot().AutoHeight().Padding(0.f, 2.f)
				[
					SNew(SButton)
					.HAlign(HAlign_Left)
					.Text(FText::Format(LOCTEXT("ChoiceFormat", "{0}. {1}"), FText::AsNumber(Index + 1), View.ChoiceTexts[Index]))
					.OnClicked_Lambda([this, ChoiceIndex]()
					{
						return HandleChoice(ChoiceIndex);
					})
				];
			}
		}
	}

	if (EffectLogBox.IsValid())
	{
		EffectLogBox->ClearChildren();

		const TArray<FString>& Log = Simulator.GetEffectLog();
		if (Log.Num() == 0)
		{
			EffectLogBox->AddSlot().AutoHeight()
			[
				SNew(STextBlock)
				.Text(LOCTEXT("EmptyLog", "Effect log is empty."))
				.ColorAndOpacity(FSlateColor::UseSubduedForeground())
			];
		}
		else
		{
			for (const FString& Line : Log)
			{
				EffectLogBox->AddSlot().AutoHeight().Padding(0.f, 1.f)
				[
					SNew(STextBlock).Text(FText::FromString(Line)).AutoWrapText(true)
				];
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
