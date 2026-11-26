#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "BackToZaraysk/AI/Behavior/BTZBotBehaviorTypes.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BackToZaraysk/AI/Loadout/BTZBotRankTypes.h"
#include "BTZBotBehaviorRegistry.generated.h"

class UBTZBotBehaviorArchetype;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "BTZ Bot Behavior"))
class BACKTOZARAYSK_API UBTZBotBehaviorRegistry : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UBTZBotBehaviorRegistry();

	static const UBTZBotBehaviorRegistry* Get();

	/** Взвешенный случайный архетип для (Faction, Rank). Seed != 0 — детерминированно. */
	UFUNCTION(BlueprintPure, Category = "BTZ|Behavior")
	const UBTZBotBehaviorArchetype* PickArchetype(EBTZFactionId Faction, EBTZBotRank Rank, int32 Seed) const;

	/** Пресет по seed, если пулы пусты. */
	EBTZBotBehaviorFallbackPreset PickFallbackPreset(int32 Seed) const;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Behavior")
	TArray<FBTZBotBehaviorPoolEntry> Pools;

	/** Используется, если для пары Faction/Rank нет пула или он пуст. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Behavior")
	TArray<FBTZBotBehaviorWeightedEntry> FallbackPool;
};
