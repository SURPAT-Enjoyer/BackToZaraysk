#include "BTZBotSquadRoleProfile.h"

FPrimaryAssetId UBTZBotSquadRoleProfile::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("BTZBotSquadRole"), GetFName());
}

void UBTZBotSquadRoleProfile::FillDefaultCombatTuningForRole(
	const EBTZBotSquadRole Role,
	FBTZBotBehaviorCombatTuning& OutCombat,
	FText& OutName)
{
	OutCombat = FBTZBotBehaviorCombatTuning{};

	switch (Role)
	{
	case EBTZBotSquadRole::Leader:
		OutName = NSLOCTEXT("BTZSquad", "Leader", "Leader");
		OutCombat.CoverSeekChance = 0.2f;
		OutCombat.DesiredDistanceMinMul = 1.f;
		OutCombat.RetreatDistanceMul = 0.95f;
		break;
	case EBTZBotSquadRole::Assault:
		OutName = NSLOCTEXT("BTZSquad", "Assault", "Assault");
		OutCombat.DesiredDistanceMinMul = 0.82f;
		OutCombat.DesiredDistanceMaxMul = 0.88f;
		OutCombat.StrafeDistanceMul = 1.15f;
		OutCombat.CoverSeekChance = 0.15f;
		break;
	case EBTZBotSquadRole::Sniper:
		OutName = NSLOCTEXT("BTZSquad", "Sniper", "Sniper");
		OutCombat.DesiredDistanceMinMul = 1.35f;
		OutCombat.DesiredDistanceMaxMul = 1.4f;
		OutCombat.StrafeIntervalMinMul = 1.35f;
		OutCombat.StrafeDistanceMul = 0.65f;
		OutCombat.CoverSeekChance = 0.35f;
		OutCombat.StationaryMaxMul = 1.4f;
		break;
	case EBTZBotSquadRole::Support:
		OutName = NSLOCTEXT("BTZSquad", "Support", "Support");
		OutCombat.FireBurstPauseChanceMul = 0.75f;
		OutCombat.DesiredDistanceMinMul = 1.05f;
		OutCombat.CoverSeekChance = 0.28f;
		break;
	case EBTZBotSquadRole::Heavy:
		OutName = NSLOCTEXT("BTZSquad", "Heavy", "Heavy");
		OutCombat.StationaryMaxMul = 1.35f;
		OutCombat.CoverSeekChance = 0.4f;
		OutCombat.FireIntervalScaleMinMul = 1.2f;
		OutCombat.FireIntervalScaleMaxMul = 1.25f;
		OutCombat.RetreatDistanceMul = 1.1f;
		break;
	case EBTZBotSquadRole::Medic:
		OutName = NSLOCTEXT("BTZSquad", "Medic", "Medic");
		OutCombat.CoverSeekChance = 0.45f;
		OutCombat.RetreatDistanceMul = 1.25f;
		OutCombat.CoverWhileGoodFireChance = 0.12f;
		OutCombat.OffFireSideStepMul = 1.2f;
		break;
	case EBTZBotSquadRole::Engineer:
		OutName = NSLOCTEXT("BTZSquad", "Engineer", "Engineer");
		OutCombat.CoverSeekChance = 0.38f;
		OutCombat.LeanPeekHoldMul = 1.2f;
		OutCombat.OffFireForwardStepMul = 0.85f;
		break;
	default:
		OutName = NSLOCTEXT("BTZSquad", "Unknown", "Unknown");
		break;
	}
}
