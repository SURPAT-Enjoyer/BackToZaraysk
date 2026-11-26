#pragma once

#include "CoreMinimal.h"
#include "BTZContinuumAgentRecord.h"

class ABTZBotCharacter;
class ABTZContinuumAnchor;
class UBTZContinuumSettings;
class UWorld;

/**
 * Offline-торговля ботов: abstract state в записи Continuum + pending grants при spawn.
 */
class BACKTOZARAYSK_API UBTZContinuumOfflineTrade
{
public:
	static void AuthorityImportTradeSnapshotFromPawn(FBTZContinuumAgentRecord& Record, const ABTZBotCharacter* Bot);

	static void AuthorityClearPendingTradeGrants(FBTZContinuumAgentRecord& Record);

	static void AuthorityApplyPendingTradeToPawn(FBTZContinuumAgentRecord& Record, ABTZBotCharacter* Bot);

	static bool AuthorityTryOfflineTrade(
		FBTZContinuumAgentRecord& Record,
		const ABTZContinuumAnchor* Anchor,
		UWorld* World,
		const UBTZContinuumSettings& Settings);
};
