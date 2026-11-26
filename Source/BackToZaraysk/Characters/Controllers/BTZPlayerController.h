// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "BackToZaraysk/Inventory/EquipmentSlotType.h"
#include "BackToZaraysk/Inventory/InventoryNetTypes.h"
#include "BackToZaraysk/Inventory/InventoryItemTooltipWidget.h"
#include "BackToZaraysk/Inventory/LootSearch/BTZLootSearchTypes.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BackToZaraysk/Trade/BTZShopTypes.h"
#include "BackToZaraysk/Health/BTZHealthComponent.h"
#include "BTZPlayerController.generated.h"

class UInventoryItemData;
class UMedicalItemData;

class APickupBase;
class AContainerBase;
class ABTZBaseCharacter;
class UBTZPlayerNarrativeComponent;
class UBTZShopWidget;

/**
 * 
 */
UCLASS()
class BACKTOZARAYSK_API ABTZPlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:
    ABTZPlayerController();
	virtual void SetPawn(APawn* InPawn) override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
	virtual void PostSeamlessTravel() override;
	virtual void ReceivedPlayer() override;
    UFUNCTION(BlueprintCallable)
    void RequestToggleInventory();

    /** После OnRep слотов/карт инвентаря (Client RPC часто приходит раньше репликации). */
    UFUNCTION(BlueprintCallable, Category = "UI")
    void RequestInventoryUIRefreshAfterReplication();

    bool GetCenterCanPickup() const { return bCenterCanPickup; }
    bool GetCenterCanOpen() const { return bCenterCanOpen; }
    bool GetCenterOpenSelected() const { return CurrentInteractChoice == EInteractChoice::Open; }

    bool HasCenterLootInteractActions() const;
    bool IsLootInteractChoiceActive() const;

    UBTZPlayerNarrativeComponent* GetPlayerNarrativeComponent() const { return PlayerNarrativeComponent; }

    bool IsDialogueSessionActive() const { return bDialogueSessionActive; }

    const FBTZDialogueClientView& GetActiveDialogueView() const { return ActiveDialogueView; }

    void RequestDialogueChoice(int32 ChoiceIndex);

    bool IsShopSessionActive() const { return bShopSessionActive; }
    const FBTZShopClientView& GetActiveShopView() const { return ActiveShopView; }
    void RequestBuyShopItem(FName RowId, int32 Count = 1);
    void RequestBarterExchange(FName RowId);
    void RequestSellShopItems(const TArray<FBTZShopSellItemRequest>& SellRequests);
    void RequestCloseShop();
    void CloseShopUI();
    void CloseInventoryUI();

    bool IsDebugModeActive() const { return bDebugModeActive; }

    UFUNCTION(Server, Reliable)
    void Server_TryPickupPickup(class APickupBase* Pickup);

    /** Клиент не может разрешить ItemInstance для «Открыть» — сервер подтверждает пикап и передаёт авторитетный ItemInstance в Client RPC. */
    UFUNCTION(Server, Reliable)
    void Server_RequestOpenWorldPickupStorage(class APickupBase* Pickup);

    /** Только актор: субобъект ItemInstance в параметре RPC часто не резолвится на клиенте в тот же кадр — читаем с пикапа после репликации. */
    UFUNCTION(Client, Reliable)
    void Client_OpenWorldPickupStorage(class APickupBase* Pickup);

    /** Контейнер: клиент может видеть actor до того, как StorageData-subobject зарезолвился. */
    UFUNCTION(Server, Reliable)
    void Server_RequestOpenContainerStorage(class AContainerBase* Container);

    UFUNCTION(Client, Reliable)
    void Client_OpenContainerStorage(class AContainerBase* Container, class UInventoryItemData* StorageRoot);

    UFUNCTION(Server, Reliable)
    void Server_RequestOpenCorpseLoot(class ABTZBaseCharacter* Corpse);

    UFUNCTION(Server, Reliable)
    void Server_RequestReviveKnockdown(class ABTZBaseCharacter* Target);

    UFUNCTION(Client, Reliable)
    void Client_OpenCorpseLoot(class ABTZBaseCharacter* Corpse);

    UFUNCTION(Server, Reliable)
    void Server_RequestBuyShopItem(FName RowId, int32 Count);

    UFUNCTION(Server, Reliable)
    void Server_RequestBarterExchange(FName RowId);

    UFUNCTION(Server, Reliable)
    void Server_RequestSellShopItems(const TArray<FBTZShopSellItemRequest>& SellRequests);

    UFUNCTION(Server, Reliable)
    void Server_RequestCloseShop();

    UFUNCTION(Client, Reliable)
    void Client_OpenShop(const FBTZShopClientView& View);

    UFUNCTION(Client, Reliable)
    void Client_UpdateShopView(const FBTZShopClientView& View);

    UFUNCTION(Client, Reliable)
    void Client_CloseShop();

    UFUNCTION(Client, Reliable)
    void Client_ShopTradeMessage(const FText& Message);

    /** Вызывается из APickupBase::OnRep_ItemInstance: сразу дооткрыть UI, не ждать тик таймера отложенного открытия. */
    void TryCompleteDeferredOpenStorageForPickup(class APickupBase* Pickup);

    /** Если открыт UI хранилища в инвентаре — принудительно перерисовать контент. */
    void RefreshOpenedEquipModStorageUI();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	void PrepareLootSearchForStorageOpen(class AActor* ContextActor, class UInventoryItemData* StorageRoot);

	void PrepareLootSearchForCorpseOpen(class ABTZBaseCharacter* Corpse);

	bool IsLootItemRevealedForOpenStorage(class AActor* ContextActor, class UInventoryItemData* StorageRoot, class UInventoryItemData* Item) const;

	bool IsLootItemRevealedForCorpse(class ABTZBaseCharacter* Corpse, class UInventoryItemData* Item) const;

	const FBTZLootSearchClientState& GetLootSearchClientState() const { return LootSearchClientState; }

	void AuthorityApplyLootSearchClientState(const FBTZLootSearchClientState& NewState);

	UFUNCTION(Server, Reliable)
	void Server_RequestBeginLootSearch(class AActor* ContextActor, class UInventoryItemData* StorageRoot);

	UFUNCTION(Server, Reliable)
	void Server_RequestBeginCorpseLootSearch(class ABTZBaseCharacter* Corpse);

	UFUNCTION(Server, Reliable)
	void Server_NotifyLootSearchUIClosed(const FBTZLootSearchTargetKey& Key);

	UFUNCTION(Server, Reliable)
	void Server_RequestStartDialogue(class AActor* TargetNpc);

	UFUNCTION(Server, Reliable)
	void Server_RequestAdvanceDialogue();

	UFUNCTION(Server, Reliable)
	void Server_SubmitDialogueChoice(int32 ChoiceIndex);

	UFUNCTION(Client, Reliable)
	void Client_UpdateDialogueView(const FBTZDialogueClientView& View);

	UFUNCTION()
	void OnRep_LootSearchClientState();

    UFUNCTION(Server, Reliable)
    void Server_DropLastBackpackItem();

    /** Принудительно обновить зеркала репликации инвентаря и отправить состояние клиенту (старт + периодический догон). */
    UFUNCTION(Server, Reliable)
    void Server_RequestInventoryResync();

	/** Переключить пистолет в кобуре: не в руках ↔ в руках (клавиша 2 по умолчанию). */
	UFUNCTION(Server, Reliable)
	void Server_ToggleHolsterWeaponCarry();

	/** Альтернативный idle для кобуры / в руках (клавиша H). */
	UFUNCTION(Server, Reliable)
	void Server_ToggleHolsterWeaponAnimAlt();

	/** Наклон Q/E: RPC на контроллере — надёжнее, чем Server на пане (владение соединением). */
	UFUNCTION(Server, Reliable)
	void Server_SetLeanTarget(float AngleDeg);

    /** Снять предмет со слота только на сервере (клиент не должен спавнить pickup локально). */
    UFUNCTION(Server, Reliable)
    void Server_UnequipSlotToWorld(EEquipmentSlotType SlotType, bool bDropToWorld);

    /**
     * Выбросить предмет в мир с сервера (клиент передаёт реплицированный Item или FInventoryNetDropLocation для stub).
     */
    UFUNCTION(Server, Reliable)
    void Server_DropItemToWorld(class UInventoryItemData* ItemMaybeNull, FInventoryNetDropLocation FallbackLocation, class ABTZBaseCharacter* LootCorpse = nullptr);

	/** Use a medical item (bandage/tourniquet/splint/painkiller/syringe). */
	UFUNCTION(Server, Reliable)
	void Server_UseMedicalItem(class UInventoryItemData* Item);

	/** Use a targeted medical item on a specific body part (destroyed part restore kit). */
	UFUNCTION(Server, Reliable)
	void Server_UseMedicalItemOnPart(class UInventoryItemData* Item, EBTZBodyPart Part);

    UFUNCTION(Server, Reliable)
    void Server_DndEquipToSlot(class UEquippableItemData* Item);

    /** Экипировать предмет в инвентарь мёртвого персонажа (DnD по слотам окна лута). */
    UFUNCTION(Server, Reliable)
    void Server_DndCorpseEquipToSlot(class ABTZBaseCharacter* Corpse, class UEquippableItemData* Item);

    UFUNCTION(Server, Reliable)
    void Server_DndMovePocketAt(class ABTZBaseCharacter* LootCorpse, int32 PocketIndex, int32 CellX, int32 CellY, bool bRotated, class UInventoryItemData* Item);

    UFUNCTION(Server, Reliable)
    void Server_DndApplyVestGridPlacement(class ABTZBaseCharacter* LootCorpse, int32 VestLocalIdx, int32 LocalCellX, int32 LocalCellY, bool bRotated, class UInventoryItemData* Item);

    UFUNCTION(Server, Reliable)
    void Server_DndApplyBackpackGridPlacement(class ABTZBaseCharacter* LootCorpse, class UInventoryItemData* Item, int32 BackpackGridIdx, int32 LocalCellX, int32 LocalCellY, bool bRotated);

    UFUNCTION(Server, Reliable)
    void Server_InstallArmorMod(FInventoryNetDropLocation ArmorItemLoc, FInventoryNetDropLocation ModItemLoc, int32 SideIndex, int32 CellX, int32 CellY);

    UFUNCTION(Server, Reliable)
    void Server_UninstallArmorMod(FInventoryNetDropLocation ArmorItemLoc, int32 InstalledModIndex);

    UFUNCTION(Server, Reliable)
    void Server_InstallWeaponMod(FInventoryNetDropLocation WeaponItemLoc, FInventoryNetDropLocation ModItemLoc, FName SocketName);

    UFUNCTION(Server, Reliable)
    void Server_UninstallWeaponMod(FInventoryNetDropLocation WeaponItemLoc, int32 InstalledWeaponModIndex);

    /** Хранилище EquipMod / контейнер: сервер применяет размещение (как жилет/карманы). */
    UFUNCTION(Server, Reliable)
    void Server_DndApplyEquipModStoragePlacement(
        class AActor* StorageContextActor,
        FInventoryNetDropLocation StorageOwnerFallbackLoc,
        int32 MiniGridIdx,
        int32 CellX,
        int32 CellY,
        bool bRotated,
        class UInventoryItemData* ItemMaybeNull,
        FInventoryNetDropLocation ItemFallbackLoc);

	/** Ammo stack merge: drop one ammo stack onto another (same class). */
	UFUNCTION(Server, Reliable)
	void Server_DndMergeAmmoStacks(
		class UInventoryItemData* TargetMaybeNull,
		FInventoryNetDropLocation TargetFallbackLoc,
		class UInventoryItemData* SourceMaybeNull,
		FInventoryNetDropLocation SourceFallbackLoc);

	/** Ammo stack split: create a new stack from Source and place it into backpack grid cell. */
	UFUNCTION(Server, Reliable)
	void Server_DndSplitAmmoStackToBackpackCell(
		class UInventoryItemData* SourceMaybeNull,
		FInventoryNetDropLocation SourceFallbackLoc,
		int32 BackpackGridIdx,
		int32 CellX,
		int32 CellY,
		bool bRotated,
		int32 SplitAmount);

	/** Ammo stack split: create a new stack from Source and place it into pocket cell. */
	UFUNCTION(Server, Reliable)
	void Server_DndSplitAmmoStackToPocketCell(
		class UInventoryItemData* SourceMaybeNull,
		FInventoryNetDropLocation SourceFallbackLoc,
		int32 PocketIndex,
		int32 CellX,
		int32 CellY,
		bool bRotated,
		int32 SplitAmount);

	/** Ammo stack split: create a new stack from Source and place it into vest cell. */
	UFUNCTION(Server, Reliable)
	void Server_DndSplitAmmoStackToVestCell(
		class UInventoryItemData* SourceMaybeNull,
		FInventoryNetDropLocation SourceFallbackLoc,
		int32 VestLocalIdx,
		int32 CellX,
		int32 CellY,
		bool bRotated,
		int32 SplitAmount);

	/** Ammo stack split: create a new stack from Source and place it into an opened external storage / container grid cell. */
	UFUNCTION(Server, Reliable)
	void Server_DndSplitAmmoStackToEquipModStorageCell(
		class AActor* StorageContextActor,
		FInventoryNetDropLocation StorageOwnerFallbackLoc,
		int32 MiniGridIdx,
		int32 CellX,
		int32 CellY,
		bool bRotated,
		class UInventoryItemData* SourceMaybeNull,
		FInventoryNetDropLocation SourceFallbackLoc,
		int32 SplitAmount);

	/** Ammo stack split: same as above, but source is addressed by index in StorageOwner->PersistentStorage (safe for external storages). */
	UFUNCTION(Server, Reliable)
	void Server_DndSplitAmmoStackToEquipModStorageCell_ByIndex(
		class AActor* StorageContextActor,
		FInventoryNetDropLocation StorageOwnerFallbackLoc,
		int32 SourceIndexInStorageOwner,
		int32 MiniGridIdx,
		int32 CellX,
		int32 CellY,
		bool bRotated,
		int32 SplitAmount);

	/** Stack split (ammo/money): split and auto-place into inventory (pockets → backpack → belt → vest → mod grids). */
	UFUNCTION(Server, Reliable)
	void Server_SplitStackAutoPlace(
		class UInventoryItemData* SourceMaybeNull,
		FInventoryNetDropLocation SourceFallbackLoc,
		int32 SplitAmount);

	/** Магазины: начать зарядку (по одному патрону). */
	UFUNCTION(Server, Reliable)
	void Server_StartLoadMagazine(
		class UInventoryItemData* MagazineMaybeNull,
		FInventoryNetDropLocation MagazineFallbackLoc,
		class UInventoryItemData* SourceAmmoMaybeNull,
		FInventoryNetDropLocation SourceAmmoFallbackLoc);

	/** Магазины: начать разрядку (по одному патрону). */
	UFUNCTION(Server, Reliable)
	void Server_StartUnloadMagazine(
		class UInventoryItemData* MagazineMaybeNull,
		FInventoryNetDropLocation MagazineFallbackLoc);

	/** Оружие: зарядить патроны в патронники из стака (DnD ammo -> firearm). */
	UFUNCTION(Server, Reliable)
	void Server_LoadAmmoIntoFirearmChambers(
		class UInventoryItemData* FirearmMaybeNull,
		FInventoryNetDropLocation FirearmFallbackLoc,
		class UInventoryItemData* SourceAmmoMaybeNull,
		FInventoryNetDropLocation SourceAmmoFallbackLoc);

	/** Оружие: разрядить патронники в стаки. */
	UFUNCTION(Server, Reliable)
	void Server_UnloadFirearmChambers(
		class UInventoryItemData* FirearmMaybeNull,
		FInventoryNetDropLocation FirearmFallbackLoc);

	/** Оружие: извлечь установленный магазин и положить в инвентарь/выбросить. */
	UFUNCTION(Server, Reliable)
	void Server_ExtractFirearmMagazine(
		class UInventoryItemData* FirearmMaybeNull,
		FInventoryNetDropLocation FirearmFallbackLoc,
		class ABTZBaseCharacter* LootCorpse = nullptr);

    UFUNCTION(Client, Reliable)
    void Client_RefreshInventoryUI();

	/** Ammo split result feedback (to debug placement failures). */
	UFUNCTION(Client, Reliable)
	void Client_NotifyAmmoSplitResult(bool bSuccess, const FString& Context);

	/** Оружие: результат разрядки (для диагностики клиентских случаев). */
	UFUNCTION(Client, Reliable)
	void Client_NotifyFirearmUnloadResult(bool bSuccess, const FString& Context);

	/** Оружие: результат перезарядки (диагностика). */
	UFUNCTION(Client, Reliable)
	void Client_NotifyFirearmReloadResult(bool bSuccess, const FString& Context);

	/** Стрельба: переключить режим огня активного оружия. */
	UFUNCTION(Server, Reliable)
	void Server_ToggleActiveFireMode();

	/** Стрельба: попытаться сделать один выстрел из активного оружия. */
	UFUNCTION(Server, Reliable)
	void Server_FireOnce();

	/** Стрельба: сервер подтвердил реальный выстрел (для локальной отдачи). */
	UFUNCTION(Client, Reliable)
	void Client_NotifyShotFired(EEquipmentSlotType Slot, float VerticalRecoil, float HorizontalRecoil);

	/** Стрельба: взвод затвора (Ctrl+R) — подача патрона из магазина в пустой патронник. */
	UFUNCTION(Server, Reliable)
	void Server_RackBolt();

	/** Оружие: перезарядка активного огнестрела (R). */
	UFUNCTION(Server, Reliable)
	void Server_ReloadActiveFirearm();

