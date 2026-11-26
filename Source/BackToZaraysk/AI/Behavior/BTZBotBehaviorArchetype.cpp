#include "BTZBotBehaviorArchetype.h"

FPrimaryAssetId UBTZBotBehaviorArchetype::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("BTZBotBehavior"), GetFName());
}

void UBTZBotBehaviorArchetype::FillFallbackPreset(
	const EBTZBotBehaviorFallbackPreset Preset,
	FBTZBotDriveProfile& OutDrive,
	FBTZBotBehaviorGoalWeights& OutGoals,
	FBTZBotBehaviorMindTuning& OutMind,
	FBTZBotBehaviorCombatTuning& OutCombat,
	FText& OutDisplayName)
{
	OutDrive = FBTZBotDriveProfile{};
	OutGoals = FBTZBotBehaviorGoalWeights{};
	OutMind = FBTZBotBehaviorMindTuning{};
	OutCombat = FBTZBotBehaviorCombatTuning{};

	switch (Preset)
	{
	case EBTZBotBehaviorFallbackPreset::Cowardly:
		OutDisplayName = NSLOCTEXT("BTZBotBehavior", "Cowardly", "Cowardly");
		OutDrive.Caution = 0.65f;
		OutDrive.Aggression = 0.25f;
		OutDrive.Greed = 0.45f;
		OutDrive.Curiosity = 0.4f;
		OutGoals.Money = 0.25f;
		OutGoals.RevealZone = 0.35f;
		OutGoals.KillTarget = 0.15f;
		OutGoals.Survive = 0.25f;
		OutMind.FearFromThreatMul = 1.35f;
		OutMind.FearFromLowHealth = 0.45f;
		OutMind.PanicThreshold = 0.45f;
		OutMind.CombatThreatThreshold = 0.75f;
		OutMind.CombatOverPanicThreatBias = 0.f;
		OutCombat.CoverWhileGoodFireChance = 0.35f;
		OutCombat.CoverSeekChance = 0.60f;
		OutCombat.OffFireSideStepMul = 1.25f;
		OutCombat.OffFireForwardStepMul = 1.15f;
		OutCombat.DesiredDistanceMinMul = 1.15f;
		OutCombat.DesiredDistanceMaxMul = 1.25f;
		OutCombat.DistanceToleranceMul = 1.15f;
		OutCombat.StrafeIntervalMinMul = 0.8f;
		OutCombat.StrafeIntervalMaxMul = 0.9f;
		OutCombat.StrafeDistanceMul = 0.75f;
		OutCombat.LeanPeekHoldMul = 1.55f;
		OutCombat.StationaryMaxMul = 0.6f;
		OutCombat.SearchEnemyDurationMul = 1.25f;
		OutCombat.CoverTacticalMoveMul = 1.15f;
		OutCombat.RetreatDistanceMul = 1.35f;
		OutCombat.BotAccuracyMoaMultiplierMul = 1.1f;
		OutCombat.BotExtraAccuracyMoaAdd = 0.5f;
		break;

	case EBTZBotBehaviorFallbackPreset::Aggressive:
		OutDisplayName = NSLOCTEXT("BTZBotBehavior", "Aggressive", "Aggressive");
		OutDrive.Aggression = 0.85f;
		OutDrive.Caution = 0.15f;
		OutDrive.Greed = 0.4f;
		OutDrive.Curiosity = 0.35f;
		OutGoals.Money = 0.2f;
		OutGoals.RevealZone = 0.2f;
		OutGoals.KillTarget = 0.6f;
		OutMind.FearFromThreatMul = 0.65f;
		OutMind.FearFromLowHealth = 0.1f;
		OutMind.PanicThreshold = 0.92f;
		OutMind.CombatThreatThreshold = 0.7f;
		OutMind.CombatOverPanicThreatBias = 0.15f;
		OutCombat.CoverWhileGoodFireChance = 0.03f;
		OutCombat.CoverSeekChance = 0.18f;
		OutCombat.OffFireSideStepMul = 0.85f;
		OutCombat.OffFireForwardStepMul = 0.9f;
		OutCombat.DesiredDistanceMinMul = 0.85f;
		OutCombat.DesiredDistanceMaxMul = 0.9f;
		OutCombat.DistanceToleranceMul = 0.9f;
		OutCombat.StrafeIntervalMinMul = 1.1f;
		OutCombat.StrafeIntervalMaxMul = 1.15f;
		OutCombat.StrafeDistanceMul = 1.1f;
		OutCombat.LeanPeekHoldMul = 0.75f;
		OutCombat.StationaryMaxMul = 1.25f;
		OutCombat.SearchEnemyDurationMul = 0.85f;
		OutCombat.CoverTacticalMoveMul = 0.85f;
		OutCombat.RetreatDistanceMul = 0.75f;
		OutCombat.BotAccuracyMoaMultiplierMul = 0.95f;
		OutCombat.FireBurstShotsMinOffset = 1;
		OutCombat.FireBurstShotsMaxOffset = 2;
		OutCombat.FireBurstPauseChanceMul = 0.85f;
		break;

	case EBTZBotBehaviorFallbackPreset::Balanced:
	default:
		OutDisplayName = NSLOCTEXT("BTZBotBehavior", "Balanced", "Balanced");
		OutDrive.Aggression = 0.5f;
		OutDrive.Caution = 0.35f;
		OutGoals.Money = 0.35f;
		OutGoals.RevealZone = 0.35f;
		OutGoals.KillTarget = 0.30f;
		OutCombat.CoverWhileGoodFireChance = 0.05f;
		OutCombat.CoverSeekChance = 0.25f;
		break;
	}
}
