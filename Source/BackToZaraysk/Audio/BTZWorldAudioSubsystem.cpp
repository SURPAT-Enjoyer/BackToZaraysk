#include "BackToZaraysk/Audio/BTZWorldAudioSubsystem.h"

#include "BackToZaraysk/Audio/BTZAudioSettings.h"
#include "BackToZaraysk/Audio/BTZAudioSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Sound/SoundBase.h"

bool UBTZWorldAudioSubsystem::ShouldHandleAudioInWorld(const UWorld& InWorld)
{
	if (!InWorld.IsGameWorld())
	{
		return false;
	}

	if (InWorld.GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}

	return InWorld.GetFirstLocalPlayerFromController() != nullptr;
}

bool UBTZWorldAudioSubsystem::IsMenuWorld(const UWorld& InWorld)
{
	return InWorld.GetMapName().Contains(TEXT("MainMenu"));
}

void UBTZWorldAudioSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (!ShouldHandleAudioInWorld(InWorld))
	{
		return;
	}

	ApplyWorldAudio(InWorld);
}

void UBTZWorldAudioSubsystem::Deinitialize()
{
	if (UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
	{
		if (UBTZAudioSubsystem* Audio = GI->GetSubsystem<UBTZAudioSubsystem>())
		{
			Audio->StopMusic();
			Audio->StopAmbient();
			Audio->SetMusicDuckMultiplier(1.f);
		}
	}

	Super::Deinitialize();
}

void UBTZWorldAudioSubsystem::ApplyWorldAudio(UWorld& InWorld)
{
	UGameInstance* GI = InWorld.GetGameInstance();
	if (!GI)
	{
		return;
	}

	UBTZAudioSubsystem* Audio = GI->GetSubsystem<UBTZAudioSubsystem>();
	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();
	if (!Audio || !Settings)
	{
		return;
	}

	Audio->SetMusicDuckMultiplier(1.f);
	Audio->StopMusic();
	Audio->StopAmbient();

	if (IsMenuWorld(InWorld))
	{
		if (USoundBase* MenuMusic = Settings->MainMenuMusic.LoadSynchronous())
		{
			Audio->PlayMusic2D(&InWorld, MenuMusic, true);
		}
		return;
	}

	if (USoundBase* Ambient = Settings->DefaultGameplayAmbient.LoadSynchronous())
	{
		Audio->PlayAmbient2D(&InWorld, Ambient, true);
	}
}
