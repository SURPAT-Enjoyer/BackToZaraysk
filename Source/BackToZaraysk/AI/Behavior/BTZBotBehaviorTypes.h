#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/AI/Loadout/BTZBotLoadoutTypes.h"
#include "BTZBotBehaviorTypes.generated.h"

class UBTZBotBehaviorArchetype;

/** Встроенный пресет, если в Project Settings нет Data Asset'ов. */
UENUM(BlueprintType)
enum class EBTZBotBehaviorFallbackPreset : uint8
{
	Balanced UMETA(DisplayName = "Balanced"),
	Cowardly UMETA(DisplayName = "Cowardly"),
	Aggressive UMETA(DisplayName = "Aggressive"),
};

USTRUCT(BlueprintType)
struct FBTZBotBehaviorWeightedEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Behavior")
	TSoftObjectPtr<UBTZBotBehaviorArchetype> Archetype;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Behavior", meta = (ClampMin = "0.01", UIMin = "0.01"))
	float Weight = 1.f;
};

USTRUCT(BlueprintType)
struct FBTZBotBehaviorPoolEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Behavior")
	FBTZBotLoadoutKey Key;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Behavior")
	TArray<FBTZBotBehaviorWeightedEntry> Archetypes;
};

USTRUCT(BlueprintType)
struct FBTZBotBehaviorGoalWeights
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Goals", meta = (ClampMin = "0"))
	float Money = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Goals", meta = (ClampMin = "0"))
	float RevealZone = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Goals", meta = (ClampMin = "0"))
	float KillTarget = 0.30f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Goals", meta = (ClampMin = "0"))
	float Survive = 0.f;
};

USTRUCT(BlueprintType)
struct FBTZBotBehaviorMindTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Mind", meta = (ClampMin = "0"))
	float FearFromThreatMul = 1.f;

	/** Добавка к Fear при низком HP (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Mind", meta = (ClampMin = "0"))
	float FearFromLowHealth = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Mind", meta = (ClampMin = "0", ClampMax = "1"))
	float LowHealthRatioThreshold = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Mind", meta = (ClampMin = "0", ClampMax = "1"))
	float PanicThreshold = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Mind", meta = (ClampMin = "0", ClampMax = "1"))
	float CombatThreatThreshold = 0.75f;

	/** При высокой угрозе агрессивный архетип реже уходит в Panic. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Mind", meta = (ClampMin = "0"))
	float CombatOverPanicThreatBias = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Mind", meta = (ClampMin = "0.1"))
	float ThreatScale = 1.f;
};

USTRUCT(BlueprintType)
struct FBTZBotBehaviorCombatTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Cover", meta = (ClampMin = "0", ClampMax = "1"))
	float CoverWhileGoodFireChance = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Cover", meta = (ClampMin = "0", ClampMax = "1"))
	float CoverSeekChance = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Movement", meta = (ClampMin = "0.25"))
	float OffFireSideStepMul = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Movement", meta = (ClampMin = "0.25"))
	float OffFireForwardStepMul = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Range", meta = (ClampMin = "0.5"))
	float DesiredDistanceMinMul = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Range", meta = (ClampMin = "0.5"))
	float DesiredDistanceMaxMul = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Range", meta = (ClampMin = "0.5"))
	float DistanceToleranceMul = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Movement", meta = (ClampMin = "0.5"))
	float StrafeIntervalMinMul = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Movement", meta = (ClampMin = "0.5"))
	float StrafeIntervalMaxMul = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Movement", meta = (ClampMin = "0.5"))
	float StrafeDistanceMul = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Lean", meta = (ClampMin = "0.5"))
	float LeanPeekHoldMul = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Movement", meta = (ClampMin = "0.5"))
	float StationaryMaxMul = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Search", meta = (ClampMin = "0.5"))
	float SearchEnemyDurationMul = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Cover", meta = (ClampMin = "0.5"))
	float CoverTacticalMoveMul = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Retreat", meta = (ClampMin = "0.5"))
	float RetreatDistanceMul = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Accuracy", meta = (ClampMin = "0.5"))
	float BotAccuracyMoaMultiplierMul = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Accuracy", meta = (ClampMin = "0"))
	float BotExtraAccuracyMoaAdd = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Accuracy", meta = (ClampMin = "0.5"))
	float BotMinAccuracyMoaMul = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Fire", meta = (ClampMin = "0.5"))
	float FireIntervalScaleMinMul = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Fire", meta = (ClampMin = "0.5"))
	float FireIntervalScaleMaxMul = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Fire")
	int32 FireBurstShotsMinOffset = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Fire")
	int32 FireBurstShotsMaxOffset = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior|Combat|Fire", meta = (ClampMin = "0.5"))
	float FireBurstPauseChanceMul = 1.f;
};
