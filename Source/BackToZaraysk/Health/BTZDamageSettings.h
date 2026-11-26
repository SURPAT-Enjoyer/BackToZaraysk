#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "BTZDamageSettings.generated.h"

class UBTZBodyPartBoneMapAsset;

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="BTZ Damage"))
class BACKTOZARAYSK_API UBTZDamageSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Optional data asset to map Hit.BoneName -> body part. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category="Damage")
	TSoftObjectPtr<UBTZBodyPartBoneMapAsset> BoneMapAsset;
};

