#pragma once

#include "CoreMinimal.h"
#include "BTZContinuumAgentRecord.h"

class ABTZBotCharacter;
class UBTZContinuumSettings;
struct FBTZOfflineCombatSide;

/**
 * Offline economy: снимок лута в записи Continuum, перенос при offline-бое, восстановление на трупе/respawn.
 */
class BACKTOZARAYSK_API UBTZContinuumOfflineEconomy
{
public:
	/** Считает предметы на pawn (экипировка + хранилища + corpse loot). */
	static int32 CountLootItemsOnPawn(const ABTZBotCharacter* Bot);

	/** Обновляет LootBaselineItemCount / LootRemainingRatio / bCorpseFullyLooted по фактическому инвентарю. */
	static void AuthoritySyncRecordLootFromPawn(FBTZContinuumAgentRecord& Record, const ABTZBotCharacter* Bot);

	/** После loadout на spawn: подрезать инвентарь под запись (или очистить облутаенный труп). */
	static void AuthorityApplyRecordLootToPawn(FBTZContinuumAgentRecord& Record, ABTZBotCharacter* Bot);

	/** Offline-бой: победитель забирает долю лута с мёртвых и живых проигравших. */
	static void AuthorityApplyOfflineCombatLootTransfer(
		const FBTZOfflineCombatSide& WinnerSide,
		const FBTZOfflineCombatSide& LoserSide,
		const UBTZContinuumSettings& Settings,
		TMap<int32, FBTZContinuumAgentRecord>& Agents);
};
