#pragma once

#include "CoreMinimal.h"

class AActor;
class ABTZBaseCharacter;
class ABTZPlayerController;

/** Client-side helpers: talk target resolution and eligibility. */
class BACKTOZARAYSK_API FBTZNarrativeInteractor
{
public:
	static FVector GetTalkFocusPoint(const ABTZBaseCharacter* Character);

	static ABTZBaseCharacter* FindTalkTargetNearViewCenter(ABTZPlayerController* PlayerController);

	/** Ближайший диалоговый NPC в радиусе MaxDistanceCm от pawn игрока (для подсказки и F). */
	static ABTZBaseCharacter* FindNearestTalkTargetInRange(
		ABTZPlayerController* PlayerController,
		float MaxDistanceCm);

	static bool CanTalkTo(ABTZPlayerController* PlayerController, AActor* TargetActor, float MaxDistanceCm);
};
