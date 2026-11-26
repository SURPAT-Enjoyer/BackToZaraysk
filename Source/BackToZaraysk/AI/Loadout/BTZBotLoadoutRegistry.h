#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "BackToZaraysk/AI/Loadout/BTZBotLoadoutTypes.h"
#include "BTZBotLoadoutRegistry.generated.h"

class UBTZBotLoadoutProfile;

USTRUCT(BlueprintType)
struct FBTZBotLoadoutRegistryEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Loadout")
	FBTZBotLoadoutKey Key;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Loadout")
	TSoftObjectPtr<UBTZBotLoadoutProfile> Profile;
};

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "BTZ Bot Loadout"))
class BACKTOZARAYSK_API UBTZBotLoadoutRegistry : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UBTZBotLoadoutRegistry();

	static const UBTZBotLoadoutRegistry* Get();

	/** Профиль по фракции и рангу (синхронная загрузка soft pointer). */
	UFUNCTION(BlueprintPure, Category = "BTZ|Loadout")
	const UBTZBotLoadoutProfile* FindProfile(EBTZFactionId Faction, EBTZBotRank Rank) const;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Loadout")
	TArray<FBTZBotLoadoutRegistryEntry> Profiles;
};
