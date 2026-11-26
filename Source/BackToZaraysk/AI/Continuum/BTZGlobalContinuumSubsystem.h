#pragma once

#include "CoreMinimal.h"
#include "Tickable.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumSaveGame.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumRespawnTypes.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadTypes.h"
#include "BTZGlobalContinuumSubsystem.generated.h"

class UBTZContinuumSubsystem;
class UBTZGlobalWorldGraphAsset;
class UBTZContinuumRespawnSquadDefinition;
struct FBTZSquadManualSpawnEntry;
struct FBTZContinuumRespawnResolvedIdentity;

UCLASS()
class BACKTOZARAYSK_API UBTZGlobalContinuumSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override;

	bool HasRuntimeSnapshot() const { return bHasRuntimeSnapshot; }
	int32 GetRuntimeAgentCount() const { return Agents.Num(); }
	double GetRuntimeSimulationSeconds() const { return RuntimeSimulationSeconds; }
	FName GetLastKnownActiveMapId() const { return LastKnownActiveMapId; }
	float ResolveInterMapTravelCost(FName FromMapId, FName ToMapId) const;

	/** BotCapacity узла графа; 0 = без лимита / узел не найден. */
	int32 GetMapBotCapacity(FName MapId) const;

	/**
	 * Число сквадов, занимающих карту (уже на месте + inbound travel).
	 * Предпочитает local Continuum, иначе runtime snapshot Global.
	 */
	int32 ResolveOccupyingSquadCount(FName MapId) const;

	/** false = карта заполнена для обычных сквадов; story-critical всегда true. */
	bool CanMapAcceptIncomingSquad(FName MapId, bool bStoryCritical) const;

	/**
	 * Capacity gate для респавна: считает только несюжетные occupying-сквады.
	 * false = non-story count >= BotCapacity.
	 */
	bool CanMapAcceptIncomingNonStorySquad(FName MapId) const;

	int32 CountOccupyingNonStorySquads(FName MapId) const;

	int32 AuthorityAllocateSquadId();
	int32 GetNextSquadId() const { return NextBootstrapSquadId; }
	void AuthoritySetNextSquadId(int32 InNextSquadId);

	const TArray<FBTZContinuumAgentSaveData>& GetRuntimeAgentsForRespawn() const { return Agents; }
	TArray<FBTZContinuumAnchorRespawnRuntime>& GetAnchorRespawnRuntimesMutable() { return AnchorRespawns; }
	const TArray<FBTZContinuumAnchorRespawnRuntime>& GetAnchorRespawnRuntimes() const { return AnchorRespawns; }

	void AuthorityUpsertAnchorRespawnFromAnchor(class ABTZContinuumAnchor* Anchor, FName MapId);
	void AuthorityEnsureAnchorRespawnsFromWorldGraph();
	void AuthoritySpawnRespawnSquadRecords(
		FName MapId,
		int32 AnchorId,
		int32 ZoneId,
		const FVector& AnchorLocation,
		float AnchorYawDegrees,
		int32 SquadId,
		const UBTZContinuumRespawnSquadDefinition& Def,
		const TArray<FBTZSquadManualSpawnEntry>& Members,
		const FBTZContinuumRespawnResolvedIdentity& Identity);

	bool TryResolvePreferredInterMapDestination(
		int32 AgentIdValue,
		FName CurrentMapId,
		EBTZBotLongTermGoal Goal,
		FName& OutTargetMapId,
		float& OutTravelCostSec,
		FName PreferredMapId = NAME_None,
		bool bStoryCritical = false) const;
	bool AuthorityBootstrapPopulationFromGraph(bool bOnlyIfEmpty = true);
	void AuthorityExportToSaveGame(UBTZContinuumSaveGame& OutSave) const;

	void CaptureFromWorldContinuum(const UBTZContinuumSubsystem* Continuum);
	bool RestoreToWorldContinuum(UBTZContinuumSubsystem* Continuum);
	void ClearRuntimeSnapshot();
	void SetLastKnownActiveMapId(FName MapId);

	/** Подсчёт сквадов по snapshot Global (без local). */
	int32 CountOccupyingSquadsInSnapshot(FName MapId) const;

private:
	const UBTZGlobalWorldGraphAsset* LoadGlobalWorldGraph() const;
	bool TryPickInterMapMigrationTarget(
		const FBTZContinuumAgentSaveData& Agent,
		const UBTZGlobalWorldGraphAsset& Graph,
		FName& OutTargetMapId,
		float& OutTravelCostSec) const;

	UPROPERTY(Transient)
	FName LastKnownActiveMapId = NAME_None;

	UPROPERTY(Transient)
	bool bHasRuntimeSnapshot = false;

	UPROPERTY(Transient)
	int32 NextAgentId = 1;

	UPROPERTY(Transient)
	int32 NextBootstrapSquadId = 1;

	UPROPERTY(Transient)
	TArray<FBTZContinuumAgentSaveData> Agents;

	UPROPERTY(Transient)
	TArray<FBTZContinuumAnchorRespawnRuntime> AnchorRespawns;

	UPROPERTY(Transient)
	double RuntimeSimulationSeconds = 0.0;

	float RespawnAccum = 0.f;
};
