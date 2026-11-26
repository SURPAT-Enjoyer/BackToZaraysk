#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "PickupNetTypes.h"
#include "PickupBase.generated.h"

/** Интервал push авторитетного состояния (сек). Не ниже 30 Гц. */
constexpr float PickupNetSyncHz = 30.f;
constexpr float PickupNetSyncIntervalSeconds = 1.f / PickupNetSyncHz;

UCLASS()
class BACKTOZARAYSK_API APickupBase : public AActor
{
    GENERATED_BODY()
public:
    APickupBase();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<class UStaticMeshComponent> Mesh;

	/** Название предмета (пусто — используется DisplayName из ItemInstance / класса данных). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Pickup|Info", meta=(DisplayName="Name"))
	FText PickupDisplayName;

	/** Описание предмета для окна «Подробно». */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Pickup|Info", meta=(DisplayName="Description", MultiLine=true))
	FText PickupDescription;

    /** Реплицируется: на клиенте нужен для подсказки «Открыть», пока не приехал ItemInstance. */
    UPROPERTY(EditAnywhere, ReplicatedUsing = OnRep_ItemClass, Category="Pickup")
    TSubclassOf<class UInventoryItemData> ItemClass;

    // Если установлен, этот экземпляр данных предмета будет использован при подборе
    UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing = OnRep_ItemInstance, Category="Pickup")
    TObjectPtr<class UInventoryItemData> ItemInstance = nullptr;

    /**
     * Параллельный канал визуала: путь к мешу в мире. UObject* на реплицируемом ItemData (EquippedMesh/WorldMesh)
     * с Iris не всегда сериализуется на клиенте; soft path реплицируется стабильно.
     */
    UPROPERTY(ReplicatedUsing = OnRep_DropVisualSoftPath, VisibleAnywhere, BlueprintReadOnly, Category="Pickup|Visual")
    FSoftObjectPath DropVisualSoftPath;

    /** Сервер: после выброса/спавна записать путь к мешу с авторитетного ItemData. */
    void AuthoritySetDropVisualSoftPathFromItem(class UInventoryItemData* ItemData);

    UPROPERTY(EditAnywhere, Category="Pickup|Physics")
    bool bEnablePhysics = true;

    // Применение визуала в соответствии с ItemInstance (по умолчанию no-op)
    virtual void ApplyItemInstanceVisuals();

    virtual void BeginPlay() override;

	virtual void OnConstruction(const FTransform& Transform) override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

    /** После инициализации сети на сервере повторно регистрируем субобъект (пикапы с уровня). */
    virtual void PostNetInit() override;

    /**
     * Сервер: зарегистрировать ItemInstance как реплицируемый субобъект.
     * Вызывать после того, как ItemInstance готов (в т.ч. после NewObject в BeginPlay наследника —
     * Super::BeginPlay у PickupBase выполняется раньше и видит nullptr).
     */
    void SyncItemInstanceReplication();

    /** Сервер: DetachInventoryItemForWorldActor уже вызвал AddReplicatedSubObject — помечаем, чтобы Sync не дублировал. */
    void NoteServerRegisteredItemInstance(class UInventoryItemData* Inst);

    /** Сервер: true если ItemInstance был перенесён из инвентаря/экипировки (runtime state нельзя затирать дефолтами актора). */
    bool WasItemInstanceInjectedFromInventory() const { return bItemInstanceInjectedFromInventory; }

    /** Сервер: один push авторитетного снимка (вызывается таймером ~30 Гц). */
    void ServerPushAuthoritativeSnapshot();

    /** Клиент: применить снимок с сервера (трансформ, скорости, при смене версии — визуал). */
    void ApplyAuthoritativeSnapshotFromNet(const FPickupAuthoritativeSnapshot& Snap);

    /** Компонент, с которого снимаем/на который накладываем мир для сети (у экипировки часто SkeletalMesh, не корневой Mesh). */
    virtual class UPrimitiveComponent* GetPickupPhysicsSyncComponent() const;

	/** Позиция для дистанции подбора / AI (меш, не корень актора). */
	UFUNCTION(BlueprintCallable, Category = "Pickup")
	FVector GetWorldInteractionLocation() const;

	/** Стабильная физика в мире: CCD, лимит депенетрации, персонаж не выталкивает предмет. */
	void ApplyWorldPickupPhysicsToComponent(UPrimitiveComponent* Prim, bool bSimulatePhysics) const;

protected:
	virtual void FellOutOfWorld(const class UDamageType& DmgType) override;

	/** Последняя валидная позиция на сервере (восстановление вместо Destroy при падении за KillZ). */
	FVector LastValidPhysicsLocation = FVector::ZeroVector;
	bool bHasLastValidPhysicsLocation = false;

	void UpdateLastValidPhysicsLocation(const FVector& WorldLocation);

