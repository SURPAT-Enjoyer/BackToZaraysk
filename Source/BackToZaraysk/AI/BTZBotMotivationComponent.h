#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BackToZaraysk/AI/Behavior/BTZBotBehaviorTypes.h"
#include "BTZBotMotivationComponent.generated.h"

UENUM(BlueprintType)
enum class EBTZBotLongTermGoal : uint8
{
	None UMETA(DisplayName="None"),
	Money UMETA(DisplayName="Money"),
	RevealZone UMETA(DisplayName="RevealZone"),
	Migration UMETA(DisplayName="Migration"),
	Trade UMETA(DisplayName="Trade"),
	KillTarget UMETA(DisplayName="KillTarget"),
	Survive UMETA(DisplayName="Survive"),
};

USTRUCT(BlueprintType)
struct FBTZBotDriveProfile
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Motivation", meta=(ClampMin="0.0"))
	float Greed = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Motivation", meta=(ClampMin="0.0"))
	float Curiosity = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Motivation", meta=(ClampMin="0.0"))
	float Aggression = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Motivation", meta=(ClampMin="0.0"))
	float Caution = 0.3f;
};

/**
 * Долгосрочная мотивация бота (пока упрощённая логика).
 * Позже SmartTerrain/POI будут влиять на выбор цели, но сейчас это заглушка с Heuristic'ами.
 */
UCLASS(ClassGroup=(AI), meta=(BlueprintSpawnableComponent))
class BACKTOZARAYSK_API UBTZBotMotivationComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBTZBotMotivationComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category="AI|Motivation")
	EBTZBotLongTermGoal GetLongTermGoal() const { return LongTermGoal; }

	UFUNCTION(BlueprintCallable, Category="AI|Motivation")
	const FBTZBotDriveProfile& GetDriveProfile() const { return DriveProfile; }

	/** Применить архетип (drive + веса целей + выбор LongTermGoal). */
	void ApplyBehaviorArchetype(const FBTZBotDriveProfile& InDrive, const FBTZBotBehaviorGoalWeights& Weights, int32 Seed);

	/** Множители от численности сквада (поверх архетипа). */
	void ApplySquadStrengthModifiers(float AggressionMultiplier, float CautionDivisor);

	/** Цель сквада от лидера (не меняет SpawnLongTermGoal). */
	void ApplySquadLongTermGoal(EBTZBotLongTermGoal SquadGoal);

	/** Цель, выбранная при спавне из архетипа (личная, для будущего лидерства). */
	UFUNCTION(BlueprintPure, Category = "AI|Motivation")
	EBTZBotLongTermGoal GetSpawnLongTermGoal() const { return SpawnLongTermGoal; }

	/** Выбирается 1 раз при спавне и больше не меняется. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Motivation")
	bool bGoalLockedAfterSpawn = true;

protected:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Motivation")
	FBTZBotDriveProfile DriveProfile;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="AI|Motivation")
	EBTZBotLongTermGoal LongTermGoal = EBTZBotLongTermGoal::None;

	/** Цель при первом выборе из архетипа; не перезаписывается сквадом. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="AI|Motivation")
	EBTZBotLongTermGoal SpawnLongTermGoal = EBTZBotLongTermGoal::None;

	UPROPERTY(Transient)
	bool bSpawnLongTermGoalCaptured = false;

	UPROPERTY(Transient)
	FBTZBotBehaviorGoalWeights GoalWeights;

	UPROPERTY(Transient)
	FBTZBotDriveProfile ArchetypeDriveProfile;

	UPROPERTY(Transient)
	bool bHasArchetypeDriveSnapshot = false;

	float GoalUpdateAccum = 0.f;

	void UpdateLongTermGoal(float DeltaSeconds);
	EBTZBotLongTermGoal ChooseLongTermGoal() const;
	EBTZBotLongTermGoal ChooseGoalFromWeights(int32 Seed) const;
};

