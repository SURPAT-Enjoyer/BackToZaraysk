#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Iris/ReplicationSystem/ReplicationFragment.h"
#include "BackToZaraysk/Health/BTZHealthComponent.h"
#include "BackToZaraysk/GameData/Items/FirearmCaliber.h"
#include "InventoryItemData.generated.h"

UENUM(BlueprintType)
enum class EInventoryItemType : uint8
{
	Generic UMETA(DisplayName = "Generic")
};

UENUM(BlueprintType)
enum class EBTZMedicalItemType : uint8
{
	RegenSyringe UMETA(DisplayName="Regen Syringe"),
	Bandage UMETA(DisplayName="Bandage"),
	Tourniquet UMETA(DisplayName="Tourniquet"),
	Splint UMETA(DisplayName="Splint"),
	Painkiller UMETA(DisplayName="Painkiller"),
	DestroyedPartRestoreKit UMETA(DisplayName="Destroyed Part Restore Kit"),
};

/** Эталонная модель сопротивления (нужна для интерпретации BC). */
UENUM(BlueprintType)
enum class EBallisticModel : uint8
{
	G1 UMETA(DisplayName="G1 standard"),
	G2 UMETA(DisplayName="G2 standard"),
	G5 UMETA(DisplayName="G5 standard"),
	G6 UMETA(DisplayName="G6 standard"),
	G7 UMETA(DisplayName="G7 standard"),
	G8 UMETA(DisplayName="G8 standard"),
	GI UMETA(DisplayName="GI standard"),
	GC UMETA(DisplayName="GC standard плоский цилиндр"),
	GL UMETA(DisplayName="GL standard круглоголовая"),
	GA UMETA(DisplayName="GA airgun"),
	GM UMETA(DisplayName="GM airgun"),
	GP UMETA(DisplayName="GP пуля пневматики"),
	GS UMETA(DisplayName="GS sphere (шар)"),
	GF UMETA(DisplayName="GF airgun"),
	RA4 UMETA(DisplayName="RA4 standard"),
	RA4Extended UMETA(DisplayName="RA4 extended"),
	GFlatAirgunMctuBauman UMETA(DisplayName="G flat airgun МГТУ БАУМАНА"),
};

/** Снимок свойств патрона на момент выстрела (без UObject). */
USTRUCT(BlueprintType)
struct BACKTOZARAYSK_API FShotAmmoProperties
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot")
	float DamageHuman = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot")
	float DamageMonster = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot")
	float DamageArmor = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot")
	float Penetration = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot")
	float FragmentationChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot")
	float FragmentationAmount = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot")
	float BleedingChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot")
	float FractureChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot")
	float ContusionChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot")
	float RicochetChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot", meta=(Units="m/s", ForceUnits="m/s"))
	float MuzzleVelocity = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot")
	bool bTracer = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot", meta=(Units="kg", ForceUnits="kg"))
	float WeightKg = 0.f;

	// --- Detailed ballistics parameters (copied from ammo instance at shot time) ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot", meta=(ClampMin="0.001", UIMin="0.001", Units="mm", ForceUnits="mm"))
	float BulletDiameterMm = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot", meta=(ClampMin="0.001", UIMin="0.001", Units="mm", ForceUnits="mm"))
	float BulletLengthMm = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot", meta=(ClampMin="0.0", UIMin="0.0"))
	float MagnusCoef = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot")
	EBallisticModel BallisticModel = EBallisticModel::G7;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot", meta=(ClampMin="0.0", UIMin="0.0"))
	float BallisticCoefficient = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot", meta=(ClampMin="0.0", ClampMax="90.0", UIMin="0.0", UIMax="90.0", Units="deg", ForceUnits="deg"))
	float RicochetMinAngleDeg = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot", meta=(ClampMin="0.0", ClampMax="90.0", UIMin="0.0", UIMax="90.0", Units="deg", ForceUnits="deg"))
	float RicochetMaxAngleDeg = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot", meta=(ClampMin="0.0", ClampMax="1.0", UIMin="0.0", UIMax="1.0"))
	float RicochetEnergyLoss = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot", meta=(ClampMin="0.0", UIMin="0.0", Units="mm", ForceUnits="mm"))
	float PenetrationMmRHA = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ammo|Shot", meta=(ClampMin="0.0", UIMin="0.0"))
	float PenetrationEnergyLossPerCm = 0.f;
};

