#pragma once

#include "CoreMinimal.h"
#include "InventoryItemData.h"
#include "EquipmentSlotType.h"
#include "BackToZaraysk/GameData/Items/ArmorModSideGrid.h"
#include "BackToZaraysk/GameData/Items/FirearmCaliber.h"
#include "EquippableItemData.generated.h"

class AActor;
class UWpnModBaseItemData;

/** Один установленный на оружие модуль: сокет меша + данные мода. */
USTRUCT(BlueprintType)
struct BACKTOZARAYSK_API FInstalledWeaponMod
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Mods")
	TObjectPtr<UInventoryItemData> ModItemData = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Mods")
	FName SocketName = NAME_None;
};

/** Один установленный на броню модуль: ссылка на предмет-мод и позиция на сетке стороны. */
USTRUCT(BlueprintType)
struct BACKTOZARAYSK_API FInstalledArmorMod
{
	GENERATED_BODY()

	/** Данные предмета-мода (должен быть UEquipModBaseItemData или наследник). Содержимое хранилища мода хранится в нём. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armor|Mods")
	TObjectPtr<UInventoryItemData> ModItemData = nullptr;

	/** Сторона: 0=Front, 1=Back, 2=Left, 3=Right. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armor|Mods", meta = (ClampMin = "0", ClampMax = "3"))
	int32 SideIndex = 0;

	/** Ячейка сетки по X (левый нижний угол модуля). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armor|Mods", meta = (ClampMin = "0"))
	int32 CellX = 0;

	/** Ячейка сетки по Y (левый нижний угол модуля). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armor|Mods", meta = (ClampMin = "0"))
	int32 CellY = 0;
};

/**
 * Данные экипируемого предмета
 */
UCLASS(BlueprintType, Blueprintable, meta=(DisplayName="Equippable Item Data"))
class BACKTOZARAYSK_API UEquippableItemData : public UInventoryItemData
{
    GENERATED_BODY()
    
public:
    UEquippableItemData();
    
    // Тип слота экипировки
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Equipment")
    TEnumAsByte<EEquipmentSlotType> EquipmentSlot;

    // Можно ли модифицировать этот предмет (используется пока только для Armor)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Equipment|Mods")
    bool bIsModdable = false;

    // Сетки для установки модулей по сторонам (заполняется из AArmorBase при pickup/конструкторе)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing=OnRep_ModSideGrids, Category="Equipment|Mods")
    TArray<FArmorModSideGrid> ModSideGrids;

    /** Установленные на эту броню модули (позиция на сетке + ссылка на ModItemData с содержимым хранилища). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing=OnRep_InstalledMods, Category="Equipment|Mods")
    TArray<FInstalledArmorMod> InstalledMods;

    /** Занятые ячейки на стороне SideIndex (пары CellX,CellY). Используется для проверки при установке мода. */
    UFUNCTION(BlueprintCallable, Category = "Equipment|Mods")
    void GetOccupiedCellsForSide(int32 SideIndex, TSet<FIntPoint>& OutOccupied) const;

    /** Можно ли установить мод с размером Footprint в ячейку (CellX, CellY) на стороне SideIndex. */
    UFUNCTION(BlueprintCallable, Category = "Equipment|Mods")
    bool CanInstallModAt(int32 SideIndex, int32 CellX, int32 CellY, FIntPoint Footprint) const;

    /** Размер мода в ячейках сетки (для UEquipModBaseItemData — ModSlotSize, иначе 1x1). */
    UFUNCTION(BlueprintCallable, Category = "Equipment|Mods")
    static FIntPoint GetModFootprint(UInventoryItemData* ModItemData);

    /** Заполняет список гридов хранилищ от установленных модов (для отображения в UI брони). Содержимое берётся из ModItemData. */
    UFUNCTION(BlueprintCallable, Category = "Equipment|Mods")
    void GetModStorageGrids(TArray<FIntPoint>& OutGridSizes, TArray<UInventoryItemData*>& OutModItemData) const;

    /** Установить мод на бронь в ячейку (SideIndex, CellX, CellY). Возвращает true при успехе. Вызывающий должен убрать мод из инвентаря. */
    UFUNCTION(BlueprintCallable, Category = "Equipment|Mods")
    bool InstallMod(UInventoryItemData* ModItemData, int32 SideIndex, int32 CellX, int32 CellY);

