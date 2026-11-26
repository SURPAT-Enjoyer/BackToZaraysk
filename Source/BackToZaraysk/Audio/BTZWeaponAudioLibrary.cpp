#include "BackToZaraysk/Audio/BTZWeaponAudioLibrary.h"

#include "BackToZaraysk/Audio/BTZAudioSettings.h"
#include "BackToZaraysk/Audio/BTZAudioSoundPicker.h"
#include "BackToZaraysk/Audio/BTZAudioSubsystem.h"
#include "BackToZaraysk/Components/EquipmentComponent.h"
#include "BackToZaraysk/Characters/PlayerCharacter.h"
#include "BackToZaraysk/GameData/Items/FirearmBase.h"
#include "BackToZaraysk/GameData/Items/WpnModBase.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "Components/SceneComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace BTZWeaponAudio
{
	static const FName MuzzleSocketCandidates[] = {
		FName(TEXT("muzzleDevice")),
		FName(TEXT("MuzzleDevice")),
		FName(TEXT("Muzzle")),
		FName(TEXT("muzzle")),
		FName(TEXT("MuzzleSocket")),
		FName(TEXT("muzzle_socket")),
		FName(TEXT("barrel")),
		FName(TEXT("Barrel")),
	};
}

bool UBTZWeaponAudioLibrary::TryGetMuzzleWorldTransform(
	const APlayerCharacter* Character,
	const EEquipmentSlotType WeaponSlot,
	FTransform& OutWorldTransform)
{
	if (!Character)
	{
		return false;
	}

	const UEquipmentComponent* Equipment = Character->FindComponentByClass<UEquipmentComponent>();
	if (!Equipment)
	{
		return false;
	}

	const USceneComponent* WeaponComponent = Equipment->GetEquipmentVisualComponent(WeaponSlot);
	if (!WeaponComponent)
	{
		return false;
	}

	for (const FName SocketName : BTZWeaponAudio::MuzzleSocketCandidates)
	{
		if (WeaponComponent->DoesSocketExist(SocketName))
		{
			OutWorldTransform = WeaponComponent->GetSocketTransform(SocketName, RTS_World);
			return true;
		}
	}

	OutWorldTransform = WeaponComponent->GetComponentTransform();
	return true;
}

float UBTZWeaponAudioLibrary::ComputeFirearmSuppressionFactor(const UFirearmBaseItemData* Firearm)
{
	if (!Firearm)
	{
		return 1.f;
	}

	float Suppression = 1.f;
	for (const FInstalledWeaponMod& InstalledMod : Firearm->InstalledWeaponMods)
	{
		const UWpnModMuzzleDeviceBaseItemData* MuzzleMod = Cast<UWpnModMuzzleDeviceBaseItemData>(InstalledMod.ModItemData);
		if (!MuzzleMod && InstalledMod.ModItemData)
		{
			MuzzleMod = Cast<UWpnModMuzzleDeviceBaseItemData>(InstalledMod.ModItemData->GetClass()->GetDefaultObject());
		}

		if (MuzzleMod)
		{
			Suppression = FMath::Min(Suppression, FMath::Clamp(MuzzleMod->Suppression, 0.f, 1.f));
		}
	}

	return Suppression;
}

const AFirearmBase* UBTZWeaponAudioLibrary::ResolveFirearmDefaults(const UFirearmBaseItemData* Firearm)
{
	if (!Firearm || !Firearm->PickupActorClass)
	{
		return nullptr;
	}

	const UClass* WeaponClass = Firearm->PickupActorClass.Get();
	if (!WeaponClass || !WeaponClass->IsChildOf(AFirearmBase::StaticClass()))
	{
		return nullptr;
	}

	return Cast<AFirearmBase>(WeaponClass->GetDefaultObject());
}

USoundAttenuation* UBTZWeaponAudioLibrary::ResolveGunshotAttenuation()
{
	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();
	return Settings ? Settings->GunshotAttenuation.LoadSynchronous() : nullptr;
}

USoundAttenuation* UBTZWeaponAudioLibrary::ResolveDryFireAttenuation()
{
	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();
	return Settings ? Settings->DryFireAttenuation.LoadSynchronous() : nullptr;
}

USoundAttenuation* UBTZWeaponAudioLibrary::ResolveReloadAttenuation()
{
	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();
	return Settings ? Settings->ReloadAttenuation.LoadSynchronous() : nullptr;
}

USoundAttenuation* UBTZWeaponAudioLibrary::ResolveBoltAttenuation()
{
	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();
	return Settings ? Settings->BoltAttenuation.LoadSynchronous() : nullptr;
}

namespace
{
	USoundBase* ResolveWeaponSound(
		const TArray<TObjectPtr<USoundBase>>& ActorSounds,
		const TArray<TSoftObjectPtr<USoundBase>>& DefaultSounds)
	{
		if (USoundBase* Sound = BTZAudioSoundPicker::PickRandom(ActorSounds))
		{
			return Sound;
		}

		return BTZAudioSoundPicker::PickRandomLoad(DefaultSounds);
	}

	FVector ResolveWeaponSoundLocation(
		const APlayerCharacter* Character,
		const EEquipmentSlotType WeaponSlot)
	{
		FTransform WeaponTransform;
		if (UBTZWeaponAudioLibrary::TryGetMuzzleWorldTransform(Character, WeaponSlot, WeaponTransform))
		{
			return WeaponTransform.GetLocation();
		}

		return Character ? Character->GetActorLocation() : FVector::ZeroVector;
	}

