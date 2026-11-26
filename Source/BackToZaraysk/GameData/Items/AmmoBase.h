#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/GameData/Items/ItemBase.h"
#include "BackToZaraysk/GameData/Items/FirearmCaliber.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h" // EBallisticModel
#include "AmmoBase.generated.h"

/**
 * Базовый боеприпас в мире (пикап). Параметры задаются в Details Blueprint/актора;
 * при спавне и в редакторе синхронизируются с UAmmoBaseItemData (инвентарь/сеть).
 */
UCLASS(Blueprintable)
class BACKTOZARAYSK_API AAmmoBase : public AItemBase
{
	GENERATED_BODY()

public:
	AAmmoBase();

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	void SanitizeAmmoProperties();
	void ApplyAmmoPropertiesToItemInstance();

	virtual void SyncActorDefaultsToItemInstance_Impl() override;

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Compatibility")
	EFirearmCaliber Caliber = EFirearmCaliber::None;

	/** Трассирующий ли это боеприпас (для визуала трассера/баллистики). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Ballistics")
	bool bTracer = false;

	/** Диаметр пули, мм. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Ballistics", meta=(ClampMin="0.001", UIMin="0.001", Units="mm", ForceUnits="mm", Delta="0.01"))
	float BulletDiameterMm = 5.56f;

	/** Длина пули, мм. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Ballistics", meta=(ClampMin="0.001", UIMin="0.001", Units="mm", ForceUnits="mm", Delta="0.01"))
	float BulletLengthMm = 10.f;

	/** Коэффициент, учитывающий влияние силы Магнуса. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Ballistics", meta=(ClampMin="0.0", UIMin="0.0", Delta="0.001"))
	float MagnusCoef = 0.f;

	/** Эталонная модель сопротивления для BC. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Ballistics")
	EBallisticModel BallisticModel = EBallisticModel::G7;

	/** Баллистический коэффициент (BC) для выбранной модели. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Ballistics", meta=(ClampMin="0.0", UIMin="0.0", Delta="0.001"))
	float BallisticCoefficient = 0.0f;

	/** Минимальный угол (от поверхности) для потенциального рикошета. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Ricochet", meta=(ClampMin="0.0", ClampMax="90.0", UIMin="0.0", UIMax="90.0", Units="deg", ForceUnits="deg", Delta="0.1"))
	float RicochetMinAngleDeg = 0.f;

	/** Максимальный угол (от поверхности) для потенциального рикошета. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Ricochet", meta=(ClampMin="0.0", ClampMax="90.0", UIMin="0.0", UIMax="90.0", Units="deg", ForceUnits="deg", Delta="0.1"))
	float RicochetMaxAngleDeg = 0.f;

	/** Потеря энергии при рикошете (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Ricochet", meta=(ClampMin="0.0", ClampMax="1.0", UIMin="0.0", UIMax="1.0", Delta="0.01"))
	float RicochetEnergyLoss = 0.f;

	/** Пробитие в эквиваленте RHA, мм (скейл баллистики). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Penetration", meta=(ClampMin="0.0", UIMin="0.0", Units="mm", ForceUnits="mm", Delta="0.1"))
	float PenetrationMmRHA = 0.f;

	/** Потеря энергии на 1 см материала при пробитии (в выбранных единицах энергии). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Penetration", meta=(ClampMin="0.0", UIMin="0.0", Delta="0.01"))
	float PenetrationEnergyLossPerCm = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Stack", meta = (ClampMin = "1", UIMin = "1"))
	int32 MaxStack = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Stack", meta = (ClampMin = "0", UIMin = "0"))
	int32 CurrentStack = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Damage", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01"))
	float DamageHuman = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Damage", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01"))
	float DamageMonster = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Damage", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01"))
	float DamageArmor = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Armor", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01"))
	float Penetration = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Critical", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0", Delta = "0.001"))
	float FragmentationChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Critical", meta = (Delta = "0.01"))
	float FragmentationAmount = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Pellets", meta = (ClampMin = "1", UIMin = "1"))
	int32 Pieces = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Effects", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0", Delta = "0.001"))
	float BleedingChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Effects", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0", Delta = "0.001"))
	float FractureChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Effects", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0", Delta = "0.001"))
	float ContusionChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Ballistics", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0", Delta = "0.001"))
	float RicochetChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Weapon", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0", Delta = "0.001"))
	float JamChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Weapon", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0", Delta = "0.0001"))
	float WearoutChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Weapon", meta = (Delta = "0.0001"))
	float WearoutFactor = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Weapon", meta = (Delta = "0.01"))
	float AddRecoil = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Weapon", meta = (Delta = "0.01"))
	float AddAccuracy = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Weapon", meta = (Delta = "0.01"))
	float AddRapidity = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Ballistics", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01", Units = "m/s", ForceUnits = "m/s"))
	float MuzzleVelocity = 1.f;

	/** Доп. нагрев оружия при выстреле этим типом патронов (0..100). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo|Weapon",
		meta = (ClampMin = "0.0", ClampMax = "100.0", UIMin = "0.0", UIMax = "100.0", Delta = "0.001"))
	float AddHeat = 0.f;

	/**
	 * Locks for Ammo fields (used by editor Details customization).
	 * When a lock is enabled in a child Blueprint, the corresponding Ammo field becomes read-only in Details.
	 */
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_Caliber = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_MaxStack = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_CurrentStack = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_DamageHuman = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_DamageMonster = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_DamageArmor = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_Penetration = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_FragmentationChance = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_FragmentationAmount = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_Pieces = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_BleedingChance = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_FractureChance = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_ContusionChance = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_RicochetChance = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_JamChance = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_WearoutChance = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_WearoutFactor = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_AddRecoil = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_AddAccuracy = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_AddRapidity = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_MuzzleVelocity = false;

	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_AddHeat = false;

	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_BulletDiameterMm = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_BulletLengthMm = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_MagnusCoef = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_BallisticModel = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_BallisticCoefficient = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_RicochetMinAngleDeg = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_RicochetMaxAngleDeg = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_RicochetEnergyLoss = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_PenetrationMmRHA = false;
	UPROPERTY(EditAnywhere, Category = "Ammo|Locks", AdvancedDisplay)
	bool bLock_PenetrationEnergyLossPerCm = false;
};
