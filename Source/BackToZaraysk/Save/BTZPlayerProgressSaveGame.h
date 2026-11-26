#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "BackToZaraysk/Inventory/BTZInventorySaveTypes.h"
#include "BTZPlayerProgressSaveGame.generated.h"

UCLASS()
class BACKTOZARAYSK_API UBTZPlayerProgressSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	bool bHasPlayerTransform = false;

	UPROPERTY()
	FVector PlayerLocation = FVector::ZeroVector;

	UPROPERTY()
	FRotator PlayerRotation = FRotator::ZeroRotator;

	UPROPERTY()
	bool bHasInventory = false;

	UPROPERTY()
	FBTZInventorySaveData Inventory;
};
