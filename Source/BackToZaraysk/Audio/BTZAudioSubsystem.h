#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Audio/BTZAudioTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BTZAudioSubsystem.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundBase;

UCLASS()
class BACKTOZARAYSK_API UBTZAudioSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UBTZAudioSubsystem* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	void ApplyVolumes(const FBTZAudioVolumeSettings& Volumes);
	const FBTZAudioVolumeSettings& GetAppliedVolumes() const { return AppliedVolumes; }

	void PlayUIClick(UObject* WorldContextObject);
	void PlayInventoryOpen(UObject* WorldContextObject);
	void PlayInventoryClose(UObject* WorldContextObject);
	void PlayShopOpen(UObject* WorldContextObject);
	void PlayShopClose(UObject* WorldContextObject);
	void PlayShopBuy(UObject* WorldContextObject);
	void PlayShopSell(UObject* WorldContextObject);
	void PlayShopBarter(UObject* WorldContextObject);
	void PlayDialogue2D(UObject* WorldContextObject, USoundBase* Sound);
	void PlaySound2DForBus(
		UObject* WorldContextObject,
		USoundBase* Sound,
		EBTZAudioBus Bus,
		float VolumeMultiplier = 1.f);
	void PlaySFX2D(UObject* WorldContextObject, USoundBase* Sound, float VolumeMultiplier = 1.f);
	void PlaySFXAtLocation(
		UObject* WorldContextObject,
		USoundBase* Sound,
		const FVector& Location,
		float VolumeMultiplier = 1.f,
		USoundAttenuation* AttenuationSettings = nullptr);

	void StopActiveDialogueVoice();

	void PlayMusic2D(UObject* WorldContextObject, USoundBase* Sound, bool bLoop = true);
	void PlayAmbient2D(UObject* WorldContextObject, USoundBase* Sound, bool bLoop = true);
	void StopMusic();
	void StopAmbient();
	void SetMusicDuckMultiplier(float Multiplier01);

private:
	void ApplySoundMixIfAvailable(UWorld* World);
	void RefreshLoopingComponentVolumes();
	UWorld* ResolveWorld(UObject* WorldContextObject) const;
	float GetPlaybackVolume(EBTZAudioBus Bus, float ExtraMultiplier = 1.f) const;
	void PlayConfiguredSound(
		UObject* WorldContextObject,
		const TArray<TSoftObjectPtr<USoundBase>>& Sounds,
		EBTZAudioBus Bus,
		float ExtraMultiplier = 1.f);

	UPROPERTY()
	FBTZAudioVolumeSettings AppliedVolumes;

	UPROPERTY()
	TObjectPtr<UAudioComponent> ActiveDialogueVoiceComponent = nullptr;

	UPROPERTY()
	TObjectPtr<UAudioComponent> ActiveMusicComponent = nullptr;

	UPROPERTY()
	TObjectPtr<UAudioComponent> ActiveAmbientComponent = nullptr;

	float MusicDuckMultiplier = 1.f;
	bool bSoundMixPushed = false;
};
