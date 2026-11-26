#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Tickable.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumSaveGame.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BTZContinuumAgentRecord.h"
#include "BTZContinuumRespawnTypes.h"
#include "BTZContinuumSubsystem.generated.h"

class ABTZContinuumAnchor;
class ABTZContinuumJobPoint;
class ABTZContinuumZoneNode;
class ABTZContinuumZonePortal;
class ABTZBotCharacter;
class ABTZBotSquad;
class APlayerCharacter;
class UAnimMontage;
class UBTZContinuumSaveGame;
class UBTZContinuumRespawnSquadDefinition;
struct FBTZBotJob;
struct FBTZSquadManualSpawnEntry;
struct FBTZContinuumRespawnResolvedIdentity;

/**
 * Continuum — непрерывная симуляция присутствия агентов в мире.
 * Online/offline: детальный AI рядом с игроком, suspend вдали (pawn скрыт, запись сохраняется).
 */
UCLASS()
class BACKTOZARAYSK_API UBTZContinuumSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UBTZContinuumSubsystem* Get(const UWorld* World);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

	UFUNCTION(BlueprintPure, Category = "Continuum")
	int32 GetAgentCount() const { return Agents.Num(); }

	UFUNCTION(BlueprintPure, Category = "Continuum")
	int32 GetOnlineAgentCount() const;

	/** Число сквадов на карте: уже прибывшие + inbound inter-map.
	 * Solo (SquadId==0) = 1 слот; мёртвые не считаются.
	 */
	int32 CountOccupyingSquadsOnMap(FName MapId) const;

	/** Как CountOccupyingSquadsOnMap, но без story-critical сквадов. */
	int32 CountOccupyingNonStorySquadsOnMap(FName MapId) const;

	const TMap<int32, FBTZContinuumAgentRecord>& GetAgentsForRespawn() const { return Agents; }

	void AuthoritySpawnRespawnSquadRecords(
		FName MapId,
		int32 AnchorId,
		int32 ZoneId,
		const FVector& AnchorLocation,
		float AnchorYawDegrees,
		int32 SquadId,
		const UBTZContinuumRespawnSquadDefinition& Def,
		const TArray<FBTZSquadManualSpawnEntry>& Members,
		const struct FBTZContinuumRespawnResolvedIdentity& Identity);

	UFUNCTION(BlueprintPure, Category = "Continuum")
	bool TryGetAgentRecord(FBTZContinuumAgentId AgentId, FBTZContinuumAgentRecord& OutRecord) const;

	FBTZContinuumAgentRecord* FindMutableAgentRecord(FBTZContinuumAgentId AgentId);

	FBTZContinuumAgentId AuthorityRegisterOnlineAgent(ABTZBotCharacter* Bot, int32 SquadId = 0);

	void AuthorityRegisterSquadMembers(ABTZBotSquad* Squad, const TArray<ABTZBotCharacter*>& Bots);

	void AuthorityOnAgentDied(ABTZBotCharacter* Bot);

	/** Offline combat: смерть по записи (pawn может отсутствовать). */
	void AuthorityApplyOfflineCombatDeath(int32 AgentId);

	/** Offline combat: debug-визуализация последней стычки. */
	void AuthorityNotifyOfflineCombatResolved(
		const FVector& Location,
		EBTZFactionId FactionA,
		EBTZFactionId FactionB,
		bool bSideAWon);

	UFUNCTION(BlueprintPure, Category = "Continuum")
	ABTZBotCharacter* GetOnlinePawn(FBTZContinuumAgentId AgentId) const;

	UFUNCTION(BlueprintPure, Category = "Continuum")
	bool IsAgentOnline(FBTZContinuumAgentId AgentId) const;

	void RegisterAnchor(ABTZContinuumAnchor* Anchor);
	void UnregisterAnchor(ABTZContinuumAnchor* Anchor);

	void RegisterJobPoint(ABTZContinuumJobPoint* JobPoint);
	void UnregisterJobPoint(ABTZContinuumJobPoint* JobPoint);

	UFUNCTION(BlueprintPure, Category = "Continuum|Job")
	bool HasJobPointsForAnchor(int32 AnchorId) const;

	ABTZContinuumJobPoint* FindJobPointById(FName JobId) const;
	int32 CountWorkersOnJob(FName JobId, int32 IgnoreAgentId = 0) const;
	const TArray<TWeakObjectPtr<ABTZContinuumJobPoint>>& GetRegisteredJobPoints() const { return RegisteredJobPoints; }

	void AuthorityReleaseJob(FBTZContinuumAgentId AgentId);
	void AuthorityNotifyJobInterrupted(FBTZContinuumAgentId AgentId);
	void AuthorityTryResumeOrReassignJob(FBTZContinuumAgentId AgentId);

	/** Цель назначенной Job Point (default / текущий path node). */
	bool GetAssignedJobDestinationForBot(const ABTZBotCharacter* Bot, FVector& OutLocation, float* OutFacingYaw = nullptr) const;

	/** Soft montage для текущей фазы assigned job (default WorkMontage или node montage). */
	UAnimMontage* ResolveAssignedJobMontageForBot(const ABTZBotCharacter* Bot) const;

	/** Радиус acceptance для MoveTo к текущей цели assigned job (0 = нет assigned job). */
	float GetAssignedJobMoveAcceptanceForBot(const ABTZBotCharacter* Bot) const;

	/** Online enrich FBTZBotJob из AssignedJobId; false = нет assigned job. */
	bool TryEnrichJobFromAssignedJobPoint(const ABTZBotCharacter* Bot, FBTZBotJob& InOutJob);

	/**
	 * Online: advance path dwell/look + sync facing; play Work/Node montage on arrival.
	 * Call from JobComponent while not in combat/assist interrupt.
	 */
	void AuthorityTickOnlineAssignedJob(ABTZBotCharacter* Bot, float DeltaSec);

	void AuthorityAssignAgentAnchor(FBTZContinuumAgentId AgentId, int32 AnchorId);
	void AuthorityAssignAgentAnchor(FBTZContinuumAgentId AgentId, ABTZContinuumAnchor* Anchor);
	void AuthorityBindAgentToBestAnchor(ABTZBotCharacter* Bot);

	/** Дополняет job точкой патруля/лута с якоря. */
	bool TryEnrichJobFromAnchor(const ABTZBotCharacter* Bot, FBTZBotJob& InOutJob, EBTZBotLongTermGoal Goal);

	/** Текущая цель патруля якоря для online-бота (без изменения job). */
	bool GetPatrolDestinationForBot(const ABTZBotCharacter* Bot, FVector& OutLocation) const;

	/** Цель миграции по Zone Graph для online-лидера / solo-бота. */
	bool GetZoneMigrationDestinationForBot(const ABTZBotCharacter* Bot, FVector& OutLocation) const;

	/** Цель дальнего перехода к якорю (PendingAnchorTravelId) для online-лидера / solo. */
	bool GetAnchorMigrationDestinationForBot(const ABTZBotCharacter* Bot, FVector& OutLocation) const;

	bool IsAgentMigratingZone(FBTZContinuumAgentId AgentId) const;
	bool IsAgentMigratingToAnchor(FBTZContinuumAgentId AgentId) const;

	/** Завершить online-переход в зону (по прибытии pawn). */
	void AuthorityCompleteOnlineZoneTravel(FBTZContinuumAgentId AgentId);

	/** Следующая точка циклического патруля якоря (online). */
	void AuthorityAdvanceAgentPatrolPoint(FBTZContinuumAgentId AgentId);

	ABTZContinuumAnchor* FindAnchorById(int32 AnchorId) const;
	ABTZContinuumAnchor* ResolveAnchorForAgent(const ABTZBotCharacter* Bot) const;
	void AuthoritySetAgentLastTradeTime(FBTZContinuumAgentId AgentId, double TimeSeconds);
	ABTZContinuumAnchor* FindBestAnchorAtLocation(
		const FVector& WorldLocation,
		EBTZFactionId FactionId,
		int32 IgnoreAgentIdForOccupancy = 0,
		EBTZBotLongTermGoal Goal = EBTZBotLongTermGoal::None,
		EBTZSpeciesId SpeciesId = EBTZSpeciesId::Human) const;
	/** Ближайший / лучший по GoalValue якорь без проверки InfluenceRadius (после travel/spawn вне диска). */
	ABTZContinuumAnchor* FindNearestAcceptingAnchor(
		const FVector& WorldLocation,
		EBTZFactionId FactionId,
		int32 IgnoreAgentIdForOccupancy = 0,
		EBTZBotLongTermGoal Goal = EBTZBotLongTermGoal::None,
		EBTZSpeciesId SpeciesId = EBTZSpeciesId::Human) const;
	int32 CountAgentsAtAnchor(int32 AnchorId) const;
	ABTZBotSquad* FindSquadById(int32 SquadId) const;
	/** После unload карты BoundSquad мёртв — найти или создать ABTZBotSquad для SquadId. */
	ABTZBotSquad* AuthorityEnsureSquadForRecord(FBTZContinuumAgentRecord& Record);

	void RegisterZoneNode(ABTZContinuumZoneNode* ZoneNode);
	void UnregisterZoneNode(ABTZContinuumZoneNode* ZoneNode);
	void RegisterZonePortal(ABTZContinuumZonePortal* ZonePortal);
	void UnregisterZonePortal(ABTZContinuumZonePortal* ZonePortal);
	float ComputeZoneDynamicThreat(int32 ZoneId) const;

	UFUNCTION(BlueprintPure, Category = "Continuum|Zone")
	ABTZContinuumZoneNode* FindZoneNodeById(int32 ZoneId) const;

	UFUNCTION(BlueprintPure, Category = "Continuum|Zone")
	ABTZContinuumZoneNode* FindZoneAtWorldLocation(const FVector& WorldLocation) const;

	void AuthorityResolveAgentZone(FBTZContinuumAgentRecord& Record);
	bool AuthorityTransferAgentToMap(
		FBTZContinuumAgentId AgentId,
		FName TargetMapId,
		int32 TravelSpawnZoneId,
		bool bBypassCapacityCheck = false);
	int32 AuthorityTransferSquadToMap(int32 SquadId, FName TargetMapId, int32 TravelSpawnZoneId);

	/** Число зарегистрированных ABTZContinuumZoneNode на уровне. */
	int32 GetRegisteredZoneNodeCount() const;

	UFUNCTION(BlueprintCallable, Category = "Continuum|Save")
	bool AuthoritySaveContinuum(const FString& SlotName, int32 UserIndex = 0);

	UFUNCTION(BlueprintCallable, Category = "Continuum|Save")
	bool AuthorityLoadContinuum(const FString& SlotName, int32 UserIndex = 0);

	void AuthorityTryLoadDefaultSlot();
	void AuthorityExportToSaveGame(UBTZContinuumSaveGame& OutSave) const;
	void AuthorityImportFromSaveGame(const UBTZContinuumSaveGame& InSave);
	void AuthorityExportRuntimeSnapshot(TArray<FBTZContinuumAgentSaveData>& OutAgents, int32& OutNextAgentId) const;
	void AuthorityImportRuntimeSnapshot(const TArray<FBTZContinuumAgentSaveData>& InAgents, int32 InNextAgentId);

