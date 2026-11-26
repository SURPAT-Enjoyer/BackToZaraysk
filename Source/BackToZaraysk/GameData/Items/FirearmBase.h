#pragma once

#include "CoreMinimal.h"
#include "WeaponBase.h"
#include "FirearmCaliber.h"
#include "FirearmBase.generated.h"

class UAnimSequence;
class USoundBase;

/**
 * Базовый класс огнестрельного оружия.
 */
UCLASS(Blueprintable)
class BACKTOZARAYSK_API AFirearmBase : public AWeaponBase
{
	GENERATED_BODY()

public:
	AFirearmBase();

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	/** Калибр (список пополняется в EFirearmCaliber). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Ballistics")
	EFirearmCaliber Caliber = EFirearmCaliber::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Ballistics", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01"))
	float VerticalRecoil = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Ballistics", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01"))
	float HorizontalRecoil = 0.f;

	/** Разброс, MOA. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Ballistics", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01"))
	float AccuracyMoa = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Handling", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01"))
	float Ergonomics = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Handling", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01"))
	float Rapidity = 0.f;

	/** Шанс неполадки оружия. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Reliability", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.001"))
	float JamRate = 0.f;

	/** Коэффициент износа (на сколько уменьшаем ConditionPercent при срабатывании износа). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Condition",
		meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.001"))
	float WearoutFactor = 0.f;

	/** Шанс износа при выстреле (доли единицы). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Condition",
		meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0", Delta = "0.001"))
	float WearoutChance = 0.f;

	/** Количество патронников. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Feed", meta = (ClampMin = "0", UIMin = "0"))
	int32 Chambers = 0;

	/** Вместимость одного патронника. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Feed", meta = (ClampMin = "1", UIMin = "1"))
	int32 ChamberCapacity = 1;

	/** Текущее количество патронов в патроннике. Не может быть больше ChamberCapacity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Feed", meta = (ClampMin = "0", UIMin = "0"))
	int32 CurrentChamberCapacity = 0;

	/** Дальность прицеливания, м. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Range", meta = (ClampMin = "0", UIMin = "0"))
	int32 SightingRangeM = 0;

	/** Эффективная дальность, м. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Range", meta = (ClampMin = "0", UIMin = "0"))
	int32 EffectiveRangeM = 0;

	/** Максимальная дальность полёта пули, м. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Range", meta = (ClampMin = "0", UIMin = "0"))
	int32 MaxRangeM = 0;

	/** Начальная скорость пули, м/с. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Ballistics", meta = (ClampMin = "0", UIMin = "0"))
	int32 MuzzleVelocityMps = 0;

	/** Шаг нарезов ствола, мм/оборот (twist rate). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Ballistics", meta=(ClampMin="0.001", UIMin="0.001", Units="mm", ForceUnits="mm", Delta="0.1"))
	float TwistRateMmPerTurn = 0.f;

	/** Состояние оружия, %. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Condition", meta = (ClampMin = "0", ClampMax = "100", UIMin = "0", UIMax = "100"))
	int32 ConditionPercent = 100;

	/** Продольно-скользящий затвор: при включении остальные режимы отключаются. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|FireMode")
	bool bBoltAction = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|FireMode", meta = (EditCondition = "!bBoltAction"))
	bool bSemiAuto = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|FireMode", meta = (EditCondition = "!bBoltAction"))
	bool bFullAuto = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|FireMode", meta = (EditCondition = "!bBoltAction"))
	bool bBurstFire = false;

	/** Число выстрелов за одно нажатие на спуск (только для очередями). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|FireMode",
		meta = (EditCondition = "bBurstFire && !bBoltAction", ClampMin = "2", UIMin = "2"))
	int32 BurstShotsPerPull = 2;

	/** Текущий нагрев оружия (0..100). Видно в Details, но редактировать нельзя. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Firearm|Heat",
		meta = (ClampMin = "0.0", ClampMax = "100.0", UIMin = "0.0", UIMax = "100.0", Delta = "0.001"))
	float CurrentHeat = 0.f;

	/** Прибавка к нагреву при каждом выстреле (0..100). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Heat",
		meta = (ClampMin = "0.0", ClampMax = "100.0", UIMin = "0.0", UIMax = "100.0", Delta = "0.001"))
	float HeatFactor = 0.f;

	/** Анимации оружия (если не назначено — ничего не происходит, fallback). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Animations")
	TObjectPtr<UAnimSequence> AnimReloadFull = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Animations")
	TObjectPtr<UAnimSequence> AnimIdle = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Animations")
	TObjectPtr<UAnimSequence> AnimInspect = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Animations")
	TObjectPtr<UAnimSequence> AnimAim = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Animations")
	TObjectPtr<UAnimSequence> AnimReloadPartly = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Animations")
	TObjectPtr<UAnimSequence> AnimFireMode = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Animations")
	TObjectPtr<UAnimSequence> AnimEquip = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Animations")
	TObjectPtr<UAnimSequence> AnimChamberCheck = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Animations")
	TObjectPtr<UAnimSequence> AnimUnjam = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Animations")
	TObjectPtr<UAnimSequence> AnimReloadFastFull = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Animations")
	TObjectPtr<UAnimSequence> AnimReloadFastPartly = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Animations")
	TObjectPtr<UAnimSequence> AnimInsertMagFull = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Animations")
	TObjectPtr<UAnimSequence> AnimInsertMagPartly = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Animations")
	TObjectPtr<UAnimSequence> AnimRemoveWater = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Animations")
	TObjectPtr<UAnimSequence> AnimBolt = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Animations")
	TObjectPtr<UAnimSequence> AnimMagCheck = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Animations")
	TObjectPtr<UAnimSequence> AnimFireModeCheck = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Audio", meta = (DisplayName = "Fire Sounds"))
	TArray<TObjectPtr<USoundBase>> FireSounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Audio", meta = (DisplayName = "Suppressed Fire Sounds"))
	TArray<TObjectPtr<USoundBase>> SuppressedFireSounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Audio", meta = (DisplayName = "Dry Fire Sounds"))
	TArray<TObjectPtr<USoundBase>> DryFireSounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Audio", meta = (DisplayName = "Reload Sounds"))
	TArray<TObjectPtr<USoundBase>> ReloadSounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Firearm|Audio", meta = (DisplayName = "Bolt Sounds"))
	TArray<TObjectPtr<USoundBase>> BoltSounds;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void SyncActorDefaultsToItemInstance_Impl() override;

	void ApplyFirearmDefaultsToItemInstance();
};
