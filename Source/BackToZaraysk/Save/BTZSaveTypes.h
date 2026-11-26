#pragma once

#include "CoreMinimal.h"
#include "BTZSaveTypes.generated.h"

namespace BTZSave
{
	inline constexpr int32 CampaignSaveVersion = 3;
	inline const TCHAR* CampaignMetaSlot = TEXT("BTZ_Campaign_Meta");
	inline const TCHAR* PlayerProgressSlot = TEXT("BTZ_Campaign_Player");
	inline const TCHAR* WorldStateSlot = TEXT("BTZ_Campaign_World");
	inline const TCHAR* GuestPendingRewardSlot = TEXT("BTZ_GuestPendingReward");
}

USTRUCT(BlueprintType)
struct FBTZCampaignSlotMetadata
{
	GENERATED_BODY()

	UPROPERTY()
	int32 SaveVersion = BTZSave::CampaignSaveVersion;

	UPROPERTY()
	FString SavedMapAssetPath;

	UPROPERTY()
	FString SavedMapShortName;

	UPROPERTY()
	FDateTime SavedAt;

	UPROPERTY()
	FString Summary;
};