UCLASS(BlueprintType, Blueprintable)
class BACKTOZARAYSK_API UInventoryItemData : public UDataAsset
{
	GENERATED_BODY()
	
public:
	UInventoryItemData();

	virtual void RegisterReplicationFragments(UE::Net::FFragmentRegistrationContext& Context, UE::Net::EFragmentRegistrationFlags RegistrationFlags) override;

	virtual bool IsSupportedForNetworking() const override;
	/** Рантайм-экземпляры предметов должны быть нестабильными для сети, иначе UDataAsset ломает репликацию как динамический субобъект. */
	virtual bool IsNameStableForNetworking() const override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Item")
	EInventoryItemType ItemType = EInventoryItemType::Generic;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Item")
	FText DisplayName = FText::FromString(TEXT("Куб"));

	/** Описание предмета (синхронизируется с APickupBase::PickupDescription). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Item", meta=(MultiLine=true))
	FText ItemDescription;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Item")
	UTexture2D* Icon = nullptr; // по умолчанию установим белый квадрат из движка, если пусто

    // Визуал, который должен использоваться при спавне/выбросе предмета в мир
    // (например, чтобы у BP-наследников ItemBase/EquipModBase при выбросе сохранялся их меш).
    UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing = OnRep_WorldMesh, Category="Item|Visual")
    TObjectPtr<UObject> WorldMesh = nullptr;

    /** Класс актора в мире при подборе с пикапа (авторитет сервера). Имеет приоритет над эвристиками GetPickupClassForItem. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Item|Visual")
    TSubclassOf<class AActor> AuthoritativePickupActorClass = nullptr;

	/** Стабильный ID runtime item для серверной логики (loot search, DnD), реплицируется клиентам. */
	UPROPERTY(VisibleAnywhere, ReplicatedUsing=OnRep_ServerItemInstanceId, Category="Item|Net")
	uint32 ServerItemInstanceId = 0;

	// Вес в кг; для пикапов с симуляцией задаёт массу меша на сервере (см. APickupBase::ApplyPickupMassFromWeightKg). При <= 0 — авто-масса.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Item|Stats", meta=(Units="kg", ForceUnits="kg", Delta="0.01"))
	float WeightKg = 1.00f;

    // Размер в клетках инвентаря (по умолчанию 1x1)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Item|Size")
    int32 SizeInCellsX = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Item|Size")
    int32 SizeInCellsY = 1;

    // Можно ли вращать предмет (R)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Item|Size")
    bool bRotatable = true;

protected:
	UFUNCTION()
	void OnRep_WorldMesh();

	UFUNCTION()
	void OnRep_ServerItemInstanceId();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};

/**
 * Плоская репликация placement-информации для PersistentStorage.
 * UE не поддерживает репликацию TMap, поэтому вместо неё используем строки.
 */
USTRUCT()
struct BACKTOZARAYSK_API FRepPersistentStorageRow
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<class UInventoryItemData> Item = nullptr;

	UPROPERTY()
	int32 GridIdx = 0;

	UPROPERTY()
	int32 CellX = 0;

	UPROPERTY()
	int32 CellY = 0;

	UPROPERTY()
	bool bRot = false;
};

// Базовые данные для предметов "в мире", которые не являются экипировкой.
// Нужен отдельный класс, чтобы корректно маппить на AItemBase при выбрасывании.
UCLASS(BlueprintType)
class BACKTOZARAYSK_API UItemBaseItemData : public UInventoryItemData
{
	GENERATED_BODY()
public:
	UItemBaseItemData()
	{
		DisplayName = FText::FromString(TEXT("Предмет"));
		// Остальные значения по умолчанию берутся из UInventoryItemData
	}
};

/**
 * Рантайм-данные медпредмета в инвентаре (синхронизируются с AMedicalBase).
 * Не создавайте отдельный Data Asset — размещайте AMedicalBase (или BP-наследник) на карте.
 */
UCLASS(NotBlueprintable)
class BACKTOZARAYSK_API UMedicalItemData : public UItemBaseItemData
{
	GENERATED_BODY()

public:
	UMedicalItemData();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category="Medical")
	EBTZMedicalItemType MedicalType = EBTZMedicalItemType::Bandage;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category="Medical|Regen")
	float RegenBoostMultiplier = 2.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category="Medical|Regen")
	float RegenBoostDurationSeconds = 45.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category="Medical|Regen")
	float DestroyedPartStartHealthRatio = 0.10f;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};

