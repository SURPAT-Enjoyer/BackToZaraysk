#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueSession.h"

#include "BackToZaraysk/Characters/BTZGameState.h"
#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Characters/Controllers/BTZPlayerController.h"
#include "BackToZaraysk/Narrative/BTZNarrativeConditions.h"
#include "BackToZaraysk/Narrative/BTZNarrativeEffects.h"
#include "BackToZaraysk/Narrative/BTZNarrativePresentationLibrary.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSettings.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSubsystem.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTextLibrary.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueVoting.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

namespace
{
constexpr int32 MaxDialogueSessionSteps = 512;
constexpr int32 MaxNonHubNodeRevisits = 16;
}

void UBTZDialogueSession::AuthorityInitialize(
	UBTZNarrativeSubsystem* InOwner,
	UBTZDialogueAsset* InDialogueAsset,
	AActor* InTargetNpc,
	ABTZPlayerController* InInitiator,
	const TArray<ABTZPlayerController*>& InParticipants,
	const FBTZDialogueNodeId& StartNodeId)
{
	OwnerSubsystem = InOwner;
	DialogueAsset = InDialogueAsset;
	TargetNpc = InTargetNpc;
	Initiator = InInitiator;
	SessionId = FGuid::NewGuid();
	Phase = EBTZDialoguePhase::Line;
	NodeVisitCount = 0;
	NonHubVisitCounts.Reset();

	Participants.Reset();
	for (ABTZPlayerController* PC : InParticipants)
	{
		if (PC)
		{
			Participants.Add(PC);
		}
	}

	if (UWorld* World = InOwner ? InOwner->GetWorld() : nullptr)
	{
		HostController = Cast<ABTZPlayerController>(World->GetFirstPlayerController());
	}

	AuthorityEnterNode(StartNodeId);
}

int32 UBTZDialogueSession::CountEligibleParticipants() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<ABTZPlayerController>& PC : Participants)
	{
		if (PC.Get())
		{
			++Count;
		}
	}
	return Count;
}

bool UBTZDialogueSession::ContainsParticipant(ABTZPlayerController* PlayerController) const
{
	if (!PlayerController)
	{
		return false;
	}

	for (const TWeakObjectPtr<ABTZPlayerController>& PC : Participants)
	{
		if (PC.Get() == PlayerController)
		{
			return true;
		}
	}
	return false;
}

bool UBTZDialogueSession::RequiresCoopVoting() const
{
	if (CountEligibleParticipants() <= 1 || !DialogueAsset)
	{
		return false;
	}

	const FBTZDialogueNode* Node = DialogueAsset->FindNode(CurrentNodeId);
	return Node && Node->bIsChoiceNode && Node->bRequirePartyVote;
}

bool UBTZDialogueSession::AuthorityAdvanceLine(ABTZPlayerController* RequestingController)
{
	if (!IsActive() || Phase != EBTZDialoguePhase::Line || !DialogueAsset || !RequestingController)
	{
		return false;
	}

	bool bIsParticipant = false;
	for (const TWeakObjectPtr<ABTZPlayerController>& PC : Participants)
	{
		if (PC.Get() == RequestingController)
		{
			bIsParticipant = true;
			break;
		}
	}
	if (!bIsParticipant)
	{
		return false;
	}

	const FBTZDialogueNode* Node = DialogueAsset->FindNode(CurrentNodeId);
	if (!Node || Node->bIsChoiceNode)
	{
		return false;
	}

	if (Node->bEndsDialogue)
	{
		AuthorityEndSession();
		return true;
	}

	if (Node->NextNodeId.IsValid())
	{
		AuthorityEnterNode(Node->NextNodeId);
		return true;
	}

	AuthorityEndSession();
	return true;
}

bool UBTZDialogueSession::AuthoritySubmitChoice(
	ABTZPlayerController* RequestingController,
	const int32 ChoiceIndex)
{
	if (!IsActive() || !DialogueAsset || !RequestingController)
	{
		return false;
	}

	if (Phase != EBTZDialoguePhase::Choice && Phase != EBTZDialoguePhase::Voting)
	{
		return false;
	}

	bool bIsParticipant = false;
	for (const TWeakObjectPtr<ABTZPlayerController>& PC : Participants)
	{
		if (PC.Get() == RequestingController)
		{
			bIsParticipant = true;
			break;
		}
	}
	if (!bIsParticipant)
	{
		return false;
	}

	if (!ActiveChoices.IsValidIndex(ChoiceIndex))
	{
		return false;
	}

	if (Phase == EBTZDialoguePhase::Choice)
	{
		AuthorityApplyWinningChoice(ChoiceIndex);
		return true;
	}

	PlayerVotes.FindOrAdd(RequestingController) = ChoiceIndex;
	AuthoritySyncVoteSnapshotToGameState();
	AuthorityBroadcastViewToParticipants();
	AuthorityTryResolveVotes();
	return true;
}

