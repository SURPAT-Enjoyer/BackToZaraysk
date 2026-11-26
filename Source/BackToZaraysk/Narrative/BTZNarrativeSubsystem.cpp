#include "BackToZaraysk/Narrative/BTZNarrativeSubsystem.h"

#include "BackToZaraysk/AI/Continuum/BTZContinuumSubsystem.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumZoneNode.h"
#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Characters/Controllers/BTZPlayerController.h"
#include "BackToZaraysk/Narrative/BTZNarrativeConditions.h"
#include "BackToZaraysk/Narrative/BTZNarrativeEffects.h"
#include "BackToZaraysk/Narrative/BTZNarrativeNetState.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSettings.h"
#include "BackToZaraysk/Narrative/BTZNarrativePersistence.h"
#include "BackToZaraysk/Trade/BTZShopSubsystem.h"
#include "BackToZaraysk/Narrative/Components/BTZNarrativeParticipantComponent.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueSession.h"
#include "BackToZaraysk/Narrative/Quest/BTZQuestDefinition.h"
#include "BackToZaraysk/Narrative/Quest/BTZQuestObjectiveTypes.h"
#include "BackToZaraysk/Narrative/Quest/BTZQuestRegistry.h"
#include "BackToZaraysk/Characters/BTZGameState.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/AI/BTZAIController.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "Stats/Stats.h"

namespace BTZNarrativeConsole
{
	static bool bCommandsRegistered = false;

	static UBTZNarrativeSubsystem* GetPlayNarrativeSubsystem()
	{
		if (!GEngine)
		{
			return nullptr;
		}
		UWorld* World = GEngine->GetCurrentPlayWorld();
		return World ? UBTZNarrativeSubsystem::Get(World) : nullptr;
	}

	static void Dump()
	{
		UBTZNarrativeSubsystem* Narrative = GetPlayNarrativeSubsystem();
		if (!Narrative)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Narrative] No active play world subsystem."));
			return;
		}

		FBTZNarrativeSaveData SaveData;
		Narrative->AuthorityExportSaveData(SaveData);
		UE_LOG(LogTemp, Log, TEXT("[Narrative] Facts=%d Quests=%d"), SaveData.Facts.Num(), SaveData.Quests.Num());
		for (const TPair<FName, FBTZFactRecord>& Pair : SaveData.Facts)
		{
			UE_LOG(LogTemp, Log, TEXT("  Fact %s = %s int=%d"),
				*Pair.Key.ToString(),
				Pair.Value.bValue ? TEXT("true") : TEXT("false"),
				Pair.Value.IntValue);
		}
		for (const TPair<FName, FBTZQuestRuntimeState>& Pair : SaveData.Quests)
		{
			UE_LOG(LogTemp, Log, TEXT("  Quest %s state=%d stage=%d"),
				*Pair.Key.ToString(),
				static_cast<int32>(Pair.Value.State),
				Pair.Value.StageIndex);
		}

		if (UWorld* World = Narrative->GetWorld())
		{
			const FBTZNarrativeReplicatedSnapshot& Journal = Narrative->GetJournalSnapshotForUI();
			UE_LOG(LogTemp, Log, TEXT("[Narrative] JournalEntries (UI)=%d"), Journal.JournalEntries.Num());
			for (const FBTZQuestJournalEntry& Entry : Journal.JournalEntries)
			{
				UE_LOG(LogTemp, Log, TEXT("  Journal %s '%s' stage=%d"),
					*Entry.QuestId.ToString(),
					*Entry.DisplayName.ToString(),
					Entry.StageIndex);
			}

			if (const AGameStateBase* AnyGS = World->GetGameState())
			{
				UE_LOG(LogTemp, Log, TEXT("[Narrative] World GameState class=%s"), *AnyGS->GetClass()->GetName());
			}
		}
	}

	static void StartQuest(const TArray<FString>& Args)
	{
		UBTZNarrativeSubsystem* Narrative = GetPlayNarrativeSubsystem();
		if (!Narrative || Args.Num() < 1)
		{
			UE_LOG(LogTemp, Warning, TEXT("Usage: BTZ.Narrative.StartQuest <QuestId>"));
			return;
		}
		FBTZQuestId QuestId;
		QuestId.Value = FName(*Args[0]);
		Narrative->AuthorityStartQuest(QuestId);
	}

	static void SetFact(const TArray<FString>& Args)
	{
		UBTZNarrativeSubsystem* Narrative = GetPlayNarrativeSubsystem();
		if (!Narrative || Args.Num() < 2)
		{
			return;
		}
		FBTZFactId FactId;
		FactId.Value = FName(*Args[0]);
		const bool bValue = FCString::Atoi(*Args[1]) != 0;
		const int32 IntValue = Args.Num() > 2 ? FCString::Atoi(*Args[2]) : 0;
		Narrative->AuthoritySetFact(FactId, bValue, IntValue);
	}

	static void Save(const TArray<FString>& Args)
	{
		UBTZNarrativeSubsystem* Narrative = GetPlayNarrativeSubsystem();
		if (!Narrative)
		{
			return;
		}
		const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
		const FString Slot = Args.Num() > 0 ? Args[0] : (Settings ? Settings->DefaultSaveSlotName : TEXT("BTZNarrative"));
		const bool bOk = Narrative->AuthoritySaveNarrative(Slot, 0);
		UE_LOG(LogTemp, Log, TEXT("[Narrative] Save slot '%s': %s"), *Slot, bOk ? TEXT("OK") : TEXT("FAILED"));
	}

	static void Load(const TArray<FString>& Args)
	{
		UBTZNarrativeSubsystem* Narrative = GetPlayNarrativeSubsystem();
		if (!Narrative)
		{
			return;
		}
		const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
		const FString Slot = Args.Num() > 0 ? Args[0] : (Settings ? Settings->DefaultSaveSlotName : TEXT("BTZNarrative"));
		const bool bOk = Narrative->AuthorityLoadNarrative(Slot, 0);
		UE_LOG(LogTemp, Log, TEXT("[Narrative] Load slot '%s': %s"), *Slot, bOk ? TEXT("OK") : TEXT("FAILED"));
	}
}