private:
	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<ABTZContinuumAnchor>> RegisteredAnchors;

	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<ABTZContinuumZoneNode>> RegisteredZoneNodes;

	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<ABTZContinuumZonePortal>> RegisteredZonePortals;

	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<ABTZContinuumJobPoint>> RegisteredJobPoints;

	UPROPERTY(Transient)
	TMap<int32, FBTZContinuumAgentRecord> Agents;

	float SwitchAccum = 0.f;
	float OfflineStepAccum = 0.f;
	float OnlineGoalsAccum = 0.f;
	float AnchorMotivationAccum = 0.f;
	float JobAssignAccum = 0.f;
	float RespawnAccum = 0.f;
	int32 OfflineStepCursor = 0;
	int32 AnchorMotivationCursor = 0;
	int32 JobAssignCursor = 0;

	FVector LastOfflineCombatLocation = FVector::ZeroVector;
	float LastOfflineCombatDebugTime = -1.f;
	bool bRuntimeSnapshotDirty = false;

	int32 AllocateAgentId();
	void MarkRuntimeSnapshotDirty();
	void SyncGlobalRuntimeSnapshotIfNeeded();

	void SnapshotFromBot(FBTZContinuumAgentRecord& Record, ABTZBotCharacter* Bot, int32 SquadId);

	bool CollectPlayerFocusLocations(TArray<FVector>& OutLocations) const;

	void EvaluatePresenceSwitch();
	void EvaluateDeadCorpsePresence();
	void EvaluateOfflineSimulation();
	/** Off-map агенты: старт/симуляция inter-map travel в локальном Continuum (Global snapshot иначе затирает прогресс). */
	void EvaluateOffMapInterMapTravel();
	void AuthorityBeginOffMapInterMapTravel(FBTZContinuumAgentRecord& LeaderRecord, FName TargetMapId, float TravelCostSec);
	void EvaluateOnlineContinuumGoals();
	void EvaluateAnchorMotivation();
	void EvaluateJobAssignment();
	void EvaluateAnchorRespawn();
	void AuthorityStepAssignedJob(FBTZContinuumAgentRecord& Record, float DeltaSec, bool bArrived);

	/** Last montage started for AssignedJobId+node (avoid restart spam). */
	TMap<int32, FName> OnlineJobMontageKeys;
	void TryStartZoneMigration(FBTZContinuumAgentRecord& Record);
	void TryStartDistantAnchorMigration(FBTZContinuumAgentRecord& Record);
	void AuthorityBeginSquadZoneTravel(
		int32 SquadId,
		int32 TargetZoneId,
		float TravelSec,
		const FVector& ArrivalLocation = FVector::ZeroVector);
	void AuthorityBeginSquadAnchorTravel(int32 SquadId, int32 TargetAnchorId, const FVector& Destination);
	void AuthorityBeginSoloAnchorTravel(FBTZContinuumAgentRecord& Record, int32 TargetAnchorId, const FVector& Destination);
	bool AuthorityTryCompletePendingAnchorTravel(FBTZContinuumAgentRecord& Record);
	void AuthorityClearPendingAnchorTravel(FBTZContinuumAgentRecord& Record);
	FBTZContinuumAgentRecord* FindLoadedRecordForSquadMember(
		int32 SquadId,
		EBTZBotSquadRole Role,
		FName CurrentMapId = NAME_None);
	void AuthoritySuspendAgent(int32 AgentId);
	void AuthorityWakeAgent(int32 AgentId);
	/** Перенести WorldLocation на TravelSpawnZone, пока PendingTravelSpawnZoneId != 0. */
	bool AuthorityApplyPendingTravelSpawnLocation(FBTZContinuumAgentRecord& Record);
	/** Сразу разбудить агентов, прибывших inter-map (без OnlineRadius). */
	void AuthorityMaterializePendingTravelArrivals();
	ABTZBotCharacter* AuthoritySpawnPawnFromRecord(FBTZContinuumAgentRecord& Record);
	ABTZBotCharacter* AuthoritySpawnCorpseFromRecord(FBTZContinuumAgentRecord& Record);

	/**
	 * XY jitter (SpreadRadius) + nav/floor project + capsule half-height.
	 * DesiredLocation обычно точка на полу / TravelSpawnZone; результат — центр капсулы.
	 */
	static FVector ResolveStandingSpawnLocation(
		UWorld* World,
		FVector DesiredLocation,
		float CapsuleHalfHeight,
		int32 SpreadSeed,
		float SpreadRadiusCm);

	/** Телепорт pawn на стоячую позицию (nav/floor + capsule). */
	static void AuthorityTeleportBotToStandingLocation(ABTZBotCharacter* Bot, FVector DesiredLocation);
	void AuthorityDespawnPawnForRecord(FBTZContinuumAgentRecord& Record);
	void AuthorityFreezeDeadAgentRecord(FBTZContinuumAgentRecord& Record, const FVector& DeathWorldLocation);
	void AuthorityDespawnCorpseForRecord(FBTZContinuumAgentRecord& Record);

	float GetAgentDistanceSqTo(const FBTZContinuumAgentRecord& Record, const FVector& Focus) const;
	float GetAgentNearestPlayerDistSq(const FBTZContinuumAgentRecord& Record, const TArray<FVector>& PlayerLocations) const;
	void GetAgentNearestPlayerDistSq(
		const FVector& AgentLocation,
		const TArray<FVector>& PlayerLocations,
		float& OutDistSq,
		int32& OutPlayerIndex) const;
	bool ShouldBeOnline(const FBTZContinuumAgentRecord& Record, float DistSq, float OnlineSq, float OfflineSq) const;
	bool ShouldGroupBeOnline(
		const TArray<int32>& MemberAgentIds,
		const TMap<int32, float>& DistSqByAgent,
		float OnlineSq,
		float OfflineSq) const;
};
