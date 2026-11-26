// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "BTZBaseCharMovementComponent.generated.h"


/**
 * 
 */
UCLASS()
class BACKTOZARAYSK_API UBTZBaseCharMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	FORCEINLINE bool IsSprinting() { return bIsSprinting; }
	FORCEINLINE bool IsOutOfStamina() const { return bIsOutOfStamina; }
	bool IsProning();
	bool bIsProning = false;

	// Swim capsule resize (uses prone capsule dimensions, but does NOT enable prone movement state)
	UFUNCTION(BlueprintCallable, Category="Character|Movement|Swimming")
	void EnterSwimmingCapsule();
	UFUNCTION(BlueprintCallable, Category="Character|Movement|Swimming")
	void ExitSwimmingCapsule();
	UFUNCTION(BlueprintCallable, Category="Character|Movement|Swimming")
	bool IsSwimmingCapsuleActive() const { return bSwimmingCapsuleActive; }

	virtual float GetMaxSpeed() const override;
	virtual bool CanAttemptJump() const override;
	void StartSprint();
	void StopSprint();
	void SetIsOutOfStamina(bool bIsOutOfStamina_In);
	virtual void Prone();
	virtual void UnProne();
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Обновить MaxAcceleration / торможение / трение по режиму (ходьба vs спринт). Вызывать при смене спринта и стамины. */
	void RefreshGroundMovementInertia();

	virtual void Crouch(bool bClientSimulation) override;
	virtual void UnCrouch(bool bClientSimulation) override;
	FCollisionShape GetCollisionShape();
	FCollisionShape StandingCapsuleShape;


	UPROPERTY(Transient, DuplicateTransient)
	TObjectPtr<ACharacter> BTZCharacterOwner;

	//void OnProne();
	//void OnUnProne();
	UPROPERTY(EditAnywhere, BlueprintreadWrite, Category = "Character|Movement|Prone")
	float ProneCapsuleRadius = 30.0f;
	UPROPERTY(EditAnywhere, BlueprintreadWrite, Category = "Character|Movement|Prone")
	float ProneCapsuleHalfHeight = 30.0f;
	UPROPERTY(EditAnywhere, BlueprintreadWrite, Category = "Character|Capsule cache")
	float DefaultCapsuleRadius;
	UPROPERTY(EditAnywhere, BlueprintreadWrite, Category = "Character|Capsule cache")
	float DefaultCapsuleHalfHeight;


protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character movement: sprint", meta = (ClampMin = 0.0f, UIMin = 0.0f))
	float SprintSpeed = 840.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character movement: out of stamina", meta = (ClampMin = 0.0f, UIMin = 0.0f))
	float TiredSpeed = 100.0f;
	UPROPERTY(EditAnywhere, BlueprintreadWrite, Category = "Character|Movement")
	float RunSpeed = 560.0f;

	// Directional speed multipliers for regular locomotion (run/sprint).
	// Forward (including slight diagonals) is typically faster than strafe/back.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character|Movement|Speed", meta=(ClampMin="0.0", UIMin="0.0"))
	float ForwardMoveSpeedMultiplier = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character|Movement|Speed", meta=(ClampMin="0.0", UIMin="0.0"))
	float StrafeBackMoveSpeedMultiplier = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character movement|Prone", meta = (ClampMin = 0.0f, UIMin = 0.0f))
	float ProneSpeed = 100.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character movement|Crouch", meta = (ClampMin = 0.0f, UIMin = 0.0f))
	float CrouchSpeed = 125.0f;

	// --- Инерция на земле (кооп PvE): тюнинг UCharacterMovementComponent без кастомной физики капсулы ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Movement|Inertia", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float WalkMaxAcceleration = 1120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Movement|Inertia", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float WalkBrakingDecelerationWalking = 350.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Movement|Inertia", meta = (ClampMin = "0.1", UIMin = "0.1"))
	float WalkGroundFriction = 1.75f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Movement|Inertia", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float SprintMaxAcceleration = 1840.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Movement|Inertia", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float SprintBrakingDecelerationWalking = 500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character|Movement|Inertia", meta = (ClampMin = "0.1", UIMin = "0.1"))
	float SprintGroundFriction = 2.125f;

	// Removed camera spring arm reference from movement component to avoid null access and coupling

	//UPROPERTY(Transient, DuplicateTransient)
	//TObjectPtr<ABTZBaseCharacter> CharacterOwner;
	