public:
    /** На клиентах без authority отключаем симуляцию: иначе локальная физика «уезжает» от серверного снимка. */
    virtual void ApplyRemotePhysicsReplicationPolicy();

    /**
     * Сервер: вызвать, когда инициализация закончена (редко — долгая логика в BP после BeginPlay).
     * По умолчанию флаг выставляется на следующий кадр после BeginPlay.
     */
    UFUNCTION(BlueprintCallable, Category="Pickup|Replication")
    void MarkServerPickupReadyForClients();

    /**
     * Сервер: перед открытием хранилища с клиента — при необходимости создать ItemInstance (BP без Super::BeginPlay)
     * и снова вызвать SyncItemInstanceReplication, иначе клиент никогда не получает субобъект (таймаут ~6 с).
     */
    UFUNCTION(BlueprintCallable, Category="Pickup|Replication")
    void EnsureServerItemInstanceAndSyncReplication();

	/**
	 * Скопировать настройки из CDO пикапа (BP) в экземпляр ItemData инвентаря.
	 * Используется при спавне лода бота — повторяет логику BeginPlay/OnConstruction пикапа.
	 */
	UFUNCTION(BlueprintCallable, Category = "Pickup|Loadout")
	void SyncActorDefaultsToItemInstance(class UInventoryItemData* TargetItem);

protected:
	/** Скопировать PickupDisplayName / PickupDescription в ItemInstance (если не пришёл из инвентаря). */
	void ApplyPickupInfoToItemInstance(UInventoryItemData* TargetItem = nullptr);

	/** Переопределяется наследниками: запись полей актора в ItemInstance (временно подменяется ItemInstance). */
	virtual void SyncActorDefaultsToItemInstance_Impl();

    /** Вызывается только на сервере сразу после ленивого NewObject(ItemClass) в EnsureServerItemInstanceAndSyncReplication. */
    virtual void OnServerItemInstanceLazyCreated() {}

    /** Сервер: после полной настройки ItemInstance; реплицируется — до прихода true клиент не показывает пикап. */
    UPROPERTY(ReplicatedUsing = OnRep_PickupReadyForClients)
    bool bPickupReadyForClients = false;

    UFUNCTION()
    void OnRep_PickupReadyForClients();

    /** Скрытие/коллизия до готовности; переопределить в EquipmentBase (SkeletalMesh). */
    virtual void ApplyPickupReadyVisibility();

    /** Показывать ли пикап: bPickupReadyForClients или (на клиенте) уже есть ItemInstance — иначе скелет ждёт флага и остаётся невидимым. */
    virtual bool ShouldShowPickupVisuals() const;

    /** Вес (кг) для физики: из ItemInstance, иначе 1. */
    float GetPickupWeightKg() const;

    /** Сервер: выставить массу симулируемого примитива по WeightKg (см. UInventoryItemData). */
    void ApplyPickupMassFromWeightKg();

    UFUNCTION()
    void OnRep_ItemClass();

    UFUNCTION()
    void OnRep_ItemInstance();

    UFUNCTION()
    void OnRep_DropVisualSoftPath();

    /** Клиент: разрешить DropVisualSoftPath и выставить меш (OnRep не всегда срабатывает при первой репликации). */
    void ApplyReplicatedDropVisualPath();

    /** Реплицируемое авторитетное состояние (~30 Гц с сервера). */
    UPROPERTY(ReplicatedUsing = OnRep_AuthoritativeSnapshot)
    FPickupAuthoritativeSnapshot AuthoritativeSnapshot;

    UFUNCTION()
    void OnRep_AuthoritativeSnapshot();

    /** Сервер: последний ItemInstance, для которого вызывали AddReplicatedSubObject (смена указателя — Remove старого). */
    TWeakObjectPtr<class UInventoryItemData> LastNetSyncedItemInstance;

    /** Сервер-only: ItemInstance пришёл извне (DetachInventoryItemForWorldActor), а не создан актором из ItemClass. */
    bool bItemInstanceInjectedFromInventory = false;

    /** Сервер: стабильный id runtime-drop для world save (выброшенный из инвентаря предмет). */
    UPROPERTY()
    FGuid RuntimeDropId;

public:
    bool HasRuntimeDropId() const { return RuntimeDropId.IsValid(); }
    const FGuid& GetRuntimeDropId() const { return RuntimeDropId; }
    void AuthorityEnsureRuntimeDropId();
    void AuthoritySetRuntimeDropId(const FGuid& Id);
    void AuthorityRestoreRuntimeDropFromSave(const FGuid& DropId, class UInventoryItemData* Item);

protected:
    FTimerHandle ClientReapplyVisualsHandle;

    /** Сервер: таймер push снимка (30 Гц). */
    FTimerHandle AuthSnapshotTimerHandle;

    /** Клиент: последний применённый Sequence (отбрасываем устаревшие). */
    uint32 ClientLastAppliedSnapshotSequence = 0;

    /** Клиент: последняя известная версия хранилища (для догрузки субобъектов). */
    uint32 ClientLastStorageContentVersion = 0;
};







