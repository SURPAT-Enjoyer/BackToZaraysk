#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BackToZaraysk/Inventory/ContainerLoot/BTZContainerLootTypes.h"
#include "BTZContainerLootPreset.generated.h"

/**
 * Пресет лута для контейнеров: список предметов с шансом и лимитом.
 * Назначается на AContainerBase::LootPreset.
 */
UCLASS(BlueprintType)
class BACKTOZARAYSK_API UBTZContainerLootPreset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Основной пул. Если GenerationPasses пуст — используется только он. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Container Loot")
	TArray<FBTZContainerLootEntry> Entries;

	/** Дополнительные проходы после Entries (опционально). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Container Loot")
	TArray<FBTZContainerLootGenerationPass> GenerationPasses;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
