#include "BackToZaraysk/Audio/BTZAudioSubsystem.h"

#include "BackToZaraysk/Audio/BTZAudioSettings.h"
#include "BackToZaraysk/Audio/BTZAudioSoundPicker.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"

UBTZAudioSubsystem* UBTZAudioSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}

	if (const UWorld* World = WorldContextObject->GetWorld())
	{
		if (UGameInstance* GI = World->GetGameInstance())
		{
			return GI->GetSubsystem<UBTZAudioSubsystem>();
		}
	}

	if (const UGameInstance* GI = Cast<UGameInstance>(WorldContextObject))
	{
		return GI->GetSubsystem<UBTZAudioSubsystem>();
	}

	return nullptr;
}

void UBTZAudioSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	AppliedVolumes.ResetToDefaults();
}

void UBTZAudioSubsystem::ApplyVolumes(const FBTZAudioVolumeSettings& Volumes)
{
	AppliedVolumes = Volumes;
	AppliedVolumes.Master = FMath::Clamp(AppliedVolumes.Master, 0.f, 1.f);
	AppliedVolumes.Music = FMath::Clamp(AppliedVolumes.Music, 0.f, 1.f);
	AppliedVolumes.SFX = FMath::Clamp(AppliedVolumes.SFX, 0.f, 1.f);
	AppliedVolumes.UI = FMath::Clamp(AppliedVolumes.UI, 0.f, 1.f);
	AppliedVolumes.Dialogue = FMath::Clamp(AppliedVolumes.Dialogue, 0.f, 1.f);

	if (UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr)
	{
		ApplySoundMixIfAvailable(World);
	}

	RefreshLoopingComponentVolumes();
}

void UBTZAudioSubsystem::ApplySoundMixIfAvailable(UWorld* World)
{
	if (!World)
	{
		return;
	}

	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();
	if (!Settings)
	{
		return;
	}

	USoundMix* Mix = Settings->GameMasterSoundMix.LoadSynchronous();
	if (!Mix)
	{
		return;
	}

	auto ApplyClassOverride = [&](const TSoftObjectPtr<USoundClass>& ClassPath, const float Volume)
	{
		if (USoundClass* SoundClass = ClassPath.LoadSynchronous())
		{
			UGameplayStatics::SetSoundMixClassOverride(World, Mix, SoundClass, Volume, 1.f, 0.f);
		}
	};

	ApplyClassOverride(Settings->MasterSoundClass, AppliedVolumes.GetEffectiveVolume(EBTZAudioBus::Master));
	ApplyClassOverride(Settings->MusicSoundClass, AppliedVolumes.GetEffectiveVolume(EBTZAudioBus::Music));
	ApplyClassOverride(Settings->SFXSoundClass, AppliedVolumes.GetEffectiveVolume(EBTZAudioBus::SFX));
	ApplyClassOverride(Settings->UISoundClass, AppliedVolumes.GetEffectiveVolume(EBTZAudioBus::UI));
	ApplyClassOverride(Settings->DialogueSoundClass, AppliedVolumes.GetEffectiveVolume(EBTZAudioBus::Dialogue));

	if (!bSoundMixPushed)
	{
		UGameplayStatics::PushSoundMixModifier(World, Mix);
		bSoundMixPushed = true;
	}
	else
	{
		UGameplayStatics::PushSoundMixModifier(World, Mix);
	}
}

UWorld* UBTZAudioSubsystem::ResolveWorld(UObject* WorldContextObject) const
{
	if (!WorldContextObject)
	{
		return GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	}

	if (UWorld* World = WorldContextObject->GetWorld())
	{
		return World;
	}

	return GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
}

float UBTZAudioSubsystem::GetPlaybackVolume(const EBTZAudioBus Bus, const float ExtraMultiplier) const
{
	return AppliedVolumes.GetEffectiveVolume(Bus) * FMath::Max(ExtraMultiplier, 0.f);
}

void UBTZAudioSubsystem::PlayConfiguredSound(
	UObject* WorldContextObject,
	const TArray<TSoftObjectPtr<USoundBase>>& Sounds,
	const EBTZAudioBus Bus,
	const float ExtraMultiplier)
{
	USoundBase* Sound = BTZAudioSoundPicker::PickRandomLoad(Sounds);
	if (!Sound)
	{
		return;
	}

	if (Bus == EBTZAudioBus::Dialogue)
	{
		PlayDialogue2D(WorldContextObject, Sound);
		return;
	}

	PlaySound2DForBus(WorldContextObject, Sound, Bus, ExtraMultiplier);
}

void UBTZAudioSubsystem::PlaySound2DForBus(
	UObject* WorldContextObject,
	USoundBase* Sound,
	const EBTZAudioBus Bus,
	const float VolumeMultiplier)
{
	if (!Sound)
	{
		return;
	}

	UGameplayStatics::PlaySound2D(
		WorldContextObject,
		Sound,
		GetPlaybackVolume(Bus, VolumeMultiplier));
}

void UBTZAudioSubsystem::PlayUIClick(UObject* WorldContextObject)
{
	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();
	if (!Settings)
	{
		return;
	}

	PlayConfiguredSound(WorldContextObject, Settings->UIClickSounds, EBTZAudioBus::UI);
}

void UBTZAudioSubsystem::PlayInventoryOpen(UObject* WorldContextObject)
{
	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();
	if (!Settings)
	{
		return;
	}

	PlayConfiguredSound(WorldContextObject, Settings->InventoryOpenSounds, EBTZAudioBus::UI);
}

void UBTZAudioSubsystem::PlayInventoryClose(UObject* WorldContextObject)
{
	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();
	if (!Settings)
	{
		return;
	}

	PlayConfiguredSound(WorldContextObject, Settings->InventoryCloseSounds, EBTZAudioBus::UI);
}

