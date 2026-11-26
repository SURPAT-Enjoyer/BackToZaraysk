#include "BackToZaraysk/Audio/BTZAudioSettings.h"

UBTZAudioSettings::UBTZAudioSettings()
{
	CategoryName = TEXT("BackToZaraysk");
	SectionName = TEXT("Audio");
}

const UBTZAudioSettings* UBTZAudioSettings::Get()
{
	return GetDefault<UBTZAudioSettings>();
}
