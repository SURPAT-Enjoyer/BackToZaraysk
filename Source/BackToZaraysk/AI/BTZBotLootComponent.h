#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BTZBotLootTypes.h"
#include "BTZBotLootComponent.generated.h"

class APickupBase;
class ABTZBaseCharacter;
class AContainerBase;

/**
 * Серверный сканер лута: пикапы, трупы, контейнеры.
 * AI-контроллер читает GetBestLootTarget().
 */
UCLASS(ClassGroup = (AI), meta = (BlueprintSpawnableComponent))
class BACKTOZARAYSK_API UBTZBotLootComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBTZBotLootComponent();

	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot|Scan", meta = (ClampMin = "100", UIMin = "100"))
	float LootScanRadius = 1500.f;

	/** Пауза после неудачного подбора с земли (сек). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot|Scan", meta = (ClampMin = "0.25", UIMin = "0.25"))
	float WorldPickupRetryBlockSeconds = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot|Scan", meta = (ClampMin = "0.1", UIMin = "0.1"))
	float ScanInterval = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot|Scan")
	bool bEnableScan = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot|Scan")
	bool bScanWorldPickups = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot|Scan")
	bool bScanCorpses = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot|Scan")
	bool bScanContainers = true;

	/** Два пикапа на почти одинаковой дистанции (см): выше типовой приоритет (оружие > рюкзак > …). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot|Scan", meta = (ClampMin = "5", UIMin = "5"))
	float PickupSameDistanceTieBreakCm = 50.f;

	/** Сортировка пикапов: учитывать горизонтальную дистанцию (удобнее на платформах). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot|Scan")
	bool bUseHorizontalDistanceForPickups = true;

	UFUNCTION(BlueprintCallable, Category = "Loot|Scan")
	APickupBase* GetNearestPickup() const { return NearestPickup.Get(); }

	UFUNCTION(BlueprintCallable, Category = "Loot|Scan")
	ABTZBaseCharacter* GetNearestCorpse() const { return NearestCorpse.Get(); }

	UFUNCTION(BlueprintCallable, Category = "Loot|Scan")
	AContainerBase* GetNearestContainer() const { return NearestContainer.Get(); }

	/** Приоритет: пикап → труп → контейнер. */
	UFUNCTION(BlueprintCallable, Category = "Loot|Scan")
	FBTZBotLootTarget GetBestLootTarget() const;

	UFUNCTION(BlueprintCallable, Category = "Loot|Scan")
	void ClearAllTargets();

	UFUNCTION(BlueprintCallable, Category = "Loot|Scan")
	void ClearLootTarget();

	UFUNCTION(BlueprintCallable, Category = "Loot|Scan")
	bool ScanNow();

	UFUNCTION(BlueprintCallable, Category = "Loot|Scan")
	static FVector GetPickupWorldLocation(const APickupBase* Pickup);

	UFUNCTION(BlueprintCallable, Category = "Loot|Scan")
	static bool IsWorldPickupEligibleForBot(const APickupBase* Pickup);

	/** Не пытаться лутать этот актор (сек). При полном инвентаре / неудачном подборе. */
	UFUNCTION(BlueprintCallable, Category = "Loot|Scan")
	void BlockLootActor(AActor* Actor, float BlockDurationSeconds = 60.f);

	UFUNCTION(BlueprintCallable, Category = "Loot|Scan")
	bool IsLootActorBlocked(const AActor* Actor) const;

	/** Сервер: прекратить периодический скан (смерть бота). */
	void AuthorityStopScan();

protected:
	UPROPERTY(Transient)
	TWeakObjectPtr<APickupBase> NearestPickup;

	UPROPERTY(Transient)
	TWeakObjectPtr<ABTZBaseCharacter> NearestCorpse;

	UPROPERTY(Transient)
	TWeakObjectPtr<AContainerBase> NearestContainer;

	FTimerHandle ScanTimerHandle;

	/** World time (сек), до которого актор в чёрном списке лута. */
	TMap<TWeakObjectPtr<AActor>, double> BlockedLootActorsUntilTime;

	void OnScanTimer();
	void PruneExpiredLootBlocks();
};