void UBTZAudioSubsystem::PlayShopOpen(UObject* WorldContextObject)
{
	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();
	if (!Settings)
	{
		return;
	}

	PlayConfiguredSound(WorldContextObject, Settings->ShopOpenSounds, EBTZAudioBus::UI);
}

void UBTZAudioSubsystem::PlayShopClose(UObject* WorldContextObject)
{
	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();
	if (!Settings)
	{
		return;
	}

	PlayConfiguredSound(WorldContextObject, Settings->ShopCloseSounds, EBTZAudioBus::UI);
}

void UBTZAudioSubsystem::PlayShopBuy(UObject* WorldContextObject)
{
	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();
	if (!Settings)
	{
		return;
	}

	PlayConfiguredSound(WorldContextObject, Settings->ShopBuySounds, EBTZAudioBus::UI);
}

void UBTZAudioSubsystem::PlayShopSell(UObject* WorldContextObject)
{
	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();
	if (!Settings)
	{
		return;
	}

	PlayConfiguredSound(WorldContextObject, Settings->ShopSellSounds, EBTZAudioBus::UI);
}

void UBTZAudioSubsystem::PlayShopBarter(UObject* WorldContextObject)
{
	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();
	if (!Settings)
	{
		return;
	}

	PlayConfiguredSound(WorldContextObject, Settings->ShopBarterSounds, EBTZAudioBus::UI);
}

void UBTZAudioSubsystem::StopActiveDialogueVoice()
{
	if (ActiveDialogueVoiceComponent && ActiveDialogueVoiceComponent->IsPlaying())
	{
		ActiveDialogueVoiceComponent->Stop();
	}
	ActiveDialogueVoiceComponent = nullptr;
}

void UBTZAudioSubsystem::PlayDialogue2D(UObject* WorldContextObject, USoundBase* Sound)
{
	if (!Sound)
	{
		return;
	}

	StopActiveDialogueVoice();

	const float Volume = GetPlaybackVolume(EBTZAudioBus::Dialogue);
	ActiveDialogueVoiceComponent = UGameplayStatics::SpawnSound2D(
		WorldContextObject,
		Sound,
		Volume,
		1.f,
		0.f,
		nullptr,
		false,
		false);
}

void UBTZAudioSubsystem::PlaySFX2D(UObject* WorldContextObject, USoundBase* Sound, const float VolumeMultiplier)
{
	if (!Sound)
	{
		return;
	}

	UGameplayStatics::PlaySound2D(
		WorldContextObject,
		Sound,
		GetPlaybackVolume(EBTZAudioBus::SFX, VolumeMultiplier));
}

void UBTZAudioSubsystem::PlaySFXAtLocation(
	UObject* WorldContextObject,
	USoundBase* Sound,
	const FVector& Location,
	const float VolumeMultiplier,
	USoundAttenuation* AttenuationSettings)
{
	if (!Sound)
	{
		return;
	}

	UGameplayStatics::PlaySoundAtLocation(
		WorldContextObject,
		Sound,
		Location,
		FRotator::ZeroRotator,
		GetPlaybackVolume(EBTZAudioBus::SFX, VolumeMultiplier),
		1.f,
		0.f,
		AttenuationSettings);
}

void UBTZAudioSubsystem::RefreshLoopingComponentVolumes()
{
	if (ActiveMusicComponent)
	{
		ActiveMusicComponent->SetVolumeMultiplier(GetPlaybackVolume(EBTZAudioBus::Music, MusicDuckMultiplier));
	}

	if (ActiveAmbientComponent)
	{
		ActiveAmbientComponent->SetVolumeMultiplier(GetPlaybackVolume(EBTZAudioBus::Music));
	}
}

void UBTZAudioSubsystem::PlayMusic2D(UObject* WorldContextObject, USoundBase* Sound, const bool bLoop)
{
	if (!Sound)
	{
		return;
	}

	StopMusic();

	ActiveMusicComponent = UGameplayStatics::SpawnSound2D(
		WorldContextObject,
		Sound,
		GetPlaybackVolume(EBTZAudioBus::Music, MusicDuckMultiplier),
		1.f,
		0.f,
		nullptr,
		false,
		bLoop);

	if (ActiveMusicComponent)
	{
		ActiveMusicComponent->bAutoDestroy = false;
	}
}

void UBTZAudioSubsystem::PlayAmbient2D(UObject* WorldContextObject, USoundBase* Sound, const bool bLoop)
{
	if (!Sound)
	{
		return;
	}

	StopAmbient();

	ActiveAmbientComponent = UGameplayStatics::SpawnSound2D(
		WorldContextObject,
		Sound,
		GetPlaybackVolume(EBTZAudioBus::Music),
		1.f,
		0.f,
		nullptr,
		false,
		bLoop);

	if (ActiveAmbientComponent)
	{
		ActiveAmbientComponent->bAutoDestroy = false;
	}
}

void UBTZAudioSubsystem::StopMusic()
{
	if (ActiveMusicComponent)
	{
		ActiveMusicComponent->Stop();
		ActiveMusicComponent = nullptr;
	}
}

void UBTZAudioSubsystem::StopAmbient()
{
	if (ActiveAmbientComponent)
	{
		ActiveAmbientComponent->Stop();
		ActiveAmbientComponent = nullptr;
	}
}

void UBTZAudioSubsystem::SetMusicDuckMultiplier(const float Multiplier01)
{
	MusicDuckMultiplier = FMath::Clamp(Multiplier01, 0.f, 1.f);
	RefreshLoopingComponentVolumes();
}
