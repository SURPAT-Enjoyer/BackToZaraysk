#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Perception/AIPerceptionTypes.h"
#include "BTZBotLootTypes.h"
#include "Navigation/PathFollowingComponent.h"
#include "BTZAIController.generated.h"

class UAIPerceptionComponent;
class UAISenseConfig_Sight;
class UAISenseConfig_Hearing;
class APlayerCharacter;
class UBTZBotLootComponent;
class UBTZBotMindComponent;
class UBTZBotJobComponent;
class UBTZBotMotivationComponent;
class UBTZBotSquadMemberComponent;
class UBTZBotBehaviorArchetype;

UENUM(BlueprintType)
enum class EBTZAIState : uint8
{
	Idle UMETA(DisplayName="Idle"),
	Follow UMETA(DisplayName="Follow"),
	Search UMETA(DisplayName="Search"),
	Loot UMETA(DisplayName="Loot")
};

/**
 * Minimal AI controller: sight + hearing, follow player when perceived.
 * Runs on server; character replication makes it react the same to client/server players.
 */
UCLASS()
class BACKTOZARAYSK_API ABTZAIController : public AAIController
{
	GENERATED_BODY()

public:
	ABTZAIController();

	virtual void OnPossess(APawn* InPawn) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Server: character took damage (even from behind). Acquire target and move off the fire line. */
	void AuthorityNotifyUnderFire(AActor* Attacker, const FVector& HitLocation);

	/** Server: force a temporary tactical move that overrides Follow repathing. */
	void AuthorityStartTacticalMoveTo(const FVector& Goal, float DurationSeconds);

	/** Половина угла периферийного зрения (из SightConfig) для проверки «противник видит бота». */
	float GetPeripheralSightHalfAngleDegrees() const;

	/** Сервер: цель в бою — обновить last known и смотреть на актёра. */
	void AuthorityNoteCombatTarget(AActor* Target);

	/** Сервер: запомнить позицию цели (без смены focus-актора). */
	void AuthorityRememberCombatTargetPosition(AActor* Target);

	/** Сервер: смотреть на последнюю известную позицию цели (без актёра в фокусе). */
	void AuthorityAimAtLastKnownTarget();

	/** Последняя известная позиция боевой цели (см). */
	FVector GetLastKnownTargetLocation() const { return LastKnownTargetLocation; }

	/** Текущая отслеживаемая цель (perception / combat). */
	AActor* GetTrackedCombatTarget() const { return TargetActor.Get(); }

	/** Бот сейчас в активном бою или в коротком SearchEnemy после потери цели. */
	bool IsCombatEngagedOrSearching() const;

	/** Текущая желаемая дистанция боя (см), рассчитанная от оружия. */
	float GetDesiredCombatDistanceCm() const { return DesiredCombatDistanceCm; }

	/** Может ли бот сейчас стрелять через lean-peek, даже если обычная eye-trace закрыта. */
	bool CanUseLeanPeekAtTarget(const AActor* Target) const;

	/** Сервер: визуально развернуть тело/меш бота к боевой цели. */
	void AuthorityFaceCombatTarget(const AActor* Target);

	/** Сервер: цель уничтожена — выйти из боя и лутать труп. */
	void AuthorityOnCombatTargetEliminated(class ABTZBaseCharacter* Victim);

	/** Сервер: остановить ИИ, перцепцию и тики компонентов (вызов при смерти бота). */
	void AuthorityDeactivateBot();

	/** Сервер: вернуть ИИ в работу после Continuum offline/suspend. */
	void AuthorityActivateBot();

	/** Сервер: остановить движение и смотреть на собеседника на время диалога. */
	void AuthorityBeginDialogueWith(AActor* Interlocutor);

	/** Сервер: вернуть обычное поведение после диалога. */
	void AuthorityEndDialogueEncounter();

	UFUNCTION(BlueprintPure, Category="AI|Narrative")
	bool IsInDialogueEncounter() const { return bDialogueEncounterActive; }

