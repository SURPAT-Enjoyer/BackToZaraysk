#include "BackToZaraysk/Narrative/Components/BTZNarrativeParticipantComponent.h"

#include "BackToZaraysk/Narrative/BTZNarrativeConditions.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSettings.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSubsystem.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"

UBTZNarrativeParticipantComponent::UBTZNarrativeParticipantComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

static UBTZDialogueAsset* PickBestBindingAsset(
	const TArray<FBTZDialogueBinding>& Bindings,
	const FBTZNarrativeContext& Context,
	const bool bBarkOnly)
{
	int32 BestPriority = MIN_int32;
	UBTZDialogueAsset* BestAsset = nullptr;

	for (const FBTZDialogueBinding& Binding : Bindings)
	{
		if (!Binding.DialogueAsset)
		{
			continue;
		}
		if (Binding.bIsBark != bBarkOnly)
		{
			continue;
		}
		if (!UBTZNarrativeConditionLibrary::EvaluateAll(Context, Binding.StartConditions))
		{
			continue;
		}
		if (Binding.Priority > BestPriority)
		{
			BestPriority = Binding.Priority;
			BestAsset = Binding.DialogueAsset;
		}
	}

	return BestAsset;
}

UBTZDialogueAsset* UBTZNarrativeParticipantComponent::ResolveDialogueAsset(const FBTZNarrativeContext& Context) const
{
	if (UBTZDialogueAsset* FromBinding = PickBestBindingAsset(DialogueBindings, Context, false))
	{
		return FromBinding;
	}

	if (PrimaryDialogue)
	{
		return PrimaryDialogue;
	}

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	if (!bUseBuiltinTestDialogueIfNoAsset || !Settings || !Settings->bUseBuiltinGymDialogueWhenNoAsset || !Context.World)
	{
		return nullptr;
	}

	if (UBTZNarrativeSubsystem* Narrative = UBTZNarrativeSubsystem::Get(Context.World))
	{
		return Narrative->GetOrCreateBuiltinGymDialogue();
	}
	return nullptr;
}

UBTZDialogueAsset* UBTZNarrativeParticipantComponent::ResolveBarkDialogue(const FBTZNarrativeContext& Context) const
{
	if (UBTZDialogueAsset* FromBinding = PickBestBindingAsset(DialogueBindings, Context, true))
	{
		return FromBinding;
	}
	return BarkDialogue;
}

FText UBTZNarrativeParticipantComponent::GetSpeakerDisplayName() const
{
	if (!DisplayNameOverride.IsEmpty())
	{
		return DisplayNameOverride;
	}

	if (PrimaryDialogue)
	{
		return PrimaryDialogue->DefaultSpeakerName;
	}

	return FText::FromString(TEXT("NPC"));
}