UBTZNarrativeSubsystem* UBTZNarrativeSubsystem::Get(const UWorld* World)
{
	return World ? World->GetSubsystem<UBTZNarrativeSubsystem>() : nullptr;
}

void UBTZNarrativeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	RegisterConsoleCommands();
}

void UBTZNarrativeSubsystem::Deinitialize()
{
	if (const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get())
	{
		UWorld* World = GetWorld();
		const bool bCanPersist =
			Settings->bAutoSaveNarrativeOnWorldTearDown
			&& World
			&& World->GetAuthGameMode()
			&& World->GetNetMode() != NM_Client;
		if (bCanPersist)
		{
			AuthoritySaveNarrative(Settings->DefaultSaveSlotName, 0);
		}
	}

	ActiveCoopSession = nullptr;
	SoloDialogueSessions.Empty();
	NpcDialogueRefCounts.Empty();
	PlayerLastContinuumZoneId.Empty();
	BuiltinGymDialogue = nullptr;
	NarrativeNetState = nullptr;
	Super::Deinitialize();
}

TStatId UBTZNarrativeSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBTZNarrativeSubsystem, STATGROUP_Tickables);
}

void UBTZNarrativeSubsystem::Tick(const float DeltaTime)
{
	UWorld* World = GetWorld();
	if (!World || !World->GetAuthGameMode())
	{
		return;
	}

	AuthorityPollPlayerZones(DeltaTime);
}

bool UBTZNarrativeSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UBTZNarrativeSubsystem::ObjectiveMatchesZoneId(const FBTZQuestObjectiveDef& Objective, const int32 ZoneId)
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

void UBTZNarrativeSubsystem::AuthorityNotifyPlayerReachedZone(const int32 ZoneId)
{
	if (ZoneId <= 0)
	{
		return;
	}

	bool bMatchedActiveReach = false;

	for (const TPair<FBTZQuestId, FBTZQuestRuntimeState>& Pair : Quests)
	{
		if (Pair.Value.State != EBTZQuestState::Active)
		{
			continue;
		}

		const UBTZQuestDefinition* Def = BTZQuestRegistry::FindDefinition(Pair.Key.Value);
		if (!Def)
		{
			continue;
		}

		for (const FBTZQuestObjectiveDef& Objective : Def->Objectives)
		{
			if (Objective.Type != EBTZQuestObjectiveType::ReachLocation)
			{
				continue;
			}
			if (!ObjectiveMatchesZoneId(Objective, ZoneId))
			{
				continue;
			}

			bMatchedActiveReach = true;

			const FName CounterId = Objective.ObjectiveId.IsNone()
				? FName(*FString::FromInt(ZoneId))
				: Objective.ObjectiveId;
			const int32 Required = FMath::Max(1, Objective.RequiredCount);
			const int32 Current = AuthorityGetQuestCounter(Pair.Key, CounterId);
			if (Current >= Required)
			{
				continue;
			}

			AuthorityAdvanceQuest(Pair.Key, 0, CounterId, Required - Current);
			UE_LOG(LogTemp, Log, TEXT("[Narrative] ReachLocation '%s' for quest '%s' (zone %d)"),
				*CounterId.ToString(), *Pair.Key.Value.ToString(), ZoneId);
		}
	}

	// Факт только пока есть активный ReachLocation на эту зону — не до выдачи и не после сдачи/провала.
	if (!bMatchedActiveReach)
	{
		return;
	}

	FBTZFactId VisitFact;
	VisitFact.Value = FName(*FString::Printf(TEXT("Zone.Visited.%d"), ZoneId));
	if (!AuthorityHasFact(VisitFact))
	{
		AuthoritySetFact(VisitFact, true, ZoneId);
		UE_LOG(LogTemp, Log, TEXT("[Narrative] Player visited zone %d → fact '%s'"),
			ZoneId, *VisitFact.Value.ToString());
	}
}

