#include "BTZBotJobComponent.h"

#include "BTZAIController.h"
#include "BTZBotCombatVisibility.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquad.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadAwareness.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadMemberComponent.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadTypes.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumSubsystem.h"
#include "BTZBotMindComponent.h"
#include "BTZBotMotivationComponent.h"
#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Faction/BTZFactionLibrary.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Sight.h"
#include "Perception/AISense_Hearing.h"
#include "AIController.h"

namespace
{
	void ApplyContinuumAnchorJob(const ABTZBotCharacter* Bot, FBTZBotJob& Job, const EBTZBotLongTermGoal Goal)
	{
		if (!Bot || Bot->IsContinuumSuspended())
		{
			return;
		}
		if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(Bot->GetWorld()))
		{
			Continuum->TryEnrichJobFromAnchor(Bot, Job, Goal);
		}
	}
}

UBTZBotJobComponent::UBTZBotJobComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	CurrentJob.Type = EBTZBotJobType::RestIdle;
}

void UBTZBotJobComponent::BeginPlay()
{
	Super::BeginPlay();
	JobUpdateAccum = 0.f;
}

void UBTZBotJobComponent::TickComponent(
	const float DeltaTime,
	const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}

	if (const ABTZBaseCharacter* OwnerChar = Cast<ABTZBaseCharacter>(Owner))
	{
		if (OwnerChar->IsDead())
		{
			return;
		}
	}

	if (!bWasHighPriorityJobInterrupt)
	{
		if (ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetOwner()))
		{
			if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(Bot->GetWorld()))
			{
				Continuum->AuthorityTickOnlineAssignedJob(Bot, DeltaTime);
			}
		}
	}

	UpdateJob(DeltaTime);
}

bool UBTZBotJobComponent::AllowsLooting() const
{
	switch (CurrentJob.Type)
	{
	case EBTZBotJobType::LootWorld:
		return true;
	default:
		return false;
	}
}

void UBTZBotJobComponent::UpdateJob(const float DeltaSeconds)
{
	JobUpdateAccum += DeltaSeconds;
	if (JobUpdateAccum < JobUpdateInterval)
	{
		return;
	}
	JobUpdateAccum = 0.f;

	const APawn* PawnOwner = Cast<APawn>(GetOwner());
	const UBTZBotMindComponent* Mind = PawnOwner ? PawnOwner->FindComponentByClass<UBTZBotMindComponent>() : nullptr;
	const bool bCombatNow = Mind && Mind->GetMindState() == EBTZBotMindState::Combat;
	const bool bAssistNow = [&]()
	{
		if (const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(PawnOwner))
		{
			if (const UBTZBotSquadMemberComponent* SMC = Bot->GetSquadMemberComponent())
			{
				return SMC->GetSquadOrder() == EBTZSquadOrder::AssistWounded;
			}
		}
		return false;
	}();

	const bool bHighPriorityNow = bCombatNow || bAssistNow;
	if (bHighPriorityNow && !bWasHighPriorityJobInterrupt)
	{
		if (const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(PawnOwner))
		{
			if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(Bot->GetWorld()))
			{
				Continuum->AuthorityNotifyJobInterrupted(Bot->GetContinuumAgentId());
			}
		}
	}
	else if (!bHighPriorityNow && bWasHighPriorityJobInterrupt)
	{
		if (const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(PawnOwner))
		{
			if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(Bot->GetWorld()))
			{
				Continuum->AuthorityTryResumeOrReassignJob(Bot->GetContinuumAgentId());
			}
		}
	}
	bWasHighPriorityJobInterrupt = bHighPriorityNow;

	CurrentJob = ChooseJob();
}

void UBTZBotJobComponent::AuthorityRefreshJobNow()
{
	JobUpdateAccum = 0.f;
	CurrentJob = ChooseJob();
}