	void PlayWeaponSoundAtLocation(
		APlayerCharacter* Character,
		const EEquipmentSlotType WeaponSlot,
		USoundBase* Sound,
		const float VolumeMultiplier,
		USoundAttenuation* Attenuation)
	{
		if (!Character || !Sound)
		{
			return;
		}

		if (UBTZAudioSubsystem* Audio = UBTZAudioSubsystem::Get(Character))
		{
			Audio->PlaySFXAtLocation(
				Character,
				Sound,
				ResolveWeaponSoundLocation(Character, WeaponSlot),
				VolumeMultiplier,
				Attenuation);
		}
	}
}

void UBTZWeaponAudioLibrary::PlayFirearmShot(
	APlayerCharacter* Character,
	const EEquipmentSlotType WeaponSlot,
	const UFirearmBaseItemData* Firearm)
{
	if (!Character)
	{
		return;
	}

	const float Suppression = ComputeFirearmSuppressionFactor(Firearm);
	const bool bSuppressed = Suppression < 0.95f;
	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();

	USoundBase* Sound = nullptr;
	if (const AFirearmBase* FirearmDefaults = ResolveFirearmDefaults(Firearm))
	{
		const TArray<TSoftObjectPtr<USoundBase>> EmptyDefaults;
		const TArray<TSoftObjectPtr<USoundBase>>& DefaultSounds = Settings
			? (bSuppressed ? Settings->DefaultSuppressedGunshotSounds : Settings->DefaultGunshotSounds)
			: EmptyDefaults;
		Sound = ResolveWeaponSound(
			bSuppressed ? FirearmDefaults->SuppressedFireSounds : FirearmDefaults->FireSounds,
			DefaultSounds);
	}
	else if (Settings)
	{
		Sound = BTZAudioSoundPicker::PickRandomLoad(
			bSuppressed ? Settings->DefaultSuppressedGunshotSounds : Settings->DefaultGunshotSounds);
	}

	if (!Sound)
	{
		return;
	}

	const float VolumeMultiplier = bSuppressed ? FMath::Max(Suppression, 0.15f) : 1.f;
	PlayWeaponSoundAtLocation(
		Character,
		WeaponSlot,
		Sound,
		VolumeMultiplier,
		ResolveGunshotAttenuation());
}

void UBTZWeaponAudioLibrary::PlayFirearmDryFire(
	APlayerCharacter* Character,
	const EEquipmentSlotType WeaponSlot,
	const UFirearmBaseItemData* Firearm)
{
	if (!Character)
	{
		return;
	}

	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();

	USoundBase* Sound = nullptr;
	if (const AFirearmBase* FirearmDefaults = ResolveFirearmDefaults(Firearm))
	{
		Sound = ResolveWeaponSound(FirearmDefaults->DryFireSounds, Settings ? Settings->DefaultDryFireSounds : TArray<TSoftObjectPtr<USoundBase>>{});
	}
	else if (Settings)
	{
		Sound = BTZAudioSoundPicker::PickRandomLoad(Settings->DefaultDryFireSounds);
	}

	if (!Sound)
	{
		return;
	}

	PlayWeaponSoundAtLocation(Character, WeaponSlot, Sound, 1.f, ResolveDryFireAttenuation());
}

void UBTZWeaponAudioLibrary::PlayFirearmReload(
	APlayerCharacter* Character,
	const EEquipmentSlotType WeaponSlot,
	const UFirearmBaseItemData* Firearm)
{
	if (!Character)
	{
		return;
	}

	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();

	USoundBase* Sound = nullptr;
	if (const AFirearmBase* FirearmDefaults = ResolveFirearmDefaults(Firearm))
	{
		Sound = ResolveWeaponSound(FirearmDefaults->ReloadSounds, Settings ? Settings->DefaultReloadSounds : TArray<TSoftObjectPtr<USoundBase>>{});
	}
	else if (Settings)
	{
		Sound = BTZAudioSoundPicker::PickRandomLoad(Settings->DefaultReloadSounds);
	}

	if (!Sound)
	{
		return;
	}

	PlayWeaponSoundAtLocation(Character, WeaponSlot, Sound, 1.f, ResolveReloadAttenuation());
}

void UBTZWeaponAudioLibrary::PlayFirearmBolt(
	APlayerCharacter* Character,
	const EEquipmentSlotType WeaponSlot,
	const UFirearmBaseItemData* Firearm)
{
	if (!Character)
	{
		return;
	}

	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();

	USoundBase* Sound = nullptr;
	if (const AFirearmBase* FirearmDefaults = ResolveFirearmDefaults(Firearm))
	{
		Sound = ResolveWeaponSound(FirearmDefaults->BoltSounds, Settings ? Settings->DefaultBoltSounds : TArray<TSoftObjectPtr<USoundBase>>{});
	}
	else if (Settings)
	{
		Sound = BTZAudioSoundPicker::PickRandomLoad(Settings->DefaultBoltSounds);
	}

	if (!Sound)
	{
		return;
	}

	PlayWeaponSoundAtLocation(Character, WeaponSlot, Sound, 1.f, ResolveBoltAttenuation());
}
