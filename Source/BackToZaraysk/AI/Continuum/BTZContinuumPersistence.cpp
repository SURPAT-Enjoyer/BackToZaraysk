#include "BTZContinuumPersistence.h"

#include "BTZContinuumSubsystem.h"
#include "BackToZaraysk/AI/Behavior/BTZBotBehaviorArchetype.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "Kismet/GameplayStatics.h"

namespace BTZContinuumPersistence
{
	void RecordToSaveData(const FBTZContinuumAgentRecord& Record, FBTZContinuumAgentSaveData& OutSave)
	{
		OutSave.AgentIdValue = Record.AgentId.Value;
		OutSave.Presence = Record.Presence;
		OutSave.WorldLocation = Record.WorldLocation;
		OutSave.CurrentMapId = Record.CurrentMapId;
		OutSave.PendingTravelSpawnZoneId = Record.PendingTravelSpawnZoneId;
		OutSave.InterMapTravelRemainingSec = Record.InterMapTravelRemainingSec;
		OutSave.InterMapTravelTotalSec = Record.InterMapTravelTotalSec;
		OutSave.InterMapTravelOriginMapId = Record.InterMapTravelOriginMapId;
		OutSave.InterMapTravelDestinationMapId = Record.InterMapTravelDestinationMapId;
		OutSave.SpawnYawDegrees = Record.SpawnYawDegrees;
		OutSave.BotClassPath = Record.BotClass ? Record.BotClass->GetPathName() : FString();
		OutSave.bApplyLoadoutOnSpawn = Record.bApplyLoadoutOnSpawn;
		OutSave.BehaviorArchetypePath = Record.BehaviorArchetypeOverride
			? Record.BehaviorArchetypeOverride->GetPathName()
			: FString();
		OutSave.FactionId = Record.FactionId;
		OutSave.SpeciesId = Record.SpeciesId;
		OutSave.BotRank = Record.BotRank;
		OutSave.LoadoutRandomSeed = Record.LoadoutRandomSeed;
		OutSave.SpawnLongTermGoal = Record.SpawnLongTermGoal;
		OutSave.ActiveLongTermGoal = Record.ActiveLongTermGoal;
		OutSave.SquadId = Record.SquadId;
		OutSave.SquadRole = Record.SquadRole;
		OutSave.HealthRatio = Record.HealthRatio;
		OutSave.bFollowsSquadLongTermGoal = Record.bFollowsSquadLongTermGoal;
		OutSave.AnchorId = Record.AnchorId;
		OutSave.PendingAnchorTravelId = Record.PendingAnchorTravelId;
		OutSave.AssignedJobId = Record.AssignedJobId;
		OutSave.JobTimeAccumGameMinutes = Record.JobTimeAccumGameMinutes;
		OutSave.JobPathNodeId = Record.JobPathNodeId;
		OutSave.JobPathLookIndex = Record.JobPathLookIndex;
		OutSave.JobPathDwellRemainingSec = Record.JobPathDwellRemainingSec;
		OutSave.JobPathDirection = Record.JobPathDirection;
		OutSave.bJobInterrupted = Record.bJobInterrupted;
		OutSave.bJobEnteredWork = Record.bJobEnteredWork;
		OutSave.bResolveLocationFromAnchor = Record.bResolveLocationFromAnchor;
		OutSave.OfflineMoveGoal = Record.OfflineMoveGoal;
		OutSave.OfflinePatrolPointIndex = Record.OfflinePatrolPointIndex;
		OutSave.CurrentZoneId = Record.CurrentZoneId;
		OutSave.TargetZoneId = Record.TargetZoneId;
		OutSave.OfflineZoneTravelRemainingSec = Record.OfflineZoneTravelRemainingSec;
		OutSave.OfflineZoneTravelTotalSec = Record.OfflineZoneTravelTotalSec;
		OutSave.OfflineZoneTravelOrigin = Record.OfflineZoneTravelOrigin;
		OutSave.OfflineZoneTravelArrivalLocation = Record.OfflineZoneTravelArrivalLocation;
		OutSave.LootRemainingRatio = Record.LootRemainingRatio;
		OutSave.LootBaselineItemCount = Record.LootBaselineItemCount;
		OutSave.bCorpseFullyLooted = Record.bCorpseFullyLooted;
		OutSave.bZoneCombatLooted = Record.bZoneCombatLooted;
		OutSave.bStoryCritical = Record.bStoryCritical;
		OutSave.LastTradeTimeSeconds = Record.LastTradeTimeSeconds;
		OutSave.AbstractCurrency = Record.AbstractCurrency;
		OutSave.AbstractFoodStacks = Record.AbstractFoodStacks;
		OutSave.AbstractMedicalStacks = Record.AbstractMedicalStacks;
		OutSave.AbstractSellableJunkStacks = Record.AbstractSellableJunkStacks;
		OutSave.AbstractEquippedCalibers = Record.AbstractEquippedCalibers;
		OutSave.AbstractAmmoStacks = Record.AbstractAmmoStacks;
		OutSave.PendingTradeCurrencyGrant = Record.PendingTradeCurrencyGrant;
		OutSave.PendingTradeItemGrants = Record.PendingTradeItemGrants;
		OutSave.ActiveBotQuests = Record.ActiveBotQuests;
		OutSave.NextQuestOfferTimeSeconds = Record.NextQuestOfferTimeSeconds;
	}

