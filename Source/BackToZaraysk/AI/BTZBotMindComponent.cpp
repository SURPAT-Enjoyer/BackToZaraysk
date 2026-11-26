#include "BTZBotMindComponent.h"

#include "BTZBotCombatVisibility.h"
#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Health/BTZHealthComponent.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BackToZaraysk/Faction/BTZFactionLibrary.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Sight.h"
#include "Perception/AISense_Hearing.h"
#include "AIController.h"

UBTZBotMindComponent::UBTZBotMindComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	MindState = EBTZBotMindState::Rest;
}

bool UBTZBotMindComponent::AllowsLootingForMindState(const EBTZBotMindState InMindState)
{
	switch (InMindState)
	{
	case EBTZBotMindState::Combat:
	case EBTZBotMindState::Rest:
	case EBTZBotMindState::Panic:
	case EBTZBotMindState::SearchEnemy:
		return false;
	default:
		return true;
	}
}

void UBTZBotMindComponent::BeginPlay()
{
	Super::BeginPlay();
	MindUpdateAccum = 0.f;
}

void UBTZBotMindComponent::ApplyBehaviorArchetype(
	const FBTZBotBehaviorMindTuning& InMindTuning,
	const FBTZBotDriveProfile& InDrive)
{
	MindTuning = InMindTuning;
	BehaviorDriveProfile = InDrive;
	bBehaviorTuningApplied = true;
}

void UBTZBotMindComponent::TickComponent(
	const float DeltaTime,
	const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Заглушка: логика состояния ума должна жить на сервере (как и логика ИИ в целом).
	// На клиенте компонент может использоваться только для отображения/дебага.
	if (const AActor* Owner = GetOwner())
	{
		if (!Owner->HasAuthority())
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
	}

	UpdateMindState(DeltaTime);
}

FBTZBotMindFactors UBTZBotMindComponent::GatherMindFactors() const
{
	FBTZBotMindFactors F;

	const APawn* PawnOwner = Cast<APawn>(GetOwner());
	if (!PawnOwner)
	{
		return F;
	}

	const AController* C = PawnOwner->GetController();
	const AAIController* AIC = Cast<AAIController>(C);
	const UAIPerceptionComponent* Perc = AIC ? AIC->FindComponentByClass<UAIPerceptionComponent>() : nullptr;
	if (!Perc)
	{
		return F;
	}

	auto ConsiderPerceived = [&](const TArray<AActor*>& Perceived)
	{
		for (AActor* Actor : Perceived)
		{
			if (!IsValid(Actor) || Actor == PawnOwner)
			{
				continue;
			}
			// Только игроки / боты (персонажи), не окружение и не пикапы.
			const ABTZBaseCharacter* OtherChar = Cast<ABTZBaseCharacter>(Actor);
			if (!OtherChar)
			{
				continue;
			}
			if (OtherChar->IsDead())
			{
				continue;
			}
			if (UBTZBotCombatVisibility::IsVisibleCombatThreat(PawnOwner, Actor, 70.f))
			{
				F.Threat = 1.f;
				return;
			}
		}
	};

	TArray<AActor*> Perceived;
	Perc->GetCurrentlyPerceivedActors(UAISense_Sight::StaticClass(), Perceived);
	ConsiderPerceived(Perceived);
	if (F.Threat < 0.75f)
	{
		Perceived.Reset();
		Perc->GetCurrentlyPerceivedActors(UAISense_Hearing::StaticClass(), Perceived);
		ConsiderPerceived(Perceived);
	}

	// Долгосрочная цель влияет на то, что мы хотим делать, даже когда угрозы нет.
	// Это и есть мост между "global goal" и mind-state.
	if (F.Threat < 0.75f)
	{
		const UBTZBotMotivationComponent* Mot = PawnOwner ? PawnOwner->FindComponentByClass<UBTZBotMotivationComponent>() : nullptr;
		if (Mot)
		{
			switch (Mot->GetLongTermGoal())
			{
			case EBTZBotLongTermGoal::Money:
				F.WorkNeed = 1.f;
				break;
			case EBTZBotLongTermGoal::Trade:
				F.WorkNeed = 0.6f;
				break;
			case EBTZBotLongTermGoal::RevealZone:
			case EBTZBotLongTermGoal::Migration:
				F.Curiosity = 1.f;
				break;
			case EBTZBotLongTermGoal::KillTarget:
				F.EnemySearchNeed = 1.f;
				break;
			default:
				break;
			}
		}
	}

	float Caution = BehaviorDriveProfile.Caution;
	if (const UBTZBotMotivationComponent* Mot = PawnOwner->FindComponentByClass<UBTZBotMotivationComponent>())
	{
		Caution = Mot->GetDriveProfile().Caution;
	}
	F.Fear = FMath::Clamp(F.Threat * Caution * MindTuning.FearFromThreatMul, 0.f, 1.f);

	if (const ABTZBaseCharacter* SelfChar = Cast<ABTZBaseCharacter>(PawnOwner))
	{
		if (const UBTZHealthComponent* Health = SelfChar->HealthComponent)
		{
			const float MaxH = Health->GetMaxTotalHealth();
			if (MaxH > KINDA_SMALL_NUMBER)
			{
				const float Ratio = Health->GetTotalHealth() / MaxH;
				if (Ratio < MindTuning.LowHealthRatioThreshold)
				{
					F.Fear = FMath::Clamp(F.Fear + MindTuning.FearFromLowHealth, 0.f, 1.f);
				}
			}
		}
	}

	return F;
}

EBTZBotMindState UBTZBotMindComponent::DecideMindStateFromFactors(const FBTZBotMindFactors& Factors) const
{
	const float EffThreat = FMath::Clamp(Factors.Threat * MindTuning.ThreatScale, 0.f, 1.f);
	if (EffThreat >= MindTuning.CombatThreatThreshold)
	{
		const bool bThreatKeepsFighting =
			EffThreat >= MindTuning.CombatThreatThreshold + MindTuning.CombatOverPanicThreatBias;
		if (Factors.Fear >= MindTuning.PanicThreshold && !bThreatKeepsFighting)
		{
			return EBTZBotMindState::Panic;
		}
		return EBTZBotMindState::Combat;
	}
	if (Factors.Fear >= MindTuning.PanicThreshold)
	{
		return EBTZBotMindState::Panic;
	}
	if (Factors.EnemySearchNeed >= 0.75f)
	{
		return EBTZBotMindState::SearchEnemy;
	}
	if (Factors.MigrationNeed >= 0.75f)
	{
		return EBTZBotMindState::Migration;
	}
	if (Factors.WorkNeed >= 0.75f)
	{
		return EBTZBotMindState::Work;
	}
	if (Factors.Fatigue >= 0.75f)
	{
		return EBTZBotMindState::Rest;
	}
	if (Factors.Curiosity >= 0.75f)
	{
		return EBTZBotMindState::Patrol;
	}
	return EBTZBotMindState::Rest;
}

void UBTZBotMindComponent::UpdateMindState(const float DeltaSeconds)
{
	MindUpdateAccum += DeltaSeconds;
	if (MindUpdateAccum < MindUpdateInterval)
	{
		return;
	}
	MindUpdateAccum = 0.f;

	LastMindFactors = GatherMindFactors();
	MindState = DecideMindStateFromFactors(LastMindFactors);
}

