// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Start.h"

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphNarrativeValidation.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphTypes.h"
#include "EdGraph/EdGraphPin.h"

#define LOCTEXT_NAMESPACE "BTZDialogueGraphNode_Start"

UBTZDialogueGraphNode_Start::UBTZDialogueGraphNode_Start()
{
	NodeId = TEXT("Start");
}

void UBTZDialogueGraphNode_Start::AllocateDefaultPins()
{
	CreatePin(EGPD_Output, BTZDialogueGraphPin::Category, BTZDialogueGraphPin::Out);
}

FText UBTZDialogueGraphNode_Start::GetNodeTitle(const ENodeTitleType::Type TitleType) const
{
	const FString Badge = BTZDialogueGraphNarrativeValidation::BuildConditionEffectBadge(Conditions.Num(), 0);
	return FText::FromString(FString::Printf(TEXT("Start (P=%d)%s"), Priority, *Badge));
}

FText UBTZDialogueGraphNode_Start::GetTooltipText() const
{
	if (Conditions.Num() == 0)
	{
		return LOCTEXT("StartTooltipEmpty", "Start node with no entry conditions.");
	}

	FString Tooltip = TEXT("Start conditions:\n");
	for (int32 Index = 0; Index < Conditions.Num(); ++Index)
	{
		Tooltip += FString::Printf(TEXT("%d) %s\n"), Index, *BTZDialogueGraphNarrativeValidation::FormatConditionSummary(Conditions[Index]));
	}

	if (!EditorComment.IsEmpty())
	{
		Tooltip += FString::Printf(TEXT("\nNote: %s"), *EditorComment);
	}

	return FText::FromString(Tooltip);
}

FLinearColor UBTZDialogueGraphNode_Start::GetNodeTitleColor() const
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

	return FLinearColor(0.1f, 0.55f, 0.2f, 1.f);
}

#undef LOCTEXT_NAMESPACE
