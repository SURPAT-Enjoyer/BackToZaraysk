#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "BTZTravelArrivalSubsystem.generated.h"

/**
 * Applies pending TravelSpawnZone placement after map load.
 * Needed because GM_PlayerGameMode is Engine GameMode, not ABackToZarayskGameModeBase,
 * so GameMode RestartPlayer overrides never run on Gym/Demo.
 */
UCLASS()
class BACKTOZARAYSK_API UBTZTravelArrivalSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void ScheduleArrivalAttempts();
	void RequestNextArrivalAttempt();
	bool TryApplyPendingTravelSpawns();

	FTimerHandle ArrivalRetryHandle;
	int32 ArrivalAttemptIndex = 0;
};
