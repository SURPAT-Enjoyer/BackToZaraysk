#pragma once

#include "CoreMinimal.h"
#include "BTZQuestObjectiveTypes.generated.h"

UENUM(BlueprintType)
enum class EBTZQuestObjectiveType : uint8
{
	None UMETA(DisplayName = "None"),
	ReachLocation UMETA(DisplayName = "Reach Location"),
	KillCount UMETA(DisplayName = "Kill Count"),
	CollectItem UMETA(DisplayName = "Collect Item"),
	TalkToNpc UMETA(DisplayName = "Talk To NPC"),
	Custom UMETA(DisplayName = "Custom"),
};

USTRUCT(BlueprintType)
struct FBTZQuestObjectiveDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FName ObjectiveId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	EBTZQuestObjectiveType Type = EBTZQuestObjectiveType::None;

	/** ReachLocation: Continuum ZoneId (числом, напр. 5). KillCount: Faction_* или пусто. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FName ParamA;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	int32 RequiredCount = 1;
};
