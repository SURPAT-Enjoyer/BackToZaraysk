#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InventoryItemData.h"
#include "EquipmentSlotType.h"
#include "UObject/SoftObjectPath.h"
#include "InventoryNetTypes.h"
#include "BackToZaraysk/GameData/Items/ArmorModSideGrid.h"
#include "InventoryComponent.generated.h"

class AActor;
class AContainerBase;
class UEquippableItemData;
class UWpnModMagBaseItemData;
class UAmmoBaseItemData;
class UFirearmBaseItemData;
class UBTZBotLoadoutProfile;
class UBTZBotLoadoutBuilder;

/** Один установленный мод в зеркале экипировки (без UObject* с сервера). */
USTRUCT()
struct FRepMirrorInstalledMod
{
	GENERATED_BODY()

	UPROPERTY()
	int32 SideIndex = 0;

	UPROPERTY()
	int32 CellX = 0;

	UPROPERTY()
	int32 CellY = 0;

	UPROPERTY()
	int32 FootprintX = 1;

	UPROPERTY()
	int32 FootprintY = 1;

	UPROPERTY()
	FSoftObjectPath ModWorldMeshPath;

	UPROPERTY()
	FSoftClassPath ModItemClassPath;

	UPROPERTY()
	FVector AttachmentGridOrigin = FVector::ZeroVector;

	/** Нужно для клиентского stub: без этого GetModStorageGrids / UI «Открыть» не совпадают с сервером. */
	UPROPERTY()
	bool bHasAdditionalStorage = false;

	UPROPERTY()
	FIntPoint AdditionalGridSize = FIntPoint(0, 0);

	UPROPERTY()
	TArray<FIntPoint> AdditionalGrids;

	UPROPERTY()
	TArray<FIntPoint> AdditionalGridOffsets;
};

/** Зеркало установленного мода оружия (без UObject*). */
USTRUCT()
struct FRepMirrorInstalledWeaponMod
{
	GENERATED_BODY()

	UPROPERTY()
	FName SocketName = NAME_None;

	UPROPERTY()
	FSoftObjectPath ModWorldMeshPath;

	UPROPERTY()
	FSoftClassPath ModItemClassPath;

	UPROPERTY()
	FVector ModSocketVisualOffset = FVector::ZeroVector;

	UPROPERTY()
	int32 AdditionalGridsLeft = 0;

	UPROPERTY()
	int32 AdditionalGridsRight = 0;

	UPROPERTY()
	int32 AdditionalGridsTop = 0;

	UPROPERTY()
	int32 AdditionalGridsBottom = 0;

	UPROPERTY()
	TArray<FName> AvailableSocketNames;

	// ---- Stats (for client visual stub tooltips / "Details") ----
	UPROPERTY()
	int32 AddMaxRange = 0;

	UPROPERTY()
	int32 AddSightingRange = 0;

	UPROPERTY()
	int32 AddEffectiveRange = 0;

	UPROPERTY()
	float AddHeat = 0.f;

	UPROPERTY()
	float AddJamChance = 0.f;

	UPROPERTY()
	float AddWearoutFactor = 0.f;

	UPROPERTY()
	float AddWearoutChance = 0.f;

	// Muzzle-device specific (if mod class derives from UWpnModMuzzleDeviceBaseItemData)
	UPROPERTY()
	float Muzzle_AddAccuracyMoa = 0.f;

	UPROPERTY()
	float Muzzle_AddErgonomics = 0.f;

	UPROPERTY()
	float Muzzle_AddRecoilVertical = 0.f;

	UPROPERTY()
	float Muzzle_AddRecoilHorizontal = 0.f;

	UPROPERTY()
	float Muzzle_AddRapidity = 0.f;

	UPROPERTY()
	int32 Muzzle_AddMuzzleVelocity = 0;

	UPROPERTY()
	float Muzzle_Suppression = 1.f;

	// Magazine specific (if mod class derives from UWpnModMagBaseItemData)
	UPROPERTY()
	float Mag_AddErgonomics = 0.f;
};

USTRUCT()
struct FFlatEquipmentSlot
{
	GENERATED_BODY()

	UPROPERTY()
	TEnumAsByte<EEquipmentSlotType> Slot = EEquipmentSlotType::None;

