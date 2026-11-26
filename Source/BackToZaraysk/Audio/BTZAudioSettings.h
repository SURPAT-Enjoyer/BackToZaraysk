#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Audio/BTZAudioTypes.h"
#include "Engine/DeveloperSettings.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "BTZAudioSettings.generated.h"

class USoundBase;
class USoundClass;
class USoundMix;
class USoundAttenuation;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "BTZ Audio"))
class BACKTOZARAYSK_API UBTZAudioSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UBTZAudioSettings();

	static const UBTZAudioSettings* Get();

	/** Optional master mix pushed when volume sliders change. Create in Content/BackToZaraysk/Audio/Master/. */
	UPROPERTY(EditAnywhere, Config, Category = "Mix")
	TSoftObjectPtr<USoundMix> GameMasterSoundMix;

	UPROPERTY(EditAnywhere, Config, Category = "Mix|Classes")
	TSoftObjectPtr<USoundClass> MasterSoundClass;

	UPROPERTY(EditAnywhere, Config, Category = "Mix|Classes")
	TSoftObjectPtr<USoundClass> MusicSoundClass;

	UPROPERTY(EditAnywhere, Config, Category = "Mix|Classes")
	TSoftObjectPtr<USoundClass> SFXSoundClass;

	UPROPERTY(EditAnywhere, Config, Category = "Mix|Classes")
	TSoftObjectPtr<USoundClass> UISoundClass;

	UPROPERTY(EditAnywhere, Config, Category = "Mix|Classes")
	TSoftObjectPtr<USoundClass> DialogueSoundClass;

	/** One entry is played as-is; multiple entries pick a random variant per action. */
	UPROPERTY(EditAnywhere, Config, Category = "UI")
	TArray<TSoftObjectPtr<USoundBase>> UIClickSounds;

	UPROPERTY(EditAnywhere, Config, Category = "UI")
	TArray<TSoftObjectPtr<USoundBase>> InventoryOpenSounds;

	UPROPERTY(EditAnywhere, Config, Category = "UI")
	TArray<TSoftObjectPtr<USoundBase>> InventoryCloseSounds;

	UPROPERTY(EditAnywhere, Config, Category = "Weapons")
	TArray<TSoftObjectPtr<USoundBase>> DefaultGunshotSounds;

	UPROPERTY(EditAnywhere, Config, Category = "Weapons")
	TArray<TSoftObjectPtr<USoundBase>> DefaultSuppressedGunshotSounds;

	UPROPERTY(EditAnywhere, Config, Category = "Weapons")
	TSoftObjectPtr<USoundAttenuation> GunshotAttenuation;

	UPROPERTY(EditAnywhere, Config, Category = "Footsteps")
	TArray<TSoftObjectPtr<USoundBase>> WalkFootstepSounds;

	UPROPERTY(EditAnywhere, Config, Category = "Footsteps")
	TArray<TSoftObjectPtr<USoundBase>> RunFootstepSounds;

	UPROPERTY(EditAnywhere, Config, Category = "Footsteps")
	TArray<TSoftObjectPtr<USoundBase>> CrouchFootstepSounds;

	UPROPERTY(EditAnywhere, Config, Category = "Footsteps")
	TSoftObjectPtr<USoundAttenuation> FootstepAttenuation;

	UPROPERTY(EditAnywhere, Config, Category = "Music")
	TSoftObjectPtr<USoundBase> MainMenuMusic;

	UPROPERTY(EditAnywhere, Config, Category = "Ambient")
	TSoftObjectPtr<USoundBase> DefaultGameplayAmbient;

	UPROPERTY(EditAnywhere, Config, Category = "Weapons")
	TArray<TSoftObjectPtr<USoundBase>> DefaultDryFireSounds;

	UPROPERTY(EditAnywhere, Config, Category = "Weapons")
	TArray<TSoftObjectPtr<USoundBase>> DefaultReloadSounds;

	UPROPERTY(EditAnywhere, Config, Category = "Weapons")
	TSoftObjectPtr<USoundAttenuation> DryFireAttenuation;

	UPROPERTY(EditAnywhere, Config, Category = "Weapons")
	TSoftObjectPtr<USoundAttenuation> ReloadAttenuation;

	UPROPERTY(EditAnywhere, Config, Category = "Weapons")
	TArray<TSoftObjectPtr<USoundBase>> DefaultBoltSounds;

	UPROPERTY(EditAnywhere, Config, Category = "Weapons")
	TSoftObjectPtr<USoundAttenuation> BoltAttenuation;

	UPROPERTY(EditAnywhere, Config, Category = "Impacts")
	TArray<TSoftObjectPtr<USoundBase>> DefaultBulletImpactSounds;

	UPROPERTY(EditAnywhere, Config, Category = "Impacts")
	TArray<TSoftObjectPtr<USoundBase>> CharacterBulletImpactSounds;

	UPROPERTY(EditAnywhere, Config, Category = "Impacts")
	TMap<TEnumAsByte<EPhysicalSurface>, FBTZSoundVariantList> BulletImpactBySurface;

	UPROPERTY(EditAnywhere, Config, Category = "Impacts")
	TSoftObjectPtr<USoundAttenuation> BulletImpactAttenuation;

	UPROPERTY(EditAnywhere, Config, Category = "Shop")
	TArray<TSoftObjectPtr<USoundBase>> ShopOpenSounds;

	UPROPERTY(EditAnywhere, Config, Category = "Shop")
	TArray<TSoftObjectPtr<USoundBase>> ShopCloseSounds;

	UPROPERTY(EditAnywhere, Config, Category = "Shop")
	TArray<TSoftObjectPtr<USoundBase>> ShopBuySounds;

	UPROPERTY(EditAnywhere, Config, Category = "Shop")
	TArray<TSoftObjectPtr<USoundBase>> ShopSellSounds;

	UPROPERTY(EditAnywhere, Config, Category = "Shop")
	TArray<TSoftObjectPtr<USoundBase>> ShopBarterSounds;

	/** Music volume multiplier while pause menu is open. */
	UPROPERTY(EditAnywhere, Config, Category = "Music", meta = (ClampMin = "0", ClampMax = "1"))
	float PauseMenuMusicDuckMultiplier = 0.35f;
};
