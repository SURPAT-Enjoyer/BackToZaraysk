#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Info.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BTZNarrativeNetState.generated.h"

/**
 * Always-replicated journal snapshot for clients.
 * Works even when World GameState is not ABTZGameState (e.g. GM_PlayerGameMode → Engine.GameMode).
 */
UCLASS()
class BACKTOZARAYSK_API ABTZNarrativeNetState : public AInfo
{
	GENERATED_BODY()

public:
	ABTZNarrativeNetState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Narrative")
	const FBTZNarrativeReplicatedSnapshot& GetNarrativeSnapshot() const { return NarrativeSnapshot; }

	void AuthoritySetNarrativeSnapshot(const FBTZNarrativeReplicatedSnapshot& Snapshot);

protected:
	UPROPERTY(ReplicatedUsing = OnRep_NarrativeSnapshot)
	FBTZNarrativeReplicatedSnapshot NarrativeSnapshot;

	UFUNCTION()
	void OnRep_NarrativeSnapshot();
};