void UBTZNarrativeSubsystem::AuthorityOnPlayerEnteredZone(
	const ABTZContinuumZoneNode* ZoneNode,
	ABTZBaseCharacter* Player)
{
	if (!ZoneNode || !Player || ZoneNode->QuestGrantsOnEnter.Num() == 0)
	{
		return;
	}

	FBTZNarrativeContext Context;
	Context.World = GetWorld();
	Context.Narrative = this;
	Context.InstigatorPlayer = Player;

	for (const FBTZZoneQuestGrant& Grant : ZoneNode->QuestGrantsOnEnter)
	{
		if (!Grant.bEnabled || Grant.QuestId.IsNone())
		{
			continue;
		}

		FBTZQuestId QuestId;
		QuestId.Value = Grant.QuestId;

		if (AuthorityGetQuestState(QuestId) != EBTZQuestState::Inactive)
		{
			continue;
		}

		if (!UBTZNarrativeConditionLibrary::EvaluateAll(Context, Grant.GrantConditions))
		{
			continue;
		}

		AuthorityStartQuest(QuestId, &Context);

		if (Grant.OnGrantEffects.Num() > 0)
		{
			UBTZNarrativeEffectLibrary::AuthorityApplyAll(Context, Grant.OnGrantEffects, nullptr);
		}

		UE_LOG(LogTemp, Log, TEXT("[Narrative] Zone %d enter → StartQuest '%s' (player %s)"),
			ZoneNode->GetZoneId(),
			*Grant.QuestId.ToString(),
			*GetNameSafe(Player));
	}
}

void UBTZNarrativeSubsystem::AuthorityPollPlayerZones(const float DeltaTime)
{
	PlayerZonePollAccum += DeltaTime;
	constexpr float PollIntervalSec = 0.5f;
	if (PlayerZonePollAccum < PollIntervalSec)
	{
		return;
	}
	PlayerZonePollAccum = 0.f;

	UWorld* World = GetWorld();
	UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(World);
	if (!World || !Continuum || Continuum->GetRegisteredZoneNodeCount() <= 0)
	{
		return;
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC)
		{
			continue;
		}
		APawn* Pawn = PC->GetPawn();
		if (!Pawn)
		{
			continue;
		}

		const ABTZContinuumZoneNode* Zone = Continuum->FindZoneAtWorldLocation(Pawn->GetActorLocation());
		const int32 ZoneId = Zone ? Zone->GetZoneId() : 0;

		int32& LastZoneId = PlayerLastContinuumZoneId.FindOrAdd(PC);
		if (ZoneId != LastZoneId)
		{
			if (ZoneId > 0 && Zone)
			{
				if (ABTZBaseCharacter* PlayerCharacter = Cast<ABTZBaseCharacter>(Pawn))
				{
					AuthorityOnPlayerEnteredZone(Zone, PlayerCharacter);
				}
			}
			LastZoneId = ZoneId;
		}

		// Пока игрок в зоне — проверяем каждый тик опроса: квест мог выдать уже внутри зоны.
		if (ZoneId > 0)
		{
			AuthorityNotifyPlayerReachedZone(ZoneId);
		}
	}
}

bool UBTZNarrativeSubsystem::AuthorityHasFact(const FBTZFactId FactId) const
{
	if (!FactId.IsValid())
	{
		return false;
	}
	const FBTZFactRecord* Record = Facts.Find(FactId);
	return Record && Record->bValue;
}

int32 UBTZNarrativeSubsystem::AuthorityGetFactInt(const FBTZFactId FactId, const int32 DefaultValue) const
{
	if (!FactId.IsValid())
	{
		return DefaultValue;
	}
	if (const FBTZFactRecord* Record = Facts.Find(FactId))
	{
		return Record->IntValue;
	}
	return DefaultValue;
}

void UBTZNarrativeSubsystem::AuthoritySetFact(const FBTZFactId FactId, const bool bValue, const int32 IntValue)
{
	if (!FactId.IsValid())
	{
		return;
	}

	FBTZFactRecord& Record = Facts.FindOrAdd(FactId);
	Record.FactId = FactId;
	Record.bValue = bValue;
	Record.IntValue = IntValue;
	if (UWorld* World = GetWorld())
	{
		Record.TimeSet = World->GetTimeSeconds();
	}
}

void UBTZNarrativeSubsystem::AuthorityClearFact(const FBTZFactId FactId)
{
	if (FactId.IsValid())
	{
		Facts.Remove(FactId);
	}
}

EBTZQuestState UBTZNarrativeSubsystem::AuthorityGetQuestState(const FBTZQuestId QuestId) const
{
	if (!QuestId.IsValid())
	{
		return EBTZQuestState::Inactive;
	}
	if (const FBTZQuestRuntimeState* State = Quests.Find(QuestId))
	{
		return State->State;
	}
	return EBTZQuestState::Inactive;
}

int32 UBTZNarrativeSubsystem::AuthorityGetQuestCounter(
	const FBTZQuestId QuestId,
	const FName CounterId) const
{
	if (!QuestId.IsValid() || CounterId.IsNone())
	{
		return 0;
	}
	if (const FBTZQuestRuntimeState* State = Quests.Find(QuestId))
	{
		if (const int32* Value = State->Counters.Find(CounterId))
		{
			return *Value;
		}
	}
	return 0;
}