	void SaveDataToRecord(const FBTZContinuumAgentSaveData& Save, FBTZContinuumAgentRecord& OutRecord)
	{
		OutRecord.AgentId.Value = Save.AgentIdValue;
		OutRecord.Presence = Save.Presence;
		OutRecord.WorldLocation = Save.WorldLocation;
		OutRecord.CurrentMapId = Save.CurrentMapId;
		OutRecord.PendingTravelSpawnZoneId = Save.PendingTravelSpawnZoneId;
		OutRecord.InterMapTravelRemainingSec = Save.InterMapTravelRemainingSec;
		OutRecord.InterMapTravelTotalSec = Save.InterMapTravelTotalSec;
		OutRecord.InterMapTravelOriginMapId = Save.InterMapTravelOriginMapId;
		OutRecord.InterMapTravelDestinationMapId = Save.InterMapTravelDestinationMapId;
		OutRecord.SpawnYawDegrees = Save.SpawnYawDegrees;
		OutRecord.BotClass = Save.BotClassPath.IsEmpty()
			? nullptr
			: LoadClass<ABTZBotCharacter>(nullptr, *Save.BotClassPath);
		OutRecord.bApplyLoadoutOnSpawn = Save.bApplyLoadoutOnSpawn;
		OutRecord.BehaviorArchetypeOverride = Save.BehaviorArchetypePath.IsEmpty()
			? nullptr
			: LoadObject<UBTZBotBehaviorArchetype>(nullptr, *Save.BehaviorArchetypePath);
		OutRecord.FactionId = Save.FactionId;
		OutRecord.SpeciesId = Save.SpeciesId;
		OutRecord.BotRank = Save.BotRank;
		OutRecord.LoadoutRandomSeed = Save.LoadoutRandomSeed;
		OutRecord.SpawnLongTermGoal = Save.SpawnLongTermGoal;
		OutRecord.ActiveLongTermGoal = Save.ActiveLongTermGoal;
		OutRecord.SquadId = Save.SquadId;
		OutRecord.SquadRole = Save.SquadRole;
		OutRecord.HealthRatio = Save.HealthRatio;
		OutRecord.bFollowsSquadLongTermGoal = Save.bFollowsSquadLongTermGoal;
		OutRecord.AnchorId = Save.AnchorId;
		OutRecord.PendingAnchorTravelId = Save.PendingAnchorTravelId;
		OutRecord.AssignedJobId = Save.AssignedJobId;
		OutRecord.JobTimeAccumGameMinutes = Save.JobTimeAccumGameMinutes;
		OutRecord.JobPathNodeId = Save.JobPathNodeId;
		OutRecord.JobPathLookIndex = Save.JobPathLookIndex;
		OutRecord.JobPathDwellRemainingSec = Save.JobPathDwellRemainingSec;
		OutRecord.JobPathDirection = Save.JobPathDirection != 0 ? Save.JobPathDirection : 1;
		OutRecord.bJobInterrupted = Save.bJobInterrupted;
		OutRecord.bJobEnteredWork = Save.bJobEnteredWork;
		// Legacy / mid-path: уже на узле — считаем вход выполненным.
		if (!OutRecord.bJobEnteredWork && !OutRecord.JobPathNodeId.IsNone())
		{
			OutRecord.bJobEnteredWork = true;
		}
		OutRecord.bResolveLocationFromAnchor = Save.bResolveLocationFromAnchor;
		OutRecord.OfflineMoveGoal = Save.OfflineMoveGoal;
		OutRecord.OfflinePatrolPointIndex = Save.OfflinePatrolPointIndex;
		OutRecord.CurrentZoneId = Save.CurrentZoneId;
		OutRecord.TargetZoneId = Save.TargetZoneId;
		OutRecord.OfflineZoneTravelRemainingSec = Save.OfflineZoneTravelRemainingSec;
		OutRecord.OfflineZoneTravelTotalSec = Save.OfflineZoneTravelTotalSec;
		OutRecord.OfflineZoneTravelOrigin = Save.OfflineZoneTravelOrigin;
		OutRecord.OfflineZoneTravelArrivalLocation = Save.OfflineZoneTravelArrivalLocation;
		OutRecord.LootRemainingRatio = Save.LootRemainingRatio;
		OutRecord.LootBaselineItemCount = Save.LootBaselineItemCount;
		OutRecord.bCorpseFullyLooted = Save.bCorpseFullyLooted;
		OutRecord.bZoneCombatLooted = Save.bZoneCombatLooted;
		OutRecord.bStoryCritical = Save.bStoryCritical;
		OutRecord.LastTradeTimeSeconds = Save.LastTradeTimeSeconds;
		OutRecord.AbstractCurrency = Save.AbstractCurrency;
		OutRecord.AbstractFoodStacks = Save.AbstractFoodStacks;
		OutRecord.AbstractMedicalStacks = Save.AbstractMedicalStacks;
		OutRecord.AbstractSellableJunkStacks = Save.AbstractSellableJunkStacks;
		OutRecord.AbstractEquippedCalibers = Save.AbstractEquippedCalibers;
		OutRecord.AbstractAmmoStacks = Save.AbstractAmmoStacks;
		OutRecord.PendingTradeCurrencyGrant = Save.PendingTradeCurrencyGrant;
		OutRecord.PendingTradeItemGrants = Save.PendingTradeItemGrants;
		OutRecord.ActiveBotQuests = Save.ActiveBotQuests;
		OutRecord.NextQuestOfferTimeSeconds = Save.NextQuestOfferTimeSeconds;
		OutRecord.OnlinePawn = nullptr;
	}

