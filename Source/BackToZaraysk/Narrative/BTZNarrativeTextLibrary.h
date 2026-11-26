#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BTZNarrativeTextLibrary.generated.h"

struct FBTZDialogueChoice;
struct FBTZDialogueNode;

UCLASS()
class BACKTOZARAYSK_API UBTZNarrativeTextLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "Narrative|Content")
	static FText ResolveTextKey(FName TextKey, const FText& Fallback);

	static FText ResolveNodeLineText(const FBTZDialogueNode& Node);
	static FText ResolveChoiceText(const FBTZDialogueChoice& Choice);
};
