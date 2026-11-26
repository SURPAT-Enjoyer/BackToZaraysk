#include "BTZBotQuestSubsystem.h"

#include "BTZBotQuestTypes.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumSettings.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumSubsystem.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BackToZaraysk/Narrative/BTZNarrativeConditions.h"
#include "BackToZaraysk/Narrative/BTZNarrativeEffects.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSubsystem.h"
#include "BackToZaraysk/Narrative/Components/BTZNarrativeParticipantComponent.h"
#include "BackToZaraysk/Narrative/Quest/BTZQuestDefinition.h"
#include "BackToZaraysk/Narrative/Quest/BTZQuestRegistry.h"
#include "BackToZaraysk/Narrative/Quest/BTZQuestObjectiveTypes.h"

namespace BTZBotQuestInternal
{
	static ABTZBotCharacter* ResolveKillerBot(AActor* DamageCauser)
	{
		if (!DamageCauser)
		{
			return nullptr;
		}

		AActor* Resolved = DamageCauser->GetOwner();
		if (!Resolved)
		{
			Resolved = DamageCauser->GetInstigator();
		}
		if (AController* Controller = Cast<AController>(Resolved))
		{
			Resolved = Controller->GetPawn();
		}
		if (!Resolved)
		{
			Resolved = DamageCauser->GetInstigator();
		}
		return Cast<ABTZBotCharacter>(Resolved);
	}

	static FBTZNarrativeContext BuildVendorContext(UWorld* World, AActor* Vendor)
	{
		FBTZNarrativeContext Context;
		Context.World = World;
		Context.Narrative = UBTZNarrativeSubsystem::Get(World);
		Context.DialogueTarget = Vendor;
		return Context;
	}
}

bool UBTZBotQuestSubsystem::CanAgentTakeQuests(
	const FBTZContinuumAgentRecord& Record,
	const UBTZContinuumSettings& Settings)
{
	if (!Settings.bEnableBotQuests || Record.bStoryCritical)
	{
		return false;
	}
	if (Record.Presence == EBTZContinuumPresence::Dead || Record.HealthRatio <= KINDA_SMALL_NUMBER)
	{
		return false;
	}
	return true;
}

FBTZBotActiveQuest* UBTZBotQuestSubsystem::FindActiveQuest(
	FBTZContinuumAgentRecord& Record,
	const FName QuestId)
{
	for (FBTZBotActiveQuest& Active : Record.ActiveBotQuests)
	{
		if (Active.QuestId == QuestId)
		{
			return &Active;
		}
	}
	return nullptr;
}

const FBTZBotActiveQuest* UBTZBotQuestSubsystem::FindActiveQuest(
	const FBTZContinuumAgentRecord& Record,
	const FName QuestId)
{
	for (const FBTZBotActiveQuest& Active : Record.ActiveBotQuests)
	{
		if (Active.QuestId == QuestId)
		{
			return &Active;
		}
	}
	return nullptr;
}

FName UBTZBotQuestSubsystem::ResolveVendorNpcId(AActor* Vendor)
{
	if (!Vendor)
	{
		return NAME_None;
	}
	if (const UBTZNarrativeParticipantComponent* Participant =
		Vendor->FindComponentByClass<UBTZNarrativeParticipantComponent>())
	{
		if (!Participant->NarrativeIdentityId.IsNone())
		{
			return Participant->NarrativeIdentityId;
		}
	}
	return Vendor->GetFName();
}

void UBTZBotQuestSubsystem::AuthorityRefreshQuestMotivation(FBTZContinuumAgentRecord& Record)
{
	for (const FBTZBotActiveQuest& Active : Record.ActiveBotQuests)
	{
		if (Active.bReadyToTurnIn)
		{
			Record.ActiveLongTermGoal = EBTZBotLongTermGoal::Trade;
			return;
		}

		if (const UBTZQuestDefinition* Def = BTZQuestRegistry::FindDefinition(Active.QuestId))
		{
			if (Def->bAvailableToBots && Def->BotMappedGoal != EBTZBotLongTermGoal::None)
			{
				Record.ActiveLongTermGoal = Def->BotMappedGoal;
				return;
			}
		}
	}

	if (Record.ActiveBotQuests.Num() == 0)
	{
		Record.ActiveLongTermGoal = Record.SpawnLongTermGoal;
	}
}