/** Физическая валюта: Current ring stack в инвентаре (1 unit = 1 «рубль»). */
UCLASS(BlueprintType, Blueprintable)
class BACKTOZARAYSK_API UMoneyItemData : public UItemBaseItemData
{
	GENERATED_BODY()

public:
	UMoneyItemData();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Money")
	FName CurrencyId = TEXT("Rubles");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Money|Stack", meta = (ClampMin = "1", UIMin = "1"))
	int32 MaxStack = 5000;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Money|Stack", meta = (ClampMin = "0", UIMin = "0"))
	int32 CurrentStack = 1;
};

/** Данные боеприпаса для инвентаря и репликации (соответствуют полям AAmmoBase). */
UCLASS(BlueprintType, Blueprintable)
class BACKTOZARAYSK_API UAmmoBaseItemData : public UItemBaseItemData
{
	GENERATED_BODY()

public:
	UAmmoBaseItemData();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Compatibility")
	EFirearmCaliber Caliber = EFirearmCaliber::None;

	/** Трассирующий ли это боеприпас (для визуала трассера/баллистики). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Ballistics")
	bool bTracer = false;

	/** Диаметр пули, мм. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Ballistics", meta=(ClampMin="0.001", UIMin="0.001", Units="mm", ForceUnits="mm", Delta="0.01"))
	float BulletDiameterMm = 5.56f;

	/** Длина пули, мм. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Ballistics", meta=(ClampMin="0.001", UIMin="0.001", Units="mm", ForceUnits="mm", Delta="0.01"))
	float BulletLengthMm = 10.f;

	/** Коэффициент, учитывающий влияние силы Магнуса. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Ballistics", meta=(ClampMin="0.0", UIMin="0.0", Delta="0.001"))
	float MagnusCoef = 0.f;

	/** Эталонная модель сопротивления для BC (G1/G7). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Ballistics")
	EBallisticModel BallisticModel = EBallisticModel::G7;

	/** Баллистический коэффициент (BC) для выбранной модели. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Ballistics", meta=(ClampMin="0.0", UIMin="0.0", Delta="0.001"))
	float BallisticCoefficient = 0.0f;

	/** Минимальный угол (от поверхности) для потенциального рикошета. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Ricochet", meta=(ClampMin="0.0", ClampMax="90.0", UIMin="0.0", UIMax="90.0", Units="deg", ForceUnits="deg", Delta="0.1"))
	float RicochetMinAngleDeg = 0.f;

	/** Максимальный угол (от поверхности) для потенциального рикошета. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Ricochet", meta=(ClampMin="0.0", ClampMax="90.0", UIMin="0.0", UIMax="90.0", Units="deg", ForceUnits="deg", Delta="0.1"))
	float RicochetMaxAngleDeg = 0.f;

	/** Потеря энергии при рикошете (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Ricochet", meta=(ClampMin="0.0", ClampMax="1.0", UIMin="0.0", UIMax="1.0", Delta="0.01"))
	float RicochetEnergyLoss = 0.f;

	/** Пробитие в эквиваленте RHA, мм (скейл баллистики). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Penetration", meta=(ClampMin="0.0", UIMin="0.0", Units="mm", ForceUnits="mm", Delta="0.1"))
	float PenetrationMmRHA = 0.f;

	/** Потеря энергии на 1 см материала при пробитии (в выбранных единицах энергии). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Penetration", meta=(ClampMin="0.0", UIMin="0.0", Delta="0.01"))
	float PenetrationEnergyLossPerCm = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Stack", meta = (ClampMin = "1", UIMin = "1"))
	int32 MaxStack = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Stack", meta = (ClampMin = "0", UIMin = "0"))
	int32 CurrentStack = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Damage", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01"))
	float DamageHuman = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Damage", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01"))
	float DamageMonster = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Damage", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01"))
	float DamageArmor = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Armor", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01"))
	float Penetration = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Critical", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0", Delta = "0.001"))
	float FragmentationChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Critical", meta = (Delta = "0.01"))
	float FragmentationAmount = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Pellets", meta = (ClampMin = "1", UIMin = "1"))
	int32 Pieces = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Effects", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0", Delta = "0.001"))
	float BleedingChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Effects", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0", Delta = "0.001"))
	float FractureChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Effects", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0", Delta = "0.001"))
	float ContusionChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Ballistics", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0", Delta = "0.001"))
	float RicochetChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Weapon", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0", Delta = "0.001"))
	float JamChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Weapon", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0", Delta = "0.0001"))
	float WearoutChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Weapon", meta = (Delta = "0.0001"))
	float WearoutFactor = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Weapon", meta = (Delta = "0.01"))
	float AddRecoil = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Weapon", meta = (Delta = "0.01"))
	float AddAccuracy = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Weapon", meta = (Delta = "0.01"))
	float AddRapidity = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Ballistics", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01", Units = "m/s", ForceUnits = "m/s"))
	float MuzzleVelocity = 1.f;

	/** Доп. нагрев оружия при выстреле этим типом патронов (0..100). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Ammo|Weapon",
		meta = (ClampMin = "0.0", ClampMax = "100.0", UIMin = "0.0", UIMax = "100.0", Delta = "0.001"))
	float AddHeat = 0.f;

	UFUNCTION(BlueprintCallable, Category="Ammo|Shot")
	FShotAmmoProperties MakeShotAmmoProperties() const;
};

// Данные модуля снаряжения (НЕ экипировка), который может иметь собственное хранилище.
UCLASS(BlueprintType, Blueprintable)
class BACKTOZARAYSK_API UEquipModBaseItemData : public UItemBaseItemData
{
	GENERATED_BODY()
public:
	UEquipModBaseItemData()
	{
		DisplayName = FText::FromString(TEXT("Модуль"));
		bHasAdditionalStorage = false;
		AdditionalGridSize = FIntPoint(1, 1);
		AdditionalGrids = { FIntPoint(1, 1) };
		AdditionalGridOffsets = { FIntPoint(0, 0) };
		ModSlotSize = FIntPoint(1, 1);
	}

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Есть ли внутреннее хранилище (если false — UI/контекстное меню не показывает "Открыть")
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Mod|Storage")
	bool bHasAdditionalStorage = false;

	// Legacy/общий размер (bounding) — может использоваться как фолбэк
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Mod|Storage", meta=(EditCondition="bHasAdditionalStorage"))
	FIntPoint AdditionalGridSize = FIntPoint(0, 0);

	// Мульти‑гриды (как у разгрузки): размеры мини‑гридов в клетках
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Mod|Storage", meta=(EditCondition="bHasAdditionalStorage"))
	TArray<FIntPoint> AdditionalGrids;

	// Смещения мини‑гридов: Offset=(Col,Row) для табличной раскладки в UI
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Mod|Storage", meta=(EditCondition="bHasAdditionalStorage"))
	TArray<FIntPoint> AdditionalGridOffsets;

	// Персистентное содержимое (живёт вместе с самим ItemData)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Mod|Storage", meta=(EditCondition="bHasAdditionalStorage"))
	TArray<TObjectPtr<class UInventoryItemData>> PersistentStorage;

	/** Репликация placement-данных для PersistentStorage (вместо TMap). */
	UPROPERTY(ReplicatedUsing=OnRep_PersistentStorageRows)
	TArray<FRepPersistentStorageRow> RepPersistentStorageRows;

