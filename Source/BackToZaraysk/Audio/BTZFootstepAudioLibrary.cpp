#include "BackToZaraysk/Audio/BTZFootstepAudioLibrary.h"

#include "BackToZaraysk/Audio/BTZAudioSettings.h"
#include "BackToZaraysk/Audio/BTZAudioSoundPicker.h"
#include "BackToZaraysk/Audio/BTZAudioSubsystem.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace BTZFootstepAudio
{
	static const FName LeftFootSockets[] = {
		FName(TEXT("foot_l")),
		FName(TEXT("Foot_L")),
		FName(TEXT("ball_l")),
		FName(TEXT("Ball_L")),
	};

	static const FName RightFootSockets[] = {
		FName(TEXT("foot_r")),
		FName(TEXT("Foot_R")),
		FName(TEXT("ball_r")),
		FName(TEXT("Ball_R")),
	};

	bool TryResolveFootLocation(const USkeletalMeshComponent* Mesh, const bool bLeftFoot, FVector& OutLocation)
	{
		if (!Mesh)
		{
			return false;
		}

		const FName* SocketNames = bLeftFoot ? LeftFootSockets : RightFootSockets;
		const int32 SocketCount = bLeftFoot ? UE_ARRAY_COUNT(LeftFootSockets) : UE_ARRAY_COUNT(RightFootSockets);
		for (int32 Index = 0; Index < SocketCount; ++Index)
		{
			const FName SocketName = SocketNames[Index];
			if (Mesh->DoesSocketExist(SocketName))
			{
				OutLocation = Mesh->GetSocketLocation(SocketName);
				return true;
			}
		}

		return false;
	}
}

USoundAttenuation* UBTZFootstepAudioLibrary::ResolveFootstepAttenuation()
{
	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();
	return Settings ? Settings->FootstepAttenuation.LoadSynchronous() : nullptr;
}

void UBTZFootstepAudioLibrary::PlayFootstep(
	ACharacter* Character,
	USkeletalMeshComponent* Mesh,
	const bool bLeftFoot,
	const EBTZFootstepGait Gait,
	const float VolumeMultiplier)
{
	if (!Character || !Mesh)
	{
		return;
	}

	if (const UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
	{
		if (!Movement->IsMovingOnGround())
		{
			return;
		}
	}

	const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();
	if (!Settings)
	{
		return;
	}

	USoundBase* Sound = nullptr;
	switch (Gait)
	{
	case EBTZFootstepGait::Run:
		Sound = BTZAudioSoundPicker::PickRandomLoad(Settings->RunFootstepSounds);
		break;
	case EBTZFootstepGait::Crouch:
		Sound = BTZAudioSoundPicker::PickRandomLoad(Settings->CrouchFootstepSounds);
		break;
	default:
		break;
	}

	if (!Sound)
	{
		Sound = BTZAudioSoundPicker::PickRandomLoad(Settings->WalkFootstepSounds);
	}

	if (!Sound)
	{
		return;
	}

	FVector FootLocation = Character->GetActorLocation();
	if (!BTZFootstepAudio::TryResolveFootLocation(Mesh, bLeftFoot, FootLocation))
	{
		FootLocation.Z = Character->GetActorLocation().Z;
	}

	if (UBTZAudioSubsystem* Audio = UBTZAudioSubsystem::Get(Character))
	{
		Audio->PlaySFXAtLocation(
			Character,
			Sound,
			FootLocation,
			FMath::Max(VolumeMultiplier, 0.f),
			ResolveFootstepAttenuation());
	}
}
