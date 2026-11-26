#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BTZHealthComponent.generated.h"

UENUM(BlueprintType)
enum class EBTZBodyPart : uint8
{
	Head UMETA(DisplayName="Head"),
	Thorax UMETA(DisplayName="Thorax"),
	Stomach UMETA(DisplayName="Stomach"),
	LeftArm UMETA(DisplayName="Left Arm"),
	RightArm UMETA(DisplayName="Right Arm"),
	LeftLeg UMETA(DisplayName="Left Leg"),
	RightLeg UMETA(DisplayName="Right Leg"),
};

UENUM(BlueprintType)
enum class EBTZMedicalStatus : uint8
{
	BleedingWeak UMETA(DisplayName="Bleeding (Weak)"),
	BleedingStrong UMETA(DisplayName="Bleeding (Strong)"),
	Fracture UMETA(DisplayName="Fracture"),
	Pain UMETA(DisplayName="Pain"),
};

USTRUCT(BlueprintType)
struct FBTZBodyPartHealth
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health", meta=(ClampMin="0.0", UIMin="0.0"))
	float Max = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health", meta=(ClampMin="0.0", UIMin="0.0"))
	float Current = 20.f;
};

USTRUCT(BlueprintType)
struct FBTZCharacterBodyHealth
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health")
	FBTZBodyPartHealth Head;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health")
	FBTZBodyPartHealth Thorax;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health")
	FBTZBodyPartHealth Stomach;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health")
	FBTZBodyPartHealth LeftArm;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health")
	FBTZBodyPartHealth RightArm;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health")
	FBTZBodyPartHealth LeftLeg;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health")
	FBTZBodyPartHealth RightLeg;
};

USTRUCT(BlueprintType)
struct FBTZDamageSpec
{
	GENERATED_BODY()

	/** Base damage to characters (before +-5% random). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage", meta=(ClampMin="0.0", UIMin="0.0"))
	float DamageHuman = 0.f;

	/** Chance to apply bleeding on hit (0..1). Will be split into weak/strong by server rules. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage|Medical", meta=(ClampMin="0.0", ClampMax="1.0", UIMin="0.0", UIMax="1.0"))
	float BleedingChance = 0.f;

	/** Chance to apply fracture on hit (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage|Medical", meta=(ClampMin="0.0", ClampMax="1.0", UIMin="0.0", UIMax="1.0"))
	float FractureChance = 0.f;

	/** Chance to apply pain on hit (0..1). Derived from contusion/blunt effects. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage|Medical", meta=(ClampMin="0.0", ClampMax="1.0", UIMin="0.0", UIMax="1.0"))
	float PainChance = 0.f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FBTZOnHealthChanged);

/**
 * First iteration: replicated per-body-part health. Total health = sum of body parts.
 * Server authoritative; clients receive replicated values.
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class BACKTOZARAYSK_API UBTZHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBTZHealthComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category="Health")
	float GetTotalHealth() const;

	UFUNCTION(BlueprintPure, Category="Health")
	float GetMaxTotalHealth() const;

	UFUNCTION(BlueprintPure, Category="Health")
	const FBTZCharacterBodyHealth& GetBodyHealth() const { return BodyHealth; }

	/** True when passive regen is blocked for this body part due to being reduced to 0 and not yet restored. */
	UFUNCTION(BlueprintPure, Category="Health|Regen")
	bool IsRegenLockedForPart(EBTZBodyPart Part) const;

	/** Convenience: returns only those parts where HP==0 AND regen is locked (used for context menu population). */
	UFUNCTION(BlueprintPure, Category="Health|Regen")
	TArray<EBTZBodyPart> GetLockedZeroParts() const;

	UFUNCTION(BlueprintPure, Category="Health|Medical")
	bool HasMedicalStatus(EBTZMedicalStatus Status) const;

	/** Movement speed multiplier from medical statuses (fracture/pain). */
	UFUNCTION(BlueprintPure, Category="Health|Medical")
	float GetMedicalMovementSpeedMultiplier() const;

	/** Server-only: reset all parts to defaults (20/20). */
	UFUNCTION(BlueprintCallable, Category="Health")
	void AuthorityResetToDefaults();

	/** Server-only: restore each body part to Max * HealthRatio after knockdown revive. */
	UFUNCTION(BlueprintCallable, Category="Health")
	void AuthorityRestoreAfterRevive(float HealthRatio);

	/** Server-only: apply damage to a body part with overflow distribution. */
	UFUNCTION(BlueprintCallable, Category="Health")
	void AuthorityApplyDamage(EBTZBodyPart HitPart, const FBTZDamageSpec& Spec, AActor* DamageCauser);

	/** Server-only: unlock passive regen for a previously destroyed (0 HP) part. */
	UFUNCTION(BlueprintCallable, Category="Health|Regen")
	void AuthorityUnlockRegenForPart(EBTZBodyPart Part);

