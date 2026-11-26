#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Audio/BTZAnimNotify_Footstep.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BTZFootstepAudioLibrary.generated.h"

class ACharacter;
class USkeletalMeshComponent;
class USoundAttenuation;

UCLASS()
class BACKTOZARAYSK_API UBTZFootstepAudioLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "BTZ|Audio|Footstep")
	static void PlayFootstep(
		ACharacter* Character,
		USkeletalMeshComponent* Mesh,
		bool bLeftFoot,
		EBTZFootstepGait Gait = EBTZFootstepGait::Walk,
		float VolumeMultiplier = 1.f);

	static USoundAttenuation* ResolveFootstepAttenuation();
};
