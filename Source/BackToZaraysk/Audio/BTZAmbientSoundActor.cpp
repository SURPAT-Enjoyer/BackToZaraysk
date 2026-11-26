#include "BackToZaraysk/Audio/BTZAmbientSoundActor.h"

#include "BackToZaraysk/Audio/BTZAudioSubsystem.h"
#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Sound/SoundAttenuation.h"

ABTZAmbientSoundActor::ABTZAmbientSoundActor()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	AudioComponent = CreateDefaultSubobject<UAudioComponent>(TEXT("AmbientAudio"));
	AudioComponent->SetupAttachment(RootComponent);
	AudioComponent->bAutoActivate = false;
}

void ABTZAmbientSoundActor::BeginPlay()
{
	Super::BeginPlay();

	if (!LoopSound || !AudioComponent)
	{
		return;
	}

	AudioComponent->SetSound(LoopSound);
	AudioComponent->bAutoDestroy = false;
	AudioComponent->AttenuationSettings = AttenuationSettings;

	float Volume = VolumeMultiplier;
	if (UBTZAudioSubsystem* Audio = UBTZAudioSubsystem::Get(this))
	{
		Volume *= Audio->GetAppliedVolumes().GetEffectiveVolume(EBTZAudioBus::Music);
	}

	AudioComponent->SetVolumeMultiplier(FMath::Max(Volume, 0.f));

	if (bPlayAs2D)
	{
		AudioComponent->bAllowSpatialization = false;
	}

	AudioComponent->Play();
}