	/**
	 * Server-only: special medical restore for a destroyed part.
	 * Unlocks regen and bumps part HP above 0 so passive regen can resume.
	 */
	UFUNCTION(BlueprintCallable, Category="Health|Regen")
	void AuthorityRestoreDestroyedPartForRegen(EBTZBodyPart Part, float StartHealthRatio = 0.10f);

	/** Server-only: apply a temporary regen multiplier boost (e.g., syringe). */
	UFUNCTION(BlueprintCallable, Category="Health|Regen")
	void AuthorityApplyRegenBoost(float Multiplier, float DurationSeconds);

	/** Server-only: add/remove medical statuses (temporary MVP API; later wired from damage/medical items). */
	UFUNCTION(BlueprintCallable, Category="Health|Medical")
	void AuthorityAddMedicalStatus(EBTZMedicalStatus Status);

	UFUNCTION(BlueprintCallable, Category="Health|Medical")
	void AuthorityRemoveMedicalStatus(EBTZMedicalStatus Status);

	UPROPERTY(BlueprintAssignable, Category="Health")
	FBTZOnHealthChanged OnHealthChanged;

protected:
	/** Editable defaults for this character (Blueprint + per-instance on scene). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health")
	FBTZCharacterBodyHealth DefaultBodyHealth;

	UPROPERTY(ReplicatedUsing=OnRep_BodyHealth, VisibleAnywhere, BlueprintReadOnly, Category="Health")
	FBTZCharacterBodyHealth BodyHealth;

	UFUNCTION()
	void OnRep_BodyHealth();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health|Regen")
	bool bEnablePassiveRegen = true;

	/** Base passive regen rate applied to each eligible body part (HP per second). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health|Regen", meta=(ClampMin="0.0", UIMin="0.0"))
	float PassiveRegenRatePerSecond = 0.35f;

	/** Delay after taking damage before regen starts again. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health|Regen", meta=(ClampMin="0.0", UIMin="0.0"))
	float PassiveRegenDelayAfterDamage = 5.0f;

	/** How often we run regen logic on the server (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health|Regen", meta=(ClampMin="0.02", UIMin="0.02"))
	float PassiveRegenIntervalSeconds = 0.25f;

	/** Parts that reached 0 HP and require a special item to restore regeneration (limbs + stomach only). */
	UPROPERTY(ReplicatedUsing=OnRep_RegenLockMask, VisibleAnywhere, BlueprintReadOnly, Category="Health|Regen")
	uint8 RegenLockMask = 0;

	/** Active medical statuses bitmask (replicated). */
	UPROPERTY(ReplicatedUsing=OnRep_MedicalStatusMask, VisibleAnywhere, BlueprintReadOnly, Category="Health|Medical")
	uint8 MedicalStatusMask = 0;

	UFUNCTION()
	void OnRep_RegenLockMask();

	UFUNCTION()
	void OnRep_MedicalStatusMask();

	/** Server-only: wall clock time of last damage (for regen delay). */
	float LastDamageTimeSeconds = -1.f;

	/** Server-only: regen accumulator to honor PassiveRegenIntervalSeconds. */
	float RegenAccumulatorSeconds = 0.f;

	/** Server-only: regen boost state (syringe). */
	float RegenBoostMultiplier = 1.f;
	float RegenBoostRemainingSeconds = 0.f;

	// --- Status effects (server-authoritative) ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health|Medical|Bleeding")
	bool bEnableBleedingDamage = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health|Medical|Bleeding", meta=(ClampMin="0.0", UIMin="0.0"))
	float BleedingWeakDamagePerSecond = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health|Medical|Bleeding", meta=(ClampMin="0.0", UIMin="0.0"))
	float BleedingStrongDamagePerSecond = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health|Medical|Bleeding", meta=(ClampMin="0.02", UIMin="0.02"))
	float BleedingTickIntervalSeconds = 0.25f;

	float BleedingAccumulatorSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health|Medical|Movement", meta=(ClampMin="0.0", UIMin="0.0"))
	float PainMoveSpeedMultiplier = 0.90f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health|Medical|Movement", meta=(ClampMin="0.0", UIMin="0.0"))
	float FractureMoveSpeedMultiplier = 0.70f;

	static void SetDefaults(FBTZCharacterBodyHealth& H, float Max, float Current);
	static void Normalize(FBTZCharacterBodyHealth& H);

	static FBTZBodyPartHealth& ResolvePartRef(FBTZCharacterBodyHealth& H, EBTZBodyPart Part);
	static const FBTZBodyPartHealth& ResolvePartRefConst(const FBTZCharacterBodyHealth& H, EBTZBodyPart Part);

	static bool IsPartEligibleForRegenLock(EBTZBodyPart Part);
	static uint8 PartToLockBit(EBTZBodyPart Part);
	static uint8 StatusToBit(EBTZMedicalStatus Status);
};

