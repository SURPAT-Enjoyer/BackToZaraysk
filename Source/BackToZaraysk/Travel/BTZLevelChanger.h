#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BTZLevelChanger.generated.h"

class APlayerController;
class UArrowComponent;
class UBillboardComponent;
class UBoxComponent;
class USceneComponent;
class UWorld;

UCLASS(Blueprintable)
class BACKTOZARAYSK_API ABTZLevelChanger : public AActor
{
	GENERATED_BODY()

public:
	ABTZLevelChanger();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Resolved `TargetMapId` (позволяет находить нужный LevelChanger для ботов). */
	UFUNCTION(BlueprintPure, Category = "Travel")
	FName GetResolvedTargetMapId() const { return ResolveTargetMapId(); }

	/** Id зоны прибытия на целевой карте (используется Continuum transfer при overlap). */
	UFUNCTION(BlueprintPure, Category = "Travel")
	int32 GetTargetTravelSpawnZoneId() const { return TargetTravelSpawnZoneId; }

	/** Точка, к которой боту имеет смысл двигаться, чтобы гарантированно сделать overlap. */
	UFUNCTION(BlueprintPure, Category = "Travel")
	FVector GetTriggerLocation() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	UFUNCTION()
	void HandleTriggerBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION()
	void HandleTriggerEndOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex);

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_SetTravelCountdown(float RemainingSec);

private:
	void RefreshOccupantsAndTryTravel();
	void CancelPendingTravelCountdown();
	void AuthorityCommitTravel();
	void AuthorityCountdownTick();
	float ResolvePlayerCountdownSec() const;
	bool AreAllPlayersReady(int32& OutReadyPlayers, int32& OutRequiredPlayers) const;
	APlayerController* ResolvePlayerController(AActor* Actor) const;
	bool IsPawnInsideTrigger(const APawn* Pawn) const;
	bool IsPlayerControllerInsideTrigger(const APlayerController* PlayerController) const;

	FString ResolveTargetMapPath() const;
	FName ResolveTargetMapId() const;
	void SyncTargetMapIdFromTargetMap();
	void ConfigureTriggerCollision();
	void AuthorityImportOverlappingPlayers();
	void AuthorityPollOccupants();

	UPROPERTY(VisibleAnywhere, Category = "Travel")
	TObjectPtr<USceneComponent> SceneRoot = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Travel")
	TObjectPtr<UBoxComponent> TriggerVolume = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Travel")
	TObjectPtr<UArrowComponent> FacingArrow = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Travel")
	TObjectPtr<UBillboardComponent> EditorIcon = nullptr;

	/** Target .umap — pick from Content Browser (World assets). */
	UPROPERTY(EditAnywhere, Category = "Travel", meta = (AllowedClasses = "/Script/Engine.World"))
	TSoftObjectPtr<UWorld> TargetMap;

	/**
	 * Stable Continuum MapId for bot/squad transfer.
	 * Leave empty to auto-resolve from TargetMap (global graph, then short name).
	 */
	UPROPERTY(EditAnywhere, Category = "Travel")
	FName TargetMapId = NAME_None;

	UPROPERTY(EditAnywhere, Category = "Travel")
	int32 TargetTravelSpawnZoneId = 0;

	/** Player countdown before travel. If <=0, uses graph TravelCostSec (fallback 5s). */
	UPROPERTY(EditAnywhere, Category = "Travel", meta = (ClampMin = "0.0"))
	float PlayerTravelCountdownSec = 5.f;

	/**
	 * Сколько игровых минут проходит для игрока при этом переходе
	 * (сдвиг мировых часов; 0 = время не прыгает).
	 */
	UPROPERTY(EditAnywhere, Category = "Travel", meta = (ClampMin = "0.0"))
	float TravelTimeAdvanceMinutes = 0.f;

	UPROPERTY(EditAnywhere, Category = "Travel")
	bool bRequireAllPlayersInside = true;

	UPROPERTY(Transient)
	TSet<TWeakObjectPtr<APlayerController>> PlayersInside;

	UPROPERTY(Transient)
	bool bTravelTriggered = false;

	UPROPERTY(Transient)
	bool bCountdownActive = false;

	UPROPERTY(Transient, Replicated)
	float CountdownRemainingSec = 0.f;

	UPROPERTY(Transient)
	float CountdownRepAccumSec = 0.f;

	FTimerHandle OccupantPollTimer;
	FTimerHandle CountdownTickTimer;

	int32 LastLoggedReadyPlayers = -1;
	int32 LastLoggedRequiredPlayers = -1;
};
