// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Line.h"

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphNarrativeValidation.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphTypes.h"
#include "EdGraph/EdGraphPin.h"

#define LOCTEXT_NAMESPACE "BTZDialogueGraphNode_Line"

UBTZDialogueGraphNode_Line::UBTZDialogueGraphNode_Line()
{
}

void UBTZDialogueGraphNode_Line::AllocateDefaultPins()
{
	CreatePin(EGPD_Input, BTZDialogueGraphPin::Category, BTZDialogueGraphPin::In);
	if (!bEndsDialogue)
	{
		CreatePin(EGPD_Output, BTZDialogueGraphPin::Category, BTZDialogueGraphPin::Out);
	}
}

void UBTZDialogueGraphNode_Line::ReconstructNode()
{
	Modify();

	TArray<UEdGraphPin*> SavedInputLinks;
	if (const UEdGraphPin* InputPin = FindPin(BTZDialogueGraphPin::In, EEdGraphPinDirection::EGPD_Input))
	{
		SavedInputLinks = InputPin->LinkedTo;
	}

	TArray<UEdGraphPin*> SavedOutputLinks;
	if (const UEdGraphPin* OutputPin = FindPin(BTZDialogueGraphPin::Out, EEdGraphPinDirection::EGPD_Output))
	{
		SavedOutputLinks = OutputPin->LinkedTo;
	}

	for (int32 PinIndex = Pins.Num() - 1; PinIndex >= 0; --PinIndex)
	{
		if (UEdGraphPin* Pin = Pins[PinIndex])
		{
			Pin->BreakAllPinLinks();
		}
	}
	Pins.Reset();
	AllocateDefaultPins();

	if (UEdGraphPin* InputPin = FindPin(BTZDialogueGraphPin::In, EEdGraphPinDirection::EGPD_Input))
	{
		for (UEdGraphPin* LinkedOutput : SavedInputLinks)
		{
			if (LinkedOutput && LinkedOutput->Direction == EGPD_Output && !LinkedOutput->IsPendingKill())
			{
				LinkedOutput->MakeLinkTo(InputPin);
			}
		}
	}

	if (UEdGraphPin* OutputPin = FindPin(BTZDialogueGraphPin::Out, EEdGraphPinDirection::EGPD_Output))
	{
		for (UEdGraphPin* LinkedInput : SavedOutputLinks)
		{
			if (LinkedInput && LinkedInput->Direction == EGPD_Input && !LinkedInput->IsPendingKill())
			{
				OutputPin->MakeLinkTo(LinkedInput);
			}
		}
	}
	else
	{
		for (UEdGraphPin* LinkedInput : SavedOutputLinks)
		{
			if (LinkedInput && LinkedInput->Direction == EGPD_Input && !LinkedInput->IsPendingKill())
			{
				LinkedInput->BreakAllPinLinks();
			}
		}
	}
}

void UBTZDialogueGraphNode_Line::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	if (PropertyChangedEvent.GetPropertyName() == GET_MEMBER_NAME_CHECKED(UBTZDialogueGraphNode_Line, bEndsDialogue))
	{
		ReconstructNode();
		if (UEdGraph* Graph = GetGraph())
		{
			Graph->NotifyNodeChanged(this);
		}
	}
}

FText UBTZDialogueGraphNode_Line::GetNodeTitle(const ENodeTitleType::Type TitleType) const
{
	const FString Badge = BTZDialogueGraphNarrativeValidation::BuildConditionEffectBadge(
		EnterConditions.Num(),
		OnEnterEffects.Num());

	if (!NodeId.IsNone())
	{
		if (!LineText.IsEmpty() && TitleType == ENodeTitleType::ListView)
		{
			return FText::FromString(FString::Printf(
				TEXT("%s: %s%s"),
				*NodeId.ToString(),
				*LineText.ToString(),
				*Badge));
		}
		return FText::FromString(NodeId.ToString() + Badge);
	}
	return LOCTEXT("LineDefaultTitle", "Line");
}

FLinearColor UBTZDialogueGraphNode_Line::GetNodeTitleColor() const
{
	FLinearColor ValidationColor;
	if (TryGetValidationTitleColor(ValidationColor))
	{
		return ValidationColor;
	}

	FLinearColor PathColor;
	if (TryGetPathTitleColor(PathColor))
	{
		return PathColor;
	}

	if (SpeakerTag == TEXT("Player"))
	{
		return FLinearColor(0.15f, 0.45f, 0.2f, 1.f);
	}
	return FLinearColor(0.15f, 0.25f, 0.55f, 1.f);
}

FText UBTZDialogueGraphNode_Line::GetTooltipText() const
{
	FString Tooltip;
	if (!LineText.IsEmpty())
	{
		Tooltip = LineText.ToString();
	}
	else
	{
		Tooltip = NodeId.ToString();
	}

	if (EnterConditions.Num() > 0)
	{
		Tooltip += TEXT("\n\nEnter conditions:\n");
		for (int32 Index = 0; Index < EnterConditions.Num(); ++Index)
		{
			Tooltip += FString::Printf(TEXT("%d) %s\n"), Index, *BTZDialogueGraphNarrativeValidation::FormatConditionSummary(EnterConditions[Index]));
		}
	}

	if (OnEnterEffects.Num() > 0)
	{
		Tooltip += TEXT("\nOn enter effects:\n");
		for (int32 Index = 0; Index < OnEnterEffects.Num(); ++Index)
		{
			Tooltip += FString::Printf(TEXT("%d) %s\n"), Index, *BTZDialogueGraphNarrativeValidation::FormatEffectSummary(OnEnterEffects[Index]));
		}
	}

	if (!EditorComment.IsEmpty())
	{
		Tooltip += FString::Printf(TEXT("\nNote: %s"), *EditorComment);
	}

	return FText::FromString(Tooltip);
}

#undef LOCTEXT_NAMESPACE