    /** Снять мод по индексу в InstalledMods. Возвращает снятый ModItemData (положить в инвентарь или выбросить в мир). */
    UFUNCTION(BlueprintCallable, Category = "Equipment|Mods")
    UInventoryItemData* UninstallMod(int32 InstalledModIndex);

    /** Найти индекс установленного мода в ячейке (SideIndex, CellX, CellY). Возвращает -1 если пусто. */
    UFUNCTION(BlueprintCallable, Category = "Equipment|Mods")
    int32 GetInstalledModIndexAt(int32 SideIndex, int32 CellX, int32 CellY) const;

    // Меш для отображения на персонаже (может быть SkeletalMesh или StaticMesh)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing = OnRep_EquippedMesh, Category="Equipment|Visual")
    TObjectPtr<UObject> EquippedMesh = nullptr;

    // Класс pickup-актора, который будет использоваться при выбрасывании предмета в мир.
    // Если не задан, используется класс по умолчанию в зависимости от EquipmentSlot.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Equipment|Visual")
    TSubclassOf<AActor> PickupActorClass;
    
    // Имя сокета для прикрепления к персонажу (для оружия — не в руках / idle; см. Attach In Hand на Weapon Item Data)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Equipment|Visual")
    FName AttachSocketName = NAME_None;
    
    // Относительный трансформ при экипировке
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Equipment|Visual")
    FTransform RelativeTransform;
    
    // Экипирован ли предмет в данный момент
    UPROPERTY(BlueprintReadOnly, Category="Equipment|State")
    bool bIsEquipped = false;

    /** Локальный stub на клиенте, собранный из FRepEquipmentMirrorSlot (не владеет серверной логикой). */
    UPROPERTY(Transient, BlueprintReadOnly, Category="Equipment|Net")
    bool bIsClientVisualStub = false;
    
    // Размер дополнительного грида для хранения предметов (например, карманы жилета)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Equipment|Storage", meta=(EditCondition="bHasAdditionalStorage"))
    FIntPoint AdditionalGridSize = FIntPoint(0, 0);

    // Мульти-гриды для хранилища (например, разгрузочный жилет как набор независимых мини-гридов слева направо).
    // Если массив непустой — используем его как источник правды для размеров хранилища.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Equipment|Storage", meta=(EditCondition="bHasAdditionalStorage"))
    TArray<FIntPoint> AdditionalGrids;

    // Смещения (в клетках) для каждого мини‑грида AdditionalGrids относительно базовой точки в UI.
    // Индекс соответствует AdditionalGrids[i]. Если пусто или длина не совпадает — UI использует раскладку по умолчанию.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Equipment|Storage", meta=(EditCondition="bHasAdditionalStorage"))
    TArray<FIntPoint> AdditionalGridOffsets;
    
    // Есть ли дополнительный грид для хранения предметов
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Equipment|Storage")
    bool bHasAdditionalStorage = false;

    // Персистентное содержимое хранилища предмета (живёт вместе с самим ItemData).
    // Реплицируем, чтобы клиент мог открыть лежащую на земле экипировку и увидеть содержимое грида.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Equipment|Storage")
    TArray<TObjectPtr<class UInventoryItemData>> PersistentStorage;

    UPROPERTY(ReplicatedUsing=OnRep_PersistentStorageRows)
    TArray<FRepPersistentStorageRow> RepPersistentStorageRows;

    // Позиции предметов в гриде (CellX, CellY) по конкретному ItemData
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Equipment|Storage")
    TMap<TObjectPtr<class UInventoryItemData>, FIntPoint> StoredCellByItem;

    // Персистентная копия позиций для переживания выброса/подбора
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Equipment|Storage")
    TMap<TObjectPtr<class UInventoryItemData>, FIntPoint> PersistentCellByItem;

    // Флаг поворота предмета внутри дополнительного хранилища (runtime)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Equipment|Storage")
    TMap<TObjectPtr<class UInventoryItemData>, bool> StoredRotByItem;

    // Персистентная копия флага поворота
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Equipment|Storage")
    TMap<TObjectPtr<class UInventoryItemData>, bool> PersistentRotByItem;