	// Позиции в мини‑гридах (локальные CellX/CellY). TMap нельзя помечать Replicated в UE — синхронизация через инвентарь/RPC при необходимости.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod|Storage", meta=(EditCondition="bHasAdditionalStorage"))
	TMap<TObjectPtr<class UInventoryItemData>, FIntPoint> StoredCellByItem;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod|Storage", meta=(EditCondition="bHasAdditionalStorage"))
	TMap<TObjectPtr<class UInventoryItemData>, FIntPoint> PersistentCellByItem;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod|Storage", meta=(EditCondition="bHasAdditionalStorage"))
	TMap<TObjectPtr<class UInventoryItemData>, bool> StoredRotByItem;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod|Storage", meta=(EditCondition="bHasAdditionalStorage"))
	TMap<TObjectPtr<class UInventoryItemData>, bool> PersistentRotByItem;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod|Storage", meta=(EditCondition="bHasAdditionalStorage"))
	TMap<TObjectPtr<class UInventoryItemData>, int32> StoredGridByItem;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mod|Storage", meta=(EditCondition="bHasAdditionalStorage"))
	TMap<TObjectPtr<class UInventoryItemData>, int32> PersistentGridByItem;

	// На будущее: сколько слотов под модификации занимает этот модуль (прямоугольник X/Y)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Mod|Slots", meta=(ClampMin="1", UIMin="1"))
	FIntPoint ModSlotSize = FIntPoint(1, 1);

