#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BackToZaraysk/AI/Behavior/BTZBotBehaviorTypes.h"
#include "BTZBotBehaviorApplicator.generated.h"

class ABTZAIController;
class APawn;
class UBTZBotBehaviorArchetype;

UCLASS()
class BACKTOZARAYSK_API UBTZBotBehaviorApplicator : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "BTZ|Behavior")
	static int32 MakeBehaviorSeed(const APawn* Pawn);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Behavior")
	static void ApplyArchetype(APawn* Pawn, ABTZAIController* Controller, const UBTZBotBehaviorArchetype* Archetype, int32 Seed);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Behavior")
	static void ApplyFallbackPreset(
		APawn* Pawn,
		ABTZAIController* Controller,
		EBTZBotBehaviorFallbackPreset Preset,
		int32 Seed);
};
