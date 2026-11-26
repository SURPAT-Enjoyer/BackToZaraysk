#include "BackToZaraysk/Audio/BTZAudioLibrary.h"

#include "BackToZaraysk/Audio/BTZAudioSubsystem.h"

void UBTZAudioLibrary::PlayUIClick(UObject* WorldContextObject)
{
	if (UBTZAudioSubsystem* Audio = UBTZAudioSubsystem::Get(WorldContextObject))
	{
		Audio->PlayUIClick(WorldContextObject);
	}
}

void UBTZAudioLibrary::PlayDialogue2D(UObject* WorldContextObject, USoundBase* Sound)
{
	if (UBTZAudioSubsystem* Audio = UBTZAudioSubsystem::Get(WorldContextObject))
	{
		Audio->PlayDialogue2D(WorldContextObject, Sound);
	}
}

void UBTZAudioLibrary::PlaySFX2D(UObject* WorldContextObject, USoundBase* Sound, const float VolumeMultiplier)
{
	if (UBTZAudioSubsystem* Audio = UBTZAudioSubsystem::Get(WorldContextObject))
	{
		Audio->PlaySFX2D(WorldContextObject, Sound, VolumeMultiplier);
	}
}

void UBTZAudioLibrary::PlaySFXAtLocation(
	UObject* WorldContextObject,
	USoundBase* Sound,
	const FVector Location,
	const float VolumeMultiplier)
{
	if (UBTZAudioSubsystem* Audio = UBTZAudioSubsystem::Get(WorldContextObject))
	{
		Audio->PlaySFXAtLocation(WorldContextObject, Sound, Location, VolumeMultiplier);
	}
}