	/** Точка отсчёта грида привязки в пространстве меша (X,Y,Z). Этой точкой мод цепляется к сетке на броне. Редактируется в редакторе грида мода. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Mod|Slots")
	FVector AttachmentGridOrigin = FVector::ZeroVector;

protected:
	UFUNCTION()
	void OnRep_PersistentStorageRows();
};

/** Данные мода оружия (крепление к сокетам по имени). */
UCLASS(BlueprintType, Blueprintable)
class BACKTOZARAYSK_API UWpnModBaseItemData : public UItemBaseItemData
{
	GENERATED_BODY()

public:
	UWpnModBaseItemData();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Sockets")
	TArray<FName> AvailableSocketNames;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Inventory", meta = (ClampMin = "0", UIMin = "0"))
	int32 AdditionalGridsLeft = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Inventory", meta = (ClampMin = "0", UIMin = "0"))
	int32 AdditionalGridsRight = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Inventory", meta = (ClampMin = "0", UIMin = "0"))
	int32 AdditionalGridsTop = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Inventory", meta = (ClampMin = "0", UIMin = "0"))
	int32 AdditionalGridsBottom = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Visual")
	FVector ModSocketVisualOffset = FVector::ZeroVector;

	/** Добавка к максимальной дальности полёта пули, м. Может быть < 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Stats", meta = (Delta = "1"))
	int32 AddMaxRange = 0;

	/** Добавка к прицельной дальности, м. Может быть < 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Stats", meta = (Delta = "1"))
	int32 AddSightingRange = 0;

	/** Добавка к эффективной дальности, м. Может быть < 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Stats", meta = (Delta = "1"))
	int32 AddEffectiveRange = 0;

	/** Добавка к изменению нагрева оружия (HeatFactor), может быть < 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Stats", meta = (Delta = "0.001"))
	float AddHeat = 0.f;

	/** Добавка к шансу клина (доли единицы), может быть < 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Stats", meta = (Delta = "0.001"))
	float AddJamChance = 0.f;

	/** Добавка к фактору износа, может быть < 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Stats", meta = (Delta = "0.001"))
	float AddWearoutFactor = 0.f;

	/** Добавка к шансу износа (доли единицы), может быть < 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Stats", meta = (Delta = "0.001"))
	float AddWearoutChance = 0.f;
};

UCLASS(BlueprintType, Blueprintable, meta = (DisplayName = "Weapon Mod Muzzle Device Base Item Data"))
class BACKTOZARAYSK_API UWpnModMuzzleDeviceBaseItemData : public UWpnModBaseItemData
{
	GENERATED_BODY()

public:
	UWpnModMuzzleDeviceBaseItemData();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Compatibility")
	EFirearmCaliber Caliber = EFirearmCaliber::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Muzzle", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.001"))
	float Suppression = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Stats", meta = (Delta = "0.01"))
	float AddAccuracyMoa = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Stats", meta = (Delta = "0.01"))
	float AddErgonomics = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Stats", meta = (Delta = "0.01"))
	float AddRecoilVertical = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Stats", meta = (Delta = "0.01"))
	float AddRecoilHorizontal = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Stats", meta = (Delta = "0.01"))
	float AddRapidity = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Stats", meta = (Delta = "1"))
	int32 AddMuzzleVelocity = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Stats", meta = (Delta = "0.01"))
	float AddSolidity = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Stats", meta = (Delta = "1"))
	int32 AddRange = 0;
};

UCLASS(BlueprintType, Blueprintable, meta = (DisplayName = "Weapon Mod Magazine Base Item Data"))
class BACKTOZARAYSK_API UWpnModMagBaseItemData : public UWpnModBaseItemData
{
	GENERATED_BODY()

public:
	UWpnModMagBaseItemData();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Compatibility")
	EFirearmCaliber Caliber = EFirearmCaliber::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Stats", meta = (Delta = "0.01"))
	float AddErgonomics = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Stats", meta = (Delta = "0.01"))
	float AddSolidity = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Stats", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.001"))
	float AddJamRate = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine", meta = (ClampMin = "0", UIMin = "0"))
	int32 AmmoCapacity = 1;

	/** Текущее число заряженных патронов в магазине (для UI). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine", meta = (ClampMin = "0", UIMin = "0"))
	int32 CurrentCapacity = 0;

	/** Скорость зарядки: патронов в секунду. Не может быть 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine", meta = (ClampMin = "0.001", UIMin = "0.001", Delta = "0.001"))
	float LoadSpeed = 1.0f;

	/** Какой тип патронов сейчас заряжен в магазине (нужно для разрядки в стаки). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine")
	FSoftClassPath LoadedAmmoItemDataClassPath;

	/**
	 * Ammo runtime properties snapshot.
	 * ВАЖНО: у патронов в этой игре часто используются instance-оверрайды (не только Icon/WorldMesh),
	 * поэтому магазин хранит значения прямо на себе, чтобы при подаче в патронник / разрядке
	 * не терять конкретный боеприпас (даже если класс ItemData общий UAmmoBaseItemData).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo", meta=(Delta="0.01"))
	float LoadedAmmo_AddRecoil = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo", meta=(Delta="0.01"))
	float LoadedAmmo_AddAccuracy = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo", meta=(Delta="0.01"))
	float LoadedAmmo_AddRapidity = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo", meta=(Delta="1"))
	int32 LoadedAmmo_MuzzleVelocity = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo", meta=(Delta="0.01"))
	float LoadedAmmo_AddHeat = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo", meta=(Delta="0.01"))
	float LoadedAmmo_WearoutFactor = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo", meta=(Delta="0.01"))
	float LoadedAmmo_WearoutChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo", meta=(Delta="0.01"))
	float LoadedAmmo_JamChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo", meta=(Delta="0.01"))
	float LoadedAmmo_RicochetChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo", meta=(Delta="0.01"))
	float LoadedAmmo_RicochetMinAngleDeg = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo", meta=(Delta="0.01"))
	float LoadedAmmo_RicochetMaxAngleDeg = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo", meta=(Delta="0.01"))
	float LoadedAmmo_RicochetEnergyLoss = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo", meta=(Delta="0.1"))
	float LoadedAmmo_DamageHuman = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo",
		meta=(ClampMin="0.0", UIMin="0.0", Units="kg", ForceUnits="kg", Delta="0.0001"))
	float LoadedAmmo_WeightKg = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo",
		meta=(ClampMin="0.001", UIMin="0.001", Units="mm", ForceUnits="mm", Delta="0.01"))
	float LoadedAmmo_BulletDiameterMm = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo",
		meta=(ClampMin="0.001", UIMin="0.001", Units="mm", ForceUnits="mm", Delta="0.01"))
	float LoadedAmmo_BulletLengthMm = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo", meta=(Delta="0.001"))
	float LoadedAmmo_MagnusCoef = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo")
	EBallisticModel LoadedAmmo_BallisticModel = EBallisticModel::G7;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo", meta=(Delta="0.0001"))
	float LoadedAmmo_BallisticCoefficient = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo",
		meta=(ClampMin="0.0", UIMin="0.0", Units="mm", ForceUnits="mm", Delta="0.1"))
	float LoadedAmmo_PenetrationMmRHA = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine|Ammo", meta=(Delta="0.0001"))
	float LoadedAmmo_PenetrationEnergyLossPerCm = 0.f;

	/** Какой MaxStack должен быть у этих патронов (важно для корректного стакинга при разрядке). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine", meta = (ClampMin = "1", UIMin = "1"))
	int32 LoadedAmmoMaxStack = 1;

	/**
	 * ВАЖНО: у патронов часто есть инстанс‑оверрайды (Icon/WorldMesh/AuthoritativePickupActorClass),
	 * которые задаются при подборе из мира (из Details актора) и могут не совпадать с дефолтами класса ItemData.
	 * Чтобы при разрядке на сервере создавались *точно такие же* патроны (и у клиента, и у сервера),
	 * сохраняем эти поля на уровне магазина и реплицируем их.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine")
	TObjectPtr<UTexture2D> LoadedAmmoIcon = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine")
	TObjectPtr<UObject> LoadedAmmoWorldMesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine")
	TSubclassOf<class AActor> LoadedAmmoAuthoritativePickupActorClass = nullptr;

	/** Идёт ли сейчас процесс зарядки/разрядки (для UI колёсика). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine")
	bool bCycleActive = false;

	/** Если bCycleActive=true: true=зарядка, false=разрядка. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "WpnMod|Magazine")
	bool bCycleLoading = false;
};

UCLASS(BlueprintType)
class BACKTOZARAYSK_API UInventoryItemData_2x1 : public UInventoryItemData
{
    GENERATED_BODY()
public:
    UInventoryItemData_2x1()
    {
        SizeInCellsX = 2;
        SizeInCellsY = 1;
        DisplayName = FText::FromString(TEXT("Параллелепипед"));
    }
};

UCLASS(BlueprintType)
class BACKTOZARAYSK_API UInventoryItemData_2x2 : public UInventoryItemData
{
    GENERATED_BODY()
public:
    UInventoryItemData_2x2()
    {
        SizeInCellsX = 2;
        SizeInCellsY = 2;
        DisplayName = FText::FromString(TEXT("Большой куб"));
    }
};

