#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BTZContinuumAnchorTypes.generated.h"

/** Подсказка якоря для слоя Job (аналог smart_terrain job в A-Life). */
UENUM(BlueprintType)
enum class EBTZContinuumAnchorJobHint : uint8
{
	None UMETA(DisplayName = "None"),
	Patrol UMETA(DisplayName = "Patrol"),
	Rest UMETA(DisplayName = "Rest"),
	Loot UMETA(DisplayName = "Loot"),
	Trade UMETA(DisplayName = "Trade"),
};

/** Слот суточного расписания job на якоре (часы 0–24, конец может быть меньше начала = через полночь). */
USTRUCT(BlueprintType)
struct FBTZContinuumAnchorScheduleSlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Schedule", meta = (ClampMin = "0", ClampMax = "24"))
	float StartHour = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Schedule", meta = (ClampMin = "0", ClampMax = "24"))
	float EndHour = 22.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Schedule")
	EBTZContinuumAnchorJobHint JobHint = EBTZContinuumAnchorJobHint::Patrol;
};

/** Диапазон рандома ценности якоря для одной long-term goal. */
USTRUCT(BlueprintType)
struct FBTZContinuumAnchorGoalValueRange
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|GoalValue", meta = (ClampMin = "0"))
	float Min = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|GoalValue", meta = (ClampMin = "0"))
	float Max = 1.f;

	float ClampMaxToMin() const
	{
		return FMath::Max(Min, Max);
	}

	float RollRandom() const
	{
		return FMath::FRandRange(Min, ClampMaxToMin());
	}
};
