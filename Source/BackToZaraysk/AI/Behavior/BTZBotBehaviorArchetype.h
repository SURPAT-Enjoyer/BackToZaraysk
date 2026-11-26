#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BackToZaraysk/AI/Behavior/BTZBotBehaviorTypes.h"
#include "BTZBotBehaviorArchetype.generated.h"

/**
 * Архетип поведения бота: мотивация, mind-пороги, боевой тюнинг.
 * Назначается через UBTZBotBehaviorRegistry, override на боте или в loadout-профиле.
 */
UCLASS(BlueprintType)
class BACKTOZARAYSK_API UBTZBotBehaviorArchetype : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior|Identity")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior|Motivation")
	FBTZBotDriveProfile DriveProfile;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior|Goals")
	FBTZBotBehaviorGoalWeights GoalWeights;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior|Mind")
	FBTZBotBehaviorMindTuning MindTuning;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior|Combat")
	FBTZBotBehaviorCombatTuning CombatTuning;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior|Flags")
	bool bPrefersAmbush = false;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/** Заполнить поля встроенным пресетом (когда нет DA в реестре). */
	static void FillFallbackPreset(
		EBTZBotBehaviorFallbackPreset Preset,
		FBTZBotDriveProfile& OutDrive,
		FBTZBotBehaviorGoalWeights& OutGoals,
		FBTZBotBehaviorMindTuning& OutMind,
		FBTZBotBehaviorCombatTuning& OutCombat,
		FText& OutDisplayName);
};