private:
	bool bIsOutOfStamina;
	bool bIsSprinting;

	bool bSwimmingCapsuleActive = false;
	float SwimmingMeshAppliedLift = 0.0f;

    // Extra mesh vertical offset (added on top of capsule half-height delta) for prone
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character movement|Prone", meta = (AllowPrivateAccess = "true"))
    float ProneMeshExtraZOffset = 2.0f;

    // Amount of Z lift applied to mesh when entering prone (to undo on exit)
    float ProneMeshAppliedLift = 0.0f;

	// Принудительное “блокирование” движения в prone при ударе о вертикальные поверхности.
	// Не отменяет prone (состояние остаётся), но гасит Acceleration/Velocity по XY.
	UPROPERTY(EditAnywhere, Category="Character|Movement|Prone|Collision")
	float ProneBlockVerticalSurfaceNormalZAbsMax = 0.25f;

	// На сколько вперёд (см) делаем sweep-сверку на вертикальную поверхность.
	UPROPERTY(EditAnywhere, Category="Character|Movement|Prone|Collision")
	float ProneBlockVerticalSurfaceTraceDistance = 30.0f;

	// Радиус сферы для sweep берётся из bounds меша: max(X,Y) * Mult.
	UPROPERTY(EditAnywhere, Category="Character|Movement|Prone|Collision")
	float ProneBlockVerticalSurfaceSphereRadiusMult = 1.0f;

	// Как часто (в секундах) выполнять sweep, чтобы не грузить CPU.
	UPROPERTY(EditAnywhere, Category="Character|Movement|Prone|Collision")
	float ProneBlockVerticalSurfaceCheckInterval = 0.05f;

	float ProneBlockVerticalSurfaceAccum = 0.0f;

	// Если включено, в prone делаем post-move overlap-тест объёма меша с WorldStatic
	// (кроме Landscape) и откатываем позицию назад по XY.
	UPROPERTY(EditAnywhere, Category="Character|Movement|Prone|Collision")
	bool bProneBlockOnMeshOverlap = true;

	// На сколько процентов расширять AABB меша для overlap-теста (страховка от дрожания).
	UPROPERTY(EditAnywhere, Category="Character|Movement|Prone|Collision", meta=(ClampMin="1.0", UIMin="1.0"))
	float ProneMeshOverlapInflateMult = 1.05f;

	// Более надёжный вариант: в prone, после хода, проверяем блокирующее пересечение
	// "виртуальной" капсулы стоя (по DefaultCapsuleHalfHeight) и откатываем XY.
	UPROPERTY(EditAnywhere, Category="Character|Movement|Prone|Collision")
	bool bProneBlockUsingStandingCapsuleOverlap = true;

	// Вынос центра проверочной капсулы вперёд по направлению движения:
	// offset = DefaultCapsuleHalfHeight * Factor.
	UPROPERTY(EditAnywhere, Category="Character|Movement|Prone|Collision", meta=(ClampMin="0.0", UIMin="0.0"))
	float ProneForwardProbeStandingHalfHeightFactor = 1.0f;

    // Extra mesh vertical offset for crouch
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character movement|Crouch", meta = (AllowPrivateAccess = "true"))
    float CrouchMeshExtraZOffset = 0.0f;

    // Amount of Z lift applied to mesh when entering crouch (to undo on exit)
    float CrouchMeshAppliedLift = 0.0f;
	
};
