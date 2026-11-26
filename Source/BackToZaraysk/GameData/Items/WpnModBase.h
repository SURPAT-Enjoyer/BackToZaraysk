#pragma once

#include "CoreMinimal.h"
#include "ItemBase.h"
#include "FirearmCaliber.h"
#include "WpnModBase.generated.h"

class UTexture2D;

/**
 * Модуль для оружия (не экипировка): крепится к именованным сокетам меша оружия.
 */
UCLASS(Blueprintable)
class BACKTOZARAYSK_API AWpnModBase : public AItemBase
{
	GENERATED_BODY()

public:
	AWpnModBase();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void ApplyItemInstanceVisuals() override;
	virtual void ApplyEditorOverridesToItemInstance();

	virtual void SyncActorDefaultsToItemInstance_Impl() override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

public:
	/**
	 * Универсальные имена сокетов (например sight_rail), с которыми может совпасть сокет любого оружия для установки.
	 */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Sockets")
	TArray<FName> AvailableSocketNames;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Inventory", meta = (ClampMin = "0", UIMin = "0"))
	int32 AdditionalGridsLeft = 0;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Inventory", meta = (ClampMin = "0", UIMin = "0"))
	int32 AdditionalGridsRight = 0;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Inventory", meta = (ClampMin = "0", UIMin = "0"))
	int32 AdditionalGridsTop = 0;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Inventory", meta = (ClampMin = "0", UIMin = "0"))
	int32 AdditionalGridsBottom = 0;

	/** Смещение визуала мода относительно сокета оружия (локально к сокету). */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Visual")
	FVector ModSocketVisualOffset = FVector::ZeroVector;

	/** Добавка к максимальной дальности полёта пули, м. Может быть < 0. */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Stats", meta = (Delta = "1"))
	int32 AddMaxRange = 0;

	/** Добавка к прицельной дальности, м. Может быть < 0. */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Stats", meta = (Delta = "1"))
	int32 AddSightingRange = 0;

	/** Добавка к эффективной дальности, м. Может быть < 0. */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Stats", meta = (Delta = "1"))
	int32 AddEffectiveRange = 0;

	/** Добавка к изменению нагрева оружия (HeatFactor), может быть < 0. */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Stats", meta = (Delta = "0.001"))
	float AddHeat = 0.f;

	/** Добавка к шансу клина (доли единицы), может быть < 0. */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Stats", meta = (Delta = "0.001"))
	float AddJamChance = 0.f;

	/** Добавка к фактору износа, может быть < 0. */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Stats", meta = (Delta = "0.001"))
	float AddWearoutFactor = 0.f;

	/** Добавка к шансу износа (доли единицы), может быть < 0. */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Stats", meta = (Delta = "0.001"))
	float AddWearoutChance = 0.f;

	void SyncWpnModPropertiesToItemInstance();

private:
};

UCLASS(Blueprintable)
class BACKTOZARAYSK_API AWpnModMuzzleDeviceBase : public AWpnModBase
{
	GENERATED_BODY()

public:
	AWpnModMuzzleDeviceBase();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Compatibility")
	EFirearmCaliber Caliber = EFirearmCaliber::None;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Muzzle", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.001"))
	float Suppression = 1.f;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Stats", meta = (Delta = "0.01"))
	float AddAccuracyMoa = 1.f;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Stats", meta = (Delta = "0.01"))
	float AddErgonomics = 0.f;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Stats", meta = (Delta = "0.01"))
	float AddRecoilVertical = 0.f;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Stats", meta = (Delta = "0.01"))
	float AddRecoilHorizontal = 0.f;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Stats", meta = (Delta = "0.01"))
	float AddRapidity = 0.f;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Stats", meta = (Delta = "1"))
	int32 AddMuzzleVelocity = 0;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Stats", meta = (Delta = "0.01"))
	float AddSolidity = 0.f;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Stats", meta = (Delta = "1"))
	int32 AddRange = 0;

protected:
	virtual void SyncActorDefaultsToItemInstance_Impl() override;
	virtual void ApplyEditorOverridesToItemInstance() override;
};

UCLASS(Blueprintable)
class BACKTOZARAYSK_API AWpnModMagBase : public AWpnModBase
{
	GENERATED_BODY()

public:
	AWpnModMagBase();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Compatibility")
	EFirearmCaliber Caliber = EFirearmCaliber::None;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Stats", meta = (Delta = "0.01"))
	float AddErgonomics = 0.f;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Stats", meta = (Delta = "0.01"))
	float AddSolidity = 0.f;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Stats", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.001"))
	float AddJamRate = 1.f;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Magazine", meta = (ClampMin = "0", UIMin = "0"))
	int32 AmmoCapacity = 1;

	/** Скорость зарядки: патронов в секунду. Не может быть 0. */
	UPROPERTY(Replicated, EditDefaultsOnly, BlueprintReadWrite, Category = "WpnMod|Magazine", meta = (ClampMin = "0.001", UIMin = "0.001", Delta = "0.001"))
	float LoadSpeed = 1.0f;

	virtual void SyncActorDefaultsToItemInstance_Impl() override;
	virtual void ApplyEditorOverridesToItemInstance() override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	/** CurrentCapacity/isEmpty normalization + optional visual/icon overrides. */
	void NormalizeMagazineStateAndApplyOverrides();

public:
	/** Сколько патронов в магазине сейчас. Не может быть больше AmmoCapacity. */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Magazine|Loaded", meta = (ClampMin = "0", UIMin = "0"))
	int32 CurrentCapacity = 0;

	/**
	 * Пуст ли магазин. По умолчанию true.
	 * Автоматически становится false, если CurrentCapacity > 0.
	 */
	UPROPERTY(Replicated, EditDefaultsOnly, BlueprintReadWrite, Category = "WpnMod|Magazine|Loaded")
	bool bIsEmpty = true;

	/** Меш, который применяется к ItemInstance->WorldMesh, если bIsEmpty=false (StaticMesh или SkeletalMesh). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "WpnMod|Magazine|Loaded", meta = (AllowedClasses = "/Script/Engine.StaticMesh,/Script/Engine.SkeletalMesh"))
	TObjectPtr<UObject> NotEmptyMesh = nullptr;

	/** Иконка в инвентаре, если bIsEmpty=false (перезаписывает ItemInstance->Icon). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "WpnMod|Magazine|Loaded")
	TObjectPtr<UTexture2D> NotEmptyIcon = nullptr;

	/**
	 * Для магазинов, предзаряженных на уровне (CurrentCapacity > 0 до начала PIE):
	 * какой тип патронов считается заряженным. Если не задан — используется фолбэк,
	 * чтобы разрядка работала (иначе LoadedAmmoItemDataClassPath будет пустым).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Magazine|Loaded")
	TSoftClassPtr<class UAmmoBaseItemData> DefaultLoadedAmmoItemDataClass;

	/** Если задан, используется как источник иконки/MaxStack/класса данных для предзаряженного магазина (предпочтительнее, чем ItemData CDO). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WpnMod|Magazine|Loaded")
	TSubclassOf<class AAmmoBase> DefaultLoadedAmmoPickupActorClass;
};
