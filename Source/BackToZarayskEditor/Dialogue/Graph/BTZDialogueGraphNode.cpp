// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode.h"

void UBTZDialogueGraphNode::ClearValidationHighlight()
{
	bHasValidationError = false;
	bHasValidationWarning = false;
}

void UBTZDialogueGraphNode::ApplyValidationHighlight(const EBTZDialogueGraphIssueSeverity Severity)
{
	if (Severity == EBTZDialogueGraphIssueSeverity::Error)
	{
		bHasValidationError = true;
	}
	else if (!bHasValidationError)
	{
		bHasValidationWarning = true;
	}
}

void UBTZDialogueGraphNode::ClearPathHighlight()
{
	bHighlightedOnPath = false;
}

void UBTZDialogueGraphNode::SetPathHighlight(const bool bHighlight)
{
	bHighlightedOnPath = bHighlight;
}

bool UBTZDialogueGraphNode::TryGetValidationTitleColor(FLinearColor& OutColor) const
{
	if (bHasValidationError)
	{
		OutColor = FLinearColor(0.75f, 0.12f, 0.12f, 1.f);
		return true;
	}
	if (bHasValidationWarning)
	{
		OutColor = FLinearColor(0.75f, 0.5f, 0.05f, 1.f);
		return true;
	}
	return false;
}

bool UBTZDialogueGraphNode::TryGetPathTitleColor(FLinearColor& OutColor) const
{
	if (bHighlightedOnPath)
	{
		OutColor = FLinearColor(0.15f, 0.55f, 0.95f, 1.f);
		return true;
	}
	return false;
}

UBTZDialogueGraphNode::UBTZDialogueGraphNode()
{
	bCanRenameNode = true;
}

FText UBTZDialogueGraphNode::GetNodeTitle(const ENodeTitleType::Type TitleType) const
{
	if (!NodeId.IsNone())
	{
		return FText::FromName(NodeId);
	}
	return GetClass()->GetDisplayNameText();
}

FLinearColor UBTZDialogueGraphNode::GetNodeTitleColor() const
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

	return FLinearColor(0.35f, 0.35f, 0.35f, 1.f);
}

FText UBTZDialogueGraphNode::GetTooltipText() const
{
	if (!EditorComment.IsEmpty())
	{
		return FText::FromString(EditorComment);
	}
	return GetClass()->GetDisplayNameText();
}