void UBTZDialogueSession::AuthorityApplyChoiceEffectsAndTransition(const FBTZDialogueChoice& Picked)
{
	const FBTZNarrativeContext Context = BuildContext(Initiator.Get());
	UBTZNarrativeEffectLibrary::AuthorityApplyAll(Context, Picked.OnPickEffects, this);

	if (!IsActive())
	{
		return;
	}

	if (Picked.TargetNodeId.IsValid())
	{
		AuthorityEnterNode(Picked.TargetNodeId);
	}
	else
	{
		AuthorityEndSession();
	}
}

void UBTZDialogueSession::AuthorityApplyWinningChoice(const int32 ChoiceIndex)
{
	if (!ActiveChoices.IsValidIndex(ChoiceIndex))
	{
		return;
	}

	AuthorityClearVoteState();
	const FBTZDialogueChoice& Picked = ActiveChoices[ChoiceIndex];
	AuthorityApplyChoiceEffectsAndTransition(Picked);
}

TArray<int32> UBTZDialogueSession::BuildVoteCounts() const
{
	TArray<int32> Counts;
	Counts.SetNumZeroed(ActiveChoices.Num());
	for (const TPair<TWeakObjectPtr<ABTZPlayerController>, int32>& Pair : PlayerVotes)
	{
		if (Counts.IsValidIndex(Pair.Value))
		{
			++Counts[Pair.Value];
		}
	}
	return Counts;
}

void UBTZDialogueSession::AuthorityTryResolveVotes()
{
	if (Phase != EBTZDialoguePhase::Voting)
	{
		return;
	}

	const int32 Eligible = CountEligibleParticipants();
	if (Eligible <= 0)
	{
		AuthorityResolveVotes();
		return;
	}

	if (PlayerVotes.Num() >= Eligible)
	{
		AuthorityResolveVotes();
	}
}

void UBTZDialogueSession::AuthorityResolveVotes()
{
	if (Phase != EBTZDialoguePhase::Voting)
	{
		return;
	}

	const TArray<int32> VoteCounts = BuildVoteCounts();
	const int32 WinningIndex = BTZDialogueVoting::ResolveWinningChoiceIndex(
		VoteCounts,
		PlayerVotes,
		HostController.Get());

	if (UWorld* World = OwnerSubsystem ? OwnerSubsystem->GetWorld() : nullptr)
	{
		if (ABTZGameState* GS = World->GetGameState<ABTZGameState>())
		{
			FBTZDialogueVoteSnapshot ResolvedSnapshot;
			ResolvedSnapshot.SessionId = SessionId;
			ResolvedSnapshot.VotesPerChoice = VoteCounts;
			ResolvedSnapshot.TotalEligibleVoters = CountEligibleParticipants();
			ResolvedSnapshot.VotesReceived = PlayerVotes.Num();
			ResolvedSnapshot.bVotingActive = false;
			ResolvedSnapshot.bResolved = true;
			ResolvedSnapshot.WinningChoiceIndex = WinningIndex;
			GS->AuthoritySetDialogueVoteSnapshot(ResolvedSnapshot);
		}
	}

	AuthorityApplyWinningChoice(WinningIndex);
}

void UBTZDialogueSession::AuthorityOnVoteTimeout()
{
	AuthorityResolveVotes();
}

void UBTZDialogueSession::AuthorityBeginVoting()
{
	PlayerVotes.Reset();
	Phase = EBTZDialoguePhase::Voting;

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	const float TimeoutSec = Settings ? Settings->DialogueVoteTimeoutSec : 30.f;

	if (UWorld* World = OwnerSubsystem ? OwnerSubsystem->GetWorld() : nullptr)
	{
		VoteDeadlineTimeSeconds = World->GetTimeSeconds() + FMath::Max(5.f, TimeoutSec);
		World->GetTimerManager().ClearTimer(VoteTimeoutTimer);
		World->GetTimerManager().SetTimer(
			VoteTimeoutTimer,
			FTimerDelegate::CreateUObject(this, &UBTZDialogueSession::AuthorityOnVoteTimeout),
			FMath::Max(5.f, TimeoutSec),
			false);
	}

	AuthoritySyncVoteSnapshotToGameState();
	AuthorityBroadcastViewToParticipants();
}

