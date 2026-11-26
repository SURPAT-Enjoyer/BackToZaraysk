#pragma once

#include "CoreMinimal.h"
#include "BTZContinuumPatrolPoint.generated.h"

/** Точка патруля относительно центра Continuum Anchor (перетаскивается в viewport редактора). */
USTRUCT(BlueprintType)
struct FBTZContinuumPatrolPoint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Patrol")
	FString Label;

	/** Смещение от актора-якоря (см). В редакторе — 3D-виджет. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Patrol", meta = (MakeEditWidget = true))
	FVector RelativeLocation = FVector::ZeroVector;
};
