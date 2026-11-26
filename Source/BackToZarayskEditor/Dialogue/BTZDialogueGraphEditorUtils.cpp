// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphEditorUtils.h"

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphCompiler.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphValidator.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraph.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Choice.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Line.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Start.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphSchema.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphTypes.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphKeyGeneration.h"

#include "Framework/Notifications/NotificationManager.h"
#include "Styling/AppStyle.h"
#include "Widgets/Notifications/SNotificationList.h"

UBTZDialogueGraph* BTZDialogueGraphEditorUtils::EnsureEditorGraph(UBTZDialogueAsset* Asset)
{
	if (!Asset)
	{
		return nullptr;
	}

	if (UBTZDialogueGraph* Existing = Cast<UBTZDialogueGraph>(Asset->EditorGraph))
	{
		if (!Existing->Schema)
		{
			Existing->Schema = UBTZDialogueGraphSchema::StaticClass();
		}
		EnsureGraphNodesHavePins(Existing);
		return Existing;
	}

	UBTZDialogueGraph* Graph = NewObject<UBTZDialogueGraph>(Asset, NAME_None, RF_Transactional);
	Graph->Schema = UBTZDialogueGraphSchema::StaticClass();
	Asset->EditorGraph = Graph;
	Graph->OnCreated();
	EnsureGraphNodesHavePins(Graph);
	return Graph;
}

void BTZDialogueGraphEditorUtils::EnsureGraphNodesHavePins(UBTZDialogueGraph* Graph)
{
	if (!Graph)
	{
		return;
	}

	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (!Node->NodeGuid.IsValid())
		{
			Node->Modify();
			Node->CreateNewGuid();
		}

		if (UBTZDialogueGraphNode_Start* StartNode = Cast<UBTZDialogueGraphNode_Start>(Node))
		{
			if (StartNode->Pins.Num() == 0)
			{
				StartNode->AllocateDefaultPins();
			}
			continue;
		}

		if (UBTZDialogueGraphNode_Line* LineNode = Cast<UBTZDialogueGraphNode_Line>(Node))
		{
			const bool bHasInputPin = LineNode->FindPin(BTZDialogueGraphPin::In, EEdGraphPinDirection::EGPD_Input) != nullptr;
			const bool bHasOutputPin = LineNode->FindPin(BTZDialogueGraphPin::Out, EEdGraphPinDirection::EGPD_Output) != nullptr;
			const bool bShouldHaveOutputPin = !LineNode->bEndsDialogue;
			const bool bPinMismatch = bHasOutputPin != bShouldHaveOutputPin;

			if (LineNode->Pins.Num() == 0)
			{
				LineNode->AllocateDefaultPins();
			}
			else if (!bHasInputPin || bPinMismatch)
			{
				LineNode->ReconstructNode();
			}
			continue;
		}

		if (UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(Node))
		{
			int32 OutputPinCount = 0;
			for (const UEdGraphPin* Pin : ChoiceNode->Pins)
			{
				if (Pin && Pin->Direction == EGPD_Output)
				{
					++OutputPinCount;
				}
			}

			const bool bMissingInput = ChoiceNode->FindPin(BTZDialogueGraphPin::In, EEdGraphPinDirection::EGPD_Input) == nullptr;
			if (ChoiceNode->Pins.Num() == 0 || bMissingInput || OutputPinCount != ChoiceNode->Choices.Num())
			{
				ChoiceNode->RefreshChoicePins();
			}
		}
	}
}

void BTZDialogueGraphEditorUtils::CreateDefaultGraph(UBTZDialogueAsset* Asset)
{
	UBTZDialogueGraph* Graph = EnsureEditorGraph(Asset);
	if (!Graph || Graph->Nodes.Num() > 0)
	{
		return;
	}

	UBTZDialogueGraphNode_Start* Start = UBTZDialogueGraphSchema::SpawnStartNode(Graph, FVector2D(0.f, 0.f));
	UBTZDialogueGraphNode_Line* Intro = UBTZDialogueGraphSchema::SpawnLineNode(Graph, FVector2D(280.f, 0.f));
	Intro->NodeId = TEXT("intro");
	Intro->LineText = FText::FromString(TEXT("..."));

	UBTZDialogueGraphNode_Choice* Choice = UBTZDialogueGraphSchema::SpawnChoiceNode(Graph, FVector2D(560.f, 0.f));
	Choice->NodeId = TEXT("choice_1");

	if (Start && Intro)
	{
		if (UEdGraphPin* StartOut = Start->FindPin(BTZDialogueGraphPin::Out, EEdGraphPinDirection::EGPD_Output))
		{
			if (UEdGraphPin* IntroIn = Intro->FindPin(BTZDialogueGraphPin::In, EEdGraphPinDirection::EGPD_Input))
			{
				StartOut->MakeLinkTo(IntroIn);
			}
		}
	}
	if (Intro && Choice)
	{
		if (UEdGraphPin* IntroOut = Intro->FindPin(BTZDialogueGraphPin::Out, EEdGraphPinDirection::EGPD_Output))
		{
			if (UEdGraphPin* ChoiceIn = Choice->FindPin(BTZDialogueGraphPin::In, EEdGraphPinDirection::EGPD_Input))
			{
				IntroOut->MakeLinkTo(ChoiceIn);
			}
		}
	}

	Graph->NotifyGraphChanged();
	Asset->MarkPackageDirty();

	FBTZDialogueKeyAssignResult KeyResult;
	BTZDialogueGraphKeyGeneration::AssignMissingLocalizationKeys(Asset, Graph, KeyResult);
}

