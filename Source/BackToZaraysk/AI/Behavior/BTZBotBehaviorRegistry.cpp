#include "BTZBotBehaviorRegistry.h"
#include "BTZBotBehaviorArchetype.h"

UBTZBotBehaviorRegistry::UBTZBotBehaviorRegistry()
{
	CategoryName = TEXT("Game");
	SectionName = TEXT("BTZ Bot Behavior");
}

const UBTZBotBehaviorRegistry* UBTZBotBehaviorRegistry::Get()
{
	return GetDefault<UBTZBotBehaviorRegistry>();
}

static const TArray<FBTZBotBehaviorWeightedEntry>* FindPoolForKey(
	const TArray<FBTZBotBehaviorPoolEntry>& Pools,
	const FBTZBotLoadoutKey& Key)
{
	for (const FBTZBotBehaviorPoolEntry& Pool : Pools)
	{
		if (Pool.Key == Key && Pool.Archetypes.Num() > 0)
		{
			return &Pool.Archetypes;
		}
	}
	return nullptr;
}

static const UBTZBotBehaviorArchetype* PickFromWeightedEntries(
	const TArray<FBTZBotBehaviorWeightedEntry>& Entries,
	FRandomStream& Rng)
{
	float Total = 0.f;
	for (const FBTZBotBehaviorWeightedEntry& E : Entries)
	{
		if (!E.Archetype.IsNull() && E.Weight > 0.f)
		{
			Total += E.Weight;
		}
	}
	if (Total <= KINDA_SMALL_NUMBER)
	{
		return nullptr;
	}

	const float Roll = Rng.FRandRange(0.f, Total);
	float Acc = 0.f;
	for (const FBTZBotBehaviorWeightedEntry& E : Entries)
	{
		if (E.Archetype.IsNull() || E.Weight <= 0.f)
		{
			continue;
		}
		Acc += E.Weight;
		if (Roll <= Acc)
		{
			return E.Archetype.LoadSynchronous();
		}
	}
	return Entries.Last().Archetype.LoadSynchronous();
}

const UBTZBotBehaviorArchetype* UBTZBotBehaviorRegistry::PickArchetype(
	const EBTZFactionId Faction,
	const EBTZBotRank Rank,
	const int32 Seed) const
{
	const FBTZBotLoadoutKey Key{Faction, Rank};
	const TArray<FBTZBotBehaviorWeightedEntry>* Pool = FindPoolForKey(Pools, Key);
	if (!Pool)
	{
		Pool = &FallbackPool;
	}

	if (!Pool || Pool->Num() == 0)
	{
		return nullptr;
	}

	const int32 SafeSeed = Seed != 0 ? Seed : FMath::Rand();
	FRandomStream Rng(SafeSeed);
	return PickFromWeightedEntries(*Pool, Rng);
}

EBTZBotBehaviorFallbackPreset UBTZBotBehaviorRegistry::PickFallbackPreset(const int32 Seed) const
{
	const int32 SafeSeed = Seed != 0 ? Seed : FMath::Rand();
	FRandomStream Rng(SafeSeed);
	const float Roll = Rng.FRand();
	if (Roll < 0.34f)
	{
		return EBTZBotBehaviorFallbackPreset::Cowardly;
	}
	if (Roll < 0.67f)
	{
		return EBTZBotBehaviorFallbackPreset::Balanced;
	}
	return EBTZBotBehaviorFallbackPreset::Aggressive;
}
