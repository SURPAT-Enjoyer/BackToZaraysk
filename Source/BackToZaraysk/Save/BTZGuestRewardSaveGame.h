#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "BackToZaraysk/Inventory/BTZInventorySaveTypes.h"
#include "BTZGuestRewardSaveGame.generated.h"

UCLASS()
class BACKTOZARAYSK_API UBTZGuestRewardSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	bool bHasInventory = false;

	UPROPERTY()
	FBTZInventorySaveData Inventory;

	UPROPERTY()
	FDateTime SavedAt;
};
