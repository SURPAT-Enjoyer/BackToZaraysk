#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BTZContinuumZonePortal.generated.h"

class UArrowComponent;
class UBillboardComponent;
class USceneComponent;

/**
 * Портал Zone Graph — точка входа/выхода между зонами (подземелье, переход, соседний сектор).
 * При offline-переходе через Portal-ребро агент прибывает в ArrivalLocation партнёрского портала.
 */
UCLASS(Blueprintable)
class BACKTOZARAYSK_API ABTZContinuumZonePortal : public AActor
{
	GENERATED_BODY()

public:
	ABTZContinuumZonePortal();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintPure, Category = "Continuum|Zone|Portal")
	int32 GetPortalId() const { return PortalId; }

	UFUNCTION(BlueprintPure, Category = "Continuum|Zone|Portal")
	int32 GetZoneId() const { return ZoneId; }

	UFUNCTION(BlueprintPure, Category = "Continuum|Zone|Portal")
	int32 GetTargetZoneId() const { return TargetZoneId; }

	UFUNCTION(BlueprintPure, Category = "Continuum|Zone|Portal")
	FVector GetArrivalLocation() const;

	/** Партнёрский портал в целевой зоне (опционально). */
	UFUNCTION(BlueprintPure, Category = "Continuum|Zone|Portal")
	ABTZContinuumZonePortal* GetLinkedPortal() const { return LinkedPortal.Get(); }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Zone|Portal")
	int32 PortalId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Zone|Portal")
	int32 ZoneId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Zone|Portal")
	int32 TargetZoneId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Zone|Portal")
	TSoftObjectPtr<ABTZContinuumZonePortal> LinkedPortal;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Editor")
	bool bShowEditorVisualization = true;

private:
	UPROPERTY(VisibleAnywhere, Category = "Continuum|Editor")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category = "Continuum|Editor")
	TObjectPtr<UArrowComponent> FacingArrow;

	UPROPERTY(VisibleAnywhere, Category = "Continuum|Editor")
	TObjectPtr<UBillboardComponent> EditorIcon;

	void RegisterWithContinuum();
	void UnregisterFromContinuum();
};
