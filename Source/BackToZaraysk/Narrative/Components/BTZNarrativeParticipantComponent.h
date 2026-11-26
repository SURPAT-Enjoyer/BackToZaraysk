#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BackToZaraysk/Narrative/BTZDialogueContentTypes.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BackToZaraysk/AI/Economy/BTZBotQuestTypes.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"
#include "BTZNarrativeParticipantComponent.generated.h"

class UBTZShopDefinition;

UCLASS(ClassGroup = (Narrative), meta = (BlueprintSpawnableComponent))
class BACKTOZARAYSK_API UBTZNarrativeParticipantComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBTZNarrativeParticipantComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	TObjectPtr<UBTZDialogueAsset> PrimaryDialogue = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	TObjectPtr<UBTZDialogueAsset> BarkDialogue = nullptr;

	/** Несколько диалогов с условиями и приоритетом (квест > флейвор). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	TArray<FBTZDialogueBinding> DialogueBindings;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	int32 DialoguePriority = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative", meta = (DisplayName = "Сюжетный персонаж"))
	bool bStoryCritical = false;

	/** Стабильный ID NPC для фактов/квестов (Narrative.NpcDead.<Id>). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	FName NarrativeIdentityId;

	/** Квесты, которые проваливаются при смерти этого NPC. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	TArray<FName> FailQuestIdsOnDeath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative|Shop")
	TObjectPtr<UBTZShopDefinition> ShopDefinition = nullptr;

	/** Поручения, которые Continuum-боты могут взять у этого NPC после торговли. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative|BotQuest")
	TArray<FBTZBotQuestOffer> BotQuestOffers;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	bool bUseBuiltinTestDialogueIfNoAsset = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	FText DisplayNameOverride;

	UFUNCTION(BlueprintPure, Category = "Narrative")
	UBTZDialogueAsset* ResolveDialogueAsset(const FBTZNarrativeContext& Context) const;

	UFUNCTION(BlueprintPure, Category = "Narrative")
	UBTZDialogueAsset* ResolveBarkDialogue(const FBTZNarrativeContext& Context) const;

	UFUNCTION(BlueprintPure, Category = "Narrative")
	FText GetSpeakerDisplayName() const;
};