	UPROPERTY()
	TObjectPtr<UEquippableItemData> Item = nullptr;
};

USTRUCT()
struct FFlatItemPosRow
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UInventoryItemData> Item = nullptr;

	UPROPERTY()
	int32 Position = 0;
};

USTRUCT()
struct FFlatPocketRow
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UInventoryItemData> Item = nullptr;

	UPROPERTY()
	int32 PocketIndex = 0;

	UPROPERTY()
	int32 CellX = 0;

	UPROPERTY()
	int32 CellY = 0;

	UPROPERTY()
	bool bRot = false;
};

/** Место предмета во внутреннем хранилище экипировки (рюкзак/жилет) для клиентского зеркала. */
USTRUCT()
struct FRepAdditionalStorageItemRow
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UInventoryItemData> Item = nullptr;

	/** Индекс мини-грида (для одногрида 0). */
	UPROPERTY()
	int32 GridIdx = 0;

	/** Локальная клетка внутри мини-грида. */
	UPROPERTY()
	int32 CellX = 0;

	UPROPERTY()
	int32 CellY = 0;

	UPROPERTY()
	bool bRot = false;
};

/** Репликация экипировки без UObject-указателей: клиент строит stub для UI и мешей. */
USTRUCT()
struct FRepEquipmentMirrorSlot
{
	GENERATED_BODY()

	UPROPERTY()
	TEnumAsByte<EEquipmentSlotType> Slot = EEquipmentSlotType::None;

	UPROPERTY()
	FSoftObjectPath EquippedMeshPath;

	UPROPERTY()
	FText DisplayName;

	UPROPERTY()
	FName AttachSocketName = NAME_None;

	/** Только для UWeaponBaseItemData: сокет «в руках». */
	UPROPERTY()
	FName AttachInHandSocketName = NAME_None;

	UPROPERTY()
	int32 WeaponInventoryBaseCellsX = 1;

	UPROPERTY()
	int32 WeaponInventoryBaseCellsY = 1;

	UPROPERTY()
	FTransform RelativeTransform;

	UPROPERTY()
	int32 SizeInCellsX = 1;

	UPROPERTY()
	int32 SizeInCellsY = 1;

	UPROPERTY()
	FSoftObjectPath IconPath;

	/** Класс UInventoryItemData/UEquippableItemData на сервере — клиент создаёт stub того же типа (IsA, выбор pickup). */
	UPROPERTY()
	FSoftClassPath ItemDataClassPath;

	/** Явный класс пикапа с сервера (если задан в данных). */
	UPROPERTY()
	FSoftClassPath PickupActorClassPath;

	/** Копия полей UEquippableItemData для совпадения клиентского stub с сервером (рюкзак/жилет и т.д.). */
	UPROPERTY()
	bool bHasAdditionalStorage = false;

	UPROPERTY()
	FIntPoint AdditionalGridSize = FIntPoint(0, 0);

	UPROPERTY()
	TArray<FIntPoint> AdditionalGrids;

	UPROPERTY()
	TArray<FIntPoint> AdditionalGridOffsets;

	UPROPERTY()
	float WeightKg = 1.f;

	UPROPERTY()
	bool bRotatable = true;

	UPROPERTY()
	FSoftObjectPath WorldMeshPath;

	UPROPERTY()
	bool bIsModdable = false;

	UPROPERTY()
	TArray<FArmorModSideGrid> ModSideGridsMirror;

	UPROPERTY()
	TArray<FRepMirrorInstalledMod> InstalledModsMirror;

	UPROPERTY()
	TArray<FRepMirrorInstalledWeaponMod> InstalledWeaponModsMirror;

	/** Содержимое внутреннего хранилища экипировки (рюкзак/жилет) + placement-карты. */
	UPROPERTY()
	TArray<FRepAdditionalStorageItemRow> AdditionalStorageItemsMirror;

	/** Только для огнестрела: сколько патронов в патронниках (суммарно). */
	UPROPERTY()
	int32 FirearmCurrentChamberCapacity = 0;

	/** Только для огнестрела: какой тип патронов заряжен (нужно для UI/разрядки). */
	UPROPERTY()
	FSoftClassPath FirearmLoadedAmmoItemDataClassPath;

