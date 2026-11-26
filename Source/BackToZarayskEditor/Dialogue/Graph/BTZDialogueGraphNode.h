// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "EdGraph/EdGraphNode.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphTypes.h"
#include "BTZDialogueGraphNode.generated.h"

UCLASS(Abstract)
class BACKTOZARAYSKEDITOR_API UBTZDialogueGraphNode : public UEdGraphNode
{
	GENERATED_BODY()

public:
	UBTZDialogueGraphNode();

	virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
	virtual FLinearColor GetNodeTitleColor() const override;
	virtual FText GetTooltipText() const override;

	/** Runtime node id (compiled into FBTZDialogueNodeId). */
	UPROPERTY(EditAnywhere, Category = "Dialogue")
	FName NodeId;

	/** Editor-only note; not compiled into runtime data. */
	UPROPERTY(EditAnywhere, Category = "Dialogue|Editor", meta = (MultiLine = true))
	FString EditorComment;

	/** Transient validation overlay from graph editor. */
	UPROPERTY(Transient)
	bool bHasValidationError = false;

	UPROPERTY(Transient)
	bool bHasValidationWarning = false;

	UPROPERTY(Transient)
	bool bHighlightedOnPath = false;

	void ClearValidationHighlight();
	void ApplyValidationHighlight(EBTZDialogueGraphIssueSeverity Severity);
	virtual void ClearPathHighlight();
	void SetPathHighlight(bool bHighlight);

protected:
	bool TryGetValidationTitleColor(FLinearColor& OutColor) const;
	bool TryGetPathTitleColor(FLinearColor& OutColor) const;
};
