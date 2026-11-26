#include "BackToZaraysk/Audio/BTZAnimNotify_Footstep.h"

#include "BackToZaraysk/Audio/BTZFootstepAudioLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"

void UBTZAnimNotify_Footstep::Notify(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	if (!MeshComp)
	{
		return;
	}

	ACharacter* Character = Cast<ACharacter>(MeshComp->GetOwner());
	if (!Character)
	{
		return;
	}

	UBTZFootstepAudioLibrary::PlayFootstep(Character, MeshComp, bLeftFoot, Gait, VolumeMultiplier);
}

FString UBTZAnimNotify_Footstep::GetNotifyName_Implementation() const
{
	const TCHAR* Side = bLeftFoot ? TEXT("L") : TEXT("R");
	const TCHAR* GaitName = TEXT("Walk");
	switch (Gait)
	{
	case EBTZFootstepGait::Run: GaitName = TEXT("Run"); break;
	case EBTZFootstepGait::Crouch: GaitName = TEXT("Crouch"); break;
	default: break;
	}

	return FString::Printf(TEXT("BTZ Footstep %s %s"), Side, GaitName);
}
