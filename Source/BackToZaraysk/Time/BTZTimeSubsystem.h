#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "BackToZaraysk/Time/BTZTimeTypes.h"
#include "BTZTimeSubsystem.generated.h"

/**
 * Канонические игровые часы мира.
 * Не зависят от класса GameState (BP GM часто ставит дефолтный AGameState).
 * При наличии ABTZGameState — зеркалят время туда для репликации/BP.
 */
UCLASS()
class BACKTOZARAYSK_API UBTZTimeSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	static UBTZTimeSubsystem* Get(const UObject* WorldContext);

	float GetDayLengthSec() const;
	float GetWorldTimeSeconds() const { return WorldTimeSeconds; }
	float GetHourOfDay() const;
	float GetDayFraction() const;
	int32 GetDayIndex() const;
	EBTZDayPhase GetDayPhase() const;
	float GetTimeScale() const { return TimeScale; }
	bool IsClockInitialized() const { return bInitialized; }

	/** Ленивая инициализация (можно вызывать из Get*). */
	void EnsureInitialized();

	void SetTimeScale(float NewScale);
	void SetHourOfDay(float Hour);
	void SetWorldTimeSeconds(float NewWorldTimeSeconds);

	/**
	 * Authority: сдвинуть внутриигровое время вперёд на N игровых минут
	 * (относительно DayLengthSec: 24*60 игровых минут = один игровой день).
	 */
	void AdvanceByGameMinutes(float GameMinutes);

private:
	bool ShouldAdvanceClock() const;
	void InitializeClockIfNeeded();
	void SyncToGameStateIfPresent();
	void PersistClockToGameInstance() const;

	float WorldTimeSeconds = 0.f;
	float TimeScale = 1.f;
	bool bInitialized = false;
};
