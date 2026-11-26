#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BTZPlayerNarrativeComponent.generated.h"

class AActor;
class ABTZPlayerController;

/** Local-client narrative state for talk targeting + HUD overlay. */
UCLASS(ClassGroup = (Narrative), meta = (BlueprintSpawnableComponent))
class BACKTOZARAYSK_API UBTZPlayerNarrativeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBTZPlayerNarrativeComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	void UpdateTalkPrompt();

	AActor* GetResolvedTalkTarget() const { return ResolvedTalkTarget.Get(); }

	bool HasTalkTargetInRange() const { return bTalkTargetInRange; }

	bool ShouldDrawTalkPromptOnHud() const { return bDrawTalkPromptOnHud; }

	FString GetTalkTargetDisplayName() const { return TalkTargetDisplayName; }

	bool ShouldStartTalkOnInteract(const ABTZPlayerController* PlayerController) const;

	/** Закреплённый для HUD квест (локально, один или ни одного). */
	FName GetPinnedQuestId() const { return PinnedQuestId; }

	void SetPinnedQuest(FName QuestId);

	/** Снять закрепление, если квеста больше нет среди активных записей журнала. */
	void SanitizePinnedQuest(const TArray<struct FBTZQuestJournalEntry>& ActiveEntries);

	bool IsQuestPinned(FName QuestId) const { return !QuestId.IsNone() && PinnedQuestId == QuestId; }

private:
	void ClearTalkPromptTimer();

	TWeakObjectPtr<AActor> ResolvedTalkTarget;

	FString TalkTargetDisplayName;

	bool bTalkTargetInRange = false;

	bool bDrawTalkPromptOnHud = false;

	FName PinnedQuestId = NAME_None;

	FTimerHandle TalkPromptTimerHandle;
};
