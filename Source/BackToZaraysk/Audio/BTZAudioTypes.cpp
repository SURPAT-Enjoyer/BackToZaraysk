#include "BackToZaraysk/Audio/BTZAudioTypes.h"

float FBTZAudioVolumeSettings::GetBusVolume(const EBTZAudioBus Bus) const
{
	switch (Bus)
	{
	case EBTZAudioBus::Master: return Master;
	case EBTZAudioBus::Music: return Music;
	case EBTZAudioBus::SFX: return SFX;
	case EBTZAudioBus::UI: return UI;
	case EBTZAudioBus::Dialogue: return Dialogue;
	default: return 1.f;
	}
}

float FBTZAudioVolumeSettings::GetEffectiveVolume(const EBTZAudioBus Bus) const
{
	if (Bus == EBTZAudioBus::Master)
	{
		return FMath::Clamp(Master, 0.f, 1.f);
	}

	return FMath::Clamp(Master, 0.f, 1.f) * FMath::Clamp(GetBusVolume(Bus), 0.f, 1.f);
}

void FBTZAudioVolumeSettings::SetBusVolume(const EBTZAudioBus Bus, const float Volume01)
{
	const float Clamped = FMath::Clamp(Volume01, 0.f, 1.f);
	switch (Bus)
	{
	case EBTZAudioBus::Master: Master = Clamped; break;
	case EBTZAudioBus::Music: Music = Clamped; break;
	case EBTZAudioBus::SFX: SFX = Clamped; break;
	case EBTZAudioBus::UI: UI = Clamped; break;
	case EBTZAudioBus::Dialogue: Dialogue = Clamped; break;
	default: break;
	}
}

void FBTZAudioVolumeSettings::ResetToDefaults()
{
	Master = 1.f;
	Music = 1.f;
	SFX = 1.f;
	UI = 1.f;
	Dialogue = 1.f;
}
