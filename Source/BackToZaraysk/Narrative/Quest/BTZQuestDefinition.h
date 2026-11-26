#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BackToZaraysk/Narrative/Quest/BTZQuestObjectiveTypes.h"
#include "BTZQuestDefinition.generated.h"

UCLASS(BlueprintType)
class BACKTOZARAYSK_API UBTZQuestDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FBTZQuestId QuestId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	TArray<FBTZQuestObjectiveDef> Objectives;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	TArray<FBTZNarrativeCondition> StartConditions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	TArray<FBTZNarrativeEffect> OnStartEffects;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	TArray<FBTZNarrativeEffect> OnCompleteEffects;

	/** Боты Continuum могут получить это поручение у торговца (не попадает в журнал игрока). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Bot")
	bool bAvailableToBots = false;

	/**
	 * Общее задание мира: старт на authority один раз, журнал реплицируется всем клиентам.
	 * Выключите для будущих персональных квестов (пока всё равно хранится в мире, но не уходит в общий journal snapshot).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Multiplayer")
	bool bSharedWithAllPlayers = true;

	/** Какую long-term goal выставить боту при принятии квеста. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest|Bot", meta = (EditCondition = "bAvailableToBots"))
	EBTZBotLongTermGoal BotMappedGoal = EBTZBotLongTermGoal::KillTarget;
};
