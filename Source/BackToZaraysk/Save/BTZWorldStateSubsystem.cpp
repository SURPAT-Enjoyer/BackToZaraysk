#include "BackToZaraysk/Save/BTZWorldStateSubsystem.h"

#include "BackToZaraysk/Core/BTZGameInstance.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Save/BTZSaveSubsystem.h"
#include "BackToZaraysk/Save/BTZWorldPersistence.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

DEFINE_LOG_CATEGORY_STATIC(LogBTZWorldState, Log, All);

void UBTZWorldStateSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		return;
	}

	const UBTZGameInstance* GI = World->GetGameInstance<UBTZGameInstance>();
	if (!GI)
	{
		return;
	}

	UBTZSaveSubsystem* SaveSubsystem = UBTZSaveSubsystem::Get(GI);
	if (!SaveSubsystem)
	{
		return;
	}

	FBTZWorldStateSaveData LoadedState;
	const bool bHasContinueRestore =
		GI->GetActiveSessionType() == EBTZCampaignSessionType::Continue
		&& SaveSubsystem->AuthorityConsumePendingWorldState(World, LoadedState);
	const bool bHasRuntimeRestore =
		!bHasContinueRestore
		&& SaveSubsystem->AuthorityConsumeRuntimeWorldState(World, LoadedState);

	if (!bHasContinueRestore && !bHasRuntimeRestore)
	{
		return;
	}

	const FString CurrentMap = UGameplayStatics::GetCurrentLevelName(World, /*bRemovePrefixString*/ true);
	if (!LoadedState.SavedMapShortName.IsEmpty()
		&& !CurrentMap.Equals(LoadedState.SavedMapShortName, ESearchCase::IgnoreCase))
	{
		UE_LOG(LogBTZWorldState, Warning,
			TEXT("[BTZWorldState] Skip restore: save map='%s' current='%s'"),
			*LoadedState.SavedMapShortName,
			*CurrentMap);
		return;
	}

	bHasLoadedWorldState = true;
	LoadedMapShortName = LoadedState.SavedMapShortName;

	for (const FBTZContainerSaveRecord& Record : LoadedState.Containers)
	{
		if (!Record.ActorPath.IsEmpty())
		{
			ContainerByPath.Add(Record.ActorPath, Record);
		}
	}

	for (const FString& RemovedPath : LoadedState.RemovedLevelPickupPaths)
	{
		if (!RemovedPath.IsEmpty())
		{
			RemovedLevelPickupPaths.Add(RemovedPath);
		}
	}

	PendingRuntimeDrops = LoadedState.RuntimeDrops;

	UE_LOG(LogBTZWorldState, Log, TEXT("[BTZWorldState] Loaded map='%s' containers=%d removedPickups=%d runtimeDrops=%d"),
		*LoadedMapShortName,
		ContainerByPath.Num(),
		RemovedLevelPickupPaths.Num(),
		PendingRuntimeDrops.Num());
}

void UBTZWorldStateSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (!bHasLoadedWorldState || bRuntimeDropsSpawned || !InWorld.GetAuthGameMode() || PendingRuntimeDrops.Num() == 0)
	{
		return;
	}

	bRuntimeDropsSpawned = true;
	BTZWorldPersistence::AuthoritySpawnRuntimeDrops(&InWorld, PendingRuntimeDrops);
	PendingRuntimeDrops.Reset();

	UE_LOG(LogBTZWorldState, Log, TEXT("[BTZWorldState] Spawned restored runtime drops"));
}

bool UBTZWorldStateSubsystem::TryTakeContainerRestore(const FString& ActorPath, FBTZContainerSaveRecord& OutRecord)
{
	if (!bHasLoadedWorldState || ActorPath.IsEmpty())
	{
		return false;
	}

	if (FBTZContainerSaveRecord* Found = ContainerByPath.Find(ActorPath))
	{
		OutRecord = *Found;
		ContainerByPath.Remove(ActorPath);
		return true;
	}

	return false;
}

bool UBTZWorldStateSubsystem::IsLevelPickupRemoved(const FString& ActorPath) const
{
	return !ActorPath.IsEmpty()
		&& (RemovedLevelPickupPaths.Contains(ActorPath) || SessionRemovedLevelPickupPaths.Contains(ActorPath));
}

bool UBTZWorldStateSubsystem::ShouldDestroyLevelPickup(const APickupBase* Pickup) const
{
	if (!Pickup || Pickup->WasItemInstanceInjectedFromInventory())
	{
		return false;
	}

	return IsLevelPickupRemoved(BTZWorldPersistence::MakeStableActorPath(Pickup));
}

void UBTZWorldStateSubsystem::AuthorityMarkLevelPickupRemoved(const AActor* Pickup)
{
	if (!Pickup || !Pickup->HasAuthority())
	{
		return;
	}

	const APickupBase* PickupBase = Cast<APickupBase>(Pickup);
	if (PickupBase && PickupBase->WasItemInstanceInjectedFromInventory())
	{
		if (PickupBase->HasRuntimeDropId())
		{
			AuthorityMarkRuntimeDropRemoved(PickupBase->GetRuntimeDropId());
		}
		return;
	}

	const FString Path = BTZWorldPersistence::MakeStableActorPath(Pickup);
	if (Path.IsEmpty())
	{
		return;
	}

	SessionRemovedLevelPickupPaths.Add(Path);
	RemovedLevelPickupPaths.Add(Path);
}

void UBTZWorldStateSubsystem::AuthorityMarkRuntimeDropRemoved(const FGuid& DropId)
{
	if (!DropId.IsValid())
	{
		return;
	}

	SessionRemovedRuntimeDropIds.Add(DropId);
	RemovedRuntimeDropIds.Add(DropId);
}

void UBTZWorldStateSubsystem::AuthorityCollectRemovedPickupPaths(TArray<FString>& OutPaths) const
{
	OutPaths.Reset();
	for (const FString& Path : RemovedLevelPickupPaths)
	{
		OutPaths.AddUnique(Path);
	}
	for (const FString& Path : SessionRemovedLevelPickupPaths)
	{
		OutPaths.AddUnique(Path);
	}
}

void UBTZWorldStateSubsystem::AuthorityCollectRuntimeDrops(TArray<FBTZRuntimeDropSaveRecord>& OutDrops) const
{
	TSet<FGuid> RemovedIds = RemovedRuntimeDropIds;
	RemovedIds.Append(SessionRemovedRuntimeDropIds);
	BTZWorldPersistence::AuthorityCollectRuntimeDrops(GetWorld(), RemovedIds, OutDrops);
}
