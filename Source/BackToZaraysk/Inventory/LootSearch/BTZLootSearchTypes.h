#pragma once

#include "CoreMinimal.h"
#include "BTZLootSearchTypes.generated.h"

UENUM(BlueprintType)
enum class EBTZLootSearchScope : uint8
{
	ContainerStorage UMETA(DisplayName = "Container / External Storage"),
	CorpseSurface UMETA(DisplayName = "Corpse Surface"),
	CorpseNestedStorage UMETA(DisplayName = "Corpse Nested Storage"),
};

/** Stable key for a loot source (per open session scope). */
USTRUCT(BlueprintType)
struct FBTZLootSearchTargetKey
{
	GENERATED_BODY()

	UPROPERTY()
	uint32 SourceActorUid = 0;

	UPROPERTY()
	uint32 StorageRootId = 0;

	UPROPERTY()
	uint8 Scope = 0;

	bool operator==(const FBTZLootSearchTargetKey& Other) const
	{
		return SourceActorUid == Other.SourceActorUid
			&& StorageRootId == Other.StorageRootId
			&& Scope == Other.Scope;
	}

	bool IsValid() const
	{
		return SourceActorUid != 0 && StorageRootId != 0;
	}
};

FORCEINLINE uint32 GetTypeHash(const FBTZLootSearchTargetKey& Key)
{
	return HashCombine(HashCombine(GetTypeHash(Key.SourceActorUid), GetTypeHash(Key.StorageRootId)), GetTypeHash(Key.Scope));
}

/** Owner-only client view of an active or completed search. */
USTRUCT(BlueprintType)
struct FBTZLootSearchClientState
{
	GENERATED_BODY()

	UPROPERTY()
	FBTZLootSearchTargetKey ActiveKey;

	UPROPERTY()
	bool bSearchActive = false;

	UPROPERTY()
	bool bFullySearched = false;

	UPROPERTY()
	TArray<uint32> RevealedItemIds;

	UPROPERTY()
	int32 TotalItems = 0;

	UPROPERTY()
	float RevealIntervalSec = 0.35f;

	bool IsItemRevealed(const uint32 ItemId) const
	{
		if (bFullySearched)
		{
			return true;
		}
		return RevealedItemIds.Contains(ItemId);
	}

	bool MatchesKey(const FBTZLootSearchTargetKey& Key) const
	{
		return ActiveKey == Key;
	}
};