protected:
	virtual void SetupInputComponent() override;

private:
    FTimerHandle InteractPromptTimerHandle;
    FTimerHandle InventoryRefreshDelayHandle;
    FTimerHandle InventoryDragDeferRefreshHandle;
    FTimerHandle InventoryInitialSyncTimerHandle;
    float InventoryPeriodicSyncAccum = 0.f;
    enum class EInteractChoice : uint8
    {
        Pickup = 0,
        Open = 1,
		Details = 2,
		Heal = 3
    };

	void MoveForward(float Value);
	void MoveRight(float Value);
	void Turn(float Value);
	void LookUp(float Value);
	void Jump();
	void ChangeCrouchState();
	void StartSprint();
	void StopSprint();
    void ChangeProneState();
    void ToggleInventory();
    void Interact();

	// Firearm input (local)
	void RequestToggleFireMode();
	void RequestFirePressed();
	void RequestFireReleased();
	void FireHeldTick();
	void RequestRackBolt();
	void RequestReload();
    void DropItem();

	FTimerHandle FireHeldTimerHandle;
	bool bFireHeld = false;
	int32 BurstShotsRemaining = 0;

	// Reload runtime (server)
	void AuthorityFinalizeReloadAfterAnim();
	FTimerHandle ReloadFinalizeTimerHandle;
	bool bReloadInProgress = false;
	float LastDryFireServerTimeSeconds = -1000.f;
	TWeakObjectPtr<class UFirearmBaseItemData> PendingReloadFirearm;
	TWeakObjectPtr<class UWpnModMagBaseItemData> PendingReloadInstalledMag;
	int32 PendingReloadTotalChamberCap = 0;
	bool bPendingReloadChamberWasEmpty = false;

    void ProcessPickupInteraction(class APickupBase* Pickup);
    void ProcessDropFromBackpack();
    void RefreshInventoryWidgetFromCharacter();
    /** Сразу + с задержкой: репликация BackpackItems/предметов приходит кадром позже Client RPC. */
    void ScheduleInventoryUIRefresh();

    /** Не вызывать полный рефреш инвентаря во время DnD / зажатой кнопки мыши (пересоздание виджетов ломает drop). */
    bool ShouldDeferInventoryRefresh() const;
    void QueueDeferredClientInventoryRefresh();
    void TryClimbObstacle();
    void CancelClimbObstacle();
    void ToggleHolsterWeaponCarry();
    void ToggleHolsterWeaponAnimAlt();
    void CycleInteractChoice(int32 Direction);
    void MouseWheelUp();
    void MouseWheelDown();
    void OnDialogueChoicePressed1();
    void OnDialogueChoicePressed2();
    void OnDialogueChoicePressed3();
    void OnDialogueChoicePressed4();
    void OnDialogueChoicePressed5();
    void OnDialogueChoicePressed6();
    void OnDialogueChoicePressed7();
    void OnDialogueChoicePressed8();
    void OnDialogueChoicePressed9();
    void UpdateCenterInteractPrompt();
    bool CanPickupFromCenter(class APickupBase* Pickup) const;
    bool CanOpenStorageFromCenter(class AActor* Actor) const;
    bool CanLootCorpseFromCenter(class ABTZBaseCharacter* Corpse) const;
    bool CanHealKnockdownFromCenter(class ABTZBaseCharacter* Target) const;
    bool CanShowHealKnockdownFromCenter(class ABTZBaseCharacter* Target) const;
    void EnsureDialogueWidget();
    UFUNCTION()
    void HandleDialogueAdvanceRequested();
    UFUNCTION()
    void HandleDialogueChoiceRequested(int32 ChoiceIndex);
    class UBTZDialogueWidget* GetDialogueWidget() const { return DialogueWidget; }
    class UInventoryItemData* ResolveOpenStorageItem(class AActor* Actor) const;

    /** Пикап жилета/рюкзака/мода: класс актора есть на клиенте, а ItemInstance может приехать позже — для подсказки «Открыть». */
    bool LooksLikeOpenableWorldPickupAwaitingItemInstance(const class APickupBase* Pickup) const;

    void ScheduleDeferredOpenStorage(class AActor* Target);
    void ProcessDeferredOpenStorageRetry();
    void ClearDeferredOpenStorage();

    /** Показать инвентарь и окно хранилища; при необходимости — на следующем кадре (после первого Show виджета). */
    void OpenEquipStorageUIForItem(class UInventoryItemData* OpenTarget, class AActor* ContextActor = nullptr);
    void OpenCorpseLootUIForCharacter(class ABTZBaseCharacter* Corpse);
    void OpenShopUI();

    /** Сервер: отложенный Client_OpenWorldPickupStorage, чтобы репликация ItemInstance успела уйти раньше RPC. */
    FTimerHandle PendingClientOpenStorageRpcHandle;

    FTimerHandle DeferredOpenStorageHandle;
    TWeakObjectPtr<class AActor> DeferredOpenStorageTarget;
    int32 DeferredOpenStorageAttemptsRemaining = 0;
    /** Время (FPlatformTime::Seconds) старта отложенного открытия — замер задержки репликации ItemInstance. */
    double DeferredOpenStorageStartTimeSeconds = 0.0;
    /** Чтобы логировать «всё ещё ждём» не чаще 1 раза в секунду. */
    double DeferredOpenStorageLastStillWaitingLogTimeSeconds = 0.0;

    /** Та же логика, что у центральной подсказки: луч игнорирует pawn и прикреплённые акторы, затем разрешение к пикапу/контейнеру. */
    class AActor* ResolveInteractTargetActorFromView() const;

	/** Нокдаун/труп у прицела: screen-space, не зависит от line trace через ландшафт. */
	class ABTZBaseCharacter* ResolveDownedCharacterNearScreenCenter() const;

	/** Только нокдаун (без трупов) у прицела — для пункта «Лечить». */
	class ABTZBaseCharacter* ResolveKnockedDownNearScreenCenter() const;

	/** Собственный персонаж rescuer (не цель взаимодействия). Не путать с IsLocallyControlled — в co-op другой игрок тоже local. */
	bool IsInteractSelfCharacter(const class ABTZBaseCharacter* Candidate) const;

	static bool TargetLooksKnockedDownForHeal(const class ABTZBaseCharacter* Target);

    // Lean control relays
    void StartLeanLeft();
    void StopLeanLeft();
    void StartLeanRight();
    void StopLeanRight();

    void ToggleDebugMode();
    void DebugDrawWeaponRay() const;

	void TogglePauseMenu();
	void OpenPauseMenu();
	void ClosePauseMenu();
	bool CanOpenPauseMenu() const;
	bool IsPauseMenuOpen() const { return bPauseMenuOpen; }

	UFUNCTION()
	void HandlePauseMenuResume();
    
    // ИСПРАВЛЕНО: Добавлены объявления функций стрейфа
    void StartStrafeLeft();
    void StopStrafeLeft();
    void StartStrafeRight();
    void StopStrafeRight();
    void StartStrafeSpace();
    void StopStrafeSpace();

    // Свободное вращение камеры средней кнопкой мыши
    void StartFreeLook();
    void StopFreeLook();
    void FreeLookX(float Value);
    void FreeLookY(float Value);

	// Swimming vertical control (only when swimming is active)
	void SwimDivePressed();
	void SwimDiveReleased();
	void SwimSurfacePressed();
	void SwimSurfaceReleased();

	TSoftObjectPtr<class ABTZBaseCharacter> CachedBaseCharacter;

    bool bDebugModeActive = false;
    bool bPrevOnScreenDebugEnabled = true;
    bool bPrevOnScreenDebugDisplayEnabled = true;

    // Переменные для свободного вращения головы персонажа
    bool bIsFreeLooking = false;
    FRotator HeadRotation;  // Текущая ротация головы
    FRotator InitialHeadRotation;  // Начальная ротация головы
    FRotator BodyRotation;  // Ротация тела (фиксированная во время FreeLook)

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Narrative")
	TObjectPtr<UBTZPlayerNarrativeComponent> PlayerNarrativeComponent = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<class UInventoryWidget> InventoryWidgetClass;