void UBTZDialogueSession::AuthoritySyncVoteSnapshotToGameState()
{
	UWorld* World = OwnerSubsystem ? OwnerSubsystem->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}

	ABTZGameState* GS = World->GetGameState<ABTZGameState>();
	if (!GS)
	{
		return;
	}

	FBTZDialogueVoteSnapshot Snapshot;
	Snapshot.SessionId = SessionId;
	Snapshot.VotesPerChoice = BuildVoteCounts();
	Snapshot.TotalEligibleVoters = CountEligibleParticipants();
	Snapshot.VotesReceived = PlayerVotes.Num();
	Snapshot.bVotingActive = Phase == EBTZDialoguePhase::Voting;
	Snapshot.bResolved = false;
	Snapshot.WinningChoiceIndex = -1;
	GS->AuthoritySetDialogueVoteSnapshot(Snapshot);
}

void UBTZDialogueSession::AuthorityClearVoteState()
{
	PlayerVotes.Reset();
	VoteDeadlineTimeSeconds = 0.f;

	if (UWorld* World = OwnerSubsystem ? OwnerSubsystem->GetWorld() : nullptr)
	{
		World->GetTimerManager().ClearTimer(VoteTimeoutTimer);
		if (ABTZGameState* GS = World->GetGameState<ABTZGameState>())
		{
			GS->AuthorityClearDialogueVoteSnapshot();
		}
	}
}

void UBTZDialogueSession::AuthorityEndSession()
{
	AuthorityClearVoteState();
	Phase = EBTZDialoguePhase::Ended;
	ActiveChoices.Reset();
	AuthorityBroadcastViewToParticipants();

	if (OwnerSubsystem)
	{
		OwnerSubsystem->AuthorityOnDialogueSessionEnded(this);
	}
}

FBTZDialogueClientView UBTZDialogueSession::BuildClientView(ABTZPlayerController* ForViewer) const
{
	FBTZDialogueClientView View;
	View.SessionId = SessionId;
	View.bSessionActive = IsActive();

	if (!DialogueAsset || !IsActive())
	{
		return View;
	}

	const FBTZDialogueNode* Node = DialogueAsset->FindNode(CurrentNodeId);
	if (!Node)
	{
		return View;
	}

	View.SpeakerName = Node->SpeakerDisplayName.IsEmpty()
		? DialogueAsset->DefaultSpeakerName
		: Node->SpeakerDisplayName;
	View.LineText = UBTZNarrativeTextLibrary::ResolveNodeLineText(*Node);
	View.CurrentLineId = Node->LineId.Value;
	View.MinDisplayDurationSec = Node->MinDisplaySec;
	if (View.MinDisplayDurationSec <= 0.f && !View.CurrentLineId.IsNone())
	{
		View.MinDisplayDurationSec = UBTZNarrativePresentationLibrary::ResolveLineDisplayDuration(View.CurrentLineId, 0.f);
	}
	View.bIsChoiceNode = Node->bIsChoiceNode;
	View.bCanAdvance = !Node->bIsChoiceNode && Phase == EBTZDialoguePhase::Line;

	if (Node->bIsChoiceNode)
	{
		for (const FBTZDialogueChoice& Choice : ActiveChoices)
		{
			View.ChoiceTexts.Add(UBTZNarrativeTextLibrary::ResolveChoiceText(Choice));
		}
	}

	View.bIsVoting = Phase == EBTZDialoguePhase::Voting;
	View.VotesPerChoice = BuildVoteCounts();
	View.VotesReceived = PlayerVotes.Num();
	View.TotalEligibleVoters = CountEligibleParticipants();

	if (ForViewer)
	{
		for (const TPair<TWeakObjectPtr<ABTZPlayerController>, int32>& Pair : PlayerVotes)
		{
			if (Pair.Key.Get() == ForViewer)
			{
				View.LocalPlayerVoteIndex = Pair.Value;
				break;
			}
		}
	}

	if (View.bIsVoting && VoteDeadlineTimeSeconds > 0.f)
	{
		if (UWorld* World = OwnerSubsystem ? OwnerSubsystem->GetWorld() : nullptr)
		{
			View.VoteTimeRemainingSec = FMath::Max(0.f, VoteDeadlineTimeSeconds - World->GetTimeSeconds());
		}
	}

	if (ForViewer)
	{
		View.PlayerCharacterIcon = ABTZBaseCharacter::ResolveCharacterIconFromActor(ForViewer->GetPawn());
	}
	View.NpcCharacterIcon = ABTZBaseCharacter::ResolveCharacterIconFromActor(TargetNpc.Get());

	return View;
}

