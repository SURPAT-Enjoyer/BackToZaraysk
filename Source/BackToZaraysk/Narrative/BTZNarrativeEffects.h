#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BTZNarrativeEffects.generated.h"

class UBTZDialogueSession;

UCLASS()
class BACKTOZARAYSK_API UBTZNarrativeEffectLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	static void AuthorityApplyAll(
		const FBTZNarrativeContext& Context,
		const TArray<FBTZNarrativeEffect>& Effects,
		UBTZDialogueSession* ActiveSession = nullptr);

	static void AuthorityApply(
		const FBTZNarrativeContext& Context,
		const FBTZNarrativeEffect& Effect,
		UBTZDialogueSession* ActiveSession = nullptr);
};
