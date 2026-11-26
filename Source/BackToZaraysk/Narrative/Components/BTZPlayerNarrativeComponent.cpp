#include "BackToZaraysk/Narrative/Components/BTZPlayerNarrativeComponent.h"

#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Characters/Controllers/BTZPlayerController.h"
#include "BackToZaraysk/Narrative/BTZNarrativeInteractor.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSettings.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BackToZaraysk/Narrative/Components/BTZNarrativeParticipantComponent.h"

#include "TimerManager.h"

UBTZPlayerNarrativeComponent::UBTZPlayerNarrativeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UBTZPlayerNarrativeComponent::BeginPlay()
{
	Super::BeginPlay();

	ABTZPlayerController* PlayerController = Cast<ABTZPlayerController>(GetOwner());
	if (!PlayerController || !PlayerController->IsLocalController())
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			TalkPromptTimerHandle,
			this,
			&UBTZPlayerNarrativeComponent::UpdateTalkPrompt,
			0.05f,
			true);
	}

	UpdateTalkPrompt();
}

void UBTZPlayerNarrativeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearTalkPromptTimer();
	Super::EndPlay(EndPlayReason);
}

void UBTZPlayerNarrativeComponent::ClearTalkPromptTimer()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TalkPromptTimerHandle);
	}
}

void UBTZPlayerNarrativeComponent::UpdateTalkPrompt()
{
	ABTZPlayerController* PlayerController = Cast<ABTZPlayerController>(GetOwner());
	if (!PlayerController || !PlayerController->IsLocalController())
	{
		bDrawTalkPromptOnHud = false;
		return;
	}

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	if (Settings && !Settings->bAlwaysShowTalkPrompt)
	{
		ResolvedTalkTarget = nullptr;
		bTalkTargetInRange = false;
		bDrawTalkPromptOnHud = false;
		TalkTargetDisplayName.Reset();
		return;
	}

	if (PlayerController->IsDialogueSessionActive())
	{
		bDrawTalkPromptOnHud = false;
		return;
	}

	const float PromptDistanceCm = Settings ? Settings->TalkPromptDistanceCm : 200.f;
	ABTZBaseCharacter* TalkTarget = FBTZNarrativeInteractor::FindNearestTalkTargetInRange(
		PlayerController,
		PromptDistanceCm);
	ResolvedTalkTarget = TalkTarget;
	bTalkTargetInRange = TalkTarget != nullptr;
	bDrawTalkPromptOnHud = TalkTarget != nullptr;

	TalkTargetDisplayName.Reset();
	if (TalkTarget)
	{
		if (const UBTZNarrativeParticipantComponent* Participant =
			TalkTarget->FindComponentByClass<UBTZNarrativeParticipantComponent>())
		{
			TalkTargetDisplayName = Participant->GetSpeakerDisplayName().ToString();
		}
		else
		{
			TalkTargetDisplayName = TalkTarget->GetName();
		}
	}
}

bool UBTZPlayerNarrativeComponent::ShouldStartTalkOnInteract(const ABTZPlayerController* PlayerController) const
{
	if (!PlayerController || !bTalkTargetInRange || !ResolvedTalkTarget.IsValid())
	{
		return false;
	}

	return !PlayerController->IsLootInteractChoiceActive();
}

void UBTZPlayerNarrativeComponent::SetPinnedQuest(const FName QuestId)
{
	PinnedQuestId = QuestId;
}

void UBTZPlayerNarrativeComponent::SanitizePinnedQuest(const TArray<FBTZQuestJournalEntry>& ActiveEntries)
{
	if (PinnedQuestId.IsNone())
	{
		return;
	}

	for (const FBTZQuestJournalEntry& Entry : ActiveEntries)
	{
		if (Entry.QuestId == PinnedQuestId)
		{
			return;
		}
	}

	PinnedQuestId = NAME_None;
}
