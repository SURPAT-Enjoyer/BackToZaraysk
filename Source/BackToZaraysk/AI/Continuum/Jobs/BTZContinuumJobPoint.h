#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BackToZaraysk/AI/Continuum/Jobs/BTZContinuumJobTypes.h"
#include "BTZContinuumJobPoint.generated.h"

class UAnimMontage;
class UArrowComponent;
class UBillboardComponent;
class USceneComponent;
class USphereComponent;
class ABTZContinuumJobPathNode;
class ABTZBotCharacter;
struct FBTZContinuumAgentRecord;

/**
 * Continuum Job Point — слот работы у якоря (default sphere или pathMode).
 * Editor-only визуал; runtime claim/assign через UBTZContinuumSubsystem.
 */
UCLASS(Blueprintable)
class BACKTOZARAYSK_API ABTZContinuumJobPoint : public AActor
{
	GENERATED_BODY()

public:
	ABTZContinuumJobPoint();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void OnConstruction(const FTransform& Transform) override;
#endif

	UFUNCTION(BlueprintPure, Category = "Continuum|Job")
	FName GetJobId() const { return JobId; }

	UFUNCTION(BlueprintPure, Category = "Continuum|Job")
	int32 GetAnchorId() const { return AnchorId; }

	UFUNCTION(BlueprintPure, Category = "Continuum|Job")
	bool IsPathMode() const { return bPathMode; }

	UFUNCTION(BlueprintPure, Category = "Continuum|Job")
	FVector GetDefaultWorkLocation() const { return GetActorLocation(); }

	UFUNCTION(BlueprintPure, Category = "Continuum|Job")
	float GetDefaultFacingYaw() const;

	bool IsScheduleActiveNow(const UWorld* World) const;
	bool AcceptsOccupant(const FBTZContinuumAgentRecord& Record) const;
	bool AcceptsBot(const ABTZBotCharacter* Bot) const;

	/** Первый доступный стартовый узел path (или nullptr). */
	ABTZContinuumJobPathNode* ResolveStartPathNode() const;

	/** Можно ли назначать: enabled, JobId, AnchorId; для path — есть PathRoots. */
	bool IsAssignable() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job")
	FName JobId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job", meta = (ClampMin = "1"))
	int32 AnchorId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job")
	EBTZContinuumJobWorkType WorkType = EBTZContinuumJobWorkType::Patrol;

	/** 1 = высший, 5 = низший. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job", meta = (ClampMin = "1", ClampMax = "5"))
	int32 Priority = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job", meta = (ClampMin = "1"))
	int32 MaxWorkers = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job", meta = (ClampMin = "0"))
	float MinJobTimeGameMinutes = 60.f;

	/**
	 * Насколько близко к центру Job Point нужно подойти (по XY), прежде чем начать работу / path.
	 * Сравнение 2D — Job Point на полу, бот — центр капсулы.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job", meta = (ClampMin = "10", ClampMax = "300"))
	float EntryArrivalRadiusCm = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job")
	bool bEnabled = true;

	/** Заглушка под narrative fact (пусто = без требования). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Narrative")
	FName RequiredFact = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Schedule")
	bool bUseSchedule = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Schedule", meta = (EditCondition = "bUseSchedule"))
	TArray<FBTZContinuumJobScheduleSlot> Schedule;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Filter")
	FBTZContinuumJobOccupantFilter OccupantFilter;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Mode")
	bool bPathMode = false;

	/** Default mode: анимация на месте. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Default", meta = (EditCondition = "!bPathMode"))
	TSoftObjectPtr<UAnimMontage> WorkMontage;

	/** Path mode: стартовые узлы цепочки. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Path", meta = (EditCondition = "bPathMode"))
	TArray<TObjectPtr<ABTZContinuumJobPathNode>> PathRoots;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Path", meta = (EditCondition = "bPathMode"))
	EBTZContinuumJobPathTraversal PathTraversal = EBTZContinuumJobPathTraversal::Loop;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Path", meta = (EditCondition = "bPathMode", ClampMin = "10"))
	float PathWalkSpeedCmPerSec = 280.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Path", meta = (EditCondition = "bPathMode"))
	bool bRandomizeLookOrder = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Debug")
	bool bShowEditorVisualization = true;

protected:
	void RefreshEditorVisualization();

	UPROPERTY(VisibleAnywhere, Category = "Continuum|Job")
	TObjectPtr<USceneComponent> SceneRoot = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Continuum|Job")
	TObjectPtr<USphereComponent> EditorSphere = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Continuum|Job")
	TObjectPtr<UArrowComponent> FacingArrow = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Continuum|Job")
	TObjectPtr<UBillboardComponent> EditorIcon = nullptr;
};