bool BTZDialogueGraphEditorUtils::TryCompileAsset(UBTZDialogueAsset* Asset, FBTZDialogueGraphValidationResult* OutResult)
{
	FBTZDialogueGraphValidationResult LocalResult;
	FBTZDialogueGraphValidationResult& Result = OutResult ? *OutResult : LocalResult;
	return BTZDialogueGraphCompiler::Compile(Asset, Result);
}

bool BTZDialogueGraphEditorUtils::TryRebuildFromFlat(UBTZDialogueAsset* Asset, FBTZDialogueGraphValidationResult* OutResult)
{
	FBTZDialogueGraphValidationResult LocalResult;
	FBTZDialogueGraphValidationResult& Result = OutResult ? *OutResult : LocalResult;
	return BTZDialogueGraphCompiler::RebuildGraphFromFlat(Asset, Result);
}

bool BTZDialogueGraphEditorUtils::CanSaveDialogueAsset(const UBTZDialogueAsset* Asset, FBTZDialogueGraphValidationResult& OutResult)
{
	OutResult.Reset();

	if (!Asset || !Asset->EditorGraph)
	{
		return true;
	}

	const UBTZDialogueGraph* Graph = Cast<UBTZDialogueGraph>(Asset->EditorGraph);
	if (!Graph)
	{
		return true;
	}

	BTZDialogueGraphValidator::ValidateAll(Graph, OutResult, true, true);
	return !OutResult.HasErrors();
}

void BTZDialogueGraphEditorUtils::ShowValidationFeedback(const FText& Title, const FBTZDialogueGraphValidationResult& Result)
{
	for (const FBTZDialogueGraphValidationIssue& Issue : Result.Issues)
	{
		if (Issue.Severity == EBTZDialogueGraphIssueSeverity::Error)
		{
			UE_LOG(LogTemp, Error, TEXT("%s: %s"), *Title.ToString(), *Issue.Message);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("%s: %s"), *Title.ToString(), *Issue.Message);
		}
	}

	FNotificationInfo Info(Title);
	Info.ExpireDuration = 5.f;
	if (Result.HasErrors())
	{
		Info.Text = FText::Format(
			NSLOCTEXT("BTZDialogueEditor", "CompileFailed", "Compile failed ({0} errors, {1} warnings). See Output Log."),
			FText::AsNumber(Result.GetErrorCount()),
			FText::AsNumber(Result.GetWarningCount()));
		Info.Image = FAppStyle::GetBrush(TEXT("Icons.Error"));
	}
	else if (Result.HasWarnings())
	{
		Info.Text = FText::Format(
			NSLOCTEXT("BTZDialogueEditor", "CompileWarnings", "Compiled with {0} warnings. See Output Log."),
			FText::AsNumber(Result.GetWarningCount()));
		Info.Image = FAppStyle::GetBrush(TEXT("Icons.Warning"));
	}
	else
	{
		Info.Text = NSLOCTEXT("BTZDialogueEditor", "CompileSuccess", "Dialogue graph compiled successfully.");
		Info.Image = FAppStyle::GetBrush(TEXT("Icons.Success"));
	}

	FSlateNotificationManager::Get().AddNotification(Info);
}

void BTZDialogueGraphEditorUtils::ApplyValidationHighlights(
	UBTZDialogueGraph* Graph,
	const FBTZDialogueGraphValidationResult& Result,
	const bool bHighlightWarnings)
{
	if (!Graph)
	{
		return;
	}

	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (UBTZDialogueGraphNode* DialogueNode = Cast<UBTZDialogueGraphNode>(Node))
		{
			DialogueNode->ClearValidationHighlight();
		}
	}

	for (const FBTZDialogueGraphValidationIssue& Issue : Result.Issues)
	{
		if (!bHighlightWarnings && Issue.Severity != EBTZDialogueGraphIssueSeverity::Error)
		{
			continue;
		}

		if (UBTZDialogueGraphNode* DialogueNode = Cast<UBTZDialogueGraphNode>(Issue.GraphNode.Get()))
		{
			DialogueNode->ApplyValidationHighlight(Issue.Severity);
		}
	}
}
