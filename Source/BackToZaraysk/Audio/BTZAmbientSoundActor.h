#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BTZAmbientSoundActor.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundBase;

/** Place in a level for local ambient loops (swamp, factory hall, etc.). */
UCLASS(Blueprintable)
class BACKTOZARAYSK_API ABTZAmbientSoundActor : public AActor
{
	GENERATED_BODY()

public:
	ABTZAmbientSoundActor();

	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> LoopSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	bool bPlayAs2D = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio", meta = (ClampMin = "0", ClampMax = "2"))
	float VolumeMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundAttenuation> AttenuationSettings = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<UAudioComponent> AudioComponent = nullptr;
};
