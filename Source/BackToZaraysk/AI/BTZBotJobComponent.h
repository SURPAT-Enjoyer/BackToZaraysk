#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BTZBotJobComponent.generated.h"

class UBTZBotMindComponent;

UENUM(BlueprintType)
enum class EBTZBotJobType : uint8
{
	None UMETA(DisplayName="None"),
	RestIdle UMETA(DisplayName="RestIdle"),
	CombatEngage UMETA(DisplayName="CombatEngage"),
	CombatSearch UMETA(DisplayName="CombatSearch"),
	LootWorld UMETA(DisplayName="LootWorld"),
	PatrolIdle UMETA(DisplayName="PatrolIdle")
};

USTRUCT(BlueprintType)
struct FBTZBotJob
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="AI|Job")
	EBTZBotJobType Type = EBTZBotJobType::None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="AI|Job")
	TWeakObjectPtr<AActor> TargetActor;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="AI|Job")
	FVector TargetLocation = FVector::ZeroVector;
};

/**
 * Goal/Job слой между MindState и low-level (Idle/Follow/Search/Loot).
 * Пока заглушка: выбирает job на основе MindState и текущей перцепции/контекста.
 * Следующий шаг: SmartTerrain будет поставщиком job'ов.
 */
UCLASS(ClassGroup=(AI), meta=(BlueprintSpawnableComponent))
class BACKTOZARAYSK_API UBTZBotJobComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBTZBotJobComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category="AI|Job")
	const FBTZBotJob& GetCurrentJob() const { return CurrentJob; }

	/** Разрешён ли лут при текущем job (например, Rest/Combat — нет). */
	UFUNCTION(BlueprintPure, Category="AI|Job")
	bool AllowsLooting() const;

	/** Немедленно пересчитать job (после смены точки патруля и т.п.). */
	void AuthorityRefreshJobNow();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Job", meta=(ClampMin="0.05", UIMin="0.05"))
	float JobUpdateInterval = 0.5f;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="AI|Job")
	FBTZBotJob CurrentJob;

	float JobUpdateAccum = 0.f;
	bool bWasHighPriorityJobInterrupt = false;

	void UpdateJob(float DeltaSeconds);
	FBTZBotJob ChooseJob() const;
};

