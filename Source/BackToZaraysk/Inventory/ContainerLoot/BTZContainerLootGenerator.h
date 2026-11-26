#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "BackToZaraysk/Inventory/ContainerLoot/BTZContainerLootTypes.h"
#include "BTZContainerLootGenerator.generated.h"

class AContainerBase;
class UBTZContainerLootPreset;
class UEquipModBaseItemData;

USTRUCT(BlueprintType)
struct FBTZContainerLootGenerationResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Container Loot")
	int32 Attempts = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Container Loot")
	int32 Spawned = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Container Loot")
	int32 Placed = 0;
};

/** Серверная генерация лута в StorageData контейнера по пресету. */
UCLASS()
class BACKTOZARAYSK_API UBTZContainerLootGenerator : public UObject
{
	GENERATED_BODY()

public:
	static bool GenerateIntoStorage(
		AContainerBase* Container,
		const UBTZContainerLootPreset* Preset,
		int32 RandomSeed,
		FBTZContainerLootGenerationResult* OutResult = nullptr);

private:
	static void ProcessEntries(
		AContainerBase* Container,
		UEquipModBaseItemData* Storage,
		const TArray<FBTZContainerLootEntry>& Entries,
		FRandomStream& Rng,
		FBTZContainerLootGenerationResult& Result);
};