void UBTZDialogueSession::AuthorityEnterNode(const FBTZDialogueNodeId& NodeId)
{
	if (!DialogueAsset || !NodeId.IsValid())
	{
		AuthorityEndSession();
		return;
	}

	if (++NodeVisitCount > MaxDialogueSessionSteps)
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("Dialogue session exceeded %d steps. Ending dialogue '%s' at node '%s'."),
			MaxDialogueSessionSteps,
			*DialogueAsset->GetName(),
			*NodeId.Value.ToString());
		AuthorityEndSession();
		return;
	}

	const FBTZDialogueNode* Node = DialogueAsset->FindNode(NodeId);
	if (!Node)
	{
		AuthorityEndSession();
		return;
	}

	if (Node->bIsHubNode)
	{
		NonHubVisitCounts.Reset();
	}
	else
	{
		int32& VisitCount = NonHubVisitCounts.FindOrAdd(NodeId.Value);
		++VisitCount;
		if (VisitCount > MaxNonHubNodeRevisits)
		{
			UE_LOG(
				LogTemp,
				Error,
				TEXT("Dialogue node '%s' visited %d times without returning to a Hub. Ending dialogue '%s'."),
				*NodeId.Value.ToString(),
				VisitCount,
				*DialogueAsset->GetName());
			AuthorityEndSession();
			return;
		}
	}

	AuthorityClearVoteState();
	CurrentNodeId = NodeId;
	ActiveChoices.Reset();

	const FBTZNarrativeContext Context = BuildContext(Initiator.Get());
	if (!UBTZNarrativeConditionLibrary::EvaluateAll(Context, Node->EnterConditions))
	{
		AuthorityEndSession();
		return;
	}

	UBTZNarrativeEffectLibrary::AuthorityApplyAll(Context, Node->OnEnterEffects, this);
	if (!IsActive())
	{
		return;
	}

	if (Node->bIsChoiceNode)
	{
		ActiveChoices = FilterChoices(*Node, Context);
		if (ActiveChoices.Num() == 0)
		{
			AuthorityEndSession();
			return;
		}

		if (RequiresCoopVoting())
		{
			AuthorityBeginVoting();
		}
		else
		{
			Phase = EBTZDialoguePhase::Choice;
			AuthorityBroadcastViewToParticipants();
		}
	}
	else
	{
		Phase = EBTZDialoguePhase::Line;
		UBTZNarrativePresentationLibrary::AuthorityOnDialogueNodeEntered(TargetNpc.Get(), *Node);
		AuthorityBroadcastViewToParticipants();
	}
}

void UBTZDialogueSession::AuthorityBroadcastViewToParticipants()
{
	for (const TWeakObjectPtr<ABTZPlayerController>& PC : Participants)
	{
		if (ABTZPlayerController* Controller = PC.Get())
		{
			const FBTZDialogueClientView View = BuildClientView(Controller);
			Controller->Client_UpdateDialogueView(View);
		}
	}
}

FBTZNarrativeContext UBTZDialogueSession::BuildContext(ABTZPlayerController* RequestingController) const
{
	FBTZNarrativeContext Context;
	Context.Narrative = OwnerSubsystem;
	Context.DialogueTarget = TargetNpc.Get();

	if (RequestingController)
	{
		Context.InstigatorPlayer = Cast<ABTZBaseCharacter>(RequestingController->GetPawn());
	}

	if (UWorld* World = OwnerSubsystem ? OwnerSubsystem->GetWorld() : nullptr)
	{
		Context.World = World;
	}

	for (const TWeakObjectPtr<ABTZPlayerController>& PC : Participants)
	{
		if (ABTZPlayerController* Controller = PC.Get())
		{
			if (ABTZBaseCharacter* Character = Cast<ABTZBaseCharacter>(Controller->GetPawn()))
			{
				Context.Participants.Add(Character);
			}
		}
	}

	return Context;
}

TArray<FBTZDialogueChoice> UBTZDialogueSession::FilterChoices(
	const FBTZDialogueNode& Node,
	const FBTZNarrativeContext& Context) const
{
	TArray<FBTZDialogueChoice> Result;
	for (const FBTZDialogueChoice& Choice : Node.Choices)
	{
		if (UBTZNarrativeConditionLibrary::EvaluateAll(Context, Choice.ShowConditions))
		{
			Result.Add(Choice);
		}
	}
	return Result;
}
