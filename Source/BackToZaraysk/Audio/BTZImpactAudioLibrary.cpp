#include "BackToZaraysk/Audio/BTZImpactAudioLibrary.h"

#include "BackToZaraysk/Audio/BTZAudioSettings.h"
#include "BackToZaraysk/Audio/BTZAudioSoundPicker.h"
#include "BackToZaraysk/Audio/BTZAudioSubsystem.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

USoundAttenuation* UBTZImpactAudioLibrary::ResolveImpactAttenuation()
{
	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();
	return Settings ? Settings->BulletImpactAttenuation.LoadSynchronous() : nullptr;
}

void UBTZImpactAudioLibrary::PlayBulletImpact(
	UObject* WorldContextObject,
	const FVector Location,
	const TEnumAsByte<EPhysicalSurface> Surface,
	const bool bHitCharacter)
{
	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();
	if (!Settings)
	{
		return;
	}

	USoundBase* Sound = nullptr;
	if (bHitCharacter)
	{
		Sound = BTZAudioSoundPicker::PickRandomLoad(Settings->CharacterBulletImpactSounds);
	}

	if (!Sound)
	{
		if (const FBTZSoundVariantList* Found = Settings->BulletImpactBySurface.Find(Surface))
		{
			Sound = BTZAudioSoundPicker::PickRandomLoad(Found->Sounds);
		}
	}

	if (!Sound)
	{
		Sound = BTZAudioSoundPicker::PickRandomLoad(Settings->DefaultBulletImpactSounds);
	}

	if (!Sound)
	{
		return;
	}

	if (UBTZAudioSubsystem* Audio = UBTZAudioSubsystem::Get(WorldContextObject))
	{
		Audio->PlaySFXAtLocation(WorldContextObject, Sound, Location, 1.f, ResolveImpactAttenuation());
	}
}