	UFUNCTION(BlueprintPure, Category="AI|State")
	bool IsInLootState() const { return State == EBTZAIState::Loot; }

	/** Подпись активного архетипа (Data Asset или fallback). */
	UFUNCTION(BlueprintPure, Category="AI|Behavior")
	FText GetActiveBehaviorLabel() const;

	/** Сервер: выбор архетипа из реестра / override и применение тюнинга. */
	void AuthorityRollAndApplyBehaviorArchetype(APawn* InPawn);

	void SetActiveBehaviorArchetype(const UBTZBotBehaviorArchetype* Archetype);
	void SetActiveBehaviorDisplayName(FText Name);
	void CacheCombatBaseTuning();
	void SetPersonalityCoverTuning(float CoverWhileGoodFire, float CoverSeek, float SideStepMul, float ForwardStepMul);
	void SetCombatRangeTuning(float MinCm, float MaxCm, float ToleranceCm);
	void SetCombatMovementTuning(
		float StrafeIntervalMin,
		float StrafeIntervalMax,
		float StrafeDistance,
		float LeanPeekHold,
		float StationaryMax,
		float SearchDuration,
		float CoverTacticalMove);

	float GetCombatDesiredDistanceMinBase() const { return BaseCombatDesiredDistanceMinCm; }
	float GetCombatDesiredDistanceMaxBase() const { return BaseCombatDesiredDistanceMaxCm; }
	float GetCombatDistanceToleranceBase() const { return BaseCombatDistanceToleranceCm; }
	float GetCombatStrafeIntervalMinBase() const { return BaseCombatStrafeIntervalMinSeconds; }
	float GetCombatStrafeIntervalMaxBase() const { return BaseCombatStrafeIntervalMaxSeconds; }
	float GetCombatStrafeDistanceBase() const { return BaseCombatStrafeDistanceCm; }
	float GetCombatLeanPeekHoldBase() const { return BaseCombatLeanPeekHoldSeconds; }
	float GetCombatStationaryMaxBase() const { return BaseCombatStationaryMaxSeconds; }
	float GetSearchEnemyDurationBase() const { return BaseSearchEnemyDurationSeconds; }
	float GetCombatCoverTacticalMoveBase() const { return BaseCombatCoverTacticalMoveSeconds; }

