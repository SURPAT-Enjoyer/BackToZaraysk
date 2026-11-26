#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BackToZaraysk/Save/BTZSaveTypes.h"
#include "BackToZaraysk/Inventory/BTZInventorySaveTypes.h"
#include "BackToZaraysk/Save/BTZWorldStateTypes.h"
#include "BTZSaveSubsystem.generated.h"

class UBTZGameInstance;
class UWorld;
struct FBTZWorldStateSaveData;

UCLASS()
class BACKTOZARAYSK_API UBTZSaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UBTZSaveSubsystem* Get(const UGameInstance* GameInstance);

	UFUNCTION(BlueprintPure, Category = "Save")
	bool HasContinueData() const;

	UFUNCTION(BlueprintPure, Category = "Save")
	FString GetContinueMapAssetPath() const;

	UFUNCTION(BlueprintPure, Category = "Save")
	FText GetContinueButtonLabel() const;

	/** Narrative + Continuum + meta + player transform. Только authority / host. */
	bool SaveCampaign(UWorld* World);

	/** Клиент-гость: снапшот локального инвентаря в BTZ_GuestPendingReward перед выходом из сессии. */
	void SavePendingGuestRewardFromLocalPlayer(UWorld* World);

	/** После load narrative/continuum: позиция и инвентарь игрока из слота. */
	void AuthorityApplyPendingPlayerTransform(UWorld* World);

	/** Прочитать player progress + world state в pending-буфер (Continue, до spawn). */
	void AuthorityPreparePlayerTransformFromSlot();

	/** WorldSubsystem: забрать pending world state для текущей карты (один раз). */
	bool AuthorityConsumePendingWorldState(const UWorld* World, FBTZWorldStateSaveData& OutData);
	bool AuthorityConsumeRuntimeWorldState(const UWorld* World, FBTZWorldStateSaveData& OutData);
	bool CaptureRuntimeWorldState(UWorld* World);
	void ClearRuntimeWorldStateCache();
	void CollectRuntimeWorldStates(TArray<FBTZWorldStateSaveData>& OutStates) const;

	void DeleteCampaignSlots();

private:
	bool bPendingApplyPlayerTransform = false;
	FVector PendingPlayerLocation = FVector::ZeroVector;
	FRotator PendingPlayerRotation = FRotator::ZeroRotator;
	bool bPendingApplyInventory = false;
	FBTZInventorySaveData PendingInventory;
	bool bPendingApplyWorldState = false;
	FBTZWorldStateSaveData PendingWorldState;
	TMap<FString, FBTZWorldStateSaveData> RuntimeWorldStateByMap;

	bool CanWriteCampaignSlots(const UWorld* World) const;
	void TryMergeGuestPendingReward();
	bool LoadCampaignMetadata(FBTZCampaignSlotMetadata& OutMetadata) const;
	FString ResolveMapAssetPathForWorld(const UWorld* World) const;
	FString BuildCampaignSummary(const UWorld* World) const;
};