	// ---- Firearm base stats (for client visual stub tooltips / "Details") ----
	UPROPERTY()
	float Firearm_VerticalRecoil = 0.f;

	UPROPERTY()
	float Firearm_HorizontalRecoil = 0.f;

	UPROPERTY()
	float Firearm_AccuracyMoa = 0.f;

	UPROPERTY()
	int32 Firearm_MuzzleVelocityMps = 0;

	UPROPERTY()
	float Firearm_Ergonomics = 0.f;

	UPROPERTY()
	float Firearm_Rapidity = 0.f;

	UPROPERTY()
	int32 Firearm_SightingRangeM = 0;

	UPROPERTY()
	int32 Firearm_EffectiveRangeM = 0;

	UPROPERTY()
	int32 Firearm_MaxRangeM = 0;

	UPROPERTY()
	float Firearm_HeatFactor = 0.f;

	UPROPERTY()
	float Firearm_WearoutFactor = 0.f;

	UPROPERTY()
	float Firearm_WearoutChance = 0.f;

	UPROPERTY()
	float Firearm_JamRate = 0.f;
};

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class BACKTOZARAYSK_API UInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

	friend class UBTZBotLoadoutBuilder;
	friend class FBTZBotLoadoutItemFactory;
	friend class FBTZStoragePlacement;