    // Для многосекционных гридов (например, жилет из 6 мини‑гридов): в каком гриде лежит предмет
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Equipment|Storage")
    TMap<TObjectPtr<class UInventoryItemData>, int32> StoredGridByItem;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Equipment|Storage")
    TMap<TObjectPtr<class UInventoryItemData>, int32> PersistentGridByItem;

protected:
    UFUNCTION()
    void OnRep_EquippedMesh();

    UFUNCTION()
    void OnRep_InstalledMods();

    UFUNCTION()
    void OnRep_ModSideGrids();

	/** Пришли placement-данные внутреннего хранилища (для отображения world pickup/не экипированного предмета). */
	UFUNCTION()
	void OnRep_PersistentStorageRows();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};

/**
 * Данные базового шлема (по умолчанию 1x1, слот: Шлем)
 */
UCLASS(BlueprintType, Blueprintable, meta=(DisplayName="Helmet Base Item Data"))
class BACKTOZARAYSK_API UHelmetBaseItemData : public UEquippableItemData
{
    GENERATED_BODY()

public:
    UHelmetBaseItemData();
};

/**
 * Данные кепки Cap01 (на базе HelmetBase)
 */
UCLASS(BlueprintType, Blueprintable, meta=(DisplayName="Cap01 Item Data"))
class BACKTOZARAYSK_API UCap01ItemData : public UHelmetBaseItemData
{
    GENERATED_BODY()

public:
    UCap01ItemData();

    // Чтобы подхватывать новую иконку даже у ранее сохранённых/заспавненных инстансов (где Icon мог остаться старым),
    // после загрузки принудительно корректируем Icon.
    virtual void PostLoad() override;
};

/**
 * Данные тактического жилета 3x3
 */
UCLASS(BlueprintType, Blueprintable, meta=(DisplayName="Tactical Vest Item Data"))
class BACKTOZARAYSK_API UTacticalVestItemData : public UEquippableItemData
{
    GENERATED_BODY()
    
public:
    UTacticalVestItemData();
};

/**
 * Данные базового разгрузочного жилета (VestBase) — размер и конфигурация хранилища переопределяются в pickup-акторе (AVestBase)
 */
UCLASS(BlueprintType, Blueprintable, meta=(DisplayName="Vest Base Item Data"))
class BACKTOZARAYSK_API UVestBaseItemData : public UEquippableItemData
{
    GENERATED_BODY()

public:
    UVestBaseItemData();
};

/**
 * Данные рюкзака 8x6
 */
UCLASS(BlueprintType, Blueprintable, meta=(DisplayName="Backpack Item Data"))
class BACKTOZARAYSK_API UBackpackItemData : public UEquippableItemData
{
    GENERATED_BODY()
    
public:
    UBackpackItemData();
};

/**
 * Данные базового рюкзака (BackpackBase) — размер и размер хранилища переопределяются в pickup-акторе (ABackpackBase)
 */
UCLASS(BlueprintType, Blueprintable, meta=(DisplayName="Backpack Base Item Data"))
class BACKTOZARAYSK_API UBackpackBaseItemData : public UEquippableItemData
{
    GENERATED_BODY()

public:
    UBackpackBaseItemData();
};

/**
 * Данные базового пояса (BeltBase)
 */
UCLASS(BlueprintType, Blueprintable, meta=(DisplayName="Belt Base Item Data"))
class BACKTOZARAYSK_API UBeltBaseItemData : public UEquippableItemData
{
    GENERATED_BODY()

public:
    UBeltBaseItemData();
};

/**
 * Данные бронежилета 3x3 (без доп. хранилищ)
 */
UCLASS(BlueprintType, Blueprintable, meta=(DisplayName="Armor Base Item Data"))
class BACKTOZARAYSK_API UArmorBaseItemData : public UEquippableItemData
{
    GENERATED_BODY()

public:
    UArmorBaseItemData();
};

/**
 * Данные базового оружия (слот по умолчанию — оружие на ремне).
 */
UCLASS(BlueprintType, Blueprintable, meta = (DisplayName = "Weapon Base Item Data"))
class BACKTOZARAYSK_API UWeaponBaseItemData : public UEquippableItemData
{
	GENERATED_BODY()

public:
	UWeaponBaseItemData();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Сокет «в руках»; копируется из AWeaponBase::AttachInHandSocketName (BP пикапа). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Equipment|Visual", meta = (DisplayName = "Attach In Hand Socket Name"))
	FName AttachInHandSocketName = NAME_None;

