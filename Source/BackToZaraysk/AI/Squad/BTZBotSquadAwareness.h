#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadTypes.h"
#include "BTZBotSquadAwareness.generated.h"

class ABTZBotSquad;
class ABTZBotCharacter;
class ABTZBaseCharacter;
class UBTZBotSquadMemberComponent;

UCLASS()
class BACKTOZARAYSK_API UBTZBotSquadAwareness : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "BTZ|Squad")
	static bool IsInSquad(const ABTZBotCharacter* Bot);

	UFUNCTION(BlueprintPure, Category = "BTZ|Squad")
	static ABTZBotSquad* GetSquad(const ABTZBotCharacter* Bot);

	/** Есть ли у живого члена сквада актуальная боевая цель. */
	UFUNCTION(BlueprintPure, Category = "BTZ|Squad")
	static bool SquadAnyMemberInActiveCombat(const ABTZBotSquad* Squad);

	/** Сквад должен координированно вступать в бой (shared enemy → Follow/Engage). */
	UFUNCTION(BlueprintPure, Category = "BTZ|Squad")
	static bool SquadShouldEngageHostiles(const ABTZBotSquad* Squad);

	/** Цель сквада допускает лут предметов/контейнеров/трупов вне жёсткого боя. */
	UFUNCTION(BlueprintPure, Category = "BTZ|Squad")
	static bool SquadAllowsOpportunisticLoot(const ABTZBotSquad* Squad);

	UFUNCTION(BlueprintPure, Category = "BTZ|Squad")
	static bool IsCoverOccupiedByAlly(
		const ABTZBotSquad* Squad,
		const ABTZBotCharacter* ExceptBot,
		const FVector& CoverLocation,
		float MinSeparationCm = 200.f);

	UFUNCTION(BlueprintPure, Category = "BTZ|Squad")
	static bool ComputeFollowSlotGoal(
		const ABTZBotCharacter* Bot,
		const ABTZBotSquad* Squad,
		FVector& OutGoal);

	UFUNCTION(BlueprintPure, Category = "BTZ|Squad")
	static float GetRoleFollowDistanceCm(EBTZBotSquadRole Role);

	UFUNCTION(BlueprintPure, Category = "BTZ|Squad")
	static float GetRoleCombatDistanceMul(EBTZBotSquadRole Role);

	UFUNCTION(BlueprintPure, Category = "BTZ|Squad")
	static bool ComputeFlankGoal(
		const ABTZBotCharacter* Bot,
		const ABTZBotSquad* Squad,
		bool bFlankLeft,
		FVector& OutGoal);

	UFUNCTION(BlueprintPure, Category = "BTZ|Squad")
	static bool IsFlankOrderTaken(const ABTZBotSquad* Squad, EBTZSquadOrder FlankOrder, const ABTZBotCharacter* ExceptBot);

	UFUNCTION(BlueprintPure, Category = "BTZ|Squad")
	static ABTZBotCharacter* FindWoundedAllyNeedingAssist(const ABTZBotSquad* Squad, float HealthRatioThreshold);

	UFUNCTION(BlueprintPure, Category = "BTZ|Squad")
	static ABTZBotCharacter* FindKnockedDownAllyNeedingRevive(const ABTZBotSquad* Squad);

	UFUNCTION(BlueprintPure, Category = "BTZ|Squad")
	static ABTZBaseCharacter* FindKnockedDownCharacterNearMedic(const ABTZBotCharacter* Medic, float SearchRadiusCm);
};
