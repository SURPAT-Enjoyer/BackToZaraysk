#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumRespawnTypes.h"
#include "BackToZaraysk/AI/Loadout/BTZBotRankTypes.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadTypes.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "Engine/DataAsset.h"
#include "Engine/World.h"
#include "BTZGlobalWorldGraphAsset.generated.h"

class ABTZBotCharacter;

UENUM(BlueprintType)
enum class EBTZPopulationFactionChoice : uint8
{
	Random UMETA(DisplayName = "Random"),
	Neutral UMETA(DisplayName = "Neutral"),
	Bandits UMETA(DisplayName = "Bandits"),
	Military UMETA(DisplayName = "Military"),
	Duty UMETA(DisplayName = "Duty"),
	Civilians UMETA(DisplayName = "Civilians"),
	Wildlife UMETA(DisplayName = "Wildlife"),
	Mutants UMETA(DisplayName = "Mutants"),
};

UENUM(BlueprintType)
enum class EBTZPopulationRankChoice : uint8
{
	Random UMETA(DisplayName = "Random"),
	Recruit UMETA(DisplayName = "Recruit"),
	Regular UMETA(DisplayName = "Regular"),
	Veteran UMETA(DisplayName = "Veteran"),
	Elite UMETA(DisplayName = "Elite"),
};

UENUM(BlueprintType)
enum class EBTZPopulationGoalChoice : uint8
{
	Random UMETA(DisplayName = "Random"),
	None UMETA(DisplayName = "None"),
	Money UMETA(DisplayName = "Money"),
	RevealZone UMETA(DisplayName = "RevealZone"),
	Migration UMETA(DisplayName = "Migration"),
	Trade UMETA(DisplayName = "Trade"),
	KillTarget UMETA(DisplayName = "KillTarget"),
	Survive UMETA(DisplayName = "Survive"),
};

UENUM(BlueprintType)
enum class EBTZPopulationRoleChoice : uint8
{
	Random UMETA(DisplayName = "Random"),
	Leader UMETA(DisplayName = "Leader"),
	Assault UMETA(DisplayName = "Assault"),
	Sniper UMETA(DisplayName = "Sniper"),
	Support UMETA(DisplayName = "Support"),
	Heavy UMETA(DisplayName = "Heavy"),
	Medic UMETA(DisplayName = "Medic"),
	Engineer UMETA(DisplayName = "Engineer"),
};

USTRUCT(BlueprintType)
struct FBTZGlobalWorldGraphEdge
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel")
	FName TargetMapId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel")
	float TravelCostSec = 60.f;
};

/** Участник стартового сквада. Позиция берётся от SpawnAnchorId + RelativeLocation. */
USTRUCT(BlueprintType)
struct FBTZGlobalPopulationMemberSeed
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Population")
	TSubclassOf<ABTZBotCharacter> BotClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Population")
	EBTZPopulationRoleChoice Role = EBTZPopulationRoleChoice::Random;

	/** Смещение от SpawnAnchor (см). Можно оставить Zero. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Population")
	FVector RelativeLocation = FVector::ZeroVector;
};

/**
 * Стартовый сквад на карте.
 * Дизайнеру достаточно указать AnchorId — координаты берутся из ABTZContinuumAnchor на карте.
 */
USTRUCT(BlueprintType)
struct FBTZGlobalPopulationSquadSeed
{
	GENERATED_BODY()

	/**
	 * Id ABTZContinuumAnchor на этой карте.
	 * Сквад появляется у этого якоря и стартует привязанным к нему.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Population", meta = (ClampMin = "1"))
	int32 SpawnAnchorId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Population")
	EBTZPopulationFactionChoice Faction = EBTZPopulationFactionChoice::Random;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Population")
	EBTZPopulationRankChoice BotRank = EBTZPopulationRankChoice::Random;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Population")
	EBTZPopulationGoalChoice InitialLongTermGoal = EBTZPopulationGoalChoice::Random;

	/** 0 = seed выведется автоматически; иначе детерминированный random. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Population")
	int32 SquadRandomSeed = 0;

	/** Состав сквада. Если нет явного Leader, первый участник станет лидером. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Population")
	TArray<FBTZGlobalPopulationMemberSeed> Members;
};

USTRUCT(BlueprintType)
struct FBTZGlobalWorldGraphNode
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel")
	FName MapId = NAME_None;

	/** Map asset — pick from Content Browser. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel", meta = (AllowedClasses = "/Script/Engine.World"))
	TSoftObjectPtr<UWorld> Map;

	/** Насколько локация интересна для исследования / миграции. 0 = не привлекает, 1 = очень привлекает. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel|AI", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ExplorationScore = 0.f;

	/** Насколько локация подходит для торговли. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel|AI", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TradeScore = 0.f;

	/** Насколько локация богата на заработок / добычу. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel|AI", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WealthScore = 0.f;

	/** Насколько локация безопасна для выживания. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel|AI", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SafetyScore = 0.f;

	/** Насколько локация перспективна для поиска врагов / конфликта. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel|AI", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ConflictScore = 0.f;

	/**
	 * Макс. число сквадов на локации (люди / животные / монстры).
	 * Solo-бот считается отдельным сквадом. 0 = без лимита.
	 * При заполнении новые не-сюжетные сквады не выбирают карту целью миграции / респавна.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel|Population", meta = (ClampMin = "0"))
	int32 BotCapacity = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel")
	TArray<FBTZGlobalWorldGraphEdge> Edges;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel|Population")
	TArray<FBTZGlobalPopulationSquadSeed> Population;

	/**
	 * Респавн якорей на непосещенных / выгруженных картах.
	 * На загруженной карте источник истины — ABTZContinuumAnchor (синхронизируется в runtime).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel|Respawn")
	TArray<FBTZGlobalWorldGraphAnchorRespawn> AnchorRespawns;
};

UCLASS(BlueprintType)
class BACKTOZARAYSK_API UBTZGlobalWorldGraphAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel")
	TArray<FBTZGlobalWorldGraphNode> Nodes;
};
