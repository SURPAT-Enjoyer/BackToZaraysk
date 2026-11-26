#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "BTZLootSearchSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "BTZ Loot Search"))
class BACKTOZARAYSK_API UBTZLootSearchSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UBTZLootSearchSettings();

	static const UBTZLootSearchSettings* Get();

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "LootSearch")
	bool bEnableLootSearch = true;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "LootSearch", meta = (ClampMin = "0.05"))
	float DefaultRevealIntervalSec = 0.35f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "LootSearch")
	bool bInstantRevealOnSecondOpen = true;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "LootSearch")
	bool bContinueSearchWhenUIClosed = false;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "LootSearch")
	bool bSearchContainerStorage = true;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "LootSearch")
	bool bSearchWorldPickupStorage = true;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "LootSearch")
	bool bSearchCorpseLoot = true;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "LootSearch")
	bool bSearchCorpseNestedStorage = true;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "LootSearch", meta = (ClampMin = "0.1"))
	float CorpseRevealIntervalMultiplier = 1.0f;
};
