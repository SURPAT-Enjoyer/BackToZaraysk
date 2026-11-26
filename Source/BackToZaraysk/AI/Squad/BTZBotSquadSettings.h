#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "BTZBotSquadSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "BTZ Bot Squad"))
class BACKTOZARAYSK_API UBTZBotSquadSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UBTZBotSquadSettings();

	static const UBTZBotSquadSettings* Get();

	/** Множитель агрессии при 1 живом боте в скваде. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Strength", meta = (ClampMin = "0.5"))
	float AggressionMulAt1 = 1.f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Strength", meta = (ClampMin = "0.5"))
	float AggressionMulAt2 = 1.08f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Strength", meta = (ClampMin = "0.5"))
	float AggressionMulAt3 = 1.15f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Strength", meta = (ClampMin = "0.5"))
	float AggressionMulAt4 = 1.22f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Strength", meta = (ClampMin = "0.5"))
	float AggressionMulAt5 = 1.30f;

	/** Делитель осторожности (больше = меньше Caution). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Strength", meta = (ClampMin = "0.5"))
	float CautionDivisorAt1 = 1.f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Strength")
	float CautionDivisorAt2 = 1.05f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Strength")
	float CautionDivisorAt3 = 1.1f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Strength")
	float CautionDivisorAt4 = 1.15f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Strength")
	float CautionDivisorAt5 = 1.2f;

	UFUNCTION(BlueprintPure, Category = "BTZ|Squad")
	float GetAggressionMultiplierForAliveCount(int32 AliveCount) const;

	UFUNCTION(BlueprintPure, Category = "BTZ|Squad")
	float GetCautionDivisorForAliveCount(int32 AliveCount) const;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Tactics", meta = (ClampMin = "0", ClampMax = "1"))
	float MedicAssistHealthRatio = 0.45f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Tactics", meta = (ClampMin = "200"))
	float FlankLateralOffsetCm = 520.f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Tactics", meta = (ClampMin = "0"))
	float FlankForwardOffsetCm = 280.f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Tactics", meta = (ClampMin = "0.5"))
	float SuppressDistanceMul = 1.12f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Tactics", meta = (ClampMin = "0.5"))
	float AssaultAdvanceDistanceMul = 0.82f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Tactics", meta = (ClampMin = "0.5"))
	float SniperAdvanceDistanceMul = 1.22f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Debug")
	bool bDrawSquadDebug = true;

	/** Разрешить объединение неполных сквадов одной фракции. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Merge")
	bool bEnableSquadMerge = true;

	/** Интервал проверки кандидатов на объединение (с). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Merge", meta = (ClampMin = "1"))
	float MergeEvaluationIntervalSec = 8.f;

	/** Шанс начать объединение при выполнении условий (0..1). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Merge", meta = (ClampMin = "0", ClampMax = "1"))
	float MergeChance = 0.2f;

	/** Макс. дистанция между сквадами для решения об объединении (см). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Merge", meta = (ClampMin = "500"))
	float MergeDiscoveryRadiusCm = 12000.f;

	/** Дистанция между лидерами для завершения объединения (см). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Merge", meta = (ClampMin = "50"))
	float MergeMeetCompleteRadiusCm = 280.f;

	/** Пауза перед повторным участием в объединении после успешного слияния (с). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Merge", meta = (ClampMin = "0"))
	float MergeCooldownSec = 90.f;

	/** После объединения сквад считается полным, пока живых >= этого числа. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Squad|Merge", meta = (ClampMin = "1"))
	int32 MergeFullSquadMinAlive = 5;
};