	bool AuthoritySaveToSlot(
		UBTZContinuumSubsystem* Subsystem,
		const FString& SlotName,
		const int32 UserIndex,
		int32& OutNextAgentId)
	{
		if (!Subsystem)
		{
			return false;
		}

		UWorld* World = Subsystem->GetWorld();
		if (!World || !World->GetAuthGameMode())
		{
			return false;
		}

		if (World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Continuum] Skip save '%s': client cannot persist host campaign (DL2 model)."), *SlotName);
			return false;
		}

		UBTZContinuumSaveGame* SaveGame = Cast<UBTZContinuumSaveGame>(
			UGameplayStatics::CreateSaveGameObject(UBTZContinuumSaveGame::StaticClass()));
		if (!SaveGame)
		{
			return false;
		}

		SaveGame->SavedLevelName = World->GetMapName();

		Subsystem->AuthorityExportToSaveGame(*SaveGame);
		OutNextAgentId = SaveGame->NextAgentId;
		return UGameplayStatics::SaveGameToSlot(SaveGame, SlotName, UserIndex);
	}

	bool AuthorityLoadFromSlot(
		UBTZContinuumSubsystem* Subsystem,
		const FString& SlotName,
		const int32 UserIndex,
		int32& OutNextAgentId)
	{
		if (!Subsystem)
		{
			return false;
		}

		if (!UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex))
		{
			return false;
		}

		USaveGame* Loaded = UGameplayStatics::LoadGameFromSlot(SlotName, UserIndex);
		UBTZContinuumSaveGame* SaveGame = Cast<UBTZContinuumSaveGame>(Loaded);
		if (!SaveGame)
		{
			return false;
		}

		Subsystem->AuthorityImportFromSaveGame(*SaveGame);
		OutNextAgentId = SaveGame->NextAgentId;
		return true;
	}
}
