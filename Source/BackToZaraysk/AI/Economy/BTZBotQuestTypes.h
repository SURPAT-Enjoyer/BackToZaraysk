#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BTZBotQuestTypes.generated.h"

/** Поручение торговца, доступное ботам (отдельно от квестов игрока). */
USTRUCT(BlueprintType)
struct FBTZBotQuestOffer
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Narrative|BotQuest")
	FBTZQuestId QuestId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Narrative|BotQuest")
	TArray<FBTZNarrativeCondition> Conditions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Narrative|BotQuest", meta = (ClampMin = "0"))
	float Weight = 1.f;
};

/** Runtime-состояние bot quest на FBTZContinuumAgentRecord. */
USTRUCT()
struct FBTZBotActiveQuest
{
	GENERATED_BODY()

	UPROPERTY()
	FName QuestId;

	UPROPERTY()
	FName GiverNpcId;

	UPROPERTY()
	int32 ObjectiveIndex = 0;

	UPROPERTY()
	int32 Progress = 0;

	UPROPERTY()
	bool bReadyToTurnIn = false;
};
