#include "BTZBotBehaviorApplicator.h"

#include "BTZBotBehaviorArchetype.h"
#include "BTZBotBehaviorRegistry.h"
#include "BackToZaraysk/AI/BTZAIController.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/AI/BTZBotCombatComponent.h"
#include "BackToZaraysk/AI/BTZBotMindComponent.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BackToZaraysk/AI/Loadout/BTZBotLoadoutProfile.h"
#include "BackToZaraysk/AI/Loadout/BTZBotLoadoutRegistry.h"

int32 UBTZBotBehaviorApplicator::MakeBehaviorSeed(const APawn* Pawn)
{
	if (!Pawn)
	{
		return FMath::Rand();
	}
	int32 Seed = Pawn->GetUniqueID();
	if (const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(Pawn))
	{
		Seed ^= Bot->LoadoutRandomSeed;
		Seed ^= static_cast<int32>(Bot->BotRank);
		Seed ^= static_cast<int32>(Bot->GetFactionId());
	}
	return Seed != 0 ? Seed : FMath::Rand();
}

static void ApplyCombatTuningToController(ABTZAIController* Controller, const FBTZBotBehaviorCombatTuning& T)
{
	if (!Controller)
	{
		return;
	}

	const float BaseMin = Controller->GetCombatDesiredDistanceMinBase();
	const float BaseMax = Controller->GetCombatDesiredDistanceMaxBase();
	const float BaseTol = Controller->GetCombatDistanceToleranceBase();
	const float BaseStrafeMinI = Controller->GetCombatStrafeIntervalMinBase();
	const float BaseStrafeMaxI = Controller->GetCombatStrafeIntervalMaxBase();
	const float BaseStrafeDist = Controller->GetCombatStrafeDistanceBase();
	const float BaseLeanHold = Controller->GetCombatLeanPeekHoldBase();
	const float BaseStationaryMax = Controller->GetCombatStationaryMaxBase();
	const float BaseSearchDur = Controller->GetSearchEnemyDurationBase();
	const float BaseCoverMove = Controller->GetCombatCoverTacticalMoveBase();

	Controller->SetPersonalityCoverTuning(T.CoverWhileGoodFireChance, T.CoverSeekChance, T.OffFireSideStepMul, T.OffFireForwardStepMul);

	const float TunedMin = FMath::Max(150.f, BaseMin * T.DesiredDistanceMinMul);
	Controller->SetCombatRangeTuning(
		TunedMin,
		FMath::Max(TunedMin + 150.f, BaseMax * T.DesiredDistanceMaxMul),
		FMath::Max(50.f, BaseTol * T.DistanceToleranceMul));

	const float TunedStrafeMin = FMath::Max(0.2f, BaseStrafeMinI * T.StrafeIntervalMinMul);
	Controller->SetCombatMovementTuning(
		TunedStrafeMin,
		FMath::Max(TunedStrafeMin, BaseStrafeMaxI * T.StrafeIntervalMaxMul),
		FMath::Max(150.f, BaseStrafeDist * T.StrafeDistanceMul),
		FMath::Max(0.1f, BaseLeanHold * T.LeanPeekHoldMul),
		FMath::Max(1.f, BaseStationaryMax * T.StationaryMaxMul),
		FMath::Max(0.5f, BaseSearchDur * T.SearchEnemyDurationMul),
		FMath::Max(0.5f, BaseCoverMove * T.CoverTacticalMoveMul));
}

static void ApplyCombatTuningToComponent(UBTZBotCombatComponent* Combat, const FBTZBotBehaviorCombatTuning& T)
{
	if (!Combat)
	{
		return;
	}
	Combat->ApplyBehaviorCombatTuning(T);
}

void UBTZBotBehaviorApplicator::ApplyArchetype(
	APawn* Pawn,
	ABTZAIController* Controller,
	const UBTZBotBehaviorArchetype* Archetype,
	const int32 Seed)
{
	if (!Pawn || !Controller || !Archetype)
	{
		return;
	}

	Controller->SetActiveBehaviorArchetype(Archetype);

	ApplyCombatTuningToController(Controller, Archetype->CombatTuning);

	if (UBTZBotCombatComponent* Combat = Pawn->FindComponentByClass<UBTZBotCombatComponent>())
	{
		ApplyCombatTuningToComponent(Combat, Archetype->CombatTuning);
	}
	if (UBTZBotMotivationComponent* Mot = Pawn->FindComponentByClass<UBTZBotMotivationComponent>())
	{
		Mot->ApplyBehaviorArchetype(Archetype->DriveProfile, Archetype->GoalWeights, Seed);
	}
	if (UBTZBotMindComponent* Mind = Pawn->FindComponentByClass<UBTZBotMindComponent>())
	{
		Mind->ApplyBehaviorArchetype(Archetype->MindTuning, Archetype->DriveProfile);
	}
}

void UBTZBotBehaviorApplicator::ApplyFallbackPreset(
	APawn* Pawn,
	ABTZAIController* Controller,
	const EBTZBotBehaviorFallbackPreset Preset,
	const int32 Seed)
{
	FBTZBotDriveProfile Drive;
	FBTZBotBehaviorGoalWeights Goals;
	FBTZBotBehaviorMindTuning Mind;
	FBTZBotBehaviorCombatTuning Combat;
	FText DisplayName;
	UBTZBotBehaviorArchetype::FillFallbackPreset(Preset, Drive, Goals, Mind, Combat, DisplayName);

	Controller->SetActiveBehaviorDisplayName(DisplayName);

	ApplyCombatTuningToController(Controller, Combat);
	if (UBTZBotCombatComponent* CombatComp = Pawn ? Pawn->FindComponentByClass<UBTZBotCombatComponent>() : nullptr)
	{
		ApplyCombatTuningToComponent(CombatComp, Combat);
	}
	if (UBTZBotMotivationComponent* Mot = Pawn ? Pawn->FindComponentByClass<UBTZBotMotivationComponent>() : nullptr)
	{
		Mot->ApplyBehaviorArchetype(Drive, Goals, Seed);
	}
	if (UBTZBotMindComponent* MindComp = Pawn ? Pawn->FindComponentByClass<UBTZBotMindComponent>() : nullptr)
	{
		MindComp->ApplyBehaviorArchetype(Mind, Drive);
	}
}
