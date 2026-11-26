#include "BTZContainerLootGenerator.h"

#include "BTZContainerLootPreset.h"
#include "BackToZaraysk/Actors/ContainerBase.h"
#include "BackToZaraysk/AI/Loadout/BTZBotLoadoutItemFactory.h"
#include "BackToZaraysk/Inventory/BTZStoragePlacement.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "Engine/World.h"

void UBTZContainerLootGenerator::ProcessEntries(
	AContainerBase* Container,
	UEquipModBaseItemData* Storage,
	const TArray<FBTZContainerLootEntry>& Entries,
	FRandomStream& Rng,
	FBTZContainerLootGenerationResult& Result)
{
	if (!Container || !Storage)
	{
		return;
	}

	for (const FBTZContainerLootEntry& Entry : Entries)
	{
		if (!FBTZBotLoadoutItemFactory::HasItemSource(Entry.PickupBlueprint, Entry.ItemClass))
		{
			continue;
		}

		const int32 MaxAttempts = FMath::Max(0, Entry.MaxCount);
		for (int32 Attempt = 0; Attempt < MaxAttempts; ++Attempt)
		{
			++Result.Attempts;
			if (Entry.Chance < 1.f && Rng.FRand() > Entry.Chance)
			{
				continue;
			}

			UInventoryItemData* Item = FBTZBotLoadoutItemFactory::CreateItem(
				Container,
				Entry.PickupBlueprint,
				Entry.ItemClass,
				Entry.State,
				Rng,
				nullptr);
			if (!Item)
			{
				continue;
			}

			++Result.Spawned;
			if (FBTZStoragePlacement::TryPlaceInModStorage(Storage, Item, nullptr))
			{
				++Result.Placed;
			}
		}
	}
}

bool UBTZContainerLootGenerator::GenerateIntoStorage(
	AContainerBase* Container,
	const UBTZContainerLootPreset* Preset,
	const int32 RandomSeed,
	FBTZContainerLootGenerationResult* OutResult)
{
	FBTZContainerLootGenerationResult LocalResult;
	FBTZContainerLootGenerationResult& Result = OutResult ? *OutResult : LocalResult;

	if (!Container || !Preset || !Container->HasAuthority())
	{
		return false;
	}

	UEquipModBaseItemData* Storage = Container->GetStorageData();
	if (!Storage || !Storage->bHasAdditionalStorage)
	{
		UE_LOG(LogTemp, Warning, TEXT("BTZContainerLoot: %s has no valid storage data"), *GetNameSafe(Container));
		return false;
	}

	int32 Seed = RandomSeed;
	if (Seed == 0)
	{
		// Default behavior:
		// - In PIE: randomize each session (user expectation for quick iteration).
		// - Outside PIE: deterministic by actor path (useful for future persistence).
		if (UWorld* World = Container->GetWorld())
		{
			if (World->WorldType == EWorldType::PIE)
			{
				Seed = FMath::Rand();
			}
		}
		if (Seed == 0)
		{
			Seed = FCrc::StrCrc32(*Container->GetPathName());
		}
	}
	FRandomStream Rng(Seed);

	if (Preset->Entries.Num() > 0)
	{
		ProcessEntries(Container, Storage, Preset->Entries, Rng, Result);
	}

	for (const FBTZContainerLootGenerationPass& Pass : Preset->GenerationPasses)
	{
		ProcessEntries(Container, Storage, Pass.Entries, Rng, Result);
	}

	UE_LOG(LogTemp, Log, TEXT("BTZContainerLoot: %s preset=%s attempts=%d spawned=%d placed=%d seed=%d"),
		*GetNameSafe(Container),
		*GetNameSafe(Preset),
		Result.Attempts,
		Result.Spawned,
		Result.Placed,
		Seed);

	return Result.Placed > 0 || Result.Spawned == 0;
}