void UBTZNarrativeSubsystem::AuthorityStartQuest(const FBTZQuestId QuestId, const FBTZNarrativeContext* EffectContext)
{
	if (!QuestId.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("[Narrative] StartQuest ignored: empty QuestId (check ParamA on the effect)."));
		return;
	}

	const FBTZQuestRuntimeState* Existing = Quests.Find(QuestId);
	const bool bNewlyStarted = !Existing || Existing->State != EBTZQuestState::Active;

	FBTZQuestRuntimeState& State = Quests.FindOrAdd(QuestId);
	State.QuestId = QuestId;
	State.State = EBTZQuestState::Active;
	if (bNewlyStarted)
	{
		State.StageIndex = 0;
	}

	if (bNewlyStarted)
	{
		if (const UBTZQuestDefinition* Def = BTZQuestRegistry::FindDefinition(QuestId.Value))
		{
			FBTZNarrativeContext Context;
			if (EffectContext)
			{
				Context = *EffectContext;
			}
			Context.Narrative = this;
			if (!Context.World)
			{
				Context.World = GetWorld();
			}
			UBTZNarrativeEffectLibrary::AuthorityApplyAll(Context, Def->OnStartEffects, nullptr);
		}
		else
		{
			UE_LOG(LogTemp, Warning,
				TEXT("[Narrative] StartQuest '%s': quest is not in Project Settings → BTZ Narrative → Quest Definition Assets. Journal will show the raw id."),
				*QuestId.Value.ToString());
		}
	}

	AuthorityRefreshReplicatedSnapshot();

	UE_LOG(LogTemp, Log, TEXT("[Narrative] StartQuest '%s' (newly=%s) → JournalEntries=%d"),
		*QuestId.Value.ToString(),
		bNewlyStarted ? TEXT("yes") : TEXT("no"),
		CachedJournalSnapshot.JournalEntries.Num());
}

void UBTZNarrativeSubsystem::AuthorityAdvanceQuest(
	const FBTZQuestId QuestId,
	const int32 StageDelta,
	const FName CounterId,
	const int32 CounterDelta)
{
	if (!QuestId.IsValid())
	{
		return;
	}

	FBTZQuestRuntimeState& State = Quests.FindOrAdd(QuestId);
	if (State.State == EBTZQuestState::Inactive)
	{
		State.State = EBTZQuestState::Active;
	}
	State.StageIndex += StageDelta;
	if (!CounterId.IsNone() && CounterDelta != 0)
	{
		State.Counters.FindOrAdd(CounterId) += CounterDelta;
	}
	AuthorityRefreshReplicatedSnapshot();
}

void UBTZNarrativeSubsystem::AuthorityCompleteQuest(const FBTZQuestId QuestId, const FBTZNarrativeContext* EffectContext)
{
	if (!QuestId.IsValid())
	{
		return;
	}

	const FBTZQuestRuntimeState* Existing = Quests.Find(QuestId);
	const bool bNewlyCompleted = !Existing || Existing->State != EBTZQuestState::Completed;

	FBTZQuestRuntimeState& State = Quests.FindOrAdd(QuestId);
	State.QuestId = QuestId;
	State.State = EBTZQuestState::Completed;

	if (bNewlyCompleted)
	{
		if (const UBTZQuestDefinition* Def = BTZQuestRegistry::FindDefinition(QuestId.Value))
		{
			FBTZNarrativeContext Context;
			if (EffectContext)
			{
				Context = *EffectContext;
			}
			Context.Narrative = this;
			if (!Context.World)
			{
				Context.World = GetWorld();
			}
			UBTZNarrativeEffectLibrary::AuthorityApplyAll(Context, Def->OnCompleteEffects, nullptr);
		}
	}

	AuthorityRefreshReplicatedSnapshot();
}

void UBTZNarrativeSubsystem::AuthorityFailQuest(const FBTZQuestId QuestId)
{
	if (!QuestId.IsValid())
	{
		return;
	}
	FBTZQuestRuntimeState& State = Quests.FindOrAdd(QuestId);
	State.QuestId = QuestId;
	State.State = EBTZQuestState::Failed;
	AuthorityRefreshReplicatedSnapshot();
}

FText UBTZNarrativeSubsystem::ResolveQuestDisplayName(const FBTZQuestId QuestId) const
{
	if (!QuestId.IsValid())
	{
		return FText::GetEmpty();
	}

	if (const UBTZQuestDefinition* Def = BTZQuestRegistry::FindDefinition(QuestId.Value))
	{
		if (!Def->DisplayName.IsEmpty())
		{
			return Def->DisplayName;
		}
	}

	return FText::FromName(QuestId.Value);
}