	/**
	 * Сокеты, скрытые в окне модификации оружия; копируется из класса пикапа (AWeaponBase::ModSocketsHiddenFromModWindow).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Weapon|Mod Sockets")
	TArray<FName> ModSocketsHiddenFromModWindow;

	/** Установленные моды оружия (по одному на сокет). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing = OnRep_InstalledWeaponMods, Category = "Weapon|Mods")
	TArray<FInstalledWeaponMod> InstalledWeaponMods;

	/** Базовый размер иконки оружия в клетках до расширений модами (синхронизируется из пикапа). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Weapon|Mods")
	int32 WeaponInventoryBaseCellsX = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Weapon|Mods")
	int32 WeaponInventoryBaseCellsY = 1;

	/** Базовая масса оружия без установленных модов. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Weapon|Mods")
	float WeaponBaseWeightKg = 1.f;

	/** Коэффициент изменения прочности при использовании. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Weapon|Condition", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01"))
	float Solidity = 1.f;

	UFUNCTION()
	void OnRep_InstalledWeaponMods();

	/** Можно ли установить мод на указанный сокет (имя сокета на меше оружия). */
	bool CanInstallWeaponMod(FName SocketName, UWpnModBaseItemData* ModData) const;

	/** Установить мод на сокет. Вызывающий должен убрать предмет из инвентаря. */
	bool InstallWeaponMod(UInventoryItemData* ModItemData, FName SocketName);

	/** Снять мод по индексу в InstalledWeaponMods. */
	UInventoryItemData* UninstallWeaponMod(int32 InstalledIndex);

	int32 FindInstalledWeaponModIndexBySocket(FName SocketName) const;

	void RecomputeInventoryCellsWithWeaponMods();
};

/**
 * Данные огнестрельного оружия.
 */
UENUM(BlueprintType)
enum class EFirearmFireMode : uint8
{
	BoltAction UMETA(DisplayName = "Bolt Action"),
	SemiAuto UMETA(DisplayName = "Semi"),
	Burst UMETA(DisplayName = "Burst"),
	FullAuto UMETA(DisplayName = "Full Auto"),
};

/** Результирующие характеристики огнестрельного оружия (оружие + патрон + моды + скиллы). */
USTRUCT(BlueprintType)
struct BACKTOZARAYSK_API FFirearmFinalStats
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Final")
	float VerticalRecoil = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Final")
	float HorizontalRecoil = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Final")
	float AccuracyMoa = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Final")
	int32 MuzzleVelocityMps = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Final")
	float Ergonomics = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Final")
	float Rapidity = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Final")
	int32 SightingRangeM = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Final")
	int32 EffectiveRangeM = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Final")
	int32 MaxRangeM = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Final")
	float HeatFactor = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Final")
	float WearoutFactor = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Final")
	float WearoutChance = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Final")
	float JamChance = 0.f;
};

