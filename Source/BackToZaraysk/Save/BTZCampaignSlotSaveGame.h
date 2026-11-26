#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "BackToZaraysk/Save/BTZSaveTypes.h"
#include "BTZCampaignSlotSaveGame.generated.h"

UCLASS()
class BACKTOZARAYSK_API UBTZCampaignSlotSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FBTZCampaignSlotMetadata Metadata;
};
