// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "BackToZarayskGameModeBase.generated.h"

/**
 * 
 */
UCLASS()
class BACKTOZARAYSK_API ABackToZarayskGameModeBase : public AGameModeBase
{
	GENERATED_BODY()
public:
	ABackToZarayskGameModeBase();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartPlay() override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void HandleSeamlessTravelPlayer(AController*& C) override;
	virtual void RestartPlayer(AController* NewPlayer) override;

private:
	static void ClearMenuSpectatorState(APlayerController* PlayerController);
	void FinalizeTravelingPlayer(APlayerController* PlayerController);
	bool TryResolvePendingTravelSpawnTransform(FTransform& OutTransform) const;
	void ApplyTravelSpawnToPawn(APawn* Pawn) const;
	void EnsureBTZOutdoorAtmosphere();
};
