#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "BTZImpactAudioLibrary.generated.h"

class USoundAttenuation;
class USoundBase;

UCLASS()
class BACKTOZARAYSK_API UBTZImpactAudioLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "BTZ|Audio|Impact")
	static void PlayBulletImpact(
		UObject* WorldContextObject,
		FVector Location,
		TEnumAsByte<EPhysicalSurface> Surface,
		bool bHitCharacter);

	static USoundAttenuation* ResolveImpactAttenuation();
};
