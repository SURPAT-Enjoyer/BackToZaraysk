#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumAgentRecord.h"
#include "BackToZaraysk/Narrative/Quest/BTZQuestObjectiveTypes.h"
#include "BTZBotQuestSubsystem.generated.h"

class AActor;
class ABTZBotCharacter;
class UBTZContinuumSettings;
class UBTZQuestDefinition;
class UWorld;

UCLASS()
class BACKTOZARAYSK_API UBTZBotQuestSubsystem : public UObject
{
	GENERATED_BODY()

public:
	static void AuthorityTryOfferQuestAtVendor(
		FBTZContinuumAgentRecord& Record,
		AActor* Vendor,
		UWorld* World);

	static void AuthorityNotifyBotVisitedVendor(
		FBTZContinuumAgentRecord& Record,
		AActor* Vendor,
		UWorld* World);

	static void AuthorityNotifyBotKill(
		FBTZContinuumAgentRecord& KillerRecord,
		const ABTZBotCharacter* VictimBot);

	static void AuthorityNotifyBotOfflineCombatWin(FBTZContinuumAgentRecord& Record);

	static void AuthorityNotifyBotReachedZone(FBTZContinuumAgentRecord& Record, int32 ZoneId);

	static void AuthorityNotifyBotKilledEnemy(
		ABTZBotCharacter* KillerBot,
		AActor* DamageCauser,
		const ABTZBotCharacter* VictimBot);

	static void AuthoritySyncOnlineMotivationFromRecord(
		const FBTZContinuumAgentRecord& Record,
		ABTZBotCharacter* Bot);

private:
	static bool CanAgentTakeQuests(const FBTZContinuumAgentRecord& Record, const UBTZContinuumSettings& Settings);
	static FBTZBotActiveQuest* FindActiveQuest(FBTZContinuumAgentRecord& Record, FName QuestId);
	static const FBTZBotActiveQuest* FindActiveQuest(const FBTZContinuumAgentRecord& Record, FName QuestId);
	static void AuthorityStartBotQuest(
		FBTZContinuumAgentRecord& Record,
		const UBTZQuestDefinition& Definition,
		FName GiverNpcId);
	static void AuthorityAdvanceObjectiveIfNeeded(FBTZBotActiveQuest& Active, const UBTZQuestDefinition& Definition);
	static bool AuthorityIsQuestComplete(const FBTZBotActiveQuest& Active, const UBTZQuestDefinition& Definition);
	static void AuthorityCompleteBotQuest(
		FBTZContinuumAgentRecord& Record,
		FBTZBotActiveQuest& Active,
		const UBTZQuestDefinition& Definition,
		AActor* Vendor,
		UWorld* World);
	static void AuthorityRefreshQuestMotivation(FBTZContinuumAgentRecord& Record);
	static FName ResolveVendorNpcId(AActor* Vendor);
	static bool ObjectiveMatchesZone(const FBTZQuestObjectiveDef& Objective, int32 ZoneId);
	static bool ObjectiveMatchesKill(
		const FBTZQuestObjectiveDef& Objective,
		const ABTZBotCharacter* VictimBot);
};
