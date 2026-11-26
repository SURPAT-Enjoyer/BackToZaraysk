#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "BTZOutdoorDayNightSubsystem.generated.h"

class ABTZOutdoorAtmosphere;

/**
 * Гарантирует спавн ABTZOutdoorAtmosphere и цикл суток в любом PIE/Game мире,
 * даже если Blueprint GameMode не вызывает ABackToZarayskGameModeBase::StartPlay.
 */
UCLASS()
class BACKTOZARAYSK_API UBTZOutdoorDayNightSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	bool IsMapExcluded() const;
	bool ShouldRun() const;
	ABTZOutdoorAtmosphere* EnsureAtmosphere();
	void DrawDebug(float Hour) const;

	float UpdateAccumulator = 0.f;
	float DebugLogAccumulator = 0.f;
	bool bLoggedBoot = false;
	bool bAtmosphereInitialized = false;

	UPROPERTY()
	TObjectPtr<ABTZOutdoorAtmosphere> CachedAtmosphere = nullptr;
};
