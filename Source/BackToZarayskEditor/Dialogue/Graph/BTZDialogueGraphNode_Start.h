// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BTZDialogueGraphNode_Start.generated.h"

/** Entry point candidate (maps to FBTZDialogueStartCandidate). */
UCLASS()
class BACKTOZARAYSKEDITOR_API UBTZDialogueGraphNode_Start : public UBTZDialogueGraphNode
{
	GENERATED_BODY()

public:
	UBTZDialogueGraphNode_Start();

	virtual void AllocateDefaultPins() override;
	virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
	virtual FText GetTooltipText() const override;
	virtual FLinearColor GetNodeTitleColor() const override;

	UPROPERTY(EditAnywhere, Category = "Dialogue")
	int32 Priority = 0;

	UPROPERTY(EditAnywhere, Category = "Dialogue")
	TArray<FBTZNarrativeCondition> Conditions;
};
