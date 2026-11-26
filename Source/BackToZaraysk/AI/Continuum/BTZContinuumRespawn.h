#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumAgentRecord.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumRespawnTypes.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumSaveGame.h"

class ABTZContinuumAnchor;
class UBTZContinuumSettings;
class UBTZContinuumSubsystem;
class UBTZGlobalContinuumSubsystem;
class UWorld;

/**
 * Continuum Anchor Respawn: контроль фракции/вида, capacity, спавн records в симуляцию.
 */
class BACKTOZARAYSK_API FBTZContinuumRespawn
{
public:
	static void EnsureCooldownArraySize(FBTZContinuumAnchorRespawnRuntime& Runtime);

	static void UpsertRuntimeFromAnchor(
		FBTZContinuumAnchorRespawnRuntime& Runtime,
		const ABTZContinuumAnchor& Anchor,
		FName MapId);

	static void UpsertRuntimeFromWorldGraph(
		FBTZContinuumAnchorRespawnRuntime& Runtime,
		const FBTZGlobalWorldGraphAnchorRespawn& GraphRespawn,
		FName MapId);

	/**
	 * Заполнить Controlling* из редакторских Initial* (None/Random/concrete).
	 * Вызывать только при создании новой runtime-записи — не перетирать сейв / геймплейный контроль.
	 */
	static void ApplyInitialControlFromChoices(
		FBTZContinuumAnchorRespawnRuntime& Runtime,
		EBTZAnchorInitialFactionChoice FactionChoice,
		EBTZAnchorInitialSpeciesChoice SpeciesChoice);

	/**
	 * Постоянная база: если Permanent* заданы — зафиксировать контроль (bControlLocked).
	 * Concrete перезаписывает Controlling*; Random резолвится только пока контроль пуст.
	 * None+None снимает lock (дальше снова динамический контроль).
	 */
	static void ApplyPermanentControlFromChoices(
		FBTZContinuumAnchorRespawnRuntime& Runtime,
		EBTZAnchorInitialFactionChoice FactionChoice,
		EBTZAnchorInitialSpeciesChoice SpeciesChoice);

	/** Обновить ControllingFaction / Species / Contested по живым агентам на якоре. */
	static void UpdateControlFromAgents(
		FBTZContinuumAnchorRespawnRuntime& Runtime,
		const TMap<int32, FBTZContinuumAgentRecord>& Agents);

	static void UpdateControlFromSaveAgents(
		FBTZContinuumAnchorRespawnRuntime& Runtime,
		const TArray<FBTZContinuumAgentSaveData>& Agents);

	static bool IsSquadEligibleForControl(
		const UBTZContinuumRespawnSquadDefinition& Def,
		EBTZFactionId ControllingFaction,
		EBTZSpeciesId ControllingSpecies);

	/**
	 * Тик респавна для одного runtime-якоря.
	 * Добавляет агентов в Local Continuum (предпочтительно) или в Global snapshot.
	 * @return число созданных сквадов
	 */
	static int32 AuthorityEvaluateAnchor(
		FBTZContinuumAnchorRespawnRuntime& Runtime,
		float GameMinutesDelta,
		UWorld* World,
		UBTZContinuumSubsystem* LocalContinuum,
		UBTZGlobalContinuumSubsystem* GlobalContinuum,
		const UBTZContinuumSettings& Settings);

	/** Пройти все runtime-записи (local + off-map). */
	static int32 AuthorityEvaluateAll(
		TArray<FBTZContinuumAnchorRespawnRuntime>& Runtimes,
		float GameMinutesDelta,
		UWorld* World,
		UBTZContinuumSubsystem* LocalContinuum,
		UBTZGlobalContinuumSubsystem* GlobalContinuum,
		const UBTZContinuumSettings& Settings);
};
