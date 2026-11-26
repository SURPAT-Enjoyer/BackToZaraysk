#include "BTZBotMotivationComponent.h"

#include "BTZBotCharacter.h"
#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Faction/BTZFactionLibrary.h"

#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Sight.h"
#include "Perception/AISense_Hearing.h"
#include "AIController.h"

UBTZBotMotivationComponent::UBTZBotMotivationComponent()
{
	// Долгосрочная цель фиксируется 1 раз на спавне: тик не нужен.
	PrimaryComponentTick.bCanEverTick = false;
}

void UBTZBotMotivationComponent::BeginPlay()
{
	Super::BeginPlay();
	GoalUpdateAccum = 0.f;
	// LongTermGoal выставляется из UBTZBotBehaviorApplicator в OnPossess контроллера.
}

void UBTZBotMotivationComponent::TickComponent(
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

	// Цель фиксирована после спавна.
	if (!bGoalLockedAfterSpawn)
	{
		UpdateLongTermGoal(DeltaTime);
	}
}

void UBTZBotMotivationComponent::UpdateLongTermGoal(const float DeltaSeconds)
{
	// Оставлено как точка расширения на будущее (если отключить bGoalLockedAfterSpawn).
	GoalUpdateAccum += DeltaSeconds;
	if (GoalUpdateAccum < 5.f)
	{
		return;
	}
	GoalUpdateAccum = 0.f;

	LongTermGoal = ChooseLongTermGoal();
}

void UBTZBotMotivationComponent::ApplyBehaviorArchetype(
	const FBTZBotDriveProfile& InDrive,
	const FBTZBotBehaviorGoalWeights& Weights,
	const int32 Seed)
{
	ArchetypeDriveProfile = InDrive;
	bHasArchetypeDriveSnapshot = true;
	DriveProfile = InDrive;
	GoalWeights = Weights;
	LongTermGoal = ChooseGoalFromWeights(Seed);
	if (!bSpawnLongTermGoalCaptured)
	{
		SpawnLongTermGoal = LongTermGoal;
		bSpawnLongTermGoalCaptured = true;
	}
}

void UBTZBotMotivationComponent::ApplySquadLongTermGoal(const EBTZBotLongTermGoal SquadGoal)
{
	if (SquadGoal == EBTZBotLongTermGoal::None)
	{
		return;
	}
	LongTermGoal = SquadGoal;
}

void UBTZBotMotivationComponent::ApplySquadStrengthModifiers(
	const float AggressionMultiplier,
	const float CautionDivisor)
{
	if (!bHasArchetypeDriveSnapshot)
	{
		ArchetypeDriveProfile = DriveProfile;
		bHasArchetypeDriveSnapshot = true;
	}
	DriveProfile = ArchetypeDriveProfile;
	DriveProfile.Aggression = FMath::Clamp(DriveProfile.Aggression * FMath::Max(0.1f, AggressionMultiplier), 0.f, 1.f);
	const float Div = FMath::Max(0.25f, CautionDivisor);
	DriveProfile.Caution = FMath::Clamp(DriveProfile.Caution / Div, 0.05f, 1.f);
}

EBTZBotLongTermGoal UBTZBotMotivationComponent::ChooseGoalFromWeights(const int32 Seed) const
{
	const float Total = FMath::Max(
		0.f,
		GoalWeights.Money + GoalWeights.RevealZone + GoalWeights.KillTarget + GoalWeights.Survive);
	if (Total <= KINDA_SMALL_NUMBER)
	{
		return EBTZBotLongTermGoal::RevealZone;
	}

	const int32 SafeSeed = Seed != 0 ? Seed : FMath::Rand();
	FRandomStream Rng(SafeSeed ^ 0x51A5EED);
	const float Roll = Rng.FRandRange(0.f, Total);

	float Acc = GoalWeights.Money;
	if (Roll <= Acc)
	{
		return EBTZBotLongTermGoal::Money;
	}
	Acc += GoalWeights.RevealZone;
	if (Roll <= Acc)
	{
		return EBTZBotLongTermGoal::RevealZone;
	}
	Acc += GoalWeights.KillTarget;
	if (Roll <= Acc)
	{
		return EBTZBotLongTermGoal::KillTarget;
	}
	return EBTZBotLongTermGoal::Survive;
}

EBTZBotLongTermGoal UBTZBotMotivationComponent::ChooseLongTermGoal() const
{
	const APawn* PawnOwner = Cast<APawn>(GetOwner());
	if (!PawnOwner)
	{
		return EBTZBotLongTermGoal::RevealZone;
	}

	const AController* C = PawnOwner->GetController();
	const AAIController* AIC = Cast<AAIController>(C);
	if (!AIC)
	{
		return EBTZBotLongTermGoal::RevealZone;
	}

	const UAIPerceptionComponent* Perc = AIC->FindComponentByClass<UAIPerceptionComponent>();
	const ABTZBaseCharacter* SelfChar = Cast<ABTZBaseCharacter>(PawnOwner);
	if (!SelfChar)
	{
		return EBTZBotLongTermGoal::RevealZone;
	}

	// Если видим/слышим hostile персонажей: приоритет — KillTarget.
	if (Perc)
	{
		TArray<AActor*> SightActors;
		Perc->GetCurrentlyPerceivedActors(UAISense_Sight::StaticClass(), SightActors);
		for (AActor* A : SightActors)
		{
			const ABTZBaseCharacter* Other = Cast<ABTZBaseCharacter>(A);
			if (!Other) continue;
			if (UBTZFactionLibrary::QueryAttitudeBetweenCharacters(SelfChar, Other) == EBTZAttitude::Hostile)
			{
				return EBTZBotLongTermGoal::KillTarget;
			}
		}

		TArray<AActor*> HearingActors;
		Perc->GetCurrentlyPerceivedActors(UAISense_Hearing::StaticClass(), HearingActors);
		for (AActor* A : HearingActors)
		{
			const ABTZBaseCharacter* Other = Cast<ABTZBaseCharacter>(A);
			if (!Other) continue;
			if (UBTZFactionLibrary::QueryAttitudeBetweenCharacters(SelfChar, Other) == EBTZAttitude::Hostile)
			{
				return EBTZBotLongTermGoal::KillTarget;
			}
		}
	}

	// Иначе выбираем по профилю.
	// Если агрессия достаточно высокая — выбираем цель "убить", даже когда сейчас никого не видим.
	// Это нужно, чтобы mind-state мог переходить в SearchEnemy и имитировать поиск.
	if (DriveProfile.Aggression >= 0.6f)
	{
		return EBTZBotLongTermGoal::KillTarget;
	}

	if (DriveProfile.Greed >= DriveProfile.Curiosity)
	{
		return EBTZBotLongTermGoal::Money;
	}
	return EBTZBotLongTermGoal::RevealZone;
}

