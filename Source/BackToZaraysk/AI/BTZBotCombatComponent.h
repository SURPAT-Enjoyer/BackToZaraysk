#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BackToZaraysk/Inventory/EquipmentSlotType.h"
#include "BackToZaraysk/AI/Behavior/BTZBotBehaviorTypes.h"
#include "BTZBotCombatComponent.generated.h"

class APlayerCharacter;
class UInventoryComponent;
class UFirearmBaseItemData;
class UWpnModMagBaseItemData;

UCLASS(ClassGroup=(AI), meta=(BlueprintSpawnableComponent))
class BACKTOZARAYSK_API UBTZBotCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBTZBotCombatComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat", meta=(ClampMin="0.05", UIMin="0.05"))
	float CombatTickInterval = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat", meta=(ClampMin="100", UIMin="100"))
	float MaxFireDistanceCm = 4500.f;

	/** 0 = не требовать взаимной видимости на ближней дистанции (устаревший параметр). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat", meta=(ClampMin="0", UIMin="0"))
	float CloseEngageMaxDistanceCm = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat", meta=(ClampMin="0", UIMin="0"))
	float CloseEngageMinDistanceCm = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat", meta=(ClampMin="100", UIMin="100"))
	float DesiredRetreatDistanceCm = 1200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat", meta=(ClampMin="0.25", UIMin="0.25"))
	float MinReloadDurationSeconds = 1.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat", meta=(ClampMin="0.25", UIMin="0.25"))
	float FireIntervalScaleMin = 0.72f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat", meta=(ClampMin="0.5", UIMin="0.5"))
	float FireIntervalScaleMax = 1.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat", meta=(ClampMin="1", UIMin="1"))
	int32 FireBurstShotsMin = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat", meta=(ClampMin="1", UIMin="1"))
	int32 FireBurstShotsMax = 7;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat", meta=(ClampMin="0", ClampMax="1", UIMin="0", UIMax="1"))
	float FireBurstPauseChance = 0.38f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat", meta=(ClampMin="0.05", UIMin="0.05"))
	float FireBurstPauseMinSeconds = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat", meta=(ClampMin="0.1", UIMin="0.1"))
	float FireBurstPauseMaxSeconds = 1.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat", meta=(ClampMin="0.25", UIMin="0.25"))
	float MagazineMaintainInterval = 2.0f;

	/** Множитель MOA поверх значения оружия (1 = как у игрока). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat|Accuracy", meta=(ClampMin="0.1", UIMin="0.1"))
	float BotAccuracyMoaMultiplier = 1.35f;

	/** Дополнительный MOA независимо от оружия. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat|Accuracy", meta=(ClampMin="0", UIMin="0"))
	float BotExtraAccuracyMoa = 1.5f;

	/** Минимальный итоговый MOA (если у оружия 0 — бот всё равно разбрасывает). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat|Accuracy", meta=(ClampMin="0", UIMin="0"))
	float BotMinAccuracyMoa = 1.25f;

	/** Накопление дрейфа прицела от вертикальной отдачи (градусов на единицу recoil). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat|Recoil", meta=(ClampMin="0", UIMin="0"))
	float BotRecoilDriftPitchScale = 0.35f;

	/** Накопление дрейфа прицела от горизонтальной отдачи. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat|Recoil", meta=(ClampMin="0", UIMin="0"))
	float BotRecoilDriftYawScale = 0.28f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat|Recoil", meta=(ClampMin="0.5", UIMin="0.5"))
	float BotMaxAimDriftPitchDeg = 4.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat|Recoil", meta=(ClampMin="0.5", UIMin="0.5"))
	float BotMaxAimDriftYawDeg = 5.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat|Recoil", meta=(ClampMin="0.5", UIMin="0.5"))
	float AimDriftRecoverySpeed = 6.f;

	/** Множитель силы визуальной отдачи оружия у бота. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Combat|Recoil", meta=(ClampMin="0", UIMin="0"))
	float BotRecoilVisualScale = 1.f;

	void ApplyBehaviorCombatTuning(const FBTZBotBehaviorCombatTuning& Tuning);

protected:
	bool bBehaviorCombatBaseCached = false;
	float BaseDesiredRetreatDistanceCm = 1200.f;
	float BaseBotAccuracyMoaMultiplier = 1.35f;
	float BaseBotExtraAccuracyMoa = 1.5f;
	float BaseBotMinAccuracyMoa = 1.25f;
	float BaseFireIntervalScaleMin = 0.72f;
	float BaseFireIntervalScaleMax = 1.45f;
	int32 BaseFireBurstShotsMin = 2;
	int32 BaseFireBurstShotsMax = 7;
	float BaseFireBurstPauseChance = 0.38f;

protected:
	float CombatTickAccum = 0.f;
	float MagazineMaintainAccum = 0.f;
	float NextAllowedShotTimeSeconds = 0.f;
	int32 FireBurstShotsRemaining = 0;
	uint32 FireRateRngSalt = 0;
	bool bReloadInProgress = false;
	FTimerHandle ReloadFinalizeTimerHandle;
	TWeakObjectPtr<UFirearmBaseItemData> PendingReloadFirearm;
	TWeakObjectPtr<UWpnModMagBaseItemData> PendingReloadInstalledMag;
	int32 PendingReloadTotalChamberCap = 0;
	bool bPendingReloadChamberWasEmpty = false;
	float AimDriftPitchDeg = 0.f;
	float AimDriftYawDeg = 0.f;
	uint32 BotShotSpreadSalt = 0;

	bool IsServer() const;
	void TickAimDriftDecay(float DeltaSeconds);
	float ComputeBotFinalMoa(const UFirearmBaseItemData* Firearm) const;
	static bool ComputeBarrelShotOriginAndDirection(
		USceneComponent* WeaponVisual,
		FVector& OutStartCm,
		FVector& OutBarrelDir);
	FVector ApplyBotAimDriftToDirection(const FVector& BarrelDir) const;
	FVector ApplyBotSpreadToDirection(const FVector& Dir, const UFirearmBaseItemData* Firearm) const;
	void ApplyBotShotRecoil(APlayerCharacter* Char, EEquipmentSlotType Slot, const UFirearmBaseItemData* Firearm);

	APlayerCharacter* GetBotChar() const;
	UInventoryComponent* GetInv() const;
	static UFirearmBaseItemData* GetActiveFirearm(APlayerCharacter* Char, EEquipmentSlotType& OutSlot);
	static UWpnModMagBaseItemData* FindInstalledMagazine(UFirearmBaseItemData* Firearm);
	bool IsAnyMagazineLoadCycleActive(APlayerCharacter* Char) const;
	void TickCombat(float DeltaSeconds);
	void EnsureWeaponInHandsLikePlayer(APlayerCharacter* Char);
	bool TryFireAtVisibleTarget(APlayerCharacter* Char);
	bool AuthorityFireOnceLikePlayer(APlayerCharacter* Char, AActor* Target);
	float ComputeNextShotIntervalSeconds(const UFirearmBaseItemData* Firearm) const;
	bool CanTakeNextShotNow() const;
	bool TryStartReloadLikePlayer(APlayerCharacter* Char);
	void AuthorityFinalizeReloadAfterAnim();
	bool HasAnyNonEmptyMagazineLikePlayer(APlayerCharacter* Char) const;
	bool TryStartMagazineLoadCycle(APlayerCharacter* Char);
	void RetreatAndLoadMagazinesIfEmpty(APlayerCharacter* Char);
	void TryTopUpAnyMagazine(APlayerCharacter* Char);
};
