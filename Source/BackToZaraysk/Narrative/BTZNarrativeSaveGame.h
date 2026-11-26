#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BTZNarrativeSaveGame.generated.h"

UCLASS()
class BACKTOZARAYSK_API UBTZNarrativeSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FString SavedLevelName;

	UPROPERTY()
	FBTZNarrativeSaveData SaveData;
};
