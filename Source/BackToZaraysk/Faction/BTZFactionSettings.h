#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BTZFactionSettings.generated.h"

USTRUCT(BlueprintType)
struct FBTZFactionRelationRow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Faction")
	EBTZFactionId FactionA = EBTZFactionId::None;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Faction")
	EBTZFactionId FactionB = EBTZFactionId::None;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Faction")
	EBTZAttitude Attitude = EBTZAttitude::Neutral;
};

USTRUCT(BlueprintType)
struct FBTZSpeciesRelationRow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Species")
	EBTZSpeciesId SpeciesA = EBTZSpeciesId::None;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Species")
	EBTZSpeciesId SpeciesB = EBTZSpeciesId::None;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Species")
	EBTZAttitude Attitude = EBTZAttitude::Neutral;
};

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "BTZ Faction"))
class BACKTOZARAYSK_API UBTZFactionSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UBTZFactionSettings();

	static const UBTZFactionSettings* Get();

	/** Symmetric lookup; returns false if no explicit row. */
	bool TryGetSpeciesAttitude(EBTZSpeciesId A, EBTZSpeciesId B, EBTZAttitude& OutAttitude) const;

	/** Symmetric lookup; returns false if no explicit row. */
	bool TryGetFactionAttitude(EBTZFactionId A, EBTZFactionId B, EBTZAttitude& OutAttitude) const;

	/** Used when no explicit species pair exists and at least one side is non-human. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Species|Defaults")
	EBTZAttitude DefaultNonHumanToHuman = EBTZAttitude::Hostile;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Species|Defaults")
	EBTZAttitude DefaultHumanToNonHuman = EBTZAttitude::Hostile;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Species|Defaults")
	EBTZAttitude DefaultNonHumanToNonHuman = EBTZAttitude::Neutral;

	/** Used when both are human-like and no faction row exists. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Faction|Defaults")
	EBTZAttitude DefaultHumanFactionAttitude = EBTZAttitude::Neutral;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Faction")
	TArray<FBTZFactionRelationRow> FactionRelations;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Species")
	TArray<FBTZSpeciesRelationRow> SpeciesRelations;

};
