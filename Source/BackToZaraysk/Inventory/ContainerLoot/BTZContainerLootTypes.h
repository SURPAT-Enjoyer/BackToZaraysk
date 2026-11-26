#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/AI/Loadout/BTZBotLoadoutTypes.h"
#include "BTZContainerLootTypes.generated.h"

class AActor;
class UInventoryItemData;

/** Одна запись пула лута контейнера: шанс, лимит и состояние предмета. */
USTRUCT(BlueprintType)
struct FBTZContainerLootEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Container Loot",
		meta = (DisplayName = "Pickup Blueprint", AllowedClasses = "/Script/BackToZaraysk.PickupBase"))
	TSoftClassPtr<AActor> PickupBlueprint;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Container Loot",
		meta = (DisplayName = "Item Data Class (fallback)"))
	TSoftClassPtr<UInventoryItemData> ItemClass;

	/** Вероятность спавна одной попытки [0..1]. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Container Loot", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float Chance = 1.f;

	/** Сколько раз максимум пытаться заспавнить эту запись (каждая попытка — отдельный roll Chance). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Container Loot", meta = (ClampMin = "0"))
	int32 MaxCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Container Loot")
	FBTZLoadoutItemState State;
};

/** Дополнительный проход генерации (все проходы выполняются последовательно). */
USTRUCT(BlueprintType)
struct FBTZContainerLootGenerationPass
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Container Loot")
	TArray<FBTZContainerLootEntry> Entries;
};