void UBTZBotQuestSubsystem::AuthorityStartBotQuest(
	FBTZContinuumAgentRecord& Record,
	const UBTZQuestDefinition& Definition,
	const FName GiverNpcId)
{
	if (!Definition.QuestId.IsValid() || FindActiveQuest(Record, Definition.QuestId.Value))
	{
		return;
	}

	FBTZBotActiveQuest Active;
	Active.QuestId = Definition.QuestId.Value;
	Active.GiverNpcId = GiverNpcId;
	Active.ObjectiveIndex = 0;
	Active.Progress = 0;
	Active.bReadyToTurnIn = false;
	Record.ActiveBotQuests.Add(Active);

	if (Definition.BotMappedGoal != EBTZBotLongTermGoal::None)
	{
		Record.ActiveLongTermGoal = Definition.BotMappedGoal;
	}
}

bool UBTZBotQuestSubsystem::ObjectiveMatchesZone(
	const FBTZQuestObjectiveDef& Objective,
	const int32 ZoneId)
{
	if (ZoneId <= 0)
	{
		return false;
	}

	if (!Objective.ParamA.IsNone())
	{
		const int32 ParamZoneId = FCString::Atoi(*Objective.ParamA.ToString());
		if (ParamZoneId > 0)
		{
			return ParamZoneId == ZoneId;
		}
	}
	return Objective.ObjectiveId == FName(*FString::FromInt(ZoneId));
}

bool UBTZBotQuestSubsystem::ObjectiveMatchesKill(
	const FBTZQuestObjectiveDef& Objective,
	const ABTZBotCharacter* VictimBot)
{
	if (!VictimBot)
	{
		return true;
	}

	if (Objective.ParamA.IsNone())
	{
		return true;
	}

	const FString Param = Objective.ParamA.ToString();
	if (Param.StartsWith(TEXT("Faction_"), ESearchCase::IgnoreCase))
	{
		const FString FactionName = Param.Mid(8);
		const UEnum* Enum = StaticEnum<EBTZFactionId>();
		if (!Enum)
		{
			return true;
		}
		const int64 Value = Enum->GetValueByNameString(FactionName);
		if (Value == INDEX_NONE)
		{
			return true;
		}
		return VictimBot->GetFactionId() == static_cast<EBTZFactionId>(Value);
	}

	return true;
}

void UBTZBotQuestSubsystem::AuthorityAdvanceObjectiveIfNeeded(
	FBTZBotActiveQuest& Active,
	const UBTZQuestDefinition& Definition)
{
	while (Active.ObjectiveIndex < Definition.Objectives.Num())
	{
		const FBTZQuestObjectiveDef& Objective = Definition.Objectives[Active.ObjectiveIndex];
		bool bDone = false;
		switch (Objective.Type)
		{
		case EBTZQuestObjectiveType::KillCount:
		case EBTZQuestObjectiveType::CollectItem:
		case EBTZQuestObjectiveType::Custom:
		case EBTZQuestObjectiveType::ReachLocation:
			bDone = Active.Progress >= FMath::Max(1, Objective.RequiredCount);
			break;
		case EBTZQuestObjectiveType::TalkToNpc:
			bDone = false;
			break;
		default:
			bDone = true;
			break;
		}

		if (!bDone)
		{
			return;
		}

		Active.Progress = 0;
		++Active.ObjectiveIndex;
	}

	Active.bReadyToTurnIn = true;
}

bool UBTZBotQuestSubsystem::AuthorityIsQuestComplete(
	const FBTZBotActiveQuest& Active,
	const UBTZQuestDefinition& Definition)
{
	if (!Active.bReadyToTurnIn)
	{
		return false;
	}

	for (int32 Index = Active.ObjectiveIndex; Index < Definition.Objectives.Num(); ++Index)
	{
		const FBTZQuestObjectiveDef& Objective = Definition.Objectives[Index];
		if (Objective.Type == EBTZQuestObjectiveType::TalkToNpc)
		{
			if (!Objective.ParamA.IsNone() && Objective.ParamA != Active.GiverNpcId)
			{
				continue;
			}
			return true;
		}
	}

	return Definition.Objectives.Num() == 0 || Active.ObjectiveIndex >= Definition.Objectives.Num();
}

void UBTZBotQuestSubsystem::AuthorityCompleteBotQuest(
	FBTZContinuumAgentRecord& Record,
	FBTZBotActiveQuest& Active,
	const UBTZQuestDefinition& Definition,
	AActor* Vendor,
	UWorld* World)
{
	if (!World)
	{
		return;
	}

	const FBTZNarrativeContext Context = BTZBotQuestInternal::BuildVendorContext(World, Vendor);
	UBTZNarrativeEffectLibrary::AuthorityApplyAll(Context, Definition.OnCompleteEffects, nullptr);

	Record.ActiveBotQuests.RemoveAll(
		[&Active](const FBTZBotActiveQuest& Entry)
		{
			return Entry.QuestId == Active.QuestId;
		});

	AuthorityRefreshQuestMotivation(Record);

	if (ABTZBotCharacter* Bot = Record.OnlinePawn.Get())
	{
		AuthoritySyncOnlineMotivationFromRecord(Record, Bot);
	}
}

