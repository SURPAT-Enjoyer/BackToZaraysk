#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BackToZaraysk/Time/BTZTimeTypes.h"
#include "BTZGameState.generated.h"

UCLASS()
class BACKTOZARAYSK_API ABTZGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	ABTZGameState();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// --- Narrative ---

	UFUNCTION(BlueprintPure, Category = "Narrative")
	const FBTZDialogueVoteSnapshot& GetDialogueVoteSnapshot() const { return DialogueVoteSnapshot; }

	void AuthoritySetDialogueVoteSnapshot(const FBTZDialogueVoteSnapshot& Snapshot);
	void AuthorityClearDialogueVoteSnapshot();

	UFUNCTION(BlueprintPure, Category = "Narrative")
	const FBTZNarrativeReplicatedSnapshot& GetNarrativeSnapshot() const { return NarrativeSnapshot; }

	void AuthoritySetNarrativeSnapshot(const FBTZNarrativeReplicatedSnapshot& Snapshot);

	// --- World clock ---

	/** Эффективное игровое время (сек), с клиентской экстраполяцией. */
	UFUNCTION(BlueprintPure, Category = "BTZ|Time")
	float GetEffectiveWorldTimeSeconds() const;

	UFUNCTION(BlueprintPure, Category = "BTZ|Time")
	float GetDayLengthSec() const;

	UFUNCTION(BlueprintPure, Category = "BTZ|Time")
	float GetHourOfDay() const;

	UFUNCTION(BlueprintPure, Category = "BTZ|Time")
	float GetDayFraction() const;

	UFUNCTION(BlueprintPure, Category = "BTZ|Time")
	int32 GetDayIndex() const;

	UFUNCTION(BlueprintPure, Category = "BTZ|Time")
	EBTZDayPhase GetDayPhase() const;

	UFUNCTION(BlueprintPure, Category = "BTZ|Time")
	float GetTimeScale() const { return TimeScale; }

	void AuthoritySetTimeScale(float NewScale);
	void AuthoritySetHourOfDay(float Hour);
	void AuthoritySetWorldTimeSeconds(float NewWorldTimeSeconds);

	/** Advances WorldTimeSeconds (authority). Used by GameState tick and TimeSubsystem. */
	void AuthorityAdvanceWorldClock(float DeltaSeconds);

	/** Зеркало из UBTZTimeSubsystem без ForceNetUpdate каждый кадр. */
	void AuthorityMirrorClockFromSubsystem(float InWorldTimeSeconds, float InTimeScale, float DeltaSeconds);

protected:
	UPROPERTY(ReplicatedUsing = OnRep_DialogueVoteSnapshot)
	FBTZDialogueVoteSnapshot DialogueVoteSnapshot;

	UPROPERTY(ReplicatedUsing = OnRep_NarrativeSnapshot)
	FBTZNarrativeReplicatedSnapshot NarrativeSnapshot;

	/** Накопленные игровые секунды с эпохи 0 (authority пишет; клиенты экстраполируют). */
	UPROPERTY(ReplicatedUsing = OnRep_WorldTimeSeconds)
	float WorldTimeSeconds = 0.f;

	UPROPERTY(Replicated)
	float TimeScale = 1.f;

	UPROPERTY(Replicated)
	bool bWorldClockInitialized = false;

	float ClientRecvWorldTimeSeconds = 0.f;
	float ClientRecvRealTimeSeconds = 0.f;
	float AuthorityRepAccumulator = 0.f;

	UFUNCTION()
	void OnRep_DialogueVoteSnapshot();

	UFUNCTION()
	void OnRep_NarrativeSnapshot();

	UFUNCTION()
	void OnRep_WorldTimeSeconds();

	bool ShouldTickWorldClock() const;
	void AuthorityInitializeWorldClockIfNeeded();
};
