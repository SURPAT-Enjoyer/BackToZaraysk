// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"
#include "BTZDialogueGraphNode_Line.generated.h"

/** Dialogue line node (maps to FBTZDialogueNode with bIsChoiceNode=false). */
UCLASS()
class BACKTOZARAYSKEDITOR_API UBTZDialogueGraphNode_Line : public UBTZDialogueGraphNode
{
	GENERATED_BODY()

public:
	UBTZDialogueGraphNode_Line();

	virtual void AllocateDefaultPins() override;
	virtual void ReconstructNode() override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
	virtual FLinearColor GetNodeTitleColor() const override;
	virtual FText GetTooltipText() const override;

	UPROPERTY(EditAnywhere, Category = "Dialogue")
	FName SpeakerTag = TEXT("NPC");

	UPROPERTY(EditAnywhere, Category = "Dialogue")
	FText SpeakerDisplayName;

	UPROPERTY(EditAnywhere, Category = "Dialogue")
	FText LineText;

	UPROPERTY(EditAnywhere, Category = "Dialogue")
	FName LineId;

	UPROPERTY(EditAnywhere, Category = "Dialogue")
	FName GestureTag;

	UPROPERTY(EditAnywhere, Category = "Dialogue", meta = (ClampMin = "0"))
	float MinDisplaySec = 0.f;

	UPROPERTY(EditAnywhere, Category = "Dialogue")
	TArray<FBTZNarrativeCondition> EnterConditions;

	UPROPERTY(EditAnywhere, Category = "Dialogue")
	TArray<FBTZNarrativeEffect> OnEnterEffects;

	UPROPERTY(EditAnywhere, Category = "Dialogue")
	bool bEndsDialogue = false;
};
