// Copyright Epic Games, Inc. All Rights Reserved.



#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Choice.h"



#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphNarrativeValidation.h"

#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphTypes.h"

#include "EdGraph/EdGraphPin.h"



#define LOCTEXT_NAMESPACE "BTZDialogueGraphNode_Choice"



UBTZDialogueGraphNode_Choice::UBTZDialogueGraphNode_Choice()
{
}



FName UBTZDialogueGraphNode_Choice::MakeChoicePinName(const int32 ChoiceIndex)

{

	return *FString::Printf(TEXT("Choice_%d"), ChoiceIndex);

}



int32 UBTZDialogueGraphNode_Choice::ParseChoicePinIndex(const FName& PinName)

{

	const FString PinStr = PinName.ToString();

	if (!PinStr.StartsWith(TEXT("Choice_")))

	{

		return INDEX_NONE;

	}

	const FString IndexStr = PinStr.Mid(7);

	if (IndexStr.IsEmpty())

	{

		return INDEX_NONE;

	}

	return FCString::Atoi(*IndexStr);

}



void UBTZDialogueGraphNode_Choice::AllocateDefaultPins()

{

	CreatePin(EGPD_Input, BTZDialogueGraphPin::Category, BTZDialogueGraphPin::In);



	if (Choices.Num() == 0)

	{

		FBTZDialogueChoice DefaultA;

		DefaultA.ChoiceText = FText::FromString(TEXT("Option A"));

		FBTZDialogueChoice DefaultB;

		DefaultB.ChoiceText = FText::FromString(TEXT("Option B"));

		Choices.Add(DefaultA);

		Choices.Add(DefaultB);

	}



	for (int32 Index = 0; Index < Choices.Num(); ++Index)

	{

		const FName PinName = MakeChoicePinName(Index);

		UEdGraphPin* OutPin = CreatePin(EGPD_Output, BTZDialogueGraphPin::Category, PinName);

		if (OutPin && !Choices[Index].ChoiceText.IsEmpty())

		{

			OutPin->PinFriendlyName = Choices[Index].ChoiceText;

		}

	}

}



void UBTZDialogueGraphNode_Choice::ReconstructNode()

{

	Modify();



	TArray<UEdGraphPin*> SavedInputLinks;

	if (const UEdGraphPin* InputPin = FindPin(BTZDialogueGraphPin::In, EEdGraphPinDirection::EGPD_Input))

	{

		SavedInputLinks = InputPin->LinkedTo;

	}



	TMap<int32, TArray<UEdGraphPin*>> SavedOutputLinks;

	for (UEdGraphPin* Pin : Pins)

	{

		if (!Pin || Pin->Direction != EGPD_Output)

		{

			continue;

		}



		const int32 ChoiceIndex = ParseChoicePinIndex(Pin->PinName);

		if (ChoiceIndex == INDEX_NONE)

		{

			continue;

		}



		SavedOutputLinks.FindOrAdd(ChoiceIndex) = Pin->LinkedTo;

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



	for (UEdGraphPin* Pin : Pins)

	{

		if (!Pin || Pin->Direction != EGPD_Output)

		{

			continue;

		}



		const int32 ChoiceIndex = ParseChoicePinIndex(Pin->PinName);

		if (ChoiceIndex == INDEX_NONE)

		{

			continue;

		}



		if (const TArray<UEdGraphPin*>* OldLinks = SavedOutputLinks.Find(ChoiceIndex))

		{

			for (UEdGraphPin* Linked : *OldLinks)

			{

				if (Linked && Linked->Direction == EGPD_Input && !Linked->IsPendingKill())

				{

					Pin->MakeLinkTo(Linked);

				}

			}

		}

	}

}



void UBTZDialogueGraphNode_Choice::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)

{

	Super::PostEditChangeProperty(PropertyChangedEvent);



	const FProperty* MemberProperty = PropertyChangedEvent.MemberProperty;

	if (!MemberProperty || MemberProperty->GetFName() != GET_MEMBER_NAME_CHECKED(UBTZDialogueGraphNode_Choice, Choices))

	{

		return;

	}



	switch (PropertyChangedEvent.ChangeType)

	{

	case EPropertyChangeType::ArrayAdd:

	case EPropertyChangeType::ArrayRemove:

	case EPropertyChangeType::ArrayClear:

	case EPropertyChangeType::ArrayMove:

		RefreshChoicePins();

		break;

	default:

		SyncChoicePinFriendlyNames();

		if (UEdGraph* Graph = GetGraph())

		{

			Graph->NotifyNodeChanged(this);

		}

		break;

	}

}



