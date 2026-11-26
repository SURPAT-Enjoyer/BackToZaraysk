#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BTZContinuumZoneTypes.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BTZContinuumZoneNode.generated.h"

class UProceduralMeshComponent;
class USphereComponent;
class USceneComponent;
class UMaterialInstanceDynamic;

/**
 * Узел Zone Graph — зона уровня (локация, сектор, подземелье).
 * Рёбра задают offline-переходы между зонами.
 */
UCLASS(Blueprintable)
class BACKTOZARAYSK_API ABTZContinuumZoneNode : public AActor
{
	GENERATED_BODY()

public:
	ABTZContinuumZoneNode();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditMove(bool bFinished) override;
#endif

	UFUNCTION(BlueprintPure, Category = "Continuum|Zone")
	int32 GetZoneId() const { return ZoneId; }

	UFUNCTION(BlueprintPure, Category = "Continuum|Zone")
	FVector GetZoneCenter() const;

	UFUNCTION(BlueprintPure, Category = "Continuum|Zone")
	bool ContainsLocation2D(const FVector& WorldLocation) const;

	UFUNCTION(BlueprintPure, Category = "Continuum|Zone")
	float GetTravelCostTo(int32 TargetZoneId) const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Zone")
	int32 ZoneId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Zone")
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Zone", meta = (ClampMin = "500"))
	float ZoneRadiusCm = 8000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Zone")
	TArray<FBTZContinuumZoneEdge> OutgoingEdges;

	/** Якорь по умолчанию в этой зоне (Continuum Anchor Id). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Zone")
	int32 DefaultAnchorId = 0;

	/** Базовая угроза зоны (0–1) для весов offline-миграции. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Zone|Threat", meta = (ClampMin = "0", ClampMax = "1"))
	float ZoneThreatLevel = 0.f;

	/** Интенсивность аномалии (0–1), повышает стоимость прохода. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Zone|Threat", meta = (ClampMin = "0", ClampMax = "1"))
	float AnomalyLevel = 0.f;

	/** Контролирующая фракция (None = нейтрально). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Zone|Threat")
	EBTZFactionId ControllingFaction = EBTZFactionId::None;

	/**
	 * Квесты, выдаваемые игроку при входе в зону (authority, shared journal).
	 * Срабатывает один раз при переходе игрока в эту зону; повтор — только если квест снова Inactive.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Zone|Narrative", meta = (TitleProperty = "QuestId"))
	TArray<FBTZZoneQuestGrant> QuestGrantsOnEnter;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Editor")
	bool bShowEditorVisualization = true;

private:
	UPROPERTY(VisibleAnywhere, Category = "Continuum|Editor")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category = "Continuum|Editor")
	TObjectPtr<UProceduralMeshComponent> PyramidVisual;

	/** Горизонтальный диск радиуса зоны (ContainsLocation2D) — основная editor-визуализация. */
	UPROPERTY(VisibleAnywhere, Category = "Continuum|Editor")
	TObjectPtr<UProceduralMeshComponent> ZoneDiscVisual;

	UPROPERTY(VisibleAnywhere, Category = "Continuum|Editor")
	TObjectPtr<USphereComponent> ZoneRadiusVisual;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PyramidMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ZoneDiscMaterial;

	void RegisterWithContinuum();
	void UnregisterFromContinuum();
	void UpdateEditorVisualization();
	void RebuildPyramidVisual();
	void RebuildZoneDiscVisual();
	void ConfigureZoneRadiusSphere();
};
