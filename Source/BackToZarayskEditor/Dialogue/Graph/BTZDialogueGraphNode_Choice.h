// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"
#include "BTZDialogueGraphNode_Choice.generated.h"

/** Player choice node (maps to FBTZDialogueNode with bIsChoiceNode=true). */
UCLASS()
class BACKTOZARAYSKEDITOR_API UBTZDialogueGraphNode_Choice : public UBTZDialogueGraphNode
{
	GENERATED_BODY()

public:
	UBTZDialogueGraphNode_Choice();

	virtual void AllocateDefaultPins() override;
	virtual void ReconstructNode() override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
	virtual FText GetTooltipText() const override;
	virtual FLinearColor GetNodeTitleColor() const override;

	UPROPERTY(EditAnywhere, Category = "Dialogue")
	FName SpeakerTag = TEXT("Player");

	UPROPERTY(EditAnywhere, Category = "Dialogue")
	FText SpeakerDisplayName;

	UPROPERTY(EditAnywhere, Category = "Dialogue")
	TArray<FBTZDialogueChoice> Choices;

	/** Return point for hub cycles (e.g. trade -> talk -> menu). */
	UPROPERTY(EditAnywhere, Category = "Dialogue")
	bool bIsHubNode = false;

	/** Coop: party must vote on this choice node (ignored in solo). */
	UPROPERTY(EditAnywhere, Category = "Dialogue|Coop", meta = (DisplayName = "Require Party Vote"))
	bool bRequirePartyVote = false;

	void RefreshChoicePins();
	void SyncChoicePinFriendlyNames();

	void SetHighlightedChoiceIndex(int32 ChoiceIndex);
	void ClearPinHighlight();
	void SetPathHighlightedChoiceIndex(int32 ChoiceIndex);
	int32 GetHighlightedChoiceIndex() const { return HighlightedChoiceIndex; }
	int32 GetPathHighlightedChoiceIndex() const { return PathHighlightedChoiceIndex; }

	static FName MakeChoicePinName(int32 ChoiceIndex);
	static int32 ParseChoicePinIndex(const FName& PinName);

	virtual void ClearPathHighlight() override;

private:
	UPROPERTY(Transient)
	int32 HighlightedChoiceIndex = INDEX_NONE;

	UPROPERTY(Transient)
	int32 PathHighlightedChoiceIndex = INDEX_NONE;
};