public:
	UInventoryComponent();

	// Простой рюкзак: список предметов
	UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category="Inventory")
	TArray<TObjectPtr<UInventoryItemData>> BackpackItems;
	
	// Карта для сохранения позиций предметов при экипировке
	UPROPERTY()
	TMap<TObjectPtr<UInventoryItemData>, int32> ItemPositions;

	UFUNCTION(BlueprintCallable, Category="Inventory")
	bool AddToBackpack(UInventoryItemData* Item);

	UFUNCTION(BlueprintCallable, Category="Inventory")
	UInventoryItemData* RemoveLastFromBackpack();

	UFUNCTION(BlueprintCallable, Category="Inventory")
	bool RemoveSpecificFromBackpack(UInventoryItemData* Item);
	
	// Функция для восстановления предмета на исходной позиции
	UFUNCTION(BlueprintCallable, Category="Inventory")
	bool RestoreItemToPosition(UInventoryItemData* Item);

	// Слоты экипировки
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Equipment Slots")
	TMap<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*> EquipmentSlots;
	
	// Дополнительные инвентари для экипированных предметов (например, карманы жилета)
	TMap<TObjectPtr<UEquippableItemData>, TArray<TObjectPtr<UInventoryItemData>>> EquipmentStorage;

	// Экипировать предмет из инвентаря
	UFUNCTION(BlueprintCallable, Category="Equipment")
	bool EquipItemFromInventory(UEquippableItemData* Item);

	// Снять предмет в инвентарь
	UFUNCTION(BlueprintCallable, Category="Equipment")
	bool UnequipItemToInventory(EEquipmentSlotType SlotType, bool bDropToWorld = false);
	
	// Функции для работы с дополнительными инвентарями экипировки
	UFUNCTION(BlueprintCallable, Category="Equipment Storage")
	bool AddToEquipmentStorage(UEquippableItemData* Equipment, UInventoryItemData* Item);
	
	UFUNCTION(BlueprintCallable, Category="Equipment Storage")
	bool RemoveFromEquipmentStorage(UEquippableItemData* Equipment, UInventoryItemData* Item);
    // Полное удаление: из оперативного и персистентного хранилища, с очисткой позиций
    UFUNCTION(BlueprintCallable, Category="Equipment Storage")
    bool RemoveCompletelyFromEquipmentStorage(UEquippableItemData* Equipment, UInventoryItemData* Item);
	
	UFUNCTION(BlueprintCallable, Category="Equipment Storage")
	TArray<UInventoryItemData*> GetEquipmentStorageItems(UEquippableItemData* Equipment);

    // Удалить предмет из любого хранения (рюкзак, хранилища экипировки, пояс и карманы)
    UFUNCTION(BlueprintCallable, Category="Inventory")
    bool RemoveFromAnyStorage(UInventoryItemData* Item);

    // Перемещение предметов по DnD
    UFUNCTION(BlueprintCallable, Category="Inventory")
    bool MoveItemToVest(UInventoryItemData* Item);
    UFUNCTION(BlueprintCallable, Category="Inventory")
    bool MoveItemToPocket(int32 PocketIndex, UInventoryItemData* Item);

    // Получить экипированный предмет
	UFUNCTION(BlueprintCallable, Category="Equipment")
	UEquippableItemData* GetEquippedItem(EEquipmentSlotType SlotType) const;

	/** Снять мод с брони по индексу. Мод и его содержимое возвращаются в инвентарь; при нехватке места — выброс в мир. */
	UFUNCTION(BlueprintCallable, Category="Equipment|Mods")
	bool UninstallArmorMod(UEquippableItemData* ArmorItemData, int32 InstalledModIndex);
	
	// Синхронизировать состояние с EquipmentComponent
	UFUNCTION(BlueprintCallable, Category="Equipment")
	bool SyncWithEquipmentComponent();

    // Новая логика подбора: попытаться экипировать или поместить в хранилища по приоритету
    UFUNCTION(BlueprintCallable, Category="Inventory")
    bool TryPickupItem(UInventoryItemData* Item);

	/** Сервер: есть ли место под предмет (свободный слот экипировки или ячейка в гридах). Без изменения инвентаря. */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	bool CanAcceptPickupItem(const UInventoryItemData* Item) const;

	/** Сервер: перепривязать предмет к владельцу инвентаря и зарегистрировать для репликации (пикап с земли, бот). */
	void AuthorityRegisterPickupItem(UInventoryItemData* Item);

	/** Сервер: выдать экипировку боту/NPC по Data Asset профилю (фракция/ранг задаются в профиле или на боте). */
	UFUNCTION(BlueprintCallable, Category="Inventory|Loadout")
	bool AuthorityApplyBotLoadout(const UBTZBotLoadoutProfile* Profile, int32 RandomSeed = 0);

	/** Сервер: полная очистка инвентаря перед восстановлением из save. */
	void AuthorityClearInventoryForSaveRestore();

    // Пояс и карманы (теперь карманы многоклеточные)
    UPROPERTY(Replicated)
    TArray<TObjectPtr<UInventoryItemData>> BeltStorageItems; // 8x2 как раньше
    UPROPERTY(Replicated)
    TArray<TObjectPtr<UInventoryItemData>> Pocket1Items;
    UPROPERTY(Replicated)
    TArray<TObjectPtr<UInventoryItemData>> Pocket2Items;
    UPROPERTY(Replicated)
    TArray<TObjectPtr<UInventoryItemData>> Pocket3Items;
    UPROPERTY(Replicated)
    TArray<TObjectPtr<UInventoryItemData>> Pocket4Items;

    /** Зеркало EquipmentSlots для репликации (TMap не реплицируется). */
    UPROPERTY(ReplicatedUsing = OnRep_RepEquipmentSlots)
    TArray<FFlatEquipmentSlot> RepEquipmentSlots;

    /** То же без UObject: надёжно доходит до owning client (меш/иконка/слот). */
    UPROPERTY(ReplicatedUsing = OnRep_RepEquipmentMirror)
    TArray<FRepEquipmentMirrorSlot> RepEquipmentMirror;

    /** Зеркало ItemPositions (TMap не реплицируется). */
    UPROPERTY(ReplicatedUsing = OnRep_RepInventoryMaps)
    TArray<FFlatItemPosRow> RepItemPositions;

    /** Зеркало PocketIndexByItem / PocketCellByItem / PocketRotByItem. */
    UPROPERTY(ReplicatedUsing = OnRep_RepInventoryMaps)
    TArray<FFlatPocketRow> RepPocketRows;

    /** Публичное зеркало раскладки трупа (для лутающих клиентов; COND_OwnerOnly не подходит для AI). */
    UPROPERTY(ReplicatedUsing = OnRep_RepCorpseLootPublicMaps)
    TArray<FFlatItemPosRow> RepCorpseLootItemPositions;

    UPROPERTY(ReplicatedUsing = OnRep_RepCorpseLootPublicMaps)
    TArray<FFlatPocketRow> RepCorpseLootPocketRows;

    UPROPERTY(ReplicatedUsing = OnRep_RepCorpseLootPublicMaps)
    TArray<TObjectPtr<UInventoryItemData>> RepCorpseLootBackpackItems;

    UPROPERTY(ReplicatedUsing = OnRep_RepCorpseLootPublicMaps)
    TArray<TObjectPtr<UInventoryItemData>> RepCorpseLootBeltItems;

    // Отображение предметов в карманах: какой карман и какая ячейка внутри него занята предметом
    UPROPERTY()
    TMap<TObjectPtr<UInventoryItemData>, int32> PocketIndexByItem;   // 1..4

    UPROPERTY()
    TMap<TObjectPtr<UInventoryItemData>, FIntPoint> PocketCellByItem; // CellX,CellY в пределах мини-грида

    UPROPERTY()
    TMap<TObjectPtr<UInventoryItemData>, bool> PocketRotByItem;

    bool HasSpaceInGridLike(const FIntPoint& GridSize, const TArray<TObjectPtr<UInventoryItemData>>& Items, int32 ItemSizeX, int32 ItemSizeY) const;
    bool AddToGridLike(TArray<TObjectPtr<UInventoryItemData>>& Items, const FIntPoint& GridSize, UInventoryItemData* Item);

    // Прямое размещение предмета в указанную ячейку кармана (используется DnD по ячейкам)
    bool MoveItemToPocketAt(int32 PocketIndex, int32 CellX, int32 CellY, bool bRotated, UInventoryItemData* Item);

    /** Проверка занятости прямоугольника в кармане (для UI DnD). */
    bool IsRectFreeInPocket(int32 PocketIndex, int32 StartX, int32 StartY, int32 SX, int32 SY, const UInventoryItemData* Ignored) const;

    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UFUNCTION()
    void OnRep_RepEquipmentSlots();

    UFUNCTION()
    void OnRep_RepEquipmentMirror();

    UFUNCTION()
    void OnRep_RepInventoryMaps();

    UFUNCTION()
    void OnRep_RepCorpseLootPublicMaps();

    /** Клиент-лутер: применить публичные зеркала трупа к локальным TMap (карманы/позиции). */
    void ApplyCorpseLootViewerState();

    void FlushInventoryReplication();

    /** Сервер: сразу пересобрать зеркала репликации и форсировать отправку (после подбора/экипировки). */
    void PushInventoryReplicationNow();

    /** Клиент/сервер: описать положение предмета для Server_DropItemToWorld (stub или поиск по контейнерам). */
    bool TryBuildNetDropLocationFromItem(UInventoryItemData* Item, FInventoryNetDropLocation& Out) const;

    /** Сервер: получить реальный предмет по описанию (валидация без доверия клиентскому UObject*). */
    UInventoryItemData* ResolveItemFromNetDropLocation(const FInventoryNetDropLocation& Loc) const;

    /** Сервер: убрать из инвентаря и заспавнить пикап с тем же ItemInstance (как в UI «Выбросить»). */
    bool AuthorityDropItemToWorld(UInventoryItemData* Item);

    /**
     * Сервер: предмет покидает инвентарь и переходит на актор в мире (пикап).
     * Снимает регистрацию реплицируемого субобъекта и переносит outer на WorldActor.
     */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Net")
    void DetachInventoryItemForWorldActor(UInventoryItemData* Item, AActor* WorldActor);

    /** Проверка владения предметом (для серверных RPC DnD). */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Net")
    bool NetIsOwnedItem(UInventoryItemData* Item) const;

    /** Сервер: экипировка из DnD в слот (логика как в UI). */
    bool TryEquipFromDragToSlot(UEquippableItemData* Item);

    /** Сервер: размещение в мини-сетке жилета с валидацией пересечений. */
    bool TryApplyVestGridPlacement(UInventoryItemData* Item, int32 VestLocalIdx, int32 LocalCellX, int32 LocalCellY, bool bRotated);

    /** Сервер: размещение в мини-сетке экипированного рюкзака (как DnD по области «рюкзакN»). */
    bool TryApplyBackpackGridPlacement(UInventoryItemData* Item, int32 BackpackGridIdx, int32 LocalCellX, int32 LocalCellY, bool bRotated);

    /** Сервер: установить мод на броню (валидация через NetDropLocation). */
    bool AuthorityInstallArmorMod(const FInventoryNetDropLocation& ArmorLoc, const FInventoryNetDropLocation& ModLoc, int32 SideIndex, int32 CellX, int32 CellY);

    /** Сервер: снять мод с брони по сетевому описанию предмета-брони. */
    bool AuthorityUninstallArmorMod(const FInventoryNetDropLocation& ArmorLoc, int32 InstalledModIndex);

	/** Установить мод оружия на сокет (сервер). */
	bool AuthorityInstallWeaponMod(const FInventoryNetDropLocation& WeaponLoc, const FInventoryNetDropLocation& ModLoc, FName SocketName);

	/** Снять мод оружия по индексу. */
	bool AuthorityUninstallWeaponMod(const FInventoryNetDropLocation& WeaponLoc, int32 InstalledWeaponModIndex);

	bool UninstallWeaponMod(class UWeaponBaseItemData* WeaponItemData, int32 InstalledWeaponModIndex);

    /**
     * Сервер: DnD в хранилище EquipMod / экипировки (в т.ч. контейнер в мире).
     * StorageContextActor: AContainerBase или APickupBase с открытым хранилищем; иначе nullptr и используется StorageOwnerFallbackLoc.
     */
    bool AuthorityApplyEquipModStoragePlacement(
        AActor* StorageContextActor,
        const FInventoryNetDropLocation& StorageOwnerFallbackLoc,
        int32 MiniGridIdx,
        int32 CellX,
        int32 CellY,
        bool bRotated,
        UInventoryItemData* ItemMaybeNull,
        const FInventoryNetDropLocation& ItemFallbackLoc);

	/** Server: зарегистрировать предметы и зеркала репликации без переноса в CorpseLootStorage. */
	bool AuthorityPrepareCorpseLootReplication();

	/** Предмет принадлежит этому инвентарю (экипировка, карманы, хранилища экипировки). */
	bool ContainsItem(UInventoryItemData* Item) const;

	/** Сервер: найти инвентарь мёртвого персонажа, владеющего предметом (для лута). */
	static UInventoryComponent* FindCorpseInventoryOwningItem(UWorld* World, UInventoryItemData* Item);

	/**
	 * Сервер: подготовить DnD в DestInv — снять с другого инвентаря (игрок↔труп) и перерегистрировать репликацию.
	 * OutSourceInv == DestInv для переноса внутри одного инвентаря.
	 */
	static bool AuthorityPrepareLootDnDTransfer(
		UInventoryItemData* Item,
		UInventoryComponent* DestInv,
		class APlayerCharacter* Looter,
		UInventoryComponent*& OutSourceInv);

	/** Сервер: сложить стаки патронов/денег при DnD «стак на стак». */
	bool AuthorityMergeAmmoStacks(
		UInventoryItemData* TargetMaybeNull,
		const FInventoryNetDropLocation& TargetFallbackLoc,
		UInventoryItemData* SourceMaybeNull,
		const FInventoryNetDropLocation& SourceFallbackLoc);

	/** Сервер: удалить предмет из инвентаря без дропа в мир (продажа и т.п.). */
	bool AuthorityRemoveOwnedItemPermanently(UInventoryItemData* Item);

	/** Сервер (бот): дозарядить магазин до ёмкости доступными патронами подходящего калибра (без таймера). */
	bool AuthorityBotTopOffMagazine(class UWpnModMagBaseItemData* Magazine);

	/** Сервер: начать последовательную зарядку магазина из стака патронов (по 1 патрону). */
	bool AuthorityStartLoadMagazine(
		UWpnModMagBaseItemData* MagazineMaybeNull,
		const FInventoryNetDropLocation& MagazineFallbackLoc,
		UAmmoBaseItemData* SourceAmmoMaybeNull,
		const FInventoryNetDropLocation& SourceAmmoFallbackLoc);

	/** Сервер: начать последовательную разрядку магазина (по 1 патрону). */
	bool AuthorityStartUnloadMagazine(
		UWpnModMagBaseItemData* MagazineMaybeNull,
		const FInventoryNetDropLocation& MagazineFallbackLoc);

	/** Сервер: зарядить патроны в патронники оружия из стака (DnD ammo -> firearm). */
	bool AuthorityLoadAmmoIntoFirearmChambers(
		UFirearmBaseItemData* FirearmMaybeNull,
		const FInventoryNetDropLocation& FirearmFallbackLoc,
		UAmmoBaseItemData* SourceAmmoMaybeNull,
		const FInventoryNetDropLocation& SourceAmmoFallbackLoc);

	/** Сервер: разрядить патронники оружия в стаки. */
	bool AuthorityUnloadFirearmChambers(
		UFirearmBaseItemData* FirearmMaybeNull,
		const FInventoryNetDropLocation& FirearmFallbackLoc);

	bool AuthorityUnloadFirearmChambers_Debug(
		UFirearmBaseItemData* FirearmMaybeNull,
		const FInventoryNetDropLocation& FirearmFallbackLoc,
		FString& OutReason);

	/** Сервер: извлечь установленный магазин (weapon mod) из огнестрела. */
	bool AuthorityExtractFirearmMagazine(
		UFirearmBaseItemData* FirearmMaybeNull,
		const FInventoryNetDropLocation& FirearmFallbackLoc);

	/** Сервер: положить предмет по приоритету перезарядки: Belt -> Vest/Armor -> Pockets -> drop. (Backpack игнорируется) */
	bool AuthorityPlaceItem_ReloadPriority(UInventoryItemData* Item);

	/** Сервер: отщипнуть часть стака (патроны/деньги) и автоматически положить новый стак в инвентарь. */
	bool AuthoritySplitStackAutoPlace(
		UInventoryItemData* SourceMaybeNull,
		const FInventoryNetDropLocation& SourceFallbackLoc,
		int32 SplitAmount);

	/** Сервер: отщипнуть часть стака патронов и положить новый стак в клетку рюкзака. */
	bool AuthoritySplitAmmoStackToBackpackCell(
		UInventoryItemData* SourceMaybeNull,
		const FInventoryNetDropLocation& SourceFallbackLoc,
		int32 BackpackGridIdx,
		int32 CellX,
		int32 CellY,
		bool bRotated,
		int32 SplitAmount);

	/** Сервер: отщипнуть часть стака патронов и положить новый стак в клетку кармана. */
	bool AuthoritySplitAmmoStackToPocketCell(
		UInventoryItemData* SourceMaybeNull,
		const FInventoryNetDropLocation& SourceFallbackLoc,
		int32 PocketIndex,
		int32 CellX,
		int32 CellY,
		bool bRotated,
		int32 SplitAmount);

	/** Сервер: отщипнуть часть стака патронов и положить новый стак в клетку жилета. */
	bool AuthoritySplitAmmoStackToVestCell(
		UInventoryItemData* SourceMaybeNull,
		const FInventoryNetDropLocation& SourceFallbackLoc,
		int32 VestLocalIdx,
		int32 CellX,
		int32 CellY,
		bool bRotated,
		int32 SplitAmount);

	/** Сервер: отщипнуть часть стака патронов и положить новый стак в клетку внешнего хранилища/контейнера (EquipModStorage RPC). */
	bool AuthoritySplitAmmoStackToEquipModStorageCell(
		AActor* StorageContextActor,
		const FInventoryNetDropLocation& StorageOwnerFallbackLoc,
		int32 MiniGridIdx,
		int32 CellX,
		int32 CellY,
		bool bRotated,
		UInventoryItemData* SourceMaybeNull,
		const FInventoryNetDropLocation& SourceFallbackLoc,
		int32 SplitAmount);

	/** Сервер: вариант split во внешнем хранилище, где source адресуется индексом в PersistentStorage (без передачи UObject* в RPC). */
	bool AuthoritySplitAmmoStackToEquipModStorageCell_ByIndex(
		AActor* StorageContextActor,
		const FInventoryNetDropLocation& StorageOwnerFallbackLoc,
		int32 SourceIndexInStorageOwner,
		int32 MiniGridIdx,
		int32 CellX,
		int32 CellY,
		bool bRotated,
		int32 SplitAmount);

	/** Найти стак патронов с местом для дозаполнения (магазин, магазин торговца и т.д.). */
	UAmmoBaseItemData* FindAmmoStackWithRoomForClass(
		const UClass* AmmoDataClass,
		const TSubclassOf<AActor> PreferredPickupActorClass = nullptr,
		EFirearmCaliber PreferredCaliber = EFirearmCaliber::None,
		int32 PreferredMaxStack = 1);

