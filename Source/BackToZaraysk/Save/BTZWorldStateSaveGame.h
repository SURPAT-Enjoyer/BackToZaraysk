#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "BackToZaraysk/Save/BTZWorldStateTypes.h"
#include "BTZWorldStateSaveGame.generated.h"

UCLASS()
class BACKTOZARAYSK_API UBTZWorldStateSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FBTZWorldStateSaveData WorldState;

	UPROPERTY()
	TArray<FBTZWorldStateSaveData> WorldStates;
};
