#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BackToZaraysk/AI/Behavior/BTZBotBehaviorTypes.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BTZBotMindComponent.generated.h"

/** Высокоуровневое состояние "ума" бота (пока заглушки). */
UENUM(BlueprintType)
enum class EBTZBotMindState : uint8
{
	Combat UMETA(DisplayName="Combat"),
	Rest UMETA(DisplayName="Rest"),
	Panic UMETA(DisplayName="Panic"),
	SearchEnemy UMETA(DisplayName="SearchEnemy"),
	Patrol UMETA(DisplayName="Patrol"),
	Work UMETA(DisplayName="Work"),
	Migration UMETA(DisplayName="Migration")
};

/** Факторы среды/ситуации, из которых будет вычисляться новое состояние (пока заглушки). */
USTRUCT(BlueprintType)
struct FBTZBotMindFactors
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Mind")
	float Threat = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Mind")
	float Fatigue = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Mind")
	float Fear = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Mind")
	float Hunger = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Mind")
	float Curiosity = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Mind")
	float EnemySearchNeed = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Mind")
	float WorkNeed = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Mind")
	float MigrationNeed = 0.f;
};

/**
 * Общий компонент "состояние ума" для любых ботов.
 * Пока заглушка: хранит MindState и пересчитывает его по факторам с заданным интервалом.
 */
UCLASS(ClassGroup=(AI), meta=(BlueprintSpawnableComponent))
class BACKTOZARAYSK_API UBTZBotMindComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBTZBotMindComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category="AI|Mind")
	EBTZBotMindState GetMindState() const { return MindState; }

	UFUNCTION(BlueprintCallable, Category="AI|Mind")
	const FBTZBotMindFactors& GetLastMindFactors() const { return LastMindFactors; }

	/** Принудительно выставить состояние (например, от сценариев). */
	UFUNCTION(BlueprintCallable, Category="AI|Mind")
	void SetMindState(const EBTZBotMindState NewState) { MindState = NewState; }

	/** Разрешён ли подбор лута в этом mind-state (Combat/Rest — нет). */
	UFUNCTION(BlueprintPure, Category="AI|Mind")
	static bool AllowsLootingForMindState(EBTZBotMindState InMindState);

	UFUNCTION(BlueprintPure, Category="AI|Mind")
	bool AllowsLooting() const { return AllowsLootingForMindState(MindState); }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Mind", meta=(ClampMin="0.05", UIMin="0.05"))
	float MindUpdateInterval = 0.5f;

	void ApplyBehaviorArchetype(const FBTZBotBehaviorMindTuning& InMindTuning, const FBTZBotDriveProfile& InDrive);

	UPROPERTY(Transient)
	FBTZBotBehaviorMindTuning MindTuning;

	UPROPERTY(Transient)
	FBTZBotDriveProfile BehaviorDriveProfile;

	bool bBehaviorTuningApplied = false;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="AI|Mind")
	EBTZBotMindState MindState = EBTZBotMindState::Rest;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="AI|Mind")
	FBTZBotMindFactors LastMindFactors;

	float MindUpdateAccum = 0.f;

	/** Собрать факторы из окружения (пока заглушка). */
	virtual FBTZBotMindFactors GatherMindFactors() const;

	/** Выбрать состояние по "взвешенной сумме факторов" (пока заглушка). */
	virtual EBTZBotMindState DecideMindStateFromFactors(const FBTZBotMindFactors& Factors) const;

	void UpdateMindState(float DeltaSeconds);
};

