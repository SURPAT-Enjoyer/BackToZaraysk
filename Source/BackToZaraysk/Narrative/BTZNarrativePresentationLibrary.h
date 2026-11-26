#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BTZNarrativePresentationLibrary.generated.h"

class AActor;
class USoundBase;
struct FBTZDialogueNode;

UCLASS()
class BACKTOZARAYSK_API UBTZNarrativePresentationLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "Narrative|Content")
	static USoundBase* ResolveVoiceForLine(FName LineId);

	UFUNCTION(BlueprintPure, Category = "Narrative|Content")
	static float ResolveLineDisplayDuration(FName LineId, float FallbackSec = 0.f);

	/** Сервер: проиграть montage жеста на NPC. */
	static void AuthorityPlayGestureOnActor(AActor* Actor, FName GestureTag);

	/** Сервер: VO/жест при входе в линейный узел NPC. */
	static void AuthorityOnDialogueNodeEntered(AActor* TargetNpc, const FBTZDialogueNode& Node);

	/** Клиент: 2D VO для реплики. */
	static void ClientPlayLineVoice(class APlayerController* PlayerController, FName LineId);
};
