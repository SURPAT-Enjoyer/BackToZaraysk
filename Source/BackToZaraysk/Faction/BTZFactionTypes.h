#pragma once

#include "CoreMinimal.h"
#include "BTZFactionTypes.generated.h"

UENUM(BlueprintType)
enum class EBTZAttitude : uint8
{
	Friendly UMETA(DisplayName = "Friendly"),
	Neutral UMETA(DisplayName = "Neutral"),
	Hostile UMETA(DisplayName = "Hostile"),
};

/** Social groups (humans, wildlife umbrella, mutants umbrella). */
UENUM(BlueprintType)
enum class EBTZFactionId : uint8
{
	None UMETA(DisplayName = "None"),
	Player UMETA(DisplayName = "Player"),
	Neutral UMETA(DisplayName = "Neutral"),
	Bandits UMETA(DisplayName = "Bandits"),
	Military UMETA(DisplayName = "Military"),
	Duty UMETA(DisplayName = "Duty"),
	Civilians UMETA(DisplayName = "Гражданские"),
	Wildlife UMETA(DisplayName = "Wildlife"),
	Mutants UMETA(DisplayName = "Mutants"),
};

/** Biological / AI behavior kind. */
UENUM(BlueprintType)
enum class EBTZSpeciesId : uint8
{
	None UMETA(DisplayName = "None"),
	Human UMETA(DisplayName = "Human"),
	Wolf UMETA(DisplayName = "Wolf"),
	Boar UMETA(DisplayName = "Boar"),
	Dog UMETA(DisplayName = "Dog"),
	Bloodsucker UMETA(DisplayName = "Bloodsucker"),
	Zombie UMETA(DisplayName = "Zombie"),
	PseudoGiant UMETA(DisplayName = "Pseudo Giant"),
};
