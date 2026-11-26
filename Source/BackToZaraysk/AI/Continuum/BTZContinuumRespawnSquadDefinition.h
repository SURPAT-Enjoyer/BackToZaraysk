#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BackToZaraysk/AI/Continuum/BTZGlobalWorldGraphAsset.h"
#include "BackToZaraysk/AI/Loadout/BTZBotRankTypes.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadTypes.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BTZContinuumRespawnSquadDefinition.generated.h"

class ABTZBotCharacter;
class UBTZBotSquadTemplate;

/** Выбор вида для респавна. FromBotClass = старый None (CDO / Human). */
UENUM(BlueprintType)
enum class EBTZRespawnSpeciesChoice : uint8
{
	FromBotClass UMETA(DisplayName = "From Bot Class"),
	Random UMETA(DisplayName = "Random"),
	Human UMETA(DisplayName = "Human"),
	Wolf UMETA(DisplayName = "Wolf"),
	Boar UMETA(DisplayName = "Boar"),
	Dog UMETA(DisplayName = "Dog"),
	Bloodsucker UMETA(DisplayName = "Bloodsucker"),
	Zombie UMETA(DisplayName = "Zombie"),
	PseudoGiant UMETA(DisplayName = "Pseudo Giant"),
};

/** Идентичность сквада после резолва Random / FromBotClass. */
USTRUCT(BlueprintType)
struct FBTZContinuumRespawnResolvedIdentity
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Respawn")
	EBTZFactionId FactionId = EBTZFactionId::Bandits;

	UPROPERTY(BlueprintReadOnly, Category = "Respawn")
	EBTZSpeciesId SpeciesId = EBTZSpeciesId::Human;

	UPROPERTY(BlueprintReadOnly, Category = "Respawn")
	EBTZBotRank BotRank = EBTZBotRank::Regular;

	UPROPERTY(BlueprintReadOnly, Category = "Respawn")
	EBTZBotLongTermGoal LongTermGoal = EBTZBotLongTermGoal::None;
};

/**
 * Data Asset состава сквада для Continuum Anchor Respawn.
 * Faction / Species / Rank / Goal поддерживают Random.
 */
UCLASS(BlueprintType)
class BACKTOZARAYSK_API UBTZContinuumRespawnSquadDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn|Squad")
	EBTZPopulationFactionChoice Faction = EBTZPopulationFactionChoice::Bandits;

	/**
	 * FromBotClass — Species с BotClass / ManualEntry / Human.
	 * Random — при респавне: ControllingSpecies, иначе случайный вид.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn|Squad")
	EBTZRespawnSpeciesChoice Species = EBTZRespawnSpeciesChoice::FromBotClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn|Squad")
	EBTZPopulationRankChoice BotRank = EBTZPopulationRankChoice::Regular;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn|Squad")
	EBTZPopulationGoalChoice InitialLongTermGoal = EBTZPopulationGoalChoice::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn|Squad")
	TSubclassOf<ABTZBotCharacter> BotClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn|Squad")
	EBTZSquadSpawnMode SpawnMode = EBTZSquadSpawnMode::RandomSize1To5;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn|Squad", meta = (ClampMin = "1", ClampMax = "5"))
	int32 RandomMemberCountMin = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn|Squad", meta = (ClampMin = "1", ClampMax = "5"))
	int32 RandomMemberCountMax = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn|Squad")
	TObjectPtr<UBTZBotSquadTemplate> SquadTemplate;

	/** Если не пуст — используется как ManualEntries (игнорирует SpawnMode Random/Template). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn|Squad")
	TArray<FBTZSquadManualSpawnEntry> ManualEntries;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn|Squad")
	bool bApplyLoadoutOnSpawn = true;

	/** 0 = детерминированный seed от AnchorId / времени. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn|Squad")
	int32 SquadRandomSeed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn|Squad", meta = (ClampMin = "50"))
	float MemberSpacingCm = 180.f;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/** Фильтр контроля якоря (Random Faction/Species = eligible при валидном контроле). */
	bool IsEligibleForControl(EBTZFactionId ControllingFaction, EBTZSpeciesId ControllingSpecies) const;

	/**
	 * Резолв Random / FromBotClass.
	 * Preferred* — контроль якоря: для Random подставляется контроль, чтобы не нарушать гейт.
	 */
	FBTZContinuumRespawnResolvedIdentity ResolveIdentity(
		FRandomStream& Rng,
		EBTZFactionId PreferredFaction = EBTZFactionId::None,
		EBTZSpeciesId PreferredSpecies = EBTZSpeciesId::None) const;

	void BuildSpawnMembers(FRandomStream& Rng, TArray<FBTZSquadManualSpawnEntry>& OutMembers) const;

private:
	EBTZSpeciesId ResolveSpeciesFromBotClass() const;
	EBTZFactionId ResolveFactionChoice(EBTZPopulationFactionChoice Choice, FRandomStream& Rng) const;
	EBTZSpeciesId ResolveSpeciesChoice(EBTZRespawnSpeciesChoice Choice, FRandomStream& Rng) const;
	EBTZBotRank ResolveRankChoice(EBTZPopulationRankChoice Choice, FRandomStream& Rng) const;
	EBTZBotLongTermGoal ResolveGoalChoice(EBTZPopulationGoalChoice Choice, FRandomStream& Rng) const;
};
