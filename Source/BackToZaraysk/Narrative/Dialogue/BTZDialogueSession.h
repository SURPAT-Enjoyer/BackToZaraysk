#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"
#include "BTZDialogueSession.generated.h"

class ABTZPlayerController;
class UBTZDialogueAsset;
class UBTZNarrativeSubsystem;

UCLASS()
class BACKTOZARAYSK_API UBTZDialogueSession : public UObject
{
	GENERATED_BODY()

public:
	void AuthorityInitialize(
		UBTZNarrativeSubsystem* InOwner,
		UBTZDialogueAsset* InDialogueAsset,
		AActor* InTargetNpc,
		ABTZPlayerController* InInitiator,
		const TArray<ABTZPlayerController*>& InParticipants,
		const FBTZDialogueNodeId& StartNodeId);

	bool AuthorityAdvanceLine(ABTZPlayerController* RequestingController);
	bool AuthoritySubmitChoice(ABTZPlayerController* RequestingController, int32 ChoiceIndex);

	void AuthorityEndSession();

	bool IsActive() const { return Phase != EBTZDialoguePhase::Ended && Phase != EBTZDialoguePhase::None; }
	const FGuid& GetSessionId() const { return SessionId; }
	AActor* GetTargetNpc() const { return TargetNpc.Get(); }

	bool ContainsParticipant(ABTZPlayerController* PlayerController) const;

	FBTZDialogueClientView BuildClientView(ABTZPlayerController* ForViewer = nullptr) const;

private:
	void AuthorityEnterNode(const FBTZDialogueNodeId& NodeId);
	void AuthorityBroadcastViewToParticipants();
	void AuthorityBeginVoting();
	void AuthorityApplyWinningChoice(int32 ChoiceIndex);
	void AuthorityTryResolveVotes();
	void AuthorityResolveVotes();
	void AuthorityOnVoteTimeout();
	void AuthoritySyncVoteSnapshotToGameState();
	void AuthorityClearVoteState();
	void AuthorityApplyChoiceEffectsAndTransition(const FBTZDialogueChoice& Picked);

	int32 CountEligibleParticipants() const;
	bool RequiresCoopVoting() const;
	TArray<int32> BuildVoteCounts() const;

	FBTZNarrativeContext BuildContext(ABTZPlayerController* RequestingController) const;
	TArray<FBTZDialogueChoice> FilterChoices(const FBTZDialogueNode& Node, const FBTZNarrativeContext& Context) const;

	UPROPERTY()
	TObjectPtr<UBTZNarrativeSubsystem> OwnerSubsystem = nullptr;

	UPROPERTY()
	TObjectPtr<UBTZDialogueAsset> DialogueAsset = nullptr;

	UPROPERTY()
	TWeakObjectPtr<AActor> TargetNpc;

	TArray<TWeakObjectPtr<ABTZPlayerController>> Participants;
	TWeakObjectPtr<ABTZPlayerController> Initiator;
	TWeakObjectPtr<ABTZPlayerController> HostController;

	TMap<TWeakObjectPtr<ABTZPlayerController>, int32> PlayerVotes;
	FTimerHandle VoteTimeoutTimer;
	float VoteDeadlineTimeSeconds = 0.f;

	FGuid SessionId;
	FBTZDialogueNodeId CurrentNodeId;
	EBTZDialoguePhase Phase = EBTZDialoguePhase::None;
	TArray<FBTZDialogueChoice> ActiveChoices;
	int32 NodeVisitCount = 0;
	TMap<FName, int32> NonHubVisitCounts;
};
