#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BTZContinuumJobPathNode.generated.h"

class UAnimMontage;
class UBillboardComponent;
class USceneComponent;
class USphereComponent;
class ABTZContinuumJobLookArrow;
class ABTZContinuumJobPoint;

/**
 * Узел path-режима Continuum Job.
 * Независимый актор: позиция, анимация, NextNodes, look-стрелки.
 */
UCLASS(Blueprintable)
class BACKTOZARAYSK_API ABTZContinuumJobPathNode : public AActor
{
	GENERATED_BODY()

public:
	ABTZContinuumJobPathNode();

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	/** Стабильный id узла внутри работы (ручной). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Path")
	FName NodeId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Path")
	TWeakObjectPtr<ABTZContinuumJobPoint> OwnerJobPoint;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Path")
	TArray<TObjectPtr<ABTZContinuumJobPathNode>> NextNodes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Path")
	TArray<TObjectPtr<ABTZContinuumJobLookArrow>> LookArrows;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Path")
	TSoftObjectPtr<UAnimMontage> NodeMontage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Path", meta = (ClampMin = "10"))
	float ArrivalRadiusCm = 120.f;

	/** Пауза в узле до начала look / перед уходом (сек реального времени для online; offline — приближение). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Path", meta = (ClampMin = "0"))
	float DwellSec = 1.f;

	UFUNCTION(BlueprintPure, Category = "Continuum|Job|Path")
	FVector GetNodeLocation() const { return GetActorLocation(); }

	/** Look-стрелки, отсортированные по LookId (возрастание). */
	void GetSortedLookArrows(TArray<ABTZContinuumJobLookArrow*>& OutArrows) const;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Continuum|Job|Path")
	TObjectPtr<USceneComponent> SceneRoot = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Continuum|Job|Path")
	TObjectPtr<USphereComponent> EditorSphere = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Continuum|Job|Path")
	TObjectPtr<UBillboardComponent> EditorIcon = nullptr;
};
