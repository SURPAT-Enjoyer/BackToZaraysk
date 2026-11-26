#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BTZBotSquadBehaviorApplicator.generated.h"

class ABTZBotCharacter;
class ABTZAIController;
class ABTZBotSquad;

UCLASS()
class BACKTOZARAYSK_API UBTZBotSquadBehaviorApplicator : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "BTZ|Squad")
	static void ApplyMemberModifiers(ABTZBotCharacter* Bot, const ABTZBotSquad* Squad);
};