UCLASS(BlueprintType, Blueprintable, meta = (DisplayName = "Firearm Base Item Data"))
class BACKTOZARAYSK_API UFirearmBaseItemData : public UWeaponBaseItemData
{
	GENERATED_BODY()

public:
	UFirearmBaseItemData();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Ballistics")
	EFirearmCaliber Caliber = EFirearmCaliber::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Ballistics", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01"))
	float VerticalRecoil = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Ballistics", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01"))
	float HorizontalRecoil = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Ballistics", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01"))
	float AccuracyMoa = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Handling", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01"))
	float Ergonomics = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Handling", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.01"))
	float Rapidity = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Reliability", meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.001"))
	float JamRate = 0.f;

	/** Коэффициент износа (на сколько уменьшаем ConditionPercent при срабатывании износа). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Condition",
		meta = (ClampMin = "0.0", UIMin = "0.0", Delta = "0.001"))
	float WearoutFactor = 0.f;

	/** Шанс износа при выстреле (доли единицы). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Condition",
		meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0", Delta = "0.001"))
	float WearoutChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Feed", meta = (ClampMin = "0", UIMin = "0"))
	int32 Chambers = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Feed", meta = (ClampMin = "1", UIMin = "1"))
	int32 ChamberCapacity = 1;

	/** Текущее количество патронов в патронниках (в сумме по всем). Не может быть больше Chambers*ChamberCapacity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Feed", meta = (ClampMin = "0", UIMin = "0"))
	int32 CurrentChamberCapacity = 0;

	/** Какой тип патронов сейчас находится в патронниках (нужно для разрядки в стаки). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Feed")
	FSoftClassPath LoadedAmmoItemDataClassPath;

	// Ammo modifiers are often configured via runtime ItemInstance overrides (not via ammo class CDO),
	// so we replicate the effective modifiers of currently loaded ammo for correct client-side UI.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Feed")
	float LoadedAmmo_AddRecoil = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Feed")
	float LoadedAmmo_AddAccuracy = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Feed")
	float LoadedAmmo_AddRapidity = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Feed")
	float LoadedAmmo_MuzzleVelocity = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Feed")
	float LoadedAmmo_AddHeat = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Feed")
	float LoadedAmmo_WearoutFactor = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Feed")
	float LoadedAmmo_WearoutChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Feed")
	float LoadedAmmo_JamChance = 0.f;

	// Ricochet parameters from currently loaded ammo instance (for shot-time physics).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Feed",
		meta=(ClampMin="0.0", UIMin="0.0", ClampMax="1.0", UIMax="1.0", Delta="0.01"))
	float LoadedAmmo_RicochetChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Feed",
		meta=(ClampMin="0.0", UIMin="0.0", ClampMax="90.0", UIMax="90.0", Delta="0.1"))
	float LoadedAmmo_RicochetMinAngleDeg = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Feed",
		meta=(ClampMin="0.0", UIMin="0.0", ClampMax="90.0", UIMax="90.0", Delta="0.1"))
	float LoadedAmmo_RicochetMaxAngleDeg = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Feed",
		meta=(ClampMin="0.0", UIMin="0.0", ClampMax="1.0", UIMax="1.0", Delta="0.01"))
	float LoadedAmmo_RicochetEnergyLoss = 0.f;

	/** Damage to human from currently loaded ammo instance (runtime override-safe). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Firearm|Feed",
		meta=(ClampMin="0.0", UIMin="0.0", Delta="0.1"))
	float LoadedAmmo_DamageHuman = 0.f;

	// Full ballistics snapshot (ammo CDO may be generic, so we need runtime instance values).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Firearm|Feed",
		meta=(ClampMin="0.0", UIMin="0.0", Units="kg", ForceUnits="kg", Delta="0.0001"))
	float LoadedAmmo_WeightKg = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Firearm|Feed",
		meta=(ClampMin="0.001", UIMin="0.001", Units="mm", ForceUnits="mm", Delta="0.01"))
	float LoadedAmmo_BulletDiameterMm = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Firearm|Feed",
		meta=(ClampMin="0.001", UIMin="0.001", Units="mm", ForceUnits="mm", Delta="0.01"))
	float LoadedAmmo_BulletLengthMm = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Firearm|Feed",
		meta=(ClampMin="0.0", UIMin="0.0", Delta="0.001"))
	float LoadedAmmo_MagnusCoef = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Firearm|Feed")
	EBallisticModel LoadedAmmo_BallisticModel = EBallisticModel::G7;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Firearm|Feed",
		meta=(ClampMin="0.0", UIMin="0.0", Delta="0.0001"))
	float LoadedAmmo_BallisticCoefficient = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Firearm|Feed",
		meta=(ClampMin="0.0", UIMin="0.0", Units="mm", ForceUnits="mm", Delta="0.1"))
	float LoadedAmmo_PenetrationMmRHA = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Firearm|Feed",
		meta=(ClampMin="0.0", UIMin="0.0", Delta="0.0001"))
	float LoadedAmmo_PenetrationEnergyLossPerCm = 0.f;

	/** Текущий нагрев оружия (0..100). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Firearm|Heat",
		meta = (ClampMin = "0.0", ClampMax = "100.0", UIMin = "0.0", UIMax = "100.0", Delta = "0.001"))
	float CurrentHeat = 0.f;

	/** Осечка/заклинивание: оружие не стреляет, пока не передёрнуть затвор. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category="Firearm|Reliability")
	bool bJammed = false;

	/** Прибавка к нагреву при каждом выстреле (0..100). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Heat",
		meta = (ClampMin = "0.0", ClampMax = "100.0", UIMin = "0.0", UIMax = "100.0", Delta = "0.001"))
	float HeatFactor = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Range", meta = (ClampMin = "0", UIMin = "0"))
	int32 SightingRangeM = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Range", meta = (ClampMin = "0", UIMin = "0"))
	int32 EffectiveRangeM = 0;

	/** Максимальная дальность полёта пули, м. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Range", meta = (ClampMin = "0", UIMin = "0"))
	int32 MaxRangeM = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Ballistics", meta = (ClampMin = "0", UIMin = "0"))
	int32 MuzzleVelocityMps = 0;

	/** Шаг нарезов ствола, мм/оборот (twist rate). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Ballistics", meta=(ClampMin="0.001", UIMin="0.001", Units="mm", ForceUnits="mm", Delta="0.1"))
	float TwistRateMmPerTurn = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|Condition", meta = (ClampMin = "0", ClampMax = "100", UIMin = "0", UIMax = "100"))
	int32 ConditionPercent = 100;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|FireMode")
	bool bBoltAction = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|FireMode", meta = (EditCondition = "!bBoltAction"))
	bool bSemiAuto = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|FireMode", meta = (EditCondition = "!bBoltAction"))
	bool bFullAuto = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|FireMode", meta = (EditCondition = "!bBoltAction"))
	bool bBurstFire = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Firearm|FireMode",
		meta = (EditCondition = "bBurstFire && !bBoltAction", ClampMin = "2", UIMin = "2"))
	int32 BurstShotsPerPull = 2;

	/** Текущий выбранный режим огня. Переключается по B. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Firearm|FireMode")
	EFirearmFireMode CurrentFireMode = EFirearmFireMode::SemiAuto;

	/** Итоговые статы (рассчитано на сервере; реплицируется клиенту для UI/визуала). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Firearm|Final")
	FFirearmFinalStats FinalStats;

	/** Серверный антиспам по скорострельности (сек). Не реплицируется. */
	UPROPERTY(Transient)
	float LastShotServerTimeSeconds = -1000.f;
};

