#pragma once

#include "CoreMinimal.h"
#include "BTZAudioTypes.generated.h"

UENUM(BlueprintType)
enum class EBTZAudioBus : uint8
{
	Master,
	Music,
	SFX,
	UI,
	Dialogue,
};

USTRUCT(BlueprintType)
struct FBTZAudioVolumeSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio", meta = (ClampMin = "0", ClampMax = "1"))
	float Master = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio", meta = (ClampMin = "0", ClampMax = "1"))
	float Music = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio", meta = (ClampMin = "0", ClampMax = "1"))
	float SFX = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio", meta = (ClampMin = "0", ClampMax = "1"))
	float UI = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio", meta = (ClampMin = "0", ClampMax = "1"))
	float Dialogue = 1.f;

	float GetBusVolume(const EBTZAudioBus Bus) const;
	float GetEffectiveVolume(const EBTZAudioBus Bus) const;

	void SetBusVolume(const EBTZAudioBus Bus, const float Volume01);
	void ResetToDefaults();
};

/** Randomly picked sound variants for one gameplay event. */
USTRUCT(BlueprintType)
struct FBTZSoundVariantList
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio")
	TArray<TSoftObjectPtr<USoundBase>> Sounds;
};