void UBTZDialogueGraphNode_Choice::RefreshChoicePins()

{

	ReconstructNode();



	if (UEdGraph* Graph = GetGraph())

	{

		Graph->NotifyNodeChanged(this);

	}

}



void UBTZDialogueGraphNode_Choice::SyncChoicePinFriendlyNames()

{

	for (int32 Index = 0; Index < Choices.Num(); ++Index)

	{

		if (UEdGraphPin* OutPin = FindPin(MakeChoicePinName(Index), EEdGraphPinDirection::EGPD_Output))

		{

			OutPin->PinFriendlyName = Choices[Index].ChoiceText;

		}

	}

}



void UBTZDialogueGraphNode_Choice::SetHighlightedChoiceIndex(const int32 ChoiceIndex)

{

	HighlightedChoiceIndex = ChoiceIndex;

}



void UBTZDialogueGraphNode_Choice::SetPathHighlightedChoiceIndex(const int32 ChoiceIndex)

{

	PathHighlightedChoiceIndex = ChoiceIndex;

}



void UBTZDialogueGraphNode_Choice::ClearPinHighlight()

{

	HighlightedChoiceIndex = INDEX_NONE;

}



void UBTZDialogueGraphNode_Choice::ClearPathHighlight()

{

	Super::ClearPathHighlight();

	PathHighlightedChoiceIndex = INDEX_NONE;

}



FText UBTZDialogueGraphNode_Choice::GetNodeTitle(const ENodeTitleType::Type TitleType) const

{

	int32 TotalEffects = 0;

	for (const FBTZDialogueChoice& Choice : Choices)

	{

		TotalEffects += Choice.OnPickEffects.Num();

	}



	const FString Badge = BTZDialogueGraphNarrativeValidation::BuildConditionEffectBadge(

		BTZDialogueGraphNarrativeValidation::CountChoicesWithConditions(Choices),

		TotalEffects);



	if (!NodeId.IsNone())

	{

		const FString HubSuffix = bIsHubNode ? TEXT(" [Hub]") : FString();

		return FText::FromString(NodeId.ToString() + Badge + HubSuffix);

	}

	return LOCTEXT("ChoiceDefaultTitle", "Choice");

}



FText UBTZDialogueGraphNode_Choice::GetTooltipText() const

{

	FString Tooltip = NodeId.IsNone() ? TEXT("Choice") : NodeId.ToString();

	if (bIsHubNode)

	{

		Tooltip += TEXT(" [Hub]");

	}

	Tooltip += TEXT("\n\nOptions:\n");



	for (int32 ChoiceIndex = 0; ChoiceIndex < Choices.Num(); ++ChoiceIndex)

	{

		const FBTZDialogueChoice& Choice = Choices[ChoiceIndex];

		Tooltip += FString::Printf(TEXT("[%d] %s\n"), ChoiceIndex, *Choice.ChoiceText.ToString());



		for (int32 CondIndex = 0; CondIndex < Choice.ShowConditions.Num(); ++CondIndex)

		{

			Tooltip += FString::Printf(

				TEXT("  if %s\n"),

				*BTZDialogueGraphNarrativeValidation::FormatConditionSummary(Choice.ShowConditions[CondIndex]));

		}



		for (int32 EffectIndex = 0; EffectIndex < Choice.OnPickEffects.Num(); ++EffectIndex)

		{

			Tooltip += FString::Printf(

				TEXT("  -> %s\n"),

				*BTZDialogueGraphNarrativeValidation::FormatEffectSummary(Choice.OnPickEffects[EffectIndex]));

		}

	}



	if (!EditorComment.IsEmpty())

	{

		Tooltip += FString::Printf(TEXT("\nNote: %s"), *EditorComment);

	}



	return FText::FromString(Tooltip);

}



FLinearColor UBTZDialogueGraphNode_Choice::GetNodeTitleColor() const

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



	return FLinearColor(0.45f, 0.3f, 0.1f, 1.f);

}



#undef LOCTEXT_NAMESPACE

