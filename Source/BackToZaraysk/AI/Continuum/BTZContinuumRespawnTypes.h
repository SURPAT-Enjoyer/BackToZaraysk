#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BTZContinuumRespawnTypes.generated.h"

class UBTZContinuumRespawnSquadDefinition;

/**
 * Стартовый контроль фракции якоря (редактор).
 * None — никто не контролирует до появления ботов; Random — один детерминированный ролл при создании runtime.
 * Дальше контроль перезаписывается живыми агентами (и сохраняется на пустом якоре).
 */
UENUM(BlueprintType)
enum class EBTZAnchorInitialFactionChoice : uint8
{
	None UMETA(DisplayName = "None"),
	Random UMETA(DisplayName = "Random"),
	Neutral UMETA(DisplayName = "Neutral"),
	Bandits UMETA(DisplayName = "Bandits"),
	Military UMETA(DisplayName = "Military"),
	Duty UMETA(DisplayName = "Duty"),
	Civilians UMETA(DisplayName = "Civilians"),
	Wildlife UMETA(DisplayName = "Wildlife"),
	Mutants UMETA(DisplayName = "Mutants"),
};

/**
 * Стартовый контроль вида якоря (редактор).
 * None / Random — как у фракции; при Random согласуется с фракцией (человек / wildlife / mutants).
 */
UENUM(BlueprintType)
enum class EBTZAnchorInitialSpeciesChoice : uint8
{
	None UMETA(DisplayName = "None"),
	Random UMETA(DisplayName = "Random"),
	Human UMETA(DisplayName = "Human"),
	Wolf UMETA(DisplayName = "Wolf"),
	Boar UMETA(DisplayName = "Boar"),
	Dog UMETA(DisplayName = "Dog"),
	Bloodsucker UMETA(DisplayName = "Bloodsucker"),
	Zombie UMETA(DisplayName = "Zombie"),
	PseudoGiant UMETA(DisplayName = "Pseudo Giant"),
};

/**
 * Один вариант респавна на якоре Continuum.
 * Вероятность — вес при выборе среди готовых записей; таймер — игровые минуты до следующего спавна.
 */
USTRUCT(BlueprintType)
struct FBTZContinuumRespawnSquadEntry
{
	GENERATED_BODY()

	/** Относительный вес / шанс выбора среди готовых записей (0 = не выбирать). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Respawn", meta = (ClampMin = "0"))
	float SpawnProbability = 1.f;

	/**
	 * Игровые минуты, раньше которых спавн этой записи невозможен
	 * (после старта кампании / после предыдущего успешного спавна этой же записи).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Respawn", meta = (ClampMin = "0"))
	float MinGameMinutesBeforeSpawn = 30.f;

	/** Условия нарратива (все должны выполниться; пусто = всегда ок). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Respawn")
	TArray<FBTZNarrativeCondition> SpawnConditions;

	/** Шаблон сквада для спавна. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Respawn")
	TObjectPtr<UBTZContinuumRespawnSquadDefinition> SquadDefinition;
};

/** Runtime-таймеры и контроль якоря (сохраняется в Continuum save / Global snapshot). */
USTRUCT(BlueprintType)
struct FBTZContinuumAnchorRespawnRuntime
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Respawn")
	FName MapId = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Respawn")
	int32 AnchorId = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Respawn")
	bool bEnableRespawn = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Respawn")
	TArray<FBTZContinuumRespawnSquadEntry> Entries;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Respawn")
	TArray<float> EntryCooldownRemainingGameMinutes;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Respawn")
	EBTZFactionId ControllingFaction = EBTZFactionId::None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Respawn")
	EBTZSpeciesId ControllingSpecies = EBTZSpeciesId::None;

	/** Постоянная база: контроль не пересчитывается по агентам / contested. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Respawn")
	bool bControlLocked = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Respawn")
	bool bContested = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Respawn")
	FVector AnchorWorldLocation = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Respawn")
	float AnchorYawDegrees = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Respawn")
	int32 ZoneId = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Respawn")
	int32 MaxOccupants = 0;
};

/** Статический оффлайн-конфиг респавна на узле Global World Graph (непосещенные карты). */
USTRUCT(BlueprintType)
struct FBTZGlobalWorldGraphAnchorRespawn
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn", meta = (ClampMin = "1"))
	int32 AnchorId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn")
	bool bEnableRespawn = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn", meta = (EditCondition = "bEnableRespawn"))
	TArray<FBTZContinuumRespawnSquadEntry> RespawnSquads;

	/** Стартовый хозяин (None / Random / конкретная фракция). См. якорь. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn", meta = (EditCondition = "bEnableRespawn"))
	EBTZAnchorInitialFactionChoice InitialControllingFaction = EBTZAnchorInitialFactionChoice::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn", meta = (EditCondition = "bEnableRespawn"))
	EBTZAnchorInitialSpeciesChoice InitialControllingSpecies = EBTZAnchorInitialSpeciesChoice::None;

	/** Постоянный хозяин (None+None = динамический контроль). См. якорь. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn", meta = (EditCondition = "bEnableRespawn"))
	EBTZAnchorInitialFactionChoice PermanentControllingFaction = EBTZAnchorInitialFactionChoice::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn", meta = (EditCondition = "bEnableRespawn"))
	EBTZAnchorInitialSpeciesChoice PermanentControllingSpecies = EBTZAnchorInitialSpeciesChoice::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn")
	FVector FallbackWorldLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn")
	float FallbackYawDegrees = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn")
	int32 ZoneId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn", meta = (ClampMin = "0"))
	int32 MaxOccupants = 0;
};
