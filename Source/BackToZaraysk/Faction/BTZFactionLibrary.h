#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BTZFactionLibrary.generated.h"

class ABTZBaseCharacter;

UCLASS()
class BACKTOZARAYSK_API UBTZFactionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "BTZ|Faction")
	static bool IsHumanSpecies(EBTZSpeciesId Species);

	UFUNCTION(BlueprintPure, Category = "BTZ|Faction")
	static bool IsAnimalSpecies(EBTZSpeciesId Species);

	UFUNCTION(BlueprintPure, Category = "BTZ|Faction")
	static bool IsMonsterSpecies(EBTZSpeciesId Species);

	/** Resolve shooter / instigator for damage and attitude (bullet -> instigator -> owner). */
	UFUNCTION(BlueprintPure, Category = "BTZ|Faction")
	static AActor* ResolveDamageSourceActor(AActor* DamageCauser);

	UFUNCTION(BlueprintPure, Category = "BTZ|Faction")
	static bool GetIdentityFromActor(const AActor* Actor, EBTZFactionId& OutFaction, EBTZSpeciesId& OutSpecies);

	/** How From treats To (priority: outgoing override > species > faction > defaults). */
	UFUNCTION(BlueprintPure, Category = "BTZ|Faction")
	static EBTZAttitude QueryAttitude(const AActor* From, const AActor* To);

	/** True when From treats To as hostile (AI combat / targeting; does not gate damage). */
	UFUNCTION(BlueprintPure, Category = "BTZ|Faction")
	static bool ShouldTreatAsCombatTarget(const AActor* From, const AActor* To);

	UFUNCTION(BlueprintPure, Category = "BTZ|Faction")
	static EBTZAttitude QueryAttitudeBetweenCharacters(const ABTZBaseCharacter* From, const ABTZBaseCharacter* To);
};