void UBTZBotQuestSubsystem::AuthorityTryOfferQuestAtVendor(
	FBTZContinuumAgentRecord& Record,
	AActor* Vendor,
	UWorld* World)
{
	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	if (!Settings || !Vendor || !World || !CanAgentTakeQuests(Record, *Settings))
	{
		return;
	}

	const double Now = World->GetTimeSeconds();
	if (Record.NextQuestOfferTimeSeconds > 0.0
		&& (Now - Record.NextQuestOfferTimeSeconds) < Settings->BotQuestOfferCooldownSec)
	{
		return;
	}

	if (Record.ActiveBotQuests.Num() >= Settings->BotQuestMaxActivePerAgent)
	{
		return;
	}

	const UBTZNarrativeParticipantComponent* Participant =
		Vendor->FindComponentByClass<UBTZNarrativeParticipantComponent>();
	if (!Participant || Participant->BotQuestOffers.Num() == 0)
	{
		return;
	}

	if (FMath::FRand() > Settings->BotQuestOfferChanceAfterTrade)
	{
		Record.NextQuestOfferTimeSeconds = Now;
		return;
	}

	const FBTZNarrativeContext Context = BTZBotQuestInternal::BuildVendorContext(World, Vendor);
	const FName GiverNpcId = ResolveVendorNpcId(Vendor);

	float TotalWeight = 0.f;
	TArray<const FBTZBotQuestOffer*> Candidates;
	for (const FBTZBotQuestOffer& Offer : Participant->BotQuestOffers)
	{
		if (!Offer.QuestId.IsValid() || FindActiveQuest(Record, Offer.QuestId.Value))
		{
			continue;
		}

		const UBTZQuestDefinition* Def = BTZQuestRegistry::FindDefinition(Offer.QuestId.Value);
		if (!Def || !Def->bAvailableToBots)
		{
			continue;
		}
		if (!UBTZNarrativeConditionLibrary::EvaluateAll(Context, Offer.Conditions))
		{
			continue;
		}
		if (!UBTZNarrativeConditionLibrary::EvaluateAll(Context, Def->StartConditions))
		{
			continue;
		}

		TotalWeight += FMath::Max(0.f, Offer.Weight);
		Candidates.Add(&Offer);
	}

	Record.NextQuestOfferTimeSeconds = Now;
	if (Candidates.Num() == 0 || TotalWeight <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	float Roll = FMath::FRandRange(0.f, TotalWeight);
	const FBTZBotQuestOffer* Chosen = Candidates.Last();
	for (const FBTZBotQuestOffer* Offer : Candidates)
	{
		Roll -= FMath::Max(0.f, Offer->Weight);
		if (Roll <= 0.f)
		{
			Chosen = Offer;
			break;
		}
	}

	if (!Chosen)
	{
		return;
	}

	const UBTZQuestDefinition* Def = BTZQuestRegistry::FindDefinition(Chosen->QuestId.Value);
	if (!Def)
	{
		return;
	}

	AuthorityStartBotQuest(Record, *Def, GiverNpcId);
	UBTZNarrativeEffectLibrary::AuthorityApplyAll(Context, Def->OnStartEffects, nullptr);

	if (ABTZBotCharacter* Bot = Record.OnlinePawn.Get())
	{
		AuthoritySyncOnlineMotivationFromRecord(Record, Bot);
	}
}

void UBTZBotQuestSubsystem::AuthorityNotifyBotVisitedVendor(
	FBTZContinuumAgentRecord& Record,
	AActor* Vendor,
	UWorld* World)
{
	if (!Vendor || !World)
	{
		return;
	}

	const FName VendorNpcId = ResolveVendorNpcId(Vendor);
	TArray<FName> CompletedQuestIds;
	for (const FBTZBotActiveQuest& Active : Record.ActiveBotQuests)
	{
		const UBTZQuestDefinition* Def = BTZQuestRegistry::FindDefinition(Active.QuestId);
		if (!Def)
		{
			continue;
		}

		if (!Active.bReadyToTurnIn)
		{
			continue;
		}

		if (!Active.GiverNpcId.IsNone() && Active.GiverNpcId != VendorNpcId)
		{
			continue;
		}

		if (!AuthorityIsQuestComplete(Active, *Def))
		{
			continue;
		}

		CompletedQuestIds.Add(Active.QuestId);
	}

	for (const FName QuestId : CompletedQuestIds)
	{
		FBTZBotActiveQuest* Live = FindActiveQuest(Record, QuestId);
		const UBTZQuestDefinition* Def = BTZQuestRegistry::FindDefinition(QuestId);
		if (Live && Def)
		{
			AuthorityCompleteBotQuest(Record, *Live, *Def, Vendor, World);
		}
	}
}

void UBTZBotQuestSubsystem::AuthorityNotifyBotKill(
	FBTZContinuumAgentRecord& KillerRecord,
	const ABTZBotCharacter* VictimBot)
{
	for (FBTZBotActiveQuest& Active : KillerRecord.ActiveBotQuests)
	{
		if (Active.bReadyToTurnIn)
		{
			continue;
		}

		const UBTZQuestDefinition* Def = BTZQuestRegistry::FindDefinition(Active.QuestId);
		if (!Def || Active.ObjectiveIndex >= Def->Objectives.Num())
		{
			continue;
		}

		const FBTZQuestObjectiveDef& Objective = Def->Objectives[Active.ObjectiveIndex];
		if (Objective.Type != EBTZQuestObjectiveType::KillCount)
		{
			continue;
		}
		if (!ObjectiveMatchesKill(Objective, VictimBot))
		{
			continue;
		}

		++Active.Progress;
		AuthorityAdvanceObjectiveIfNeeded(Active, *Def);
		if (Active.bReadyToTurnIn)
		{
			KillerRecord.ActiveLongTermGoal = EBTZBotLongTermGoal::Trade;
		}
	}
}

void UBTZBotQuestSubsystem::AuthorityNotifyBotOfflineCombatWin(FBTZContinuumAgentRecord& Record)
{
	AuthorityNotifyBotKill(Record, nullptr);
}

void UBTZBotQuestSubsystem::AuthorityNotifyBotReachedZone(
	FBTZContinuumAgentRecord& Record,
	const int32 ZoneId)
{
	for (FBTZBotActiveQuest& Active : Record.ActiveBotQuests)
	{
		if (Active.bReadyToTurnIn)
		{
			continue;
		}

		const UBTZQuestDefinition* Def = BTZQuestRegistry::FindDefinition(Active.QuestId);
		if (!Def || Active.ObjectiveIndex >= Def->Objectives.Num())
		{
			continue;
		}

		const FBTZQuestObjectiveDef& Objective = Def->Objectives[Active.ObjectiveIndex];
		if (Objective.Type != EBTZQuestObjectiveType::ReachLocation)
		{
			continue;
		}
		if (!ObjectiveMatchesZone(Objective, ZoneId))
		{
			continue;
		}

		Active.Progress = FMath::Max(Active.Progress, 1);
		AuthorityAdvanceObjectiveIfNeeded(Active, *Def);
		if (Active.bReadyToTurnIn)
		{
			Record.ActiveLongTermGoal = EBTZBotLongTermGoal::Trade;
		}
	}
}

void UBTZBotQuestSubsystem::AuthorityNotifyBotKilledEnemy(
	ABTZBotCharacter* KillerBot,
	AActor* DamageCauser,
	const ABTZBotCharacter* VictimBot)
{
	ABTZBotCharacter* ResolvedKiller = KillerBot;
	if (ABTZBotCharacter* FromCauser = BTZBotQuestInternal::ResolveKillerBot(DamageCauser))
	{
		ResolvedKiller = FromCauser;
	}
	if (!ResolvedKiller)
	{
		return;
	}

	UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(ResolvedKiller->GetWorld());
	if (!Continuum)
	{
		return;
	}

	FBTZContinuumAgentRecord* Record = Continuum->FindMutableAgentRecord(ResolvedKiller->GetContinuumAgentId());
	if (!Record)
	{
		return;
	}

	AuthorityNotifyBotKill(*Record, VictimBot);

	if (ABTZBotCharacter* OnlineBot = Record->OnlinePawn.Get())
	{
		AuthoritySyncOnlineMotivationFromRecord(*Record, OnlineBot);
	}
}

void UBTZBotQuestSubsystem::AuthoritySyncOnlineMotivationFromRecord(
	const FBTZContinuumAgentRecord& Record,
	ABTZBotCharacter* Bot)
{
	if (!Bot)
	{
		return;
	}

	UBTZBotMotivationComponent* Mot = Bot->FindComponentByClass<UBTZBotMotivationComponent>();
	if (!Mot)
	{
		return;
	}

	const EBTZBotLongTermGoal Goal = Record.ActiveLongTermGoal != EBTZBotLongTermGoal::None
		? Record.ActiveLongTermGoal
		: Record.SpawnLongTermGoal;
	if (Goal != EBTZBotLongTermGoal::None)
	{
		Mot->ApplySquadLongTermGoal(Goal);
	}
}
