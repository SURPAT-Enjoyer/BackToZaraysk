#include "BTZBotSquadBehaviorApplicator.h"

#include "BTZBotSquad.h"
#include "BTZBotSquadRoleProfile.h"
#include "BTZBotSquadSettings.h"
#include "BackToZaraysk/AI/BTZAIController.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/AI/BTZBotCombatComponent.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BackToZaraysk/AI/Behavior/BTZBotBehaviorApplicator.h"

static void ApplyRoleCombatToController(ABTZAIController* Controller, const FBTZBotBehaviorCombatTuning& T)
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

	Controller->SetPersonalityCoverTuning(
		T.CoverWhileGoodFireChance,
		T.CoverSeekChance,
		T.OffFireSideStepMul,
		T.OffFireForwardStepMul);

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

void UBTZBotSquadBehaviorApplicator::ApplyMemberModifiers(ABTZBotCharacter* Bot, const ABTZBotSquad* Squad)
{
	if (!Bot || !Squad || !Bot->HasAuthority())
	{
		return;
	}

	const int32 Alive = Squad->GetAliveMemberCount();
	const UBTZBotSquadSettings* Settings = UBTZBotSquadSettings::Get();
	const float AggMul = Settings ? Settings->GetAggressionMultiplierForAliveCount(Alive) : 1.f;
	const float CautionDiv = Settings ? Settings->GetCautionDivisorForAliveCount(Alive) : 1.f;

	if (UBTZBotMotivationComponent* Mot = Bot->FindComponentByClass<UBTZBotMotivationComponent>())
	{
		Mot->ApplySquadStrengthModifiers(AggMul, CautionDiv);
	}

	FBTZBotBehaviorCombatTuning RoleCombat;
	FText RoleName;
	UBTZBotSquadRoleProfile::FillDefaultCombatTuningForRole(Bot->GetSquadRole(), RoleCombat, RoleName);

	if (ABTZAIController* AIC = Cast<ABTZAIController>(Bot->GetController()))
	{
		ApplyRoleCombatToController(AIC, RoleCombat);
	}
}