private:
	void ApplyGameplayInputMode();

	UPROPERTY()
	class UBTZPauseMenuWidget* PauseMenuWidget = nullptr;

	bool bPauseMenuOpen = false;

	UPROPERTY()
	class UInventoryWidget* InventoryWidgetInstance = nullptr;

	UPROPERTY()
	class UBTZShopWidget* ShopWidgetInstance = nullptr;

    UPROPERTY()
    class UInteractionPromptWidget* InteractionPromptWidget = nullptr;

	/** Tooltip for the item under center interaction (world pickups). */
	UPROPERTY()
	class UInventoryItemTooltipWidget* CenterPickupTooltipWidget = nullptr;

	/** Details window ("Подробно") for world pickups. */
	UPROPERTY()
	class UInventoryItemTooltipWidget* PickupDetailsWindowWidget = nullptr;
	TWeakObjectPtr<class APickupBase> PickupDetailsTarget;

    UPROPERTY(Transient)
    TObjectPtr<class AActor> CenterInteractActor = nullptr;

	UPROPERTY(ReplicatedUsing = OnRep_LootSearchClientState)
	FBTZLootSearchClientState LootSearchClientState;

    EInteractChoice CurrentInteractChoice = EInteractChoice::Pickup;
    bool bCenterCanPickup = false;
    bool bCenterCanOpen = false;
    bool bCenterCanHeal = false;
    bool bCenterShowHeal = false;

    FBTZDialogueClientView ActiveDialogueView;
    bool bDialogueSessionActive = false;

    FBTZShopClientView ActiveShopView;
    bool bShopSessionActive = false;

    FGuid LastDialogueVoiceSessionId;
    FName LastDialogueVoiceLineId = NAME_None;

    UPROPERTY()
    class UBTZDialogueWidget* DialogueWidget = nullptr;

    FTimerHandle ReviveChannelTimerHandle;
    TWeakObjectPtr<class ABTZBaseCharacter> ReviveChannelTarget;
    void TickReviveChannel();
    void CancelReviveChannel();

    /** Дебаг: не дублировать один и тот же лог подсказки каждый тик */
    TWeakObjectPtr<AActor> DebugLastLoggedPromptActor;
    bool DebugLastLoggedCanOpen = false;
    bool DebugLastLoggedCanPickup = false;

	void UpdateCenterPickupTooltip();
	void HideCenterPickupTooltip();
	void TogglePickupDetailsWindow(class APickupBase* Pickup);

	// World pickup RMB context menu ("Подробно")
	void ShowWorldPickupContextMenu(class APickupBase* Pickup, const FVector2D& ScreenPos);
	void HideWorldPickupContextMenu();
	UFUNCTION()
	void OnWorldPickupDetailsClicked();

	UPROPERTY()
	class UUserWidget* WorldPickupContextMenuWidget = nullptr;
	UPROPERTY()
	class UBorder* WorldPickupContextMenuBorder = nullptr;
	UPROPERTY()
	class UButton* WorldPickupDetailsButton = nullptr;
	UPROPERTY()
	class UTextBlock* WorldPickupDetailsText = nullptr;
	TWeakObjectPtr<class APickupBase> WorldPickupContextTarget;
	FVector2D WorldPickupContextMenuPos = FVector2D::ZeroVector;
	bool bPrevRmbDown = false;
};
