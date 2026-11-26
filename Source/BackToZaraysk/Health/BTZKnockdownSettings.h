#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "BackToZaraysk/AI/Loadout/BTZBotRankTypes.h"
#include "BTZKnockdownSettings.generated.h"

class ABTZBaseCharacter;
class ABTZBotCharacter;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "BTZ Knockdown"))
class BACKTOZARAYSK_API UBTZKnockdownSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UBTZKnockdownSettings();

	/** Сколько секунд персонаж может лежать в нокдауне до смерти. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Knockdown", meta = (ClampMin = "1"))
	float KnockdownDurationSec = 30.f;

	/** Доля максимального HP по каждой части тела после поднятия. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Knockdown", meta = (ClampMin = "0.01", ClampMax = "1"))
	float ReviveHealthRatio = 0.35f;

	/** Игрок всегда уходит в нокдаун при летальном уроне (не в голову). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Knockdown", meta = (ClampMin = "0", ClampMax = "1"))
	float PlayerKnockdownChance = 1.f;

	/** Fallback, если ранг бота отсутствует в таблице. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Knockdown|Bots", meta = (ClampMin = "0", ClampMax = "1"))
	float BotKnockdownBaseChance = 0.20f;

	/** Шанс нокдауна по рангу бота. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Knockdown|Bots")
	TMap<EBTZBotRank, float> BotKnockdownChanceByRank;

	/** Макс. дистанция для поднятия из нокдауна (см). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Knockdown|Revive", meta = (ClampMin = "50"))
	float ReviveMaxDistanceCm = 350.f;

	/** Время удержания «лечения» игроком (с). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Knockdown|Revive", meta = (ClampMin = "0.5"))
	float PlayerReviveChannelSec = 5.f;

	/** Время, которое медик-бот стоит рядом перед поднятием (с). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Knockdown|Revive", meta = (ClampMin = "0.5"))
	float BotMedicReviveChannelSec = 4.f;

	/** Радиус поиска нокдауна для медика вне сквада (см). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Knockdown|Revive", meta = (ClampMin = "200"))
	float MedicKnockdownSearchRadiusCm = 2500.f;

	UFUNCTION(BlueprintPure, Category = "BTZ|Knockdown")
	float GetBotKnockdownChance(EBTZBotRank Rank) const;

	/** Может ли rescuer поднять target (friendly/neutral, target в нокдауне). */
	UFUNCTION(BlueprintPure, Category = "BTZ|Knockdown")
	static bool CanReviveKnockdownTarget(const ABTZBaseCharacter* Rescuer, const ABTZBaseCharacter* Target, float MaxDistanceCm);

	/** Может ли медик выбрать target для движения (friendly/neutral, нокдаун, в радиусе поиска). */
	UFUNCTION(BlueprintPure, Category = "BTZ|Knockdown")
	static bool CanMedicSearchKnockdownTarget(const ABTZBaseCharacter* Medic, const ABTZBaseCharacter* Target, float SearchRadiusCm);

	/** Проверка дистанции до лежащего тела с учётом ragdoll/bounds. */
	UFUNCTION(BlueprintPure, Category = "BTZ|Knockdown")
	static bool IsWithinReviveDistance(const ABTZBaseCharacter* Rescuer, const ABTZBaseCharacter* Target, float MaxDistanceCm);

	/** World bounds for knocked-down/dead ragdoll (mesh or component bounds). */
	static FBox GetKnockdownInteractBounds(const ABTZBaseCharacter* Character);

	/** Representative interact point (bounds center) for ragdolled characters. */
	static FVector GetKnockdownInteractPoint(const ABTZBaseCharacter* Character);

	/** Server: roll whether a bot enters knockdown instead of instant death. */
	bool AuthorityRollBotKnockdown(const ABTZBotCharacter* Bot, AActor* DamageCauser) const;
};
