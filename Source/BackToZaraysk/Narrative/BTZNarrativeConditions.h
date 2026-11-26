#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BTZNarrativeConditions.generated.h"

UCLASS()
class BACKTOZARAYSK_API UBTZNarrativeConditionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "BTZ|Narrative")
	static bool EvaluateAll(const FBTZNarrativeContext& Context, const TArray<FBTZNarrativeCondition>& Conditions);

	static bool Evaluate(const FBTZNarrativeContext& Context, const FBTZNarrativeCondition& Condition);
};