FBTZNarrativeReplicatedSnapshot UBTZNarrativeSubsystem::BuildJournalSnapshot() const
{
	FBTZNarrativeReplicatedSnapshot Snapshot;
	for (const TPair<FBTZQuestId, FBTZQuestRuntimeState>& Pair : Quests)
	{
		if (Pair.Value.State != EBTZQuestState::Active)
		{
			continue;
		}

		if (const UBTZQuestDefinition* Def = BTZQuestRegistry::FindDefinition(Pair.Key.Value))
		{
			if (!Def->bSharedWithAllPlayers)
			{
				continue;
			}
		}

		FBTZQuestJournalEntry Entry;
		Entry.QuestId = Pair.Key.Value;
		Entry.DisplayName = ResolveQuestDisplayName(Pair.Key);
		Entry.StageIndex = Pair.Value.StageIndex;
		Entry.State = Pair.Value.State;
		Snapshot.JournalEntries.Add(Entry);
	}
	return Snapshot;
}

ABTZNarrativeNetState* UBTZNarrativeSubsystem::FindNarrativeNetState() const
{
	if (NarrativeNetState)
	{
		return NarrativeNetState;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<ABTZNarrativeNetState> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

ABTZNarrativeNetState* UBTZNarrativeSubsystem::AuthorityEnsureNetState()
{
	if (NarrativeNetState)
	{
		return NarrativeNetState;
	}

	if (ABTZNarrativeNetState* Existing = FindNarrativeNetState())
	{
		NarrativeNetState = Existing;
		return NarrativeNetState;
	}

	UWorld* World = GetWorld();
	if (!World || !World->GetAuthGameMode())
	{
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.Name = TEXT("BTZNarrativeNetState");
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	NarrativeNetState = World->SpawnActor<ABTZNarrativeNetState>(ABTZNarrativeNetState::StaticClass(), Params);
	return NarrativeNetState;
}

const FBTZNarrativeReplicatedSnapshot& UBTZNarrativeSubsystem::GetJournalSnapshotForUI() const
{
	if (const ABTZNarrativeNetState* NetState = FindNarrativeNetState())
	{
		return NetState->GetNarrativeSnapshot();
	}

	if (const UWorld* World = GetWorld())
	{
		if (const ABTZGameState* GS = World->GetGameState<ABTZGameState>())
		{
			return GS->GetNarrativeSnapshot();
		}
	}
	return CachedJournalSnapshot;
}

void UBTZNarrativeSubsystem::AuthorityRefreshReplicatedSnapshot()
{
	CachedJournalSnapshot = BuildJournalSnapshot();

	UWorld* World = GetWorld();
	if (!World || !World->GetAuthGameMode())
	{
		return;
	}

	if (ABTZNarrativeNetState* NetState = AuthorityEnsureNetState())
	{
		NetState->AuthoritySetNarrativeSnapshot(CachedJournalSnapshot);
	}

	if (ABTZGameState* GameState = World->GetGameState<ABTZGameState>())
	{
		if (GameState->HasAuthority())
		{
			GameState->AuthoritySetNarrativeSnapshot(CachedJournalSnapshot);
		}
	}
	else if (!bWarnedMissingBTZGameState)
	{
		bWarnedMissingBTZGameState = true;
		const AGameStateBase* AnyGS = World->GetGameState();
		UE_LOG(LogTemp, Warning,
			TEXT("[Narrative] World GameState is '%s' (not ABTZGameState). Journal replicates via ABTZNarrativeNetState (%d entries). Optional: set GM Game State Class = BTZGameState."),
			AnyGS ? *AnyGS->GetClass()->GetName() : TEXT("null"),
			CachedJournalSnapshot.JournalEntries.Num());
	}
}

void UBTZNarrativeSubsystem::AuthorityOnStoryNpcDied(AActor* Npc)
{
	if (!Npc || !Npc->HasAuthority())
	{
		return;
	}

	const UBTZNarrativeParticipantComponent* Participant = Npc->FindComponentByClass<UBTZNarrativeParticipantComponent>();
	if (!Participant)
	{
		return;
	}

	if (Participant->bStoryCritical && !Participant->NarrativeIdentityId.IsNone())
	{
		FBTZFactId FactId;
		FactId.Value = FName(*FString::Printf(TEXT("Narrative.NpcDead.%s"), *Participant->NarrativeIdentityId.ToString()));
		AuthoritySetFact(FactId, true);
	}

	for (const FName QuestIdName : Participant->FailQuestIdsOnDeath)
	{
		if (QuestIdName.IsNone())
		{
			continue;
		}

		FBTZQuestId QuestId;
		QuestId.Value = QuestIdName;
		AuthorityFailQuest(QuestId);
	}
}

int32 UBTZNarrativeSubsystem::AuthorityGetReputation(const EBTZFactionId Faction) const
{
	if (const int32* Value = FactionReputation.Find(Faction))
	{
		return *Value;
	}
	return 0;
}

void UBTZNarrativeSubsystem::AuthorityAddReputation(const EBTZFactionId Faction, const int32 Delta)
{
	int32& Value = FactionReputation.FindOrAdd(Faction);
	Value = FMath::Clamp(Value + Delta, -100, 100);
}

void UBTZNarrativeSubsystem::AuthorityExportSaveData(FBTZNarrativeSaveData& OutData) const
{
	OutData.Facts.Reset();
	for (const TPair<FBTZFactId, FBTZFactRecord>& Pair : Facts)
	{
		OutData.Facts.Add(Pair.Key.Value, Pair.Value);
	}

	OutData.Quests.Reset();
	for (const TPair<FBTZQuestId, FBTZQuestRuntimeState>& Pair : Quests)
	{
		OutData.Quests.Add(Pair.Key.Value, Pair.Value);
	}

	OutData.FactionReputation = FactionReputation;

	if (UBTZShopSubsystem* ShopSubsystem = UBTZShopSubsystem::Get(GetWorld()))
	{
		ShopSubsystem->AuthorityExportVendorStocks(OutData.ShopVendorStocks);
		ShopSubsystem->AuthorityExportLifetimePurchases(OutData.ShopLifetimePurchases);
	}
}

void UBTZNarrativeSubsystem::AuthorityImportSaveData(const FBTZNarrativeSaveData& InData)
{
	Facts.Reset();
	for (const TPair<FName, FBTZFactRecord>& Pair : InData.Facts)
	{
		FBTZFactId FactId;
		FactId.Value = Pair.Key;
		Facts.Add(FactId, Pair.Value);
	}

	Quests.Reset();
	for (const TPair<FName, FBTZQuestRuntimeState>& Pair : InData.Quests)
	{
		FBTZQuestId QuestId;
		QuestId.Value = Pair.Key;
		Quests.Add(QuestId, Pair.Value);
	}

	FactionReputation = InData.FactionReputation;
	if (UBTZShopSubsystem* ShopSubsystem = UBTZShopSubsystem::Get(GetWorld()))
	{
		ShopSubsystem->AuthorityImportVendorStocks(InData.ShopVendorStocks);
		ShopSubsystem->AuthorityImportLifetimePurchases(InData.ShopLifetimePurchases);
	}
	AuthorityRefreshReplicatedSnapshot();
}

bool UBTZNarrativeSubsystem::AuthoritySaveNarrative(const FString& SlotName, const int32 UserIndex)
{
	return BTZNarrativePersistence::AuthoritySaveToSlot(this, SlotName, UserIndex);
}

bool UBTZNarrativeSubsystem::AuthorityLoadNarrative(const FString& SlotName, const int32 UserIndex)
{
	return BTZNarrativePersistence::AuthorityLoadFromSlot(this, SlotName, UserIndex);
}

void UBTZNarrativeSubsystem::AuthorityTryLoadDefaultSlot()
{
	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	if (!Settings || !Settings->bRestoreNarrativeOnLevelStart)
	{
		return;
	}
	AuthorityLoadNarrative(Settings->DefaultSaveSlotName, 0);
}

UBTZDialogueAsset* UBTZNarrativeSubsystem::GetOrCreateBuiltinGymDialogue()
{
	if (!BuiltinGymDialogue)
	{
		BuiltinGymDialogue = UBTZDialogueAsset::CreateBuiltinGymTestDialogue(this);
	}
	return BuiltinGymDialogue;
}

bool UBTZNarrativeSubsystem::CanTalkToActor(
	const ABTZPlayerController* Initiator,
	AActor* TargetActor,
	const float MaxDistanceCm)
{
	if (!Initiator || !TargetActor)
	{
		return false;
	}

	const UBTZNarrativeParticipantComponent* Participant =
		TargetActor->FindComponentByClass<UBTZNarrativeParticipantComponent>();
	const bool bBotFallback = Cast<ABTZBotCharacter>(TargetActor) != nullptr;
	if (!Participant && !bBotFallback)
	{
		return false;
	}

	if (const ABTZBaseCharacter* Character = Cast<ABTZBaseCharacter>(TargetActor))
	{
		if (Character->IsDead() || Character->IsKnockedDown())
		{
			return false;
		}
	}

	if (Participant)
	{
		FBTZNarrativeContext TalkContext;
		TalkContext.World = Initiator->GetWorld();
		TalkContext.DialogueTarget = TargetActor;
		TalkContext.InstigatorPlayer = Cast<ABTZBaseCharacter>(Initiator->GetPawn());

		if (!Participant->ResolveDialogueAsset(TalkContext))
		{
			const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
			if (!Cast<ABTZBotCharacter>(TargetActor)
				|| !Settings
				|| !Settings->bUseBuiltinGymDialogueWhenNoAsset)
			{
				return false;
			}
		}
	}
	else
	{
		const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
		if (!Settings || !Settings->bUseBuiltinGymDialogueWhenNoAsset)
		{
			return false;
		}
	}

	if (const APawn* Pawn = Initiator->GetPawn())
	{
		const float DistSq = FVector::DistSquared(Pawn->GetActorLocation(), TargetActor->GetActorLocation());
		if (DistSq > FMath::Square(MaxDistanceCm))
		{
			return false;
		}
	}

	return true;
}

bool UBTZNarrativeSubsystem::AuthorityCanStartDialogueWith(
	ABTZPlayerController* Initiator,
	AActor* TargetNpc,
	UBTZDialogueAsset*& OutDialogueAsset)
{
	OutDialogueAsset = nullptr;
	if (!Initiator || !TargetNpc || !Initiator->HasAuthority())
	{
		return false;
	}

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	const float TalkDistance = Settings ? Settings->TalkInteractDistanceCm : 200.f;
	if (!CanTalkToActor(Initiator, TargetNpc, TalkDistance))
	{
		return false;
	}

	const UBTZNarrativeParticipantComponent* Participant =
		TargetNpc->FindComponentByClass<UBTZNarrativeParticipantComponent>();

	FBTZNarrativeContext TalkContext;
	TalkContext.World = GetWorld();
	TalkContext.Narrative = this;
	TalkContext.DialogueTarget = TargetNpc;
	TalkContext.InstigatorPlayer = Cast<ABTZBaseCharacter>(Initiator->GetPawn());

	OutDialogueAsset = Participant
		? Participant->ResolveDialogueAsset(TalkContext)
		: (Cast<ABTZBotCharacter>(TargetNpc) ? GetOrCreateBuiltinGymDialogue() : nullptr);
	return OutDialogueAsset != nullptr;
}

bool UBTZNarrativeSubsystem::ShouldStartCoopDialogue(
	ABTZPlayerController* Initiator,
	AActor* TargetNpc,
	const UBTZDialogueAsset* DialogueAsset) const
{
	if (!Initiator || !TargetNpc || !DialogueAsset)
	{
		return false;
	}

	const UBTZNarrativeParticipantComponent* Participant =
		TargetNpc->FindComponentByClass<UBTZNarrativeParticipantComponent>();
	if (!Participant || !Participant->bStoryCritical || !DialogueAsset->bStoryDialogue)
	{
		return false;
	}

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	const float PartyRadius = Settings ? Settings->StoryDialoguePartyRadiusCm : 1000.f;
	const FVector PartyOrigin = TargetNpc->GetActorLocation();
	const float PartyRadiusSq = FMath::Square(PartyRadius);

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	bool bFoundOtherPlayer = false;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		ABTZPlayerController* PC = Cast<ABTZPlayerController>(It->Get());
		if (!PC || PC == Initiator)
		{
			continue;
		}

		bFoundOtherPlayer = true;
		const APawn* Pawn = PC->GetPawn();
		if (!Pawn || FVector::DistSquared(Pawn->GetActorLocation(), PartyOrigin) > PartyRadiusSq)
		{
			return false;
		}
	}

	return bFoundOtherPlayer;
}

void UBTZNarrativeSubsystem::GatherCoopParticipants(
	ABTZPlayerController* Initiator,
	AActor* TargetNpc,
	const float PartyRadiusCm,
	TArray<ABTZPlayerController*>& InOutParticipants) const
{
	InOutParticipants.Reset();
	if (!Initiator || !TargetNpc)
	{
		return;
	}

	InOutParticipants.Add(Initiator);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector PartyOrigin = TargetNpc->GetActorLocation();
	const float PartyRadiusSq = FMath::Square(PartyRadiusCm);

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		ABTZPlayerController* PC = Cast<ABTZPlayerController>(It->Get());
		if (!PC || PC == Initiator)
		{
			continue;
		}

		const APawn* Pawn = PC->GetPawn();
		if (Pawn && FVector::DistSquared(Pawn->GetActorLocation(), PartyOrigin) <= PartyRadiusSq)
		{
			InOutParticipants.Add(PC);
		}
	}
}

void UBTZNarrativeSubsystem::AuthorityOnDialogueSessionStarted(AActor* TargetNpc, AActor* Interlocutor)
{
	if (!TargetNpc)
	{
		return;
	}

	int32& RefCount = NpcDialogueRefCounts.FindOrAdd(TargetNpc);
	if (RefCount++ == 0)
	{
		if (ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(TargetNpc))
		{
			Bot->AuthorityEnterDialogue(Interlocutor);
		}
	}
}

UBTZDialogueSession* UBTZNarrativeSubsystem::FindSessionForController(ABTZPlayerController* Controller) const
{
	if (!Controller)
	{
		return nullptr;
	}

	if (ActiveCoopSession && ActiveCoopSession->IsActive() && ActiveCoopSession->ContainsParticipant(Controller))
	{
		return ActiveCoopSession;
	}

	if (const TObjectPtr<UBTZDialogueSession>* Found = SoloDialogueSessions.Find(Controller))
	{
		if (Found->Get() && Found->Get()->IsActive())
		{
			return Found->Get();
		}
	}

	return nullptr;
}

bool UBTZNarrativeSubsystem::AuthorityTryStartDialogue(
	ABTZPlayerController* Initiator,
	AActor* TargetNpc)
{
	if (!Initiator || !Initiator->HasAuthority())
	{
		return false;
	}

	if (FindSessionForController(Initiator))
	{
		return false;
	}

	UBTZDialogueAsset* DialogueAsset = nullptr;
	if (!AuthorityCanStartDialogueWith(Initiator, TargetNpc, DialogueAsset) || !DialogueAsset)
	{
		return false;
	}

	FBTZNarrativeContext Context;
	Context.World = GetWorld();
	Context.Narrative = const_cast<UBTZNarrativeSubsystem*>(this);
	Context.DialogueTarget = TargetNpc;
	Context.InstigatorPlayer = Cast<ABTZBaseCharacter>(Initiator->GetPawn());

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	const bool bUseCoopDialogue = ShouldStartCoopDialogue(Initiator, TargetNpc, DialogueAsset);
	if (bUseCoopDialogue && ActiveCoopSession && ActiveCoopSession->IsActive())
	{
		return false;
	}

	TArray<ABTZPlayerController*> Participants;
	if (bUseCoopDialogue)
	{
		const float CoopRadius = Settings ? Settings->StoryDialoguePartyRadiusCm : 1000.f;
		GatherCoopParticipants(Initiator, TargetNpc, CoopRadius, Participants);
	}
	else
	{
		Participants.Add(Initiator);
	}

	FBTZDialogueNodeId StartNodeId;
	if (!DialogueAsset->ResolveStartNode(Context, StartNodeId))
	{
		return false;
	}

	UBTZDialogueSession* Session = NewObject<UBTZDialogueSession>(this);
	Session->AuthorityInitialize(this, DialogueAsset, TargetNpc, Initiator, Participants, StartNodeId);

	if (bUseCoopDialogue)
	{
		ActiveCoopSession = Session;
	}
	else
	{
		SoloDialogueSessions.Add(Initiator, Session);
	}

	AuthorityOnDialogueSessionStarted(TargetNpc, Initiator->GetPawn());

	return true;
}

bool UBTZNarrativeSubsystem::AuthorityAdvanceDialogue(ABTZPlayerController* RequestingController)
{
	UBTZDialogueSession* Session = FindSessionForController(RequestingController);
	if (!Session || !Session->IsActive())
	{
		return false;
	}
	return Session->AuthorityAdvanceLine(RequestingController);
}

bool UBTZNarrativeSubsystem::AuthoritySubmitDialogueChoice(
	ABTZPlayerController* RequestingController,
	const int32 ChoiceIndex)
{
	UBTZDialogueSession* Session = FindSessionForController(RequestingController);
	if (!Session || !Session->IsActive())
	{
		return false;
	}
	return Session->AuthoritySubmitChoice(RequestingController, ChoiceIndex);
}

void UBTZNarrativeSubsystem::AuthorityOnDialogueSessionEnded(UBTZDialogueSession* Session)
{
	if (Session)
	{
		if (AActor* Npc = Session->GetTargetNpc())
		{
			if (int32* RefCount = NpcDialogueRefCounts.Find(Npc))
			{
				if (--(*RefCount) <= 0)
				{
					NpcDialogueRefCounts.Remove(Npc);
					if (ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(Npc))
					{
						Bot->AuthorityLeaveDialogue();
					}
				}
			}
		}
	}

	if (ActiveCoopSession == Session)
	{
		ActiveCoopSession = nullptr;
	}
	else
	{
		for (auto It = SoloDialogueSessions.CreateIterator(); It; ++It)
		{
			if (It.Value() == Session)
			{
				It.RemoveCurrent();
				break;
			}
		}
	}
}

void UBTZNarrativeSubsystem::RegisterConsoleCommands()
{
	if (BTZNarrativeConsole::bCommandsRegistered)
	{
		return;
	}
	BTZNarrativeConsole::bCommandsRegistered = true;

	IConsoleManager& Console = IConsoleManager::Get();
	Console.RegisterConsoleCommand(
		TEXT("BTZ.Narrative.Dump"),
		TEXT("Dump narrative facts/quests to log (server)."),
		FConsoleCommandDelegate::CreateStatic(&BTZNarrativeConsole::Dump),
		ECVF_Cheat);
	Console.RegisterConsoleCommand(
		TEXT("BTZ.Narrative.SetFact"),
		TEXT("BTZ.Narrative.SetFact <FactName> <0|1> [IntValue]"),
		FConsoleCommandWithArgsDelegate::CreateStatic(&BTZNarrativeConsole::SetFact),
		ECVF_Cheat);
	Console.RegisterConsoleCommand(
		TEXT("BTZ.Narrative.StartQuest"),
		TEXT("BTZ.Narrative.StartQuest <QuestId> — start quest and refresh journal (server)."),
		FConsoleCommandWithArgsDelegate::CreateStatic(&BTZNarrativeConsole::StartQuest),
		ECVF_Cheat);
	Console.RegisterConsoleCommand(
		TEXT("BTZ.Narrative.Save"),
		TEXT("BTZ.Narrative.Save [SlotName] — save facts/quests/reputation (server)."),
		FConsoleCommandWithArgsDelegate::CreateStatic(&BTZNarrativeConsole::Save),
		ECVF_Cheat);
	Console.RegisterConsoleCommand(
		TEXT("BTZ.Narrative.Load"),
		TEXT("BTZ.Narrative.Load [SlotName] — load narrative save (server)."),
		FConsoleCommandWithArgsDelegate::CreateStatic(&BTZNarrativeConsole::Load),
		ECVF_Cheat);
}
