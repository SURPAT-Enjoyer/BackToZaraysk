#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BTZAudioLibrary.generated.h"

class USoundBase;

UCLASS()
class BACKTOZARAYSK_API UBTZAudioLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "BTZ|Audio", meta = (WorldContext = "WorldContextObject"))
	static void PlayUIClick(UObject* WorldContextObject);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Audio", meta = (WorldContext = "WorldContextObject"))
	static void PlayDialogue2D(UObject* WorldContextObject, USoundBase* Sound);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Audio", meta = (WorldContext = "WorldContextObject"))
	static void PlaySFX2D(UObject* WorldContextObject, USoundBase* Sound, float VolumeMultiplier = 1.f);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Audio", meta = (WorldContext = "WorldContextObject"))
	static void PlaySFXAtLocation(
		UObject* WorldContextObject,
		USoundBase* Sound,
		FVector Location,
		float VolumeMultiplier = 1.f);
};