	/** После смены фазы Continuum Job (entry→path / next node) — сразу идти к новой цели. */
	void AuthorityRequestContinuumJobMove();

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="AI")
	UAIPerceptionComponent* PerceptionComp = nullptr;

	UPROPERTY()
	UAISenseConfig_Sight* SightConfig = nullptr;

	UPROPERTY()
	UAISenseConfig_Hearing* HearingConfig = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Debug")
	bool bDebugAI = false;

	/** Idle wandering when there is no target: stay within this radius around spawn/home (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|IdleWander", meta=(ClampMin="0", UIMin="0"))
	float IdleWanderRadiusCm = 600.f;

	/** How often we pick a new wander destination when idle (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|IdleWander", meta=(ClampMin="0.2", UIMin="0.2"))
	float IdleWanderIntervalMin = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|IdleWander", meta=(ClampMin="0.2", UIMin="0.2"))
	float IdleWanderIntervalMax = 6.0f;

	/** MoveTo acceptance radius for idle wandering (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|IdleWander", meta=(ClampMin="25", UIMin="25"))
	float IdleWanderAcceptanceRadius = 120.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="AI|State")
	EBTZAIState State = EBTZAIState::Idle;

	UPROPERTY(Transient)
	TWeakObjectPtr<AActor> TargetActor;

	UPROPERTY(Transient)
	FVector LastKnownTargetLocation = FVector::ZeroVector;

	/** Home anchor for idle wandering (set on possess). */
	UPROPERTY(Transient)
	FVector IdleWanderHomeLocation = FVector::ZeroVector;

	/** Server-time when we may pick the next idle wander destination. */
	UPROPERTY(Transient)
	float IdleWanderNextPickTimeSeconds = 0.f;

	/** Temporary tactical move goal that overrides Follow/Search repathing (server). */
	UPROPERTY(Transient)
	bool bTacticalMoveActive = false;

	UPROPERTY(Transient)
	FVector TacticalMoveGoal = FVector::ZeroVector;

	UPROPERTY(Transient)
	float TacticalMoveUntilTimeSeconds = 0.f;

	/** Диалог: бот стоит и смотрит на игрока, обычная логика приостановлена. */
	UPROPERTY(Transient)
	bool bDialogueEncounterActive = false;

	UPROPERTY(Transient)
	TWeakObjectPtr<AActor> DialogueInterlocutor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Follow", meta=(ClampMin="50", UIMin="50"))
	float FollowAcceptanceRadius = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Follow", meta=(ClampMin="50", UIMin="50"))
	float FollowRepathSeconds = 0.25f;

	/** Combat: если бот почти не двигается дольше этого времени — смещение к укрытию (сек). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat", meta=(ClampMin="1", UIMin="1"))
	float CombatStationaryMaxSeconds = 6.f;

	/** Combat: порог смещения за интервал сэмпла, ниже — считаем «стоит на месте» (см). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat", meta=(ClampMin="5", UIMin="5"))
	float CombatStationaryMinMoveCm = 35.f;

	/** Combat: как часто проверять смещение (сек). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat", meta=(ClampMin="0.1", UIMin="0.1"))
	float CombatStationarySampleInterval = 0.4f;

	/** Combat: длительность тактического смещения к укрытию (сек). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat", meta=(ClampMin="0.5", UIMin="0.5"))
	float CombatCoverTacticalMoveSeconds = 2.5f;

	/** После потери/смерти цели бот ищет врага столько секунд, затем выходит из боя. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat", meta=(ClampMin="0.5", UIMin="0.5"))
	float SearchEnemyDurationSeconds = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat|Range", meta=(ClampMin="150", UIMin="150"))
	float CombatDesiredDistanceMinCm = 650.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat|Range", meta=(ClampMin="300", UIMin="300"))
	float CombatDesiredDistanceMaxCm = 3600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat|Range", meta=(ClampMin="50", UIMin="50"))
	float CombatDistanceToleranceCm = 260.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat|Movement", meta=(ClampMin="0.2", UIMin="0.2"))
	float CombatStrafeIntervalMinSeconds = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat|Movement", meta=(ClampMin="0.2", UIMin="0.2"))
	float CombatStrafeIntervalMaxSeconds = 1.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat|Movement", meta=(ClampMin="100", UIMin="100"))
	float CombatStrafeDistanceCm = 360.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat|Lean", meta=(ClampMin="0.1", UIMin="0.1"))
	float CombatLeanPeekHoldSeconds = 0.55f;

	/** Лут (земля / трупы / контейнеры), когда нет боевой цели. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Loot")
	bool bEnableLooting = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Loot", meta=(ClampMin="50", UIMin="50"))
	float LootAcceptanceRadius = 120.f;

	/** Дистанция подбора пикапа с земли для AuthorityPickup (см). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Loot", meta=(ClampMin="50", UIMin="50"))
	float LootPickupDistanceCm = 180.f;

	/** Подойти ближе этого расстояния, прежде чем пытаться подобрать с земли (см). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Loot", meta=(ClampMin="40", UIMin="40"))
	float LootApproachDistanceCm = 140.f;

	/** Дистанция переноса предмета с трупа / контейнера (см). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Loot", meta=(ClampMin="50", UIMin="50"))
	float LootInteractDistanceCm = 350.f;

	/** Сколько предметов с трупа забирать за один цикл TryLootAtTarget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Loot", meta=(ClampMin="1", UIMin="1"))
	int32 CorpseLootMaxItemsPerAttempt = 8;

	UPROPERTY(Transient)
	FBTZBotLootTarget ActiveLootTarget;

	/** Труп убитой цели — лут после полного выхода из боя. */
	UPROPERTY(Transient)
	TWeakObjectPtr<class ABTZBaseCharacter> PendingCorpseLootTarget;

	void TryLootAtTarget(APlayerCharacter* BotChar);

	UBTZBotLootComponent* GetBotLootComponent() const;
	UBTZBotMindComponent* GetBotMindComponent() const;
	UBTZBotJobComponent* GetBotJobComponent() const;
	bool IsLootingAllowedByMind() const;
	void AbandonLootDueToMindState();
	/** Mind Rest: не реагируем перцепцией переходом в Follow/Search. */
	bool IsMindRest() const;
	void AbandonFollowOrSearchIfMindRest();
	bool HasContinuumPatrolGoal(FVector* OutGoal = nullptr) const;
	bool HasContinuumMigrationGoal(FVector* OutGoal = nullptr) const;
	/** Online-режим: если long-term goal ведёт на другую карту, бот должен двигаться к выходу LevelChanger. */
	bool HasInterMapLevelChangerMoveGoal(FVector* OutGoal = nullptr) const;
	bool TryStartContinuumPatrolMove();
	bool TryStartContinuumMigrationMove();
	bool TryStartInterMapLevelChangerMove();
	bool IsBotLogicServer() const;
	/** Мозг выключен (смерть) — не тикаем логику и не рисуем отладку. */
	bool IsBotBrainSuspended() const;

	UPROPERTY(Transient)
	TObjectPtr<const UBTZBotBehaviorArchetype> ActiveBehaviorArchetype = nullptr;

	UPROPERTY(Transient)
	FText ActiveBehaviorDisplayName;

	UPROPERTY(Transient)
	bool bCombatBaseTuningCached = false;

	UPROPERTY(Transient)
	float BaseCombatDesiredDistanceMinCm = 650.f;
	UPROPERTY(Transient)
	float BaseCombatDesiredDistanceMaxCm = 3600.f;
	UPROPERTY(Transient)
	float BaseCombatDistanceToleranceCm = 260.f;
	UPROPERTY(Transient)
	float BaseCombatStrafeIntervalMinSeconds = 0.9f;
	UPROPERTY(Transient)
	float BaseCombatStrafeIntervalMaxSeconds = 1.8f;
	UPROPERTY(Transient)
	float BaseCombatStrafeDistanceCm = 360.f;
	UPROPERTY(Transient)
	float BaseCombatLeanPeekHoldSeconds = 0.55f;
	UPROPERTY(Transient)
	float BaseCombatStationaryMaxSeconds = 6.f;
	UPROPERTY(Transient)
	float BaseSearchEnemyDurationSeconds = 5.f;
	UPROPERTY(Transient)
	float BaseCombatCoverTacticalMoveSeconds = 2.5f;

	/** Если бот в "хорошей позиции для стрельбы", иногда всё равно уходит на укрытие. */
	UPROPERTY(Transient)
	float PersonalityCoverWhileGoodFireChance = 0.f;

	/** Трусишка чаще пытается искать укрытие, даже когда может начать стрелять. */
	UPROPERTY(Transient)
	float PersonalityCoverSeekChance = 0.f;

	/** Сколько "шагов" в сторону/вперёд делает бот при экстренном уходе с линии огня. */
	UPROPERTY(Transient)
	float PersonalityOffFireSideStepMul = 1.f;
	UPROPERTY(Transient)
	float PersonalityOffFireForwardStepMul = 1.f;

	/** Периодически экипировать оружие и ставить моды из инвентаря (в Idle). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Loot", meta=(ClampMin="0.5", UIMin="0.5"))
	float InventoryOptimizeInterval = 2.f;

	/** Минимальный интервал между попытками подбора у одной цели (сек). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Loot", meta=(ClampMin="0.1", UIMin="0.1"))
	float LootAttemptInterval = 0.75f;

	/** Не возвращаться к актору после неудачи (сек). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Loot", meta=(ClampMin="1", UIMin="1"))
	float LootFailureBlockSeconds = 45.f;

	/** Как часто проверять, что бот не застрял у препятствия (сек). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Navigation", meta=(ClampMin="0.1", UIMin="0.1"))
	float StuckDetectionInterval = 0.35f;

	/** Меньше этого смещения за интервал — считаем застрявшим (см). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Navigation", meta=(ClampMin="5", UIMin="5"))
	float StuckMinMoveDistanceCm = 30.f;

	/** Сколько раз пробовать обход, прежде чем сбросить цель лута (0 = без лимита). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Navigation", meta=(ClampMin="1", UIMin="1"))
	int32 StuckMaxRecoveryAttempts = 5;

	/** Проекция цели на NavMesh: горизонтальный радиус поиска (см). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Navigation", meta=(ClampMin="50", UIMin="50"))
	float NavProjectExtentXY = 150.f;

	/** Проекция цели на NavMesh: вертикальный полуразмер (см). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Navigation", meta=(ClampMin="50", UIMin="50"))
	float NavProjectExtentZ = 350.f;

	/** Радиус поиска альтернативной точки при обходе (см). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Navigation", meta=(ClampMin="80", UIMin="80"))
	float StuckAlternateGoalRadiusCm = 280.f;

	/** Допустимый перепад высоты между ботом и пикапом при подборе (см). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Loot", meta=(ClampMin="40", UIMin="40"))
	float LootPickupVerticalToleranceCm = 130.f;

	/** Проекция NavMesh для лута: полуразмер по Z вокруг высоты пикапа (см). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Navigation", meta=(ClampMin="30", UIMin="30"))
	float NavLootProjectionZBandCm = 90.f;

	/** Макс. расхождение Z цели NavMesh и пикапа (см). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Navigation", meta=(ClampMin="30", UIMin="30"))
	float NavLootMaxVerticalGapCm = 140.f;

	float RepathAccum = 0.f;
	float InventoryOptimizeAccum = 0.f;
	float LootAttemptAccum = 0.f;
	float StuckCheckAccum = 0.f;
	FVector StuckLastSampleLocation = FVector::ZeroVector;
	int32 StuckRecoveryAttempt = 0;

	float CombatStationarySeconds = 0.f;
	float CombatStationarySampleAccum = 0.f;
	FVector CombatStationaryAnchor = FVector::ZeroVector;

	UPROPERTY(Transient)
	TWeakObjectPtr<AActor> CombatMemoryTarget;

	UPROPERTY(Transient)
	bool bCombatSearchEnemyActive = false;

	UPROPERTY(Transient)
	float LastCombatContactTimeSeconds = 0.f;

	UPROPERTY(Transient)
	float CombatSearchUntilTimeSeconds = 0.f;

	UPROPERTY(Transient)
	float DesiredCombatDistanceCm = 1200.f;

	UPROPERTY(Transient)
	float NextCombatStrafeTimeSeconds = 0.f;

	UPROPERTY(Transient)
	float LeanPeekUntilTimeSeconds = 0.f;

	UPROPERTY(Transient)
	TWeakObjectPtr<AActor> LeanPeekTarget;

	/** Копия радиуса/высоты капсулы для запросов NavMesh (см). */
	float CachedNavAgentRadius = 34.f;
	float CachedNavAgentHeight = 176.f;

	UFUNCTION()
	void OnPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus);

	void OnPathFollowFinished(FAIRequestID RequestID, const FPathFollowingResult& Result);

	void SetState(EBTZAIState NewState);
	void UpdateLogic(float DeltaSeconds);
	bool TryRegisterCombatTarget(AActor* Target, const FVector& KnownLocation, bool bVisible);
	void StartSearchEnemy(AActor* LostTarget, const FVector& SearchLocation);
	void UpdateCombatMemory(float DeltaSeconds);
	void ExitCombatMemory();
	float ComputeDesiredCombatDistanceCm() const;
	void UpdateCombatPositioning(AActor* ThreatActor);
	bool RequestCombatPositionMove(AActor* ThreatActor);
	bool TryCombatStrafe(AActor* ThreatActor);
	void ResetCombatLean();
	void UpdateCombatLean(AActor* ThreatActor);
	/** Скан лута и переход в Loot; при bAllowCombatInterrupt — оружие/моды прерывают Follow/Search. */
	bool TryAcquireLootTarget(bool bAllowCombatInterrupt);
	bool TryBeginLootCorpse(class ABTZBaseCharacter* Corpse);

	void AuthorityQueueCorpseLootAfterCombat(class ABTZBaseCharacter* Victim);
	void TryProcessPendingCorpseLoot();
	bool IsBotInActiveCombat() const;
	bool HasLivingHostileThreat() const;

	void UpdateCombatTargetDeathCheck();

	void ConfigureNavigationFromPawn(APawn* InPawn);
	bool ProjectPointToNavigation(FVector& InOutLocation) const;
	/** NavMesh рядом с высотой пикапа (не схлопывать Z к земле под платформой). */
	bool ProjectLootPickupGoalToNavigation(const FVector& PickupLoc, FVector& OutGoal) const;
	bool FindAlternateNavGoal(const FVector& Desired, FVector& OutGoal, int32 AttemptIndex) const;
	EPathFollowingRequestResult::Type RequestMoveToNavGoal(const FVector& DesiredGoal, float AcceptanceRadius);
	EPathFollowingRequestResult::Type RequestLootPathMove();
	EPathFollowingRequestResult::Type RequestFollowPathMove(AActor* MoveTarget);
	void UpdateMovementStuckRecovery(float DeltaSeconds);
	void UpdateCombatStationaryReposition(float DeltaSeconds);
	void UpdatePanicRetreat(float DeltaSeconds);
	void UpdateSquadCoordination(float DeltaSeconds);
	void TryApplySquadSharedEnemyTarget();
	bool ApplySquadOrderCombatMovement(AActor* ThreatActor);
	bool TryMoveToSquadHoldPosition(AActor* ThreatActor);
	bool TryMoveToSquadFollowSlot();
	bool TryMoveToSquadRally();
	bool TryMoveToMergeMeetLeader();
	bool TryMoveToSquadFlank(AActor* ThreatActor, bool bFlankLeft);
	bool TryMoveToSquadSuppress(AActor* ThreatActor);
	bool TryMoveToAssistWoundedAlly();
	float GetSquadRoleCombatDistanceMul() const;
	void SquadReportCoverFromCombat(bool bInCover, const FVector& CoverLocation);
	UBTZBotSquadMemberComponent* GetSquadMemberComponent() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Squad", meta = (ClampMin = "80"))
	float SquadCoverSeparationCm = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Squad", meta = (ClampMin = "50"))
	float SquadHoldAcceptanceCm = 140.f;

	float SquadCoordinationAccum = 0.f;

	float MedicReviveChannelAccum = 0.f;
	TWeakObjectPtr<class ABTZBaseCharacter> MedicReviveTarget;

	void HandleStuckRecovery();
	void ResetStuckTracking();
	void ResetCombatStationaryTracking();
	void AbandonActiveMoveGoal();

	/** Idle: pick a random reachable point around home and go there (Search state). */
	void TryIdleWander();

	/** Try to move to a point that breaks LOS from attacker to pawn. */
	void TryMoveOffFireLine(AActor* Attacker, const FVector& HitLocation);
	/** Combat: lateral step toward nearest nav point without LOS to threat. */
	bool TryMoveToNearestCover(AActor* ThreatActor);
	void StartTacticalMoveTo(const FVector& Goal, float DurationSeconds, bool bSwitchToSearchState = true);

	void DebugDraw() const;
	void DebugDrawPath() const;
};

