#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BackToZaraysk/Ballistics/BallisticsAtmosphere.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "BTZDebugBulletFlight.generated.h"

/**
 * Server-authoritative debug projectile that:
 * - simulates drag + gravity using ammo shot params and atmosphere
 * - line-traces for first contact
 * - draws thin trace polyline + green impact sphere
 * - draws a moving red "bullet" sphere along the simulated points
 */
UCLASS()
class BACKTOZARAYSK_API ABTZDebugBulletFlight : public AActor
{
	GENERATED_BODY()

public:
	ABTZDebugBulletFlight();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server-side init. Also safe to call right after SpawnActor (before/after BeginPlay). */
	void InitFromShotServer(
		const FVector& InStartCm,
		const FVector& InDirWorldUnit,
		const float InSpeedMps,
		const FShotAmmoProperties& InShot,
		const float InTwistRateMmPerTurn,
		const FBallisticsAtmosphere& InAtmosphere,
		const ECollisionChannel InTraceChannel,
		const AActor* InIgnoreActor);

protected:
	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot")
	FVector StartCm = FVector::ZeroVector;

	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot")
	FVector DirWorldUnit = FVector::ForwardVector;

	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot")
	float SpeedMps = 0.f;

	/** Damage to characters (human). Armor/melee/explosion will extend later. */
	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot")
	float DamageHuman = 0.f;

	// Medical effect chances (from shot ammo snapshot).
	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot|Medical")
	float BleedingChance = 0.f;

	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot|Medical")
	float FractureChance = 0.f;

	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot|Medical")
	float ContusionChance = 0.f;

	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot")
	float BallisticCoefficient = 0.f;

	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot")
	EBallisticModel BallisticModel = EBallisticModel::G7;

	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot")
	float BulletDiameterMm = 0.f;

	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot")
	float BulletLengthMm = 0.f;

	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot")
	float BulletWeightKg = 0.f;

	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot")
	float MagnusCoef = 0.f;

	/** Weapon twist rate, mm per turn (twist rate). */
	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot")
	float TwistRateMmPerTurn = 0.f;

	// Ricochet parameters (from shot ammo snapshot).
	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot")
	float RicochetChance = 0.f;

	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot")
	float RicochetMinAngleDeg = 0.f;

	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot")
	float RicochetMaxAngleDeg = 0.f;

	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot")
	float RicochetEnergyLoss = 0.f;

	// Penetration parameters (from shot ammo snapshot).
	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot")
	float PenetrationMmRHA = 0.f;

	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot")
	float PenetrationEnergyLossPerCm = 0.f;

	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Shot")
	FBallisticsAtmosphere Atmosphere;

	UPROPERTY(ReplicatedUsing=OnRep_Trajectory, VisibleInstanceOnly, Category="Trajectory")
	TArray<FVector_NetQuantize10> TrajectoryPointsCm;

	UPROPERTY(ReplicatedUsing=OnRep_Trajectory, VisibleInstanceOnly, Category="Trajectory")
	TArray<FVector_NetQuantize10> ImpactPointsCm;

	UPROPERTY(ReplicatedUsing=OnRep_Trajectory, VisibleInstanceOnly, Category="Trajectory")
	TArray<uint8> ImpactSurfaceTypes;

	UPROPERTY(ReplicatedUsing=OnRep_Trajectory, VisibleInstanceOnly, Category="Trajectory")
	TArray<uint8> ImpactOnCharacterFlags;

	// Debug per-impact gating for ricochet.
	UPROPERTY(ReplicatedUsing=OnRep_Trajectory, VisibleInstanceOnly, Category="Trajectory")
	TArray<float> RicochetIncidenceDegs;

	UPROPERTY(ReplicatedUsing=OnRep_Trajectory, VisibleInstanceOnly, Category="Trajectory")
	TArray<uint8> bRicochetAccepted;

	UPROPERTY(EditDefaultsOnly, Category="Debug")
	float BulletRadiusCm = 6.f;

	UPROPERTY(EditDefaultsOnly, Category="Debug")
	float ImpactSphereRadiusCm = 12.f;

	UPROPERTY(EditDefaultsOnly, Category="Debug")
	float TraceLineThickness = 0.5f;

	UPROPERTY(EditDefaultsOnly, Category="Debug")
	float DebugLifeTimeSeconds = 0.12f;

private:
	static constexpr float SimStepDtSeconds = 1.f / 200.f; // 0.005s, good compromise for trace precision
	static constexpr float MaxSimTimeSeconds = 2.5f;
	static constexpr float GravityMps2 = 9.81f;

	// For local playback.
	bool bBegunPlay = false;
	bool bHasShotParams = false;
	bool bTraceDrawn = false;
	bool bImpactDrawn = false;

	float ElapsedSeconds = 0.f;

	UPROPERTY(Replicated)
	uint8 bTrajectoryReady = 0;

	UPROPERTY()
	TObjectPtr<AActor> IgnoreActor;

	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Debug")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Visibility;

	UFUNCTION()
	void OnRep_Trajectory();

	void TrySimulateServerIfReady();
	void SimulateServer();

	void DrawArtifactsIfNeeded();
	void DrawTraceLine();
	void DrawImpactSpheres();
	void PlayNewImpactSounds();

	int32 LastPlayedImpactSoundCount = 0;
};

