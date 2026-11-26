#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Tickable.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BTZNarrativeSubsystem.generated.h"

class AActor;
class ABTZPlayerController;
class ABTZGameState;
class ABTZNarrativeNetState;
class ABTZContinuumZoneNode;
class ABTZBaseCharacter;
class UBTZDialogueAsset;
class UBTZDialogueSession;
class UBTZNarrativeParticipantComponent;

UCLASS()
class BACKTOZARAYSK_API UBTZNarrativeSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UBTZNarrativeSubsystem* Get(const UWorld* World);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

	/**
	 * Игрок в Continuum-зоне: если есть Active ReachLocation на эту зону —
	 * прогресс счётчика и факт Zone.Visited.{ZoneId}. Без такого квеста — ничего.
	 */
	void AuthorityNotifyPlayerReachedZone(int32 ZoneId);

	/** Первый вход игрока в Continuum-зону: QuestGrantsOnEnter на ABTZContinuumZoneNode. */
	void AuthorityOnPlayerEnteredZone(const ABTZContinuumZoneNode* ZoneNode, ABTZBaseCharacter* Player);

	UFUNCTION(BlueprintPure, Category = "Narrative")
	bool AuthorityHasFact(FBTZFactId FactId) const;

	UFUNCTION(BlueprintPure, Category = "Narrative")
	int32 AuthorityGetFactInt(FBTZFactId FactId, int32 DefaultValue = 0) const;

	void AuthoritySetFact(FBTZFactId FactId, bool bValue, int32 IntValue = 0);
	void AuthorityClearFact(FBTZFactId FactId);

	UFUNCTION(BlueprintPure, Category = "Narrative")
	EBTZQuestState AuthorityGetQuestState(FBTZQuestId QuestId) const;

	int32 AuthorityGetQuestCounter(FBTZQuestId QuestId, FName CounterId) const;

	void AuthorityStartQuest(FBTZQuestId QuestId, const FBTZNarrativeContext* EffectContext = nullptr);
	void AuthorityAdvanceQuest(FBTZQuestId QuestId, int32 StageDelta, FName CounterId, int32 CounterDelta);
	void AuthorityCompleteQuest(FBTZQuestId QuestId, const FBTZNarrativeContext* EffectContext = nullptr);
	void AuthorityFailQuest(FBTZQuestId QuestId);

	/** Смерть сюжетного NPC: факт Narrative.NpcDead.* и провал квестов из FailQuestIdsOnDeath. */
	void AuthorityOnStoryNpcDied(AActor* Npc);

	UFUNCTION(BlueprintPure, Category = "Narrative")
	int32 AuthorityGetReputation(EBTZFactionId Faction) const;

	void AuthorityAddReputation(EBTZFactionId Faction, int32 Delta);

	void AuthorityExportSaveData(FBTZNarrativeSaveData& OutData) const;
	void AuthorityImportSaveData(const FBTZNarrativeSaveData& InData);

	bool AuthoritySaveNarrative(const FString& SlotName, int32 UserIndex = 0);
	bool AuthorityLoadNarrative(const FString& SlotName, int32 UserIndex = 0);
	void AuthorityTryLoadDefaultSlot();

	UBTZDialogueAsset* GetOrCreateBuiltinGymDialogue();

	bool AuthorityCanStartDialogueWith(
		ABTZPlayerController* Initiator,
		AActor* TargetNpc,
		UBTZDialogueAsset*& OutDialogueAsset);

	bool AuthorityTryStartDialogue(ABTZPlayerController* Initiator, AActor* TargetNpc);

	bool AuthorityAdvanceDialogue(ABTZPlayerController* RequestingController);
	bool AuthoritySubmitDialogueChoice(ABTZPlayerController* RequestingController, int32 ChoiceIndex);

	void AuthorityOnDialogueSessionEnded(UBTZDialogueSession* Session);

	UBTZDialogueSession* FindSessionForController(ABTZPlayerController* Controller) const;
	UBTZDialogueSession* GetActiveCoopSession() const { return ActiveCoopSession; }

	/** Journal for UI: NetState / ABTZGameState snapshot (clients), else local cache (authority). */
	UFUNCTION(BlueprintPure, Category = "Narrative|Quest")
	const FBTZNarrativeReplicatedSnapshot& GetJournalSnapshotForUI() const;

	static bool CanTalkToActor(const ABTZPlayerController* Initiator, AActor* TargetActor, float MaxDistanceCm);

private:
	bool ShouldStartCoopDialogue(
		ABTZPlayerController* Initiator,
		AActor* TargetNpc,
		const UBTZDialogueAsset* DialogueAsset) const;

	void GatherCoopParticipants(
		ABTZPlayerController* Initiator,
		AActor* TargetNpc,
		float PartyRadiusCm,
		TArray<ABTZPlayerController*>& InOutParticipants) const;

	void AuthorityOnDialogueSessionStarted(AActor* TargetNpc, AActor* Interlocutor);

	void AuthorityRefreshReplicatedSnapshot();
	FBTZNarrativeReplicatedSnapshot BuildJournalSnapshot() const;
	FText ResolveQuestDisplayName(const FBTZQuestId QuestId) const;
	void RegisterConsoleCommands();
	void AuthorityPollPlayerZones(float DeltaTime);
	static bool ObjectiveMatchesZoneId(const struct FBTZQuestObjectiveDef& Objective, int32 ZoneId);
	ABTZNarrativeNetState* AuthorityEnsureNetState();
	ABTZNarrativeNetState* FindNarrativeNetState() const;

	TMap<FBTZFactId, FBTZFactRecord> Facts;
	TMap<FBTZQuestId, FBTZQuestRuntimeState> Quests;
	TMap<EBTZFactionId, int32> FactionReputation;

	float PlayerZonePollAccum = 0.f;

	/** Последняя Continuum-зона на PlayerController (0 = вне зон) — для события «вход в зону». */
	TMap<TWeakObjectPtr<APlayerController>, int32> PlayerLastContinuumZoneId;

	/** Always updated on authority so journal works even if World GameState is not ABTZGameState. */
	FBTZNarrativeReplicatedSnapshot CachedJournalSnapshot;
	bool bWarnedMissingBTZGameState = false;

	UPROPERTY()
	TObjectPtr<ABTZNarrativeNetState> NarrativeNetState = nullptr;

	UPROPERTY()
	TObjectPtr<UBTZDialogueSession> ActiveCoopSession = nullptr;

	UPROPERTY()
	TMap<TObjectPtr<ABTZPlayerController>, TObjectPtr<UBTZDialogueSession>> SoloDialogueSessions;

	TMap<TWeakObjectPtr<AActor>, int32> NpcDialogueRefCounts;

	UPROPERTY()
	TObjectPtr<UBTZDialogueAsset> BuiltinGymDialogue = nullptr;
};
