#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BTZDialogueAsset.generated.h"

USTRUCT(BlueprintType)
struct FBTZDialogueChoice
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FText ChoiceText;

	/** Ключ локализации (String Table); если пуст — используется ChoiceText. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FName ChoiceTextKey;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FBTZDialogueNodeId TargetNodeId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	TArray<FBTZNarrativeCondition> ShowConditions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	TArray<FBTZNarrativeEffect> OnPickEffects;
};

USTRUCT(BlueprintType)
struct FBTZDialogueNode
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FBTZDialogueNodeId NodeId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FName SpeakerTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FText SpeakerDisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FText LineText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FBTZDialogueLineId LineId;

	/** Тег жеста (строка в DT_DialogueGestures). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FName GestureTag;

	/** Минимальное время показа реплики (сек), 0 = без авто-лимита. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue", meta = (ClampMin = "0"))
	float MinDisplaySec = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	TArray<FBTZNarrativeCondition> EnterConditions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	TArray<FBTZNarrativeEffect> OnEnterEffects;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	bool bIsChoiceNode = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue", meta = (EditCondition = "bIsChoiceNode"))
	TArray<FBTZDialogueChoice> Choices;

	/** Menu/hub choice node that other branches may loop back to (trade/talk loops). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue", meta = (EditCondition = "bIsChoiceNode"))
	bool bIsHubNode = false;

	/**
	 * В coop-сессии (>1 игрок) эта choice-нода требует голосования партии.
	 * Без флага выбор применяет сразу тот, кто нажал (даже в coop).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue|Coop", meta = (EditCondition = "bIsChoiceNode", DisplayName = "Require Party Vote"))
	bool bRequirePartyVote = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue", meta = (EditCondition = "!bIsChoiceNode"))
	FBTZDialogueNodeId NextNodeId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	bool bEndsDialogue = false;
};

USTRUCT(BlueprintType)
struct FBTZDialogueStartCandidate
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FBTZDialogueNodeId StartNodeId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	int32 Priority = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	TArray<FBTZNarrativeCondition> Conditions;
};

UCLASS(BlueprintType)
class BACKTOZARAYSK_API UBTZDialogueAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue", meta = (DisplayName = "Сюжетный диалог"))
	bool bStoryDialogue = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FName DialogueId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FText DefaultSpeakerName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	TArray<FBTZDialogueStartCandidate> StartNodeCandidates;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	TArray<FBTZDialogueNode> Nodes;

#if WITH_EDITORONLY_DATA
	/** Authoring graph; compiled into Nodes / StartNodeCandidates on save. */
	UPROPERTY(VisibleAnywhere, Instanced, Category = "Dialogue|Editor")
	TObjectPtr<class UEdGraph> EditorGraph = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Dialogue|Editor")
	bool bGraphCompiled = false;
#endif

	const FBTZDialogueNode* FindNode(const FBTZDialogueNodeId& NodeId) const;

	bool ResolveStartNode(const FBTZNarrativeContext& Context, FBTZDialogueNodeId& OutNodeId) const;

	static UBTZDialogueAsset* CreateBuiltinGymTestDialogue(UObject* Outer);
};
