#include "BackToZaraysk/Audio/BTZUIButtonSoundProxy.h"

#include "BackToZaraysk/Audio/BTZAudioLibrary.h"

void UBTZUIButtonSoundProxy::HandleButtonClicked()
{
	UBTZAudioLibrary::PlayUIClick(WorldContext);
}
