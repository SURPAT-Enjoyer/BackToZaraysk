#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BTZContinuumJobLookArrow.generated.h"

class UArrowComponent;
class UBillboardComponent;
class USceneComponent;
class ABTZContinuumJobPathNode;

/**
 * Исходящая look-стрелка узла path-работы.
 * Editor-only визуал; в runtime задаёт направление взгляда и длительность.
 */
UCLASS(Blueprintable)
class BACKTOZARAYSK_API ABTZContinuumJobLookArrow : public AActor
{
	GENERATED_BODY()

public:
	ABTZContinuumJobLookArrow();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Look", meta = (ClampMin = "0"))
	int32 LookId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Look", meta = (ClampMin = "0.1"))
	float LookDurationSec = 2.f;

	/** Опциональная привязка к узлу (для валидации / авто-регистрации). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Look")
	TWeakObjectPtr<ABTZContinuumJobPathNode> OwnerPathNode;

	UFUNCTION(BlueprintPure, Category = "Continuum|Job|Look")
	FVector GetLookDirection() const;

	UFUNCTION(BlueprintPure, Category = "Continuum|Job|Look")
	float GetLookYawDegrees() const;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Continuum|Job|Look")
	TObjectPtr<USceneComponent> SceneRoot = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Continuum|Job|Look")
	TObjectPtr<UArrowComponent> FacingArrow = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Continuum|Job|Look")
	TObjectPtr<UBillboardComponent> EditorIcon = nullptr;
};