FBTZBotJob UBTZBotJobComponent::ChooseJob() const
{
	FBTZBotJob Out;

	const APawn* PawnOwner = Cast<APawn>(GetOwner());
	const UBTZBotMindComponent* Mind = PawnOwner ? PawnOwner->FindComponentByClass<UBTZBotMindComponent>() : nullptr;
	const UBTZBotMotivationComponent* Mot = PawnOwner ? PawnOwner->FindComponentByClass<UBTZBotMotivationComponent>() : nullptr;
	const AAIController* AIC = PawnOwner ? Cast<AAIController>(PawnOwner->GetController()) : nullptr;
	const UAIPerceptionComponent* Perc = AIC ? AIC->FindComponentByClass<UAIPerceptionComponent>() : nullptr;
	const EBTZBotLongTermGoal Goal = Mot ? Mot->GetLongTermGoal() : EBTZBotLongTermGoal::RevealZone;

	// 1) Rest: отдых, но патруль якоря Continuum всё равно может переопределить job.
	if (Mind && Mind->GetMindState() == EBTZBotMindState::Rest)
	{
		Out.Type = EBTZBotJobType::RestIdle;
		if (const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(PawnOwner))
		{
			ApplyContinuumAnchorJob(Bot, Out, Goal);
		}
		return Out;
	}

	// 2) Combat: приоритет — общая цель сквада, затем перцепция.
	if (Mind && Mind->GetMindState() == EBTZBotMindState::Combat)
	{
		if (const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(PawnOwner))
		{
			if (ABTZBotSquad* Squad = UBTZBotSquadAwareness::GetSquad(Bot))
			{
				if (AActor* Shared = Squad->GetBlackboard().SharedEnemy.Get())
				{
					if (const ABTZBaseCharacter* SharedChar = Cast<ABTZBaseCharacter>(Shared))
					{
						if (!SharedChar->IsDead()
							&& UBTZFactionLibrary::QueryAttitudeBetweenCharacters(Bot, SharedChar) == EBTZAttitude::Hostile)
						{
							Out.Type = EBTZBotJobType::CombatEngage;
							Out.TargetActor = Shared;
							Out.TargetLocation = Squad->GetBlackboard().SharedEnemyLastKnown;
							if (Out.TargetLocation.IsNearlyZero())
							{
								Out.TargetLocation = Shared->GetActorLocation();
							}
							return Out;
						}
					}
				}
			}
		}

		if (Perc && PawnOwner)
		{
			float SightHalfAngle = 70.f;
			if (const ABTZAIController* BTZAIC = Cast<ABTZAIController>(AIC))
			{
				SightHalfAngle = BTZAIC->GetPeripheralSightHalfAngleDegrees();
			}

			TArray<AActor*> Perceived;
			Perc->GetCurrentlyPerceivedActors(UAISense_Sight::StaticClass(), Perceived);
			for (AActor* A : Perceived)
			{
				ABTZBaseCharacter* Other = Cast<ABTZBaseCharacter>(A);
				if (!Other) continue;
				if (!UBTZBotCombatVisibility::IsVisibleCombatThreat(PawnOwner, Other, SightHalfAngle)) continue;
				Out.Type = EBTZBotJobType::CombatEngage;
				Out.TargetActor = A;
				Out.TargetLocation = A->GetActorLocation();
				return Out;
			}

			Perceived.Reset();
			Perc->GetCurrentlyPerceivedActors(UAISense_Hearing::StaticClass(), Perceived);
			for (AActor* A : Perceived)
			{
				ABTZBaseCharacter* Other = Cast<ABTZBaseCharacter>(A);
				if (!Other) continue;
				if (!UBTZBotCombatVisibility::IsVisibleCombatThreat(PawnOwner, Other, SightHalfAngle)) continue;
				Out.Type = EBTZBotJobType::CombatSearch;
				Out.TargetActor = A;
				Out.TargetLocation = A->GetActorLocation();
				return Out;
			}
		}

		Out.Type = EBTZBotJobType::CombatSearch;
		return Out;
	}

	if (const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(PawnOwner))
	{
		if (const UBTZBotSquadMemberComponent* SMC = Bot->GetSquadMemberComponent())
		{
			if (SMC->GetSquadOrder() == EBTZSquadOrder::AssistWounded)
			{
				if (ABTZBaseCharacter* Ally = SMC->GetAssistTarget())
				{
					Out.Type = EBTZBotJobType::PatrolIdle;
					Out.TargetActor = Ally;
					Out.TargetLocation = Ally->GetActorLocation();
					return Out;
				}
			}
		}

		// Assigned Continuum Job Point (hybrid) — before generic mind Work/Patrol.
		if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(Bot->GetWorld()))
		{
			if (Continuum->TryEnrichJobFromAssignedJobPoint(Bot, Out))
			{
				return Out;
			}
		}
	}

	// 3) Panic/SearchEnemy: пока заглушка — просто idle (без лута).
	if (Mind && (Mind->GetMindState() == EBTZBotMindState::Panic || Mind->GetMindState() == EBTZBotMindState::SearchEnemy))
	{
		Out.Type = EBTZBotJobType::PatrolIdle;
		if (const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(PawnOwner))
		{
			ApplyContinuumAnchorJob(Bot, Out, Goal);
		}
		return Out;
	}

	// 4) Patrol/Work/Migration/Trade: из мотивации выбираем, хотим ли лут (деньги) или просто бродим.
	if (Mind && Mind->GetMindState() == EBTZBotMindState::Work)
	{
		if (Goal == EBTZBotLongTermGoal::Trade)
		{
			Out.Type = EBTZBotJobType::RestIdle;
		}
		else
		{
			Out.Type = (Goal == EBTZBotLongTermGoal::Money) ? EBTZBotJobType::LootWorld : EBTZBotJobType::PatrolIdle;
		}
		if (const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(PawnOwner))
		{
			ApplyContinuumAnchorJob(Bot, Out, Goal);
		}
		return Out;
	}

	if (Mind && Mind->GetMindState() == EBTZBotMindState::Patrol)
	{
		if (Goal == EBTZBotLongTermGoal::Trade)
		{
			Out.Type = EBTZBotJobType::RestIdle;
		}
		else
		{
			Out.Type = (Goal == EBTZBotLongTermGoal::Money) ? EBTZBotJobType::LootWorld : EBTZBotJobType::PatrolIdle;
		}
		if (const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(PawnOwner))
		{
			ApplyContinuumAnchorJob(Bot, Out, Goal);
		}
		return Out;
	}

	// Migration/прочее: пока просто блуждание.
	Out.Type = EBTZBotJobType::PatrolIdle;
	if (const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(PawnOwner))
	{
		ApplyContinuumAnchorJob(Bot, Out, Goal);
	}
	return Out;
}

