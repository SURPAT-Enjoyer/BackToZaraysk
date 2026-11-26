#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "BackToZaraysk/Save/BTZWorldStateTypes.h"
#include "BTZWorldStateSubsystem.generated.h"

class AActor;
class APickupBase;

UCLASS()
class BACKTOZARAYSK_API UBTZWorldStateSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	bool TryTakeContainerRestore(const FString& ActorPath, FBTZContainerSaveRecord& OutRecord);
	bool IsLevelPickupRemoved(const FString& ActorPath) const;
	bool ShouldDestroyLevelPickup(const APickupBase* Pickup) const;
	void AuthorityMarkLevelPickupRemoved(const AActor* Pickup);
	void AuthorityMarkRuntimeDropRemoved(const FGuid& DropId);
	void AuthorityCollectRemovedPickupPaths(TArray<FString>& OutPaths) const;
	void AuthorityCollectRuntimeDrops(TArray<FBTZRuntimeDropSaveRecord>& OutDrops) const;

private:
	bool bHasLoadedWorldState = false;
	bool bRuntimeDropsSpawned = false;
	FString LoadedMapShortName;
	TMap<FString, FBTZContainerSaveRecord> ContainerByPath;
	TSet<FString> RemovedLevelPickupPaths;
	TSet<FString> SessionRemovedLevelPickupPaths;
	TArray<FBTZRuntimeDropSaveRecord> PendingRuntimeDrops;
	TSet<FGuid> RemovedRuntimeDropIds;
	TSet<FGuid> SessionRemovedRuntimeDropIds;
};