private:
	bool AuthorityPrepareStackSplit(
		UInventoryItemData* SourceMaybeNull,
		const FInventoryNetDropLocation& SourceFallbackLoc,
		int32 SplitAmount,
		UInventoryItemData*& OutSource,
		UInventoryItemData*& OutNewItem,
		int32& OutValidatedAmount);

	bool AuthorityPrepareStackSplitFromResolved(
		UInventoryItemData* SourceResolved,
		int32 SplitAmount,
		UInventoryItemData*& OutNewItem,
		int32& OutValidatedAmount);

private:
    /** Сервер: runtime-предметы с outer на пикапе не реплицируются как субобъекты — переносим под инвентарь и регистрируем на акторе. */
    void RegisterInventoryItemForReplication(UInventoryItemData* Item);
    void UnregisterInventoryItemFromReplication(UInventoryItemData* Item);

	/** Сервер: пересчитать FinalStats для всех огнестрелов перед репликацией. */
	void AuthorityRecomputeFinalStatsForEquippedFirearms();

    /** Пересобрать EquipmentSlots из RepEquipmentSlots и синхронизировать меши/UI (важно для owning client: UObject-ссылки могут резолвиться позже первого OnRep). */
    void ApplyRepEquipmentSlotsToLocalState();

    /** Клиент: собрать EquipmentSlots из RepEquipmentMirror (stub-объекты). */
    void ApplyClientEquipmentFromMirror();

    void ClearClientVisualEquipmentStubs();

    /** Клиент: подпись последнего применённого RepEquipmentMirror — не пересоздаём stub при повторных OnRep без изменений. */
    uint32 ClientLastEquipmentMirrorSignature = 0;

    /** Клиент: подпись "визуально значимых" полей RepEquipmentMirror (без volatile состояния оружия). */
    uint32 ClientLastEquipmentMirrorVisualSignature = 0;

    FTimerHandle RepEquipmentSlotsRetryHandle;

    /** Уже зарегистрированы через AddReplicatedSubObject (сервер). */
    TSet<TObjectPtr<UInventoryItemData>> RegisteredInvItemsForReplication;

	struct FMagazineCycleSession
	{
		TWeakObjectPtr<UWpnModMagBaseItemData> Magazine;
		TWeakObjectPtr<UAmmoBaseItemData> SourceAmmo; // for loading
		bool bLoading = false;
		bool bUnloading = false;
		FTimerHandle Timer;
	};

	TMap<TWeakObjectPtr<UWpnModMagBaseItemData>, FMagazineCycleSession> MagazineSessions;
	bool MagazineCycle_TickLoad(UWpnModMagBaseItemData* Mag, UAmmoBaseItemData* Source);
	bool MagazineCycle_TickUnload(UWpnModMagBaseItemData* Mag);
	void MagazineCycle_Stop(UWpnModMagBaseItemData* Mag);

    // Вспомогательные функции для многоклеточных карманов
    FIntPoint GetPocketGridSize(int32 PocketIndex) const;
    bool FindPlacementInPocket(int32 PocketIndex, const UInventoryItemData* Item, int32& OutX, int32& OutY, bool& bOutRot) const;

	/** Рюкзак/пояс в карманах или хранилищах, ещё не надетые — у них уже есть гриды для проверки вместимости. */
	UEquippableItemData* FindLooseUnequippedBySlot(EEquipmentSlotType Slot) const;

	bool CanPlaceInVestSectionStorage(const UEquippableItemData* Vest, const UInventoryItemData* Item) const;
	bool CanPlaceInModStorageOwner(const UInventoryItemData* StorageOwner, const UInventoryItemData* Item) const;
	bool TryPlaceInModStorageOwner(UInventoryItemData* StorageOwner, UInventoryItemData* Item);
	bool CanPlaceInAnyEquippedModStorages(const UInventoryItemData* Item) const;
	bool TryPlaceInAnyEquippedModStorages(UInventoryItemData* Item);
};







