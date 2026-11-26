#include "BackToZaraysk/Narrative/BTZNarrativePresentationLibrary.h"

#include "BackToZaraysk/Audio/BTZAudioLibrary.h"
#include "BackToZaraysk/Narrative/BTZDialogueContentTypes.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSettings.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"
#include "Animation/AnimMontage.h"
#include "Engine/DataTable.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

static const UDataTable* LoadDialogueDataTable(const FSoftObjectPath& Path)
{
	if (Path.IsNull())
	{
		return nullptr;
	}
	return Cast<UDataTable>(Path.TryLoad());
}

USoundBase* UBTZNarrativePresentationLibrary::ResolveVoiceForLine(const FName LineId)
{
	if (LineId.IsNone())
	{
		return nullptr;
	}

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	const UDataTable* Table = Settings ? LoadDialogueDataTable(Settings->DialogueVODataTable) : nullptr;
	if (!Table)
	{
		return nullptr;
	}

	const FBTZDialogueVORow* Row = Table->FindRow<FBTZDialogueVORow>(
		LineId,
		TEXT("ResolveVoiceForLine"),
		false);
	if (!Row || Row->Voice.IsNull())
	{
		return nullptr;
	}

	return Row->Voice.LoadSynchronous();
}

float UBTZNarrativePresentationLibrary::ResolveLineDisplayDuration(const FName LineId, const float FallbackSec)
{
	if (LineId.IsNone())
	{
		return FallbackSec;
	}

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	const UDataTable* Table = Settings ? LoadDialogueDataTable(Settings->DialogueVODataTable) : nullptr;
	if (!Table)
	{
		return FallbackSec;
	}

	const FBTZDialogueVORow* Row = Table->FindRow<FBTZDialogueVORow>(
		LineId,
		TEXT("ResolveLineDisplayDuration"),
		false);
	if (!Row || Row->DurationSec <= 0.f)
	{
		return FallbackSec;
	}
	return Row->DurationSec;
}

UAnimMontage* ResolveGestureMontage(const FName GestureTag)
{
	if (GestureTag.IsNone())
	{
		return nullptr;
	}

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	const UDataTable* Table = Settings ? LoadDialogueDataTable(Settings->DialogueGestureDataTable) : nullptr;
	if (!Table)
	{
		return nullptr;
	}

	const FBTZDialogueGestureRow* Row = Table->FindRow<FBTZDialogueGestureRow>(
		GestureTag,
		TEXT("ResolveGestureMontage"),
		false);
	if (!Row || Row->Montage.IsNull())
	{
		return nullptr;
	}

	return Row->Montage.LoadSynchronous();
}

void UBTZNarrativePresentationLibrary::AuthorityPlayGestureOnActor(AActor* Actor, const FName GestureTag)
{
	if (!Actor || GestureTag.IsNone() || !Actor->HasAuthority())
	{
		return;
	}

	UAnimMontage* Montage = ResolveGestureMontage(GestureTag);
	if (!Montage)
	{
		return;
	}

	if (ACharacter* Character = Cast<ACharacter>(Actor))
	{
		Character->PlayAnimMontage(Montage);
	}
}

void UBTZNarrativePresentationLibrary::AuthorityOnDialogueNodeEntered(AActor* TargetNpc, const FBTZDialogueNode& Node)
{
	if (Node.bIsChoiceNode)
	{
		return;
	}

	if (Node.SpeakerTag == TEXT("Player"))
	{
		return;
	}

	AuthorityPlayGestureOnActor(TargetNpc, Node.GestureTag);
}

void UBTZNarrativePresentationLibrary::ClientPlayLineVoice(APlayerController* PlayerController, const FName LineId)
{
	if (!PlayerController || LineId.IsNone())
	{
		return;
	}

	if (USoundBase* Voice = ResolveVoiceForLine(LineId))
	{
		UBTZAudioLibrary::PlayDialogue2D(PlayerController, Voice);
	}
}