/**
 * Данные пистолета: экипируется только в кобуру.
 */
UCLASS(BlueprintType, Blueprintable, meta = (DisplayName = "Pistol Base Item Data"))
class BACKTOZARAYSK_API UPistolBaseItemData : public UFirearmBaseItemData
{
	GENERATED_BODY()

public:
	UPistolBaseItemData();

	virtual void PostLoad() override;
};

UCLASS(BlueprintType, Blueprintable, meta = (DisplayName = "Bladed Base Item Data"))
class BACKTOZARAYSK_API UBladedBaseItemData : public UWeaponBaseItemData
{
	GENERATED_BODY()

public:
	UBladedBaseItemData();
};

UCLASS(BlueprintType, Blueprintable, meta = (DisplayName = "Throwable Base Item Data"))
class BACKTOZARAYSK_API UThrowableBaseItemData : public UWeaponBaseItemData
{
	GENERATED_BODY()

public:
	UThrowableBaseItemData();
};

UCLASS(BlueprintType, Blueprintable, meta = (DisplayName = "Magic Base Item Data"))
class BACKTOZARAYSK_API UMagicBaseItemData : public UWeaponBaseItemData
{
	GENERATED_BODY()

public:
	UMagicBaseItemData();
};

/**
 * Бронежилет (bege) — на базе ArmorBase, но с моделью SK_Bulletproof_Bege
 * Размер: 3x3, слот: Бронежилет, без доп. хранилищ
 */
UCLASS(BlueprintType, Blueprintable, meta=(DisplayName="Bulletproof Vest Bege Item Data"))
class BACKTOZARAYSK_API UBulletproofVestBegeItemData : public UEquippableItemData
{
    GENERATED_BODY()

public:
    UBulletproofVestBegeItemData();
};
