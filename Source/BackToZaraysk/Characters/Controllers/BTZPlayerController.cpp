// Fill out your copyright notice in the Description page of Project Settings.


#include "BTZPlayerController.h"
#include"../BTZBaseCharacter.h"
#include "../PlayerCharacter.h"
#include "Blueprint/UserWidget.h"
#include "BackToZaraysk/Inventory/InventoryWidget.h"
#include "BackToZaraysk/Trade/UI/BTZShopWidget.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"
#include "BackToZaraysk/GameData/Items/Test/PickupCube.h"
#include "BackToZaraysk/GameData/Items/Test/PickupParallelepiped.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBackpack.h"
#include "BackToZaraysk/GameData/Items/TacticalVest.h"
#include "BackToZaraysk/GameData/Items/ItemBase.h"
#include "BackToZaraysk/GameData/Items/BackpackBase.h"
#include "BackToZaraysk/GameData/Items/BeltBase.h"
#include "BackToZaraysk/GameData/Items/EquipModBase.h"
#include "BackToZaraysk/GameData/Items/VestBase.h"
#include "BackToZaraysk/GameData/Items/ArmorBase.h"
#include "BackToZaraysk/GameData/Items/EquipmentBase.h"
#include "BackToZaraysk/GameData/Items/WeaponBase.h"
#include "BackToZaraysk/GameData/Items/FirearmBase.h"
#include "BackToZaraysk/GameData/Items/HelmetBase.h"
#include "BackToZaraysk/Actors/ContainerBase.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/InventoryNetTypes.h"
#include "BackToZaraysk/Inventory/InventoryBlueprintLibrary.h"
#include "BackToZaraysk/Inventory/BTZInventoryAuthorityService.h"
#include "BackToZaraysk/UI/InteractionPromptWidget.h"
#include "BackToZaraysk/Narrative/BTZNarrativePresentationLibrary.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSettings.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSubsystem.h"
#include "BackToZaraysk/Trade/BTZShopSubsystem.h"
#include "BackToZaraysk/Narrative/Components/BTZPlayerNarrativeComponent.h"
#include "BackToZaraysk/Narrative/BTZNarrativeInteractor.h"
#include "BackToZaraysk/Narrative/Components/BTZNarrativeParticipantComponent.h"
#include "BackToZaraysk/Narrative/UI/BTZDialogueWidget.h"
#include "BackToZaraysk/UI/BTZHUD.h"
#include "BackToZaraysk/UI/BTZContextMenuPositioning.h"
#include "BackToZaraysk/Debug/BTZDebugGlobals.h"
#include "BackToZaraysk/UI/Menu/BTZPauseMenuWidget.h"
#include "BackToZaraysk/Core/BTZGameInstance.h"
#include "BackToZaraysk/Inventory/InventoryItemTooltipWidget.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetTree.h"
#include "DrawDebugHelpers.h"
#include "UObject/ConstructorHelpers.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Engine/EngineTypes.h"
#include "Engine/OverlapResult.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "BackToZaraysk/BTZInteractLog.h"
#include "BackToZaraysk/Health/BTZKnockdownSettings.h"
#include "BackToZaraysk/Faction/BTZFactionLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "BackToZaraysk/Inventory/LootSearch/BTZLootSearchQueueBuilder.h"
#include "BackToZaraysk/Inventory/LootSearch/BTZLootSearchSubsystem.h"
#include "BackToZaraysk/Inventory/LootSearch/BTZLootSearchSettings.h"
#include "BackToZaraysk/Inventory/PickupReplicationUtils.h"
#include "InputCoreTypes.h"
#include "DrawDebugHelpers.h"
#include "BackToZaraysk/Components/ObstacleClimbingComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "HAL/PlatformTime.h"
#include "BackToZaraysk/Components/EquipmentComponent.h"
#include "BackToZaraysk/Ballistics/BTZDebugBulletFlight.h"
#include "BackToZaraysk/Audio/BTZAudioSettings.h"
#include "BackToZaraysk/Audio/BTZAudioSubsystem.h"
#include "GameFramework/SpectatorPawn.h"

namespace
{
	/** РљР»СЋС‡ AddOnScreenDebugMessage В«Р¶РґС‘Рј ItemInstanceВ»; СЃРЅРёРјР°РµС‚СЃСЏ С‡РµСЂРµР· UEngine::RemoveOnScreenDebugMessage. */
	constexpr uint64 BTZDebugKeyPendingItemInstance = 91005ULL;


	static void StampItemDataFromSpawnedWorldActor(UInventoryItemData* Data, AActor* Spawned)
	{
		if (!Data || !Spawned)
		{
			return;
		}
		Data->AuthoritativePickupActorClass = Spawned->GetClass();
		if (UEquippableItemData* Eq = Cast<UEquippableItemData>(Data))
		{
			Eq->PickupActorClass = Spawned->GetClass();
		}
	}

	static bool AuthorityLootTakeAllowed(
		ABTZPlayerController* PC,
		UInventoryItemData* Item,
		AActor* LootContextActor,
		UInventoryItemData* StorageRoot = nullptr)
	{
		if (!PC || !Item)
		{
			return true;
		}
		if (UBTZLootSearchSubsystem* LootSearch = UBTZLootSearchSubsystem::Get(PC->GetWorld()))
		{
			return LootSearch->AuthorityCanTakeLootItem(PC, Item, LootContextActor, StorageRoot);
		}
		return true;
	}


	// Р Р°СЃСЃС‚РѕСЏРЅРёРµ РѕС‚ С‚РѕС‡РєРё РґРѕ РѕС‚СЂРµР·РєР° [A,B] (РєРІР°РґСЂР°С‚) вЂ” РґР»СЏ РІС‹Р±РѕСЂР° РїРёРєР°РїР° РІРґРѕР»СЊ Р»СѓС‡Р° РІР·РіР»СЏРґР°.
	static float PointToSegmentDistSq(const FVector& P, const FVector& A, const FVector& B)
	{
		const FVector AB = B - A;
		const float LenSq = AB.SizeSquared();
		if (LenSq < KINDA_SMALL_NUMBER)
		{
			return FVector::DistSquared(P, A);
		}
		const float T = FMath::Clamp(FVector::DotProduct(P - A, AB) / LenSq, 0.f, 1.f);
		const FVector Closest = A + AB * T;
		return FVector::DistSquared(P, Closest);
	}

	// РџР°СЂР°РјРµС‚СЂ t РІРґРѕР»СЊ РѕС‚СЂРµР·РєР° [0,1] вЂ” РґР»СЏ СЂР°Р·СЂРµС€РµРЅРёСЏ РЅРёС‡СЊРёС… (Р±Р»РёР¶Рµ Рє РєР°РјРµСЂРµ).
	static float PointToSegmentAlongT(const FVector& P, const FVector& A, const FVector& B)
	{
		const FVector AB = B - A;
		const float LenSq = AB.SizeSquared();
		if (LenSq < KINDA_SMALL_NUMBER)
		{
			return 0.f;
		}
		return FMath::Clamp(FVector::DotProduct(P - A, AB) / LenSq, 0.f, 1.f);
	}

	/** РџРѕРєР° ItemInstance == null: РїРѕ ItemClass (CDO) вЂ” С‚РѕР»СЊРєРѕ РµСЃР»Рё РІ РґР°РЅРЅС‹С… СЂРµР°Р»СЊРЅРѕ Р·Р°РґР°РЅС‹ РіСЂРёРґС‹ С…СЂР°РЅРёР»РёС‰Р°. */
	static bool ItemClassCDOImpliesOpenableWorldStorage(const TSubclassOf<UInventoryItemData>& ItemClass)
	{
		if (!ItemClass)
		{
			return false;
		}
		if (const UEquipModBaseItemData* ModCDO = Cast<UEquipModBaseItemData>(ItemClass->GetDefaultObject()))
		{
			if (ModCDO->bHasAdditionalStorage
				&& (ModCDO->AdditionalGrids.Num() > 0 || (ModCDO->AdditionalGridSize.X > 0 && ModCDO->AdditionalGridSize.Y > 0)))
			{
				return true;
			}
		}
		if (const UEquippableItemData* EqCDO = Cast<UEquippableItemData>(ItemClass->GetDefaultObject()))
		{
			if (EqCDO->bHasAdditionalStorage
				&& (EqCDO->AdditionalGrids.Num() > 0 || (EqCDO->AdditionalGridSize.X > 0 && EqCDO->AdditionalGridSize.Y > 0)))
			{
				return true;
			}
			TArray<FIntPoint> ModGridSizes;
			TArray<UInventoryItemData*> ModItems;
			EqCDO->GetModStorageGrids(ModGridSizes, ModItems);
			if (ModGridSizes.Num() > 0)
			{
				return true;
			}
		}
		return false;
	}

	static bool TArrayHasPositiveGridSizes(const TArray<FIntPoint>& Sizes)
	{
		for (const FIntPoint& P : Sizes)
		{
			if (P.X > 0 && P.Y > 0)
			{
				return true;
			}
		}
		return false;
	}

	static bool ContainerActorHasOpenableStorageGeometry(const AContainerBase* Container)
	{
		return Container
			&& Container->StorageGridCount > 0
			&& TArrayHasPositiveGridSizes(Container->StorageGridSizes);
	}

	/** Р РµРїР»РёС†РёСЂРѕРІР°РЅРЅС‹Рµ СЂР°Р·РјРµСЂС‹ РіСЂРёРґРѕРІ РЅР° Р°РєС‚РѕСЂРµ-РїРёРєР°РїРµ (СЂР°РЅСЊС€Рµ РїРѕР»РµР№ ItemInstance). */
	static bool PickupActorHasReplicatedStorageGrids(const APickupBase* Pickup)
	{
		if (!Pickup)
		{
			return false;
		}
		if (const AVestBase* V = Cast<AVestBase>(Pickup))
		{
			return V->StorageGridCount > 0 && TArrayHasPositiveGridSizes(V->StorageGridSizes);
		}
		if (const ABackpackBase* B = Cast<ABackpackBase>(Pickup))
		{
			return B->StorageGridCount > 0 && TArrayHasPositiveGridSizes(B->StorageGridSizes);
		}
		if (const ABeltBase* Be = Cast<ABeltBase>(Pickup))
		{
			return Be->StorageGridCount > 0 && TArrayHasPositiveGridSizes(Be->StorageGridSizes);
		}
		if (const AEquipModBase* M = Cast<AEquipModBase>(Pickup))
		{
			return M->bIsHasGrid && TArrayHasPositiveGridSizes(M->StorageGridSizes);
		}
		return false;
	}
}

ABTZPlayerController::ABTZPlayerController()
{
    PrimaryActorTick.bCanEverTick = true;
    PlayerNarrativeComponent = CreateDefaultSubobject<UBTZPlayerNarrativeComponent>(TEXT("PlayerNarrative"));
    // РСЃРїРѕР»СЊР·СѓРµРј C++ РєР»Р°СЃСЃ РЅР°РїСЂСЏРјСѓСЋ РІРјРµСЃС‚Рѕ Blueprint
    InventoryWidgetClass = UInventoryWidget::StaticClass();
    
    // РРЅРёС†РёР°Р»РёР·Р°С†РёСЏ РїРµСЂРµРјРµРЅРЅС‹С… СЃРІРѕР±РѕРґРЅРѕРіРѕ РІСЂР°С‰РµРЅРёСЏ РіРѕР»РѕРІС‹
    bIsFreeLooking = false;
    HeadRotation = FRotator::ZeroRotator;
    InitialHeadRotation = FRotator::ZeroRotator;
    BodyRotation = FRotator::ZeroRotator;
}

void ABTZPlayerController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ThisClass, LootSearchClientState, COND_OwnerOnly);
}

void ABTZPlayerController::AuthorityApplyLootSearchClientState(const FBTZLootSearchClientState& NewState)
{
	if (!HasAuthority())
	{
		return;
	}

	LootSearchClientState = NewState;
	OnRep_LootSearchClientState();
}

void ABTZPlayerController::OnRep_LootSearchClientState()
{
	RefreshOpenedEquipModStorageUI();
	if (InventoryWidgetInstance)
	{
		InventoryWidgetInstance->RefreshCorpseLootSearchUI();
	}
}

void ABTZPlayerController::PrepareLootSearchForStorageOpen(AActor* ContextActor, UInventoryItemData* StorageRoot)
{
	if (!StorageRoot)
	{
		return;
	}

	if (HasAuthority())
	{
		if (UBTZLootSearchSubsystem* LootSearch = UBTZLootSearchSubsystem::Get(GetWorld()))
		{
			const EBTZLootSearchScope Scope = BTZLootSearchQueueBuilder::ResolveStorageOpenScope(ContextActor);
			LootSearch->AuthorityBeginSearchForOpenStorage(this, ContextActor, StorageRoot, Scope);
		}
	}
	else
	{
		Server_RequestBeginLootSearch(ContextActor, StorageRoot);
	}
}

void ABTZPlayerController::Server_RequestBeginLootSearch_Implementation(AActor* ContextActor, UInventoryItemData* StorageRoot)
{
	if (!StorageRoot)
	{
		return;
	}

	if (UBTZLootSearchSubsystem* LootSearch = UBTZLootSearchSubsystem::Get(GetWorld()))
	{
		const EBTZLootSearchScope Scope = BTZLootSearchQueueBuilder::ResolveStorageOpenScope(ContextActor);
		LootSearch->AuthorityBeginSearchForOpenStorage(this, ContextActor, StorageRoot, Scope);
	}
}

void ABTZPlayerController::PrepareLootSearchForCorpseOpen(ABTZBaseCharacter* Corpse)
{
	if (!Corpse)
	{
		return;
	}

	if (HasAuthority())
	{
		if (UBTZLootSearchSubsystem* LootSearch = UBTZLootSearchSubsystem::Get(GetWorld()))
		{
			LootSearch->AuthorityBeginSearchForCorpseSurface(this, Corpse);
		}
	}
	else
	{
		Server_RequestBeginCorpseLootSearch(Corpse);
	}
}

void ABTZPlayerController::Server_RequestBeginCorpseLootSearch_Implementation(ABTZBaseCharacter* Corpse)
{
	if (!IsValid(Corpse) || !Corpse->IsDead())
	{
		return;
	}

	if (UBTZLootSearchSubsystem* LootSearch = UBTZLootSearchSubsystem::Get(GetWorld()))
	{
		LootSearch->AuthorityBeginSearchForCorpseSurface(this, Corpse);
	}
}

void ABTZPlayerController::Server_NotifyLootSearchUIClosed_Implementation(const FBTZLootSearchTargetKey& Key)
{
	if (!Key.IsValid())
	{
		return;
	}
	if (UBTZLootSearchSubsystem* LootSearch = UBTZLootSearchSubsystem::Get(GetWorld()))
	{
		LootSearch->AuthorityNotifyStorageUIClosed(this, Key);
	}
}

bool ABTZPlayerController::IsLootItemRevealedForCorpse(
	ABTZBaseCharacter* Corpse,
	UInventoryItemData* Item) const
{
	if (!Item || !IsValid(Corpse))
	{
		return true;
	}

	const UBTZLootSearchSettings* Settings = UBTZLootSearchSettings::Get();
	if (!Settings || !Settings->bEnableLootSearch || !Settings->bSearchCorpseLoot)
	{
		return true;
	}

	const FBTZLootSearchTargetKey Key = BTZLootSearchQueueBuilder::MakeCorpseSurfaceKey(Corpse);
	if (!Key.IsValid())
	{
		return true;
	}

	if (!LootSearchClientState.MatchesKey(Key))
	{
		return false;
	}

	const uint32 ItemId = PickupReplicationUtils::ComputeServerItemInstanceId(Item);
	return LootSearchClientState.IsItemRevealed(ItemId);
}

bool ABTZPlayerController::IsLootItemRevealedForOpenStorage(
	AActor* ContextActor,
	UInventoryItemData* StorageRoot,
	UInventoryItemData* Item) const
{
	if (!Item)
	{
		return true;
	}

	const UBTZLootSearchSettings* Settings = UBTZLootSearchSettings::Get();
	if (!Settings || !Settings->bEnableLootSearch)
	{
		return true;
	}

	const EBTZLootSearchScope Scope = BTZLootSearchQueueBuilder::ResolveStorageOpenScope(ContextActor);
	const FBTZLootSearchTargetKey Key = BTZLootSearchQueueBuilder::MakeKey(
		ContextActor,
		StorageRoot,
		Scope);
	if (!Key.IsValid())
	{
		return true;
	}

	if (!LootSearchClientState.MatchesKey(Key))
	{
		return false;
	}

	const uint32 ItemId = PickupReplicationUtils::ComputeServerItemInstanceId(Item);
	return LootSearchClientState.IsItemRevealed(ItemId);
}

void ABTZPlayerController::RequestInventoryUIRefreshAfterReplication()
{
    ScheduleInventoryUIRefresh();
}

void ABTZPlayerController::RequestToggleInventory()
{
    ToggleInventory();
}

void ABTZPlayerController::BeginPlay()
{
    Super::BeginPlay();

    // Р“Р°СЂР°РЅС‚РёСЂСѓРµРј, С‡С‚Рѕ HUD Р±СѓРґРµС‚ РЅР°С€РёРј ABTZHUD, РЅРµР·Р°РІРёСЃРёРјРѕ РѕС‚ С‚РѕРіРѕ, РєР°РєРѕР№ GameMode/Blueprint СЂРµР°Р»СЊРЅРѕ РёСЃРїРѕР»СЊР·СѓРµС‚СЃСЏ.
    // Р­С‚Рѕ РЅСѓР¶РЅРѕ, С‚.Рє. GlobalDefaultGameMode СѓРєР°Р·С‹РІР°РµС‚ РЅР° Blueprint GameMode, Р° РЅРµ РЅР° C++.
    if (IsLocalController())
    {
        ClientSetHUD(ABTZHUD::StaticClass());
    }

    // РќР°РґС‘Р¶РЅС‹Р№ Р°РїРґРµР№С‚ РїРѕРґСЃРєР°Р·РєРё РЅРµР·Р°РІРёСЃРёРјРѕ РѕС‚ actor tick/blueprint override.
    // Р’РђР–РќРћ: Р»СЋР±С‹Рµ UMG-РІРёРґР¶РµС‚С‹ РґРѕР»Р¶РЅС‹ Р¶РёС‚СЊ С‚РѕР»СЊРєРѕ РЅР° Р»РѕРєР°Р»СЊРЅРѕРј PlayerController, РёРЅР°С‡Рµ Р±СѓРґРµС‚
    // "Only Local Player Controllers can be assigned to widgets."
    if (IsLocalController())
    {
        if (UWorld* W = GetWorld())
        {
            W->GetTimerManager().SetTimer(
                InteractPromptTimerHandle,
                this,
                &ABTZPlayerController::UpdateCenterInteractPrompt,
                0.05f,
                true
            );
        }
    }

    if (IsLocalController() && GetWorld())
    {
        GetWorld()->GetTimerManager().SetTimer(
            InventoryInitialSyncTimerHandle,
            FTimerDelegate::CreateWeakLambda(this, [this]()
            {
                Server_RequestInventoryResync();
                RequestInventoryUIRefreshAfterReplication();
            }),
            0.15f,
            false);

		if (UBTZGameInstance* GI = GetGameInstance<UBTZGameInstance>())
		{
			if (GI->ConsumePendingShowHostAddress() && CanOpenPauseMenu())
			{
				GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
				{
					OpenPauseMenu();
				}));
			}
		}
    }
}

void ABTZPlayerController::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    // Р›СЋР±РѕР№ UI/UMG Р°РїРґРµР№С‚ вЂ” С‚РѕР»СЊРєРѕ РЅР° Р»РѕРєР°Р»СЊРЅРѕРј РєРѕРЅС‚СЂРѕР»Р»РµСЂРµ.
    if (!IsLocalController())
    {
        return;
    }

	// World pickup context menu (RMB): show "РџРѕРґСЂРѕР±РЅРѕ" for PickupBase and descendants.
	{
		const bool bRmbDown = IsInputKeyDown(EKeys::RightMouseButton);
		const bool bRmbPressed = bRmbDown && !bPrevRmbDown;
		bPrevRmbDown = bRmbDown;

		if (bRmbPressed && !(InventoryWidgetInstance && InventoryWidgetInstance->IsInventoryVisible()))
		{
			APickupBase* Pickup = Cast<APickupBase>(CenterInteractActor.Get());
			if (Pickup)
			{
				float MX = 0.f, MY = 0.f;
				if (GetMousePosition(MX, MY))
				{
					ShowWorldPickupContextMenu(Pickup, FVector2D(MX, MY));
				}
				else
				{
					// Fallback near center.
					int32 VPX = 0, VPY = 0;
					GetViewportSize(VPX, VPY);
					ShowWorldPickupContextMenu(Pickup, FVector2D(VPX * 0.5f, VPY * 0.5f));
				}
			}
		}
		// If target changed, hide the menu.
		if (WorldPickupContextMenuBorder && WorldPickupContextMenuBorder->GetVisibility() != ESlateVisibility::Collapsed)
		{
			APickupBase* Cur = Cast<APickupBase>(CenterInteractActor.Get());
			if (!Cur || (WorldPickupContextTarget.IsValid() && WorldPickupContextTarget.Get() != Cur))
			{
				HideWorldPickupContextMenu();
			}
		}
	}

    if (bDebugModeActive)
    {
        DebugDrawWeaponRay();
    }

    // Р”СѓР±Р»РёСЂСѓРµРј РІС‹Р·РѕРІ Рё РІ Tick, РµСЃР»Рё РѕРЅ Р°РєС‚РёРІРµРЅ вЂ” СЌС‚Рѕ РґР°С‘С‚ Р±РѕР»РµРµ РїР»Р°РІРЅРѕРµ РѕР±РЅРѕРІР»РµРЅРёРµ.
    UpdateCenterInteractPrompt();
    if (PlayerNarrativeComponent)
    {
        PlayerNarrativeComponent->UpdateTalkPrompt();
    }

    // Синхронизация "как 30 Гц" делается без RPC: РїРѕРєР° РёРЅРІРµРЅС‚Р°СЂСЊ РѕС‚РєСЂС‹С‚, РїСЂРѕСЃС‚Рѕ С‡Р°С‰Рµ РѕР±РЅРѕРІР»СЏРµРј UI.
    const bool bInventoryVisible = (InventoryWidgetInstance && InventoryWidgetInstance->IsInventoryVisible());
    if (bInventoryVisible)
    {
        // Р›РѕРєР°Р»СЊРЅС‹Р№ UI refresh: РЅРµРґРѕСЂРѕРіРѕ, РЅРµ РЅР°РіСЂСѓР¶Р°РµС‚ СЃРµС‚СЊ.
        // Р’РђР–РќРћ: РµСЃР»Рё СЃРµР№С‡Р°СЃ РёРґС‘С‚ drag&drop, RefreshInventoryUI РјРѕР¶РµС‚ РїРµСЂРµСЃРѕР·РґР°РІР°С‚СЊ/РїРµСЂРµРїСЂРёРІСЏР·С‹РІР°С‚СЊ РІРёРґР¶РµС‚С‹
        // (Update*Grid + Remove/AddChild), РёР·-Р·Р° С‡РµРіРѕ "РїРѕРґС†РµРїРёС‚СЊ" РїСЂРµРґРјРµС‚ РїРѕР»СѓС‡Р°РµС‚СЃСЏ С‡РµСЂРµР· СЂР°Р·.
        // РўР°РєР¶Рµ РЅРµ РѕР±РЅРѕРІР»СЏРµРј, РїРѕРєР° Р·Р°Р¶Р°С‚Р° РєРЅРѕРїРєР° РјС‹С€Рё: DetectDragIfPressed Р¶РґС‘С‚ РїРѕСЂРѕРіР° РґРІРёР¶РµРЅРёСЏ, Рё РІ СЌС‚РѕС‚ РјРѕРјРµРЅС‚
        // РїРµСЂРµСЃРѕР·РґР°РЅРёРµ РІРёРґР¶РµС‚РѕРІ Р»РѕРјР°РµС‚ СЃС‚Р°СЂС‚ drag.
        if (UWidgetBlueprintLibrary::GetDragDroppingContent() != nullptr
            || IsInputKeyDown(EKeys::LeftMouseButton)
            || IsInputKeyDown(EKeys::RightMouseButton))
        {
            return;
        }
        InventoryPeriodicSyncAccum += DeltaSeconds;
        if (InventoryPeriodicSyncAccum >= (1.0f / 30.0f))
        {
            InventoryPeriodicSyncAccum = 0.f;
            Client_RefreshInventoryUI();
        }
    }
    else
    {
        InventoryPeriodicSyncAccum = 0.f;
    }
}

void ABTZPlayerController::ShowWorldPickupContextMenu(APickupBase* Pickup, const FVector2D& ScreenPos)
{
	if (!IsLocalController() || !Pickup)
	{
		return;
	}

	if (!WorldPickupContextMenuWidget)
	{
		// Build once using the InventoryWidgetInstance widget tree if possible, otherwise create our own transient widgets.
		// We create as UWidget objects and add them to viewport via a minimal UUserWidget container.
		WorldPickupContextMenuWidget = CreateWidget<UUserWidget>(this, UUserWidget::StaticClass());
		if (!WorldPickupContextMenuWidget || !WorldPickupContextMenuWidget->WidgetTree)
		{
			return;
		}

		WorldPickupContextMenuBorder = WorldPickupContextMenuWidget->WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("WorldPickupContextMenu"));
		WorldPickupContextMenuBorder->SetBrushColor(FLinearColor(0.05f, 0.05f, 0.05f, 0.85f));
		WorldPickupContextMenuBorder->SetPadding(FMargin(8.f, 6.f));
		WorldPickupContextMenuBorder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		WorldPickupContextMenuWidget->WidgetTree->RootWidget = WorldPickupContextMenuBorder;

		WorldPickupDetailsButton = WorldPickupContextMenuWidget->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("WorldPickupDetailsBtn"));
		WorldPickupDetailsText = WorldPickupContextMenuWidget->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("WorldPickupDetailsTxt"));
		if (!WorldPickupDetailsButton || !WorldPickupDetailsText)
		{
			return;
		}
		WorldPickupDetailsText->SetText(FText::FromString(TEXT("РџРѕРґСЂРѕР±РЅРѕ")));
		WorldPickupDetailsButton->AddChild(WorldPickupDetailsText);
		WorldPickupContextMenuBorder->SetContent(WorldPickupDetailsButton);

		// Store the container by parenting border in viewport via container.
		WorldPickupContextMenuWidget->AddToViewport(20000);
		WorldPickupContextMenuWidget->SetVisibility(ESlateVisibility::HitTestInvisible);

		WorldPickupDetailsButton->OnClicked.Clear();
		WorldPickupDetailsButton->OnClicked.AddDynamic(this, &ABTZPlayerController::OnWorldPickupDetailsClicked);
	}

	WorldPickupContextTarget = Pickup;
	WorldPickupContextMenuPos = ScreenPos;
	if (WorldPickupContextMenuWidget)
	{
		WorldPickupContextMenuWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
		const FVector2D MenuSize = BTZContextMenuPositioning::MeasureWidgetSize(WorldPickupContextMenuWidget);
		const FVector2D ViewportPos = BTZContextMenuPositioning::ComputeViewportPosition(ScreenPos, MenuSize, this);
		WorldPickupContextMenuWidget->SetPositionInViewport(ViewportPos, false);
	}
}

void ABTZPlayerController::HideWorldPickupContextMenu()
{
	if (WorldPickupContextMenuWidget)
	{
		WorldPickupContextMenuWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	WorldPickupContextTarget.Reset();
}

void ABTZPlayerController::OnWorldPickupDetailsClicked()
{
	if (WorldPickupContextTarget.IsValid())
	{
		TogglePickupDetailsWindow(WorldPickupContextTarget.Get());
	}
	HideWorldPickupContextMenu();
}

void ABTZPlayerController::ToggleDebugMode()
{
    bDebugModeActive = !bDebugModeActive;
	BTZDebug::SetEnabled(bDebugModeActive);

    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(
            93001,
            1.5f,
            bDebugModeActive ? FColor::Green : FColor::Red,
            bDebugModeActive ? TEXT("DEBUG MODE: ON") : TEXT("DEBUG MODE: OFF"));

        if (bDebugModeActive)
        {
            bPrevOnScreenDebugEnabled = GEngine->bEnableOnScreenDebugMessages;
            bPrevOnScreenDebugDisplayEnabled = GEngine->bEnableOnScreenDebugMessagesDisplay;
            GEngine->bEnableOnScreenDebugMessages = true;
            GEngine->bEnableOnScreenDebugMessagesDisplay = true;
        }
        else
        {
            // Requirement: when debug is OFF, no on-screen debug output should be visible at all.
            // We intentionally force-disable display instead of restoring previous state.
            GEngine->bEnableOnScreenDebugMessages = false;
            GEngine->bEnableOnScreenDebugMessagesDisplay = false;
        }
    }

    if (ABTZBaseCharacter* Ch = CachedBaseCharacter.Get())
    {
        Ch->bDebugFootIK = bDebugModeActive;
    }
}

void ABTZPlayerController::DebugDrawWeaponRay() const
{
    const APlayerCharacter* PC = Cast<APlayerCharacter>(GetPawn());
    if (!PC)
    {
        return;
    }
    if (PC->GetHolsterWeaponCarryState() != EWeaponCarryState::InHands)
    {
        return;
    }
    const UEquipmentComponent* Eq = PC->FindComponentByClass<UEquipmentComponent>();
    if (!Eq)
    {
        return;
    }
    USceneComponent* WpnComp = Eq->GetEquipmentVisualComponent(Holster);
    if (!WpnComp)
    {
        return;
    }

    // РўСЂР°СЃСЃРёСЂРѕРІРєР° СЃС‚СЂРѕРіРѕ РёР· СЃРѕРєРµС‚Р° barrel Р»СЋР±РѕРіРѕ FirearmBase-РЅР°СЃР»РµРґРЅРёРєР°.
    // РќР°РїСЂР°РІР»РµРЅРёРµ: РІ СЃС‚РѕСЂРѕРЅСѓ СѓРјРµРЅСЊС€РµРЅРёСЏ РєРѕРѕСЂРґРёРЅР°С‚С‹ Y СЃРѕРєРµС‚Р° (РјРёРЅСѓСЃ Y-РѕСЃСЊ РІ РјРёСЂРµ).
    const FName BarrelSock = WpnComp->DoesSocketExist(FName(TEXT("barrel")))
        ? FName(TEXT("barrel"))
        : (WpnComp->DoesSocketExist(FName(TEXT("Barrel"))) ? FName(TEXT("Barrel")) : NAME_None);
    if (BarrelSock.IsNone())
    {
        return;
    }

    const FTransform SockXf = WpnComp->GetSocketTransform(BarrelSock, RTS_World);
    const FVector Start = SockXf.GetLocation();
    const FVector Dir = -SockXf.GetUnitAxis(EAxis::Y);
    const FVector End = Start + Dir * 10000.0f; // 100Рј

    if (UWorld* W = GetWorld())
    {
        // Р’ 3 СЂР°Р·Р° С‚РѕРЅСЊС€Рµ
        DrawDebugLine(W, Start, End, FColor::Green, false, 0.0f, 0, 0.17f);
    }
}

void ABTZPlayerController::ApplyGameplayInputMode()
{
	if (!IsLocalPlayerController())
	{
		return;
	}

	if (bPauseMenuOpen)
	{
		return;
	}

	ResetIgnoreInputFlags();

	if (GetPawn() && !GetPawn()->IsA(ASpectatorPawn::StaticClass()))
	{
		UWidgetBlueprintLibrary::SetInputMode_GameOnly(this);
		SetIgnoreLookInput(false);
		SetShowMouseCursor(false);
		bShowMouseCursor = false;
		bEnableClickEvents = false;
		bEnableMouseOverEvents = false;
	}
}

bool ABTZPlayerController::CanOpenPauseMenu() const
{
	if (!IsLocalPlayerController())
	{
		return false;
	}

	if (const UWorld* World = GetWorld())
	{
		if (World->GetMapName().Contains(TEXT("MainMenu")))
		{
			return false;
		}
	}

	if (bDialogueSessionActive || bShopSessionActive)
	{
		return false;
	}

	if (InventoryWidgetInstance && InventoryWidgetInstance->IsInventoryVisible())
	{
		return false;
	}

	return true;
}

void ABTZPlayerController::TogglePauseMenu()
{
	if (bPauseMenuOpen)
	{
		if (PauseMenuWidget && PauseMenuWidget->IsSettingsOpen())
		{
			return;
		}

		ClosePauseMenu();
		return;
	}

	if (!CanOpenPauseMenu())
	{
		return;
	}

	OpenPauseMenu();
}

void ABTZPlayerController::OpenPauseMenu()
{
	if (!IsLocalPlayerController() || bPauseMenuOpen)
	{
		return;
	}

	if (!CanOpenPauseMenu())
	{
		return;
	}

	PauseMenuWidget = CreateWidget<UBTZPauseMenuWidget>(this, UBTZPauseMenuWidget::StaticClass());
	if (!PauseMenuWidget)
	{
		return;
	}

	bPauseMenuOpen = true;

	if (IsLocalPlayerController())
	{
		if (UBTZAudioSubsystem* Audio = UBTZAudioSubsystem::Get(this))
		{
			const UBTZAudioSettings* Settings = UBTZAudioSettings::Get();
			const float Duck = Settings ? Settings->PauseMenuMusicDuckMultiplier : 0.35f;
			Audio->SetMusicDuckMultiplier(Duck);
		}
	}

	PauseMenuWidget->OnResumeRequested.AddDynamic(this, &ABTZPlayerController::HandlePauseMenuResume);
	PauseMenuWidget->AddToViewport(100);
	PauseMenuWidget->SetIsFocusable(true);

	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;

	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetWidgetToFocus(PauseMenuWidget->TakeWidget());
	SetInputMode(InputMode);
}

void ABTZPlayerController::ClosePauseMenu()
{
	if (!bPauseMenuOpen)
	{
		return;
	}

	if (PauseMenuWidget)
	{
		PauseMenuWidget->CloseSettingsIfOpen();
		PauseMenuWidget->OnResumeRequested.RemoveDynamic(this, &ABTZPlayerController::HandlePauseMenuResume);
		PauseMenuWidget->RemoveFromParent();
		PauseMenuWidget = nullptr;
	}

	bPauseMenuOpen = false;

	if (IsLocalPlayerController())
	{
		if (UBTZAudioSubsystem* Audio = UBTZAudioSubsystem::Get(this))
		{
			Audio->SetMusicDuckMultiplier(1.f);
		}
	}

	ApplyGameplayInputMode();
}

void ABTZPlayerController::HandlePauseMenuResume()
{
	ClosePauseMenu();
}

void ABTZPlayerController::PostSeamlessTravel()
{
	Super::PostSeamlessTravel();
	ApplyGameplayInputMode();
}

void ABTZPlayerController::ReceivedPlayer()
{
	Super::ReceivedPlayer();
	ApplyGameplayInputMode();
}

void ABTZPlayerController::SetPawn(APawn* InPawn)
{
	Super::SetPawn(InPawn);
	CachedBaseCharacter = Cast<ABTZBaseCharacter>(InPawn);
	ApplyGameplayInputMode();

	if (IsLocalController() && InPawn && GetWorld())
	{
		GetWorld()->GetTimerManager().SetTimer(
			InventoryInitialSyncTimerHandle,
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				Server_RequestInventoryResync();
				RequestInventoryUIRefreshAfterReplication();
			}),
			0.12f,
			false);
	}
}

void ABTZPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindAxis("MoveForward", this, &ABTZPlayerController::MoveForward);
	InputComponent->BindAxis("MoveRight", this, &ABTZPlayerController::MoveRight);
	InputComponent->BindAxis("Turn", this, &ABTZPlayerController::Turn);
	InputComponent->BindAxis("LookUp", this, &ABTZPlayerController::LookUp);
	InputComponent->BindAction("Jump", EInputEvent::IE_Pressed, this, &ABTZPlayerController::Jump);
	InputComponent->BindAction("Crouch", EInputEvent::IE_Pressed, this, &ABTZPlayerController::ChangeCrouchState);
	InputComponent->BindAction("Sprint", EInputEvent::IE_Pressed, this, &ABTZPlayerController::StartSprint);
	InputComponent->BindAction("Sprint", EInputEvent::IE_Released, this, &ABTZPlayerController::StopSprint);
	InputComponent->BindAction("Prone", EInputEvent::IE_Pressed, this, &ABTZPlayerController::ChangeProneState);
    InputComponent->BindAction("OpenInventory", EInputEvent::IE_Pressed, this, &ABTZPlayerController::ToggleInventory);
    InputComponent->BindAction("Interact", EInputEvent::IE_Pressed, this, &ABTZPlayerController::Interact);
    InputComponent->BindAction("Drop", EInputEvent::IE_Pressed, this, &ABTZPlayerController::DropItem);
    InputComponent->BindAction("ClimbObstacle", EInputEvent::IE_Pressed, this, &ABTZPlayerController::TryClimbObstacle);
    InputComponent->BindAction("CancelClimbObstacle", EInputEvent::IE_Pressed, this, &ABTZPlayerController::CancelClimbObstacle);
    InputComponent->BindAction("ToggleHolsterWeapon", EInputEvent::IE_Pressed, this, &ABTZPlayerController::ToggleHolsterWeaponCarry);
    InputComponent->BindAction("ToggleHolsterWeaponAnimAlt", EInputEvent::IE_Pressed, this, &ABTZPlayerController::ToggleHolsterWeaponAnimAlt);
    // Lean
    InputComponent->BindAction("LeanLeft", EInputEvent::IE_Pressed, this, &ABTZPlayerController::StartLeanLeft);
    InputComponent->BindAction("LeanLeft", EInputEvent::IE_Released, this, &ABTZPlayerController::StopLeanLeft);
    InputComponent->BindAction("LeanRight", EInputEvent::IE_Pressed, this, &ABTZPlayerController::StartLeanRight);
    InputComponent->BindAction("LeanRight", EInputEvent::IE_Released, this, &ABTZPlayerController::StopLeanRight);
    
    // РРЎРџР РђР’Р›Р•РќРћ: Р”РѕР±Р°РІР»РµРЅС‹ РїСЂРёРІСЏР·РєРё РґР»СЏ СЃРёСЃС‚РµРјС‹ СЃС‚СЂРµР№С„Р°
    InputComponent->BindAction("StrafeLeft", EInputEvent::IE_Pressed, this, &ABTZPlayerController::StartStrafeLeft);
    InputComponent->BindAction("StrafeLeft", EInputEvent::IE_Released, this, &ABTZPlayerController::StopStrafeLeft);
    InputComponent->BindAction("StrafeRight", EInputEvent::IE_Pressed, this, &ABTZPlayerController::StartStrafeRight);
    InputComponent->BindAction("StrafeRight", EInputEvent::IE_Released, this, &ABTZPlayerController::StopStrafeRight);
    InputComponent->BindAction("StrafeSpace", EInputEvent::IE_Pressed, this, &ABTZPlayerController::StartStrafeSpace);
    InputComponent->BindAction("StrafeSpace", EInputEvent::IE_Released, this, &ABTZPlayerController::StopStrafeSpace);
    
    // РЎРІРѕР±РѕРґРЅРѕРµ РІСЂР°С‰РµРЅРёРµ РєР°РјРµСЂС‹ СЃСЂРµРґРЅРµР№ РєРЅРѕРїРєРѕР№ РјС‹С€Рё
    InputComponent->BindAction("FreeLook", EInputEvent::IE_Pressed, this, &ABTZPlayerController::StartFreeLook);
    InputComponent->BindAction("FreeLook", EInputEvent::IE_Released, this, &ABTZPlayerController::StopFreeLook);

	InputComponent->BindAction("SwimDive", EInputEvent::IE_Pressed, this, &ABTZPlayerController::SwimDivePressed);
	InputComponent->BindAction("SwimDive", EInputEvent::IE_Released, this, &ABTZPlayerController::SwimDiveReleased);
	InputComponent->BindAction("SwimSurface", EInputEvent::IE_Pressed, this, &ABTZPlayerController::SwimSurfacePressed);
    InputComponent->BindAction("SwimSurface", EInputEvent::IE_Released, this, &ABTZPlayerController::SwimSurfaceReleased);
    InputComponent->BindAction("InteractScrollUp", EInputEvent::IE_Pressed, this, &ABTZPlayerController::MouseWheelUp);
    InputComponent->BindAction("InteractScrollDown", EInputEvent::IE_Pressed, this, &ABTZPlayerController::MouseWheelDown);
    InputComponent->BindAction("OpenSettings", EInputEvent::IE_Pressed, this, &ABTZPlayerController::TogglePauseMenu);

    InputComponent->BindAction("DialogueChoice1", EInputEvent::IE_Pressed, this, &ABTZPlayerController::OnDialogueChoicePressed1);
    InputComponent->BindAction("DialogueChoice2", EInputEvent::IE_Pressed, this, &ABTZPlayerController::OnDialogueChoicePressed2);
    InputComponent->BindAction("DialogueChoice3", EInputEvent::IE_Pressed, this, &ABTZPlayerController::OnDialogueChoicePressed3);
    InputComponent->BindAction("DialogueChoice4", EInputEvent::IE_Pressed, this, &ABTZPlayerController::OnDialogueChoicePressed4);
    InputComponent->BindAction("DialogueChoice5", EInputEvent::IE_Pressed, this, &ABTZPlayerController::OnDialogueChoicePressed5);
    InputComponent->BindAction("DialogueChoice6", EInputEvent::IE_Pressed, this, &ABTZPlayerController::OnDialogueChoicePressed6);
    InputComponent->BindAction("DialogueChoice7", EInputEvent::IE_Pressed, this, &ABTZPlayerController::OnDialogueChoicePressed7);
    InputComponent->BindAction("DialogueChoice8", EInputEvent::IE_Pressed, this, &ABTZPlayerController::OnDialogueChoicePressed8);
    InputComponent->BindAction("DialogueChoice9", EInputEvent::IE_Pressed, this, &ABTZPlayerController::OnDialogueChoicePressed9);

    InputComponent->BindAction("ToggleDebug", EInputEvent::IE_Pressed, this, &ABTZPlayerController::ToggleDebugMode);

	InputComponent->BindAction("ToggleFireMode", EInputEvent::IE_Pressed, this, &ABTZPlayerController::RequestToggleFireMode);
	InputComponent->BindAction("Fire", EInputEvent::IE_Pressed, this, &ABTZPlayerController::RequestFirePressed);
	InputComponent->BindAction("Fire", EInputEvent::IE_Released, this, &ABTZPlayerController::RequestFireReleased);
	InputComponent->BindAction("Reload", EInputEvent::IE_Pressed, this, &ABTZPlayerController::RequestReload);
	InputComponent->BindAction("RackBolt", EInputEvent::IE_Pressed, this, &ABTZPlayerController::RequestRackBolt);
}

void ABTZPlayerController::SwimDivePressed()
{
	if (APlayerCharacter* PC = Cast<APlayerCharacter>(GetPawn()))
	{
		if (PC->IsSwimmingActive())
		{
			PC->SetSwimDiveHeld(true);
		}
	}
}

void ABTZPlayerController::SwimDiveReleased()
{
	if (APlayerCharacter* PC = Cast<APlayerCharacter>(GetPawn()))
	{
		PC->SetSwimDiveHeld(false);
	}
}

void ABTZPlayerController::SwimSurfacePressed()
{
	if (APlayerCharacter* PC = Cast<APlayerCharacter>(GetPawn()))
	{
		if (PC->IsSwimmingActive())
		{
			PC->SetSwimSurfaceHeld(true);
		}
	}
}

void ABTZPlayerController::SwimSurfaceReleased()
{
	if (APlayerCharacter* PC = Cast<APlayerCharacter>(GetPawn()))
	{
		PC->SetSwimSurfaceHeld(false);
	}
}
void ABTZPlayerController::Interact()
{
    if (!CachedBaseCharacter.IsValid()) return;

	if (bDialogueSessionActive && ActiveDialogueView.bSessionActive)
	{
		if (!ActiveDialogueView.bIsChoiceNode)
		{
			Server_RequestAdvanceDialogue();
		}
		return;
	}

	if (PlayerNarrativeComponent && PlayerNarrativeComponent->ShouldStartTalkOnInteract(this))
	{
		if (AActor* TalkTarget = PlayerNarrativeComponent->GetResolvedTalkTarget())
		{
			Server_RequestStartDialogue(TalkTarget);
			return;
		}
	}

    if (IsLocalController() && GEngine)
    {
        GEngine->AddOnScreenDebugMessage(
            91001,
            2.5f,
            FColor::Cyan,
            FString::Printf(TEXT("[BTZ] F (Interact): РґРµР№СЃС‚РІРёРµ=%s | authority=%s"),
                CurrentInteractChoice == EInteractChoice::Open ? TEXT("РћС‚РєСЂС‹С‚СЊ") : TEXT("РџРѕРґРЅСЏС‚СЊ"),
                HasAuthority() ? TEXT("РґР°") : TEXT("РЅРµС‚")));
    }

    UE_LOG(LogBTZInteract, Log, TEXT("[Interact] РљРЅРѕРїРєР° РІР·Р°РёРјРѕРґРµР№СЃС‚РІРёСЏ: РІС‹Р±СЂР°РЅРѕ РґРµР№СЃС‚РІРёРµ=%s | CenterActor=%s | NetMode=%s Authority=%s"),
        CurrentInteractChoice == EInteractChoice::Open ? TEXT("РћС‚РєСЂС‹С‚СЊ") : TEXT("РџРѕРґРЅСЏС‚СЊ"),
        IsValid(CenterInteractActor.Get()) ? *CenterInteractActor->GetName() : TEXT("(РЅРµС‚)"),
        HasAuthority() ? TEXT("Listen/DedicatedServ") : TEXT("Client"),
        HasAuthority() ? TEXT("РґР°") : TEXT("РЅРµС‚"));

    AActor* Target = nullptr;
    // В«РћС‚РєСЂС‹С‚СЊВ» РїСЂРёРІСЏР·Р°РЅРѕ Рє РїРѕРґСЃРєР°Р·РєРµ (CenterInteractActor). РЎРІРµР¶РёР№ Р»СѓС‡/С†РёР»РёРЅРґСЂ РЅР° РєР»РёРµРЅС‚Рµ С‡Р°СЃС‚Рѕ СЂР°СЃС…РѕРґРёС‚СЃСЏ
    // СЃ РїРѕСЃР»РµРґРЅРёРј С‚РёРєРѕРј РїРѕРґСЃРєР°Р·РєРё Рё РґР°С‘С‚ РґСЂСѓРіРѕР№ Р°РєС‚РѕСЂ РёР»Рё nullptr вЂ” С‚РѕРіРґР° СЃСЂР°Р±Р°С‚С‹РІР°РµС‚ В«РџРѕРґРЅСЏС‚СЊВ» РІРјРµСЃС‚Рѕ РѕС‚РєСЂС‹С‚РёСЏ.
    if (CurrentInteractChoice == EInteractChoice::Open)
    {
        if (CenterInteractActor && IsValid(CenterInteractActor.Get()) && CanOpenStorageFromCenter(CenterInteractActor.Get()))
        {
            Target = CenterInteractActor.Get();
        }
    }
    if (!Target)
    {
        Target = ResolveInteractTargetActorFromView();
    }
	if (!Target)
	{
		Target = ResolveKnockedDownNearScreenCenter();
	}
	if (!Target)
	{
		Target = ResolveDownedCharacterNearScreenCenter();
	}
    if (!Target && CenterInteractActor && IsValid(CenterInteractActor.Get()))
    {
        Target = CenterInteractActor.Get();
    }
    if (!Target)
    {
        UE_LOG(LogBTZInteract, Log, TEXT("[Interact] Р¦РµР»СЊ РЅРµ РЅР°Р№РґРµРЅР° вЂ” РІС‹С…РѕРґ"));
        return;
    }

    UE_LOG(LogBTZInteract, Log, TEXT("[Interact] Р¦РµР»СЊ: %s (%s)"), *Target->GetName(), *Target->GetClass()->GetName());

	if (CurrentInteractChoice == EInteractChoice::Details)
	{
		if (APickupBase* const Pickup = Cast<APickupBase>(Target))
		{
			TogglePickupDetailsWindow(Pickup);
		}
		return;
	}

	if (CurrentInteractChoice == EInteractChoice::Heal)
	{
		if (ABTZBaseCharacter* const KnockdownTarget = Cast<ABTZBaseCharacter>(Target))
		{
			const bool bCanAttemptHeal = CanHealKnockdownFromCenter(KnockdownTarget)
				|| (!HasAuthority() && CanShowHealKnockdownFromCenter(KnockdownTarget));
			if (!bCanAttemptHeal)
			{
				return;
			}
			CancelReviveChannel();
			ReviveChannelTarget = KnockdownTarget;
			const UBTZKnockdownSettings* Settings = GetDefault<UBTZKnockdownSettings>();
			const float ChannelSec = Settings ? Settings->PlayerReviveChannelSec : 5.f;
			if (UWorld* World = GetWorld())
			{
				World->GetTimerManager().SetTimer(
					ReviveChannelTimerHandle,
					this,
					&ABTZPlayerController::TickReviveChannel,
					ChannelSec,
					false);
			}
		}
		return;
	}

    if (CurrentInteractChoice == EInteractChoice::Open)
    {
        // РљРѕРЅС‚РµР№РЅРµСЂ: StorageData СЃРѕР·РґР°С‘С‚СЃСЏ Р»РѕРєР°Р»СЊРЅРѕ РЅР° РєР»РёРµРЅС‚Рµ РІ BeginPlay (РєР°Рє РЅР° СЃРµСЂРІРµСЂРµ) вЂ” РѕС‚РєСЂС‹С‚РёРµ РєР°Рє В«Р»РѕРєР°Р»СЊРЅС‹Р№ UIВ».
        if (AContainerBase* const Container = Cast<AContainerBase>(Target))
        {
            if (!HasAuthority())
            {
                UE_LOG(LogBTZInteract, Log, TEXT("[Interact] Container client -> Server_RequestOpenContainerStorage(%s)"), *Container->GetName());
                Server_RequestOpenContainerStorage(Container);
                return;
            }
            if (UInventoryItemData* const OpenTarget = ResolveOpenStorageItem(Container))
            {
                UE_LOG(LogBTZInteract, Log, TEXT("[Interact] Р’РµС‚РєР°: РєРѕРЅС‚РµР№РЅРµСЂ в†’ OpenEquipStorageUI (%s)"), *OpenTarget->GetName());
                if (InventoryWidgetClass)
                {
                    OpenEquipStorageUIForItem(OpenTarget, Container);
                }
            }
            else
            {
                UE_LOG(LogBTZInteract, Warning, TEXT("[Interact] РљРѕРЅС‚РµР№РЅРµСЂ: ResolveOpenStorageItem РІРµСЂРЅСѓР» null"));
            }
            return;
        }

        // РџРёРєР°Рї РІ РјРёСЂРµ: РЅР° РєР»РёРµРЅС‚Рµ ItemInstance/РїРѕР»СЏ РїСЂРёС…РѕРґСЏС‚ РїР°РєРµС‚Р°РјРё вЂ” С‚РѕР»СЊРєРѕ СЃРµСЂРІРµСЂРЅС‹Р№ RPC РґР°С‘С‚ С‚РѕС‚ Р¶Рµ СѓСЂРѕРІРµРЅСЊ
        // СѓРІРµСЂРµРЅРЅРѕСЃС‚Рё РІ СѓРєР°Р·Р°С‚РµР»Рµ, С‡С‚Рѕ Сѓ РєРѕРЅС‚РµР№РЅРµСЂР° СЃ Р»РѕРєР°Р»СЊРЅС‹Рј StorageData (Listen server РѕС‚РєСЂС‹РІР°РµС‚ Р»РѕРєР°Р»СЊРЅРѕ).
        if (ABTZBaseCharacter* const Corpse = Cast<ABTZBaseCharacter>(Target))
        {
            if (!CanLootCorpseFromCenter(Corpse))
            {
                UE_LOG(LogBTZInteract, Warning, TEXT("[Interact] РўСЂСѓРї: CanLootCorpseFromCenter=false"));
                return;
            }
            if (!HasAuthority())
            {
                Server_RequestOpenCorpseLoot(Corpse);
                return;
            }
            if (UInventoryComponent* DeadInv = Corpse->FindComponentByClass<UInventoryComponent>())
            {
                DeadInv->AuthorityPrepareCorpseLootReplication();
            }
            OpenCorpseLootUIForCharacter(Corpse);
            return;
        }

        if (APickupBase* const Pickup = Cast<APickupBase>(Target))
        {
            if (!CanOpenStorageFromCenter(Pickup))
            {
                UE_LOG(LogBTZInteract, Warning, TEXT("[Interact] РџРёРєР°Рї: CanOpenStorageFromCenter=false вЂ” РѕС‚РјРµРЅР°"));
                return;
            }
            if (!HasAuthority())
            {
                UE_LOG(LogBTZInteract, Log, TEXT("[Interact] РџРёРєР°Рї: РєР»РёРµРЅС‚ в†’ Server_RequestOpenWorldPickupStorage(%s)"), *Pickup->GetName());
                if (IsLocalController() && GEngine)
                {
                    GEngine->AddOnScreenDebugMessage(
                        91002,
                        3.f,
                        FColor::Yellow,
                        FString::Printf(TEXT("[BTZ] РљР»РёРµРЅС‚ в†’ RPC РѕС‚РєСЂС‹С‚СЊ С…СЂР°РЅРёР»РёС‰Рµ: %s"), *Pickup->GetName()));
                }
                Server_RequestOpenWorldPickupStorage(Pickup);
                return;
            }
            if (UInventoryItemData* const OpenTarget = ResolveOpenStorageItem(Pickup))
            {
                UE_LOG(LogBTZInteract, Log, TEXT("[Interact] РџРёРєР°Рї: СЃРµСЂРІРµСЂ/Р°РІС‚РѕСЂРёС‚РµС‚ в†’ OpenEquipStorageUI (%s)"), *OpenTarget->GetName());
                if (InventoryWidgetClass)
                {
                    OpenEquipStorageUIForItem(OpenTarget, Pickup);
                }
            }
            else if (Pickup->ItemInstance)
            {
                UE_LOG(LogBTZInteract, Log, TEXT("[Interact] РџРёРєР°Рї: fallback ItemInstance в†’ OpenEquipStorageUI (%s)"), *Pickup->ItemInstance->GetName());
                OpenEquipStorageUIForItem(Pickup->ItemInstance, Pickup);
            }
            return;
        }

        UE_LOG(LogBTZInteract, Warning, TEXT("[Interact] Р РµР¶РёРј В«РћС‚РєСЂС‹С‚СЊВ», РЅРѕ С†РµР»СЊ РЅРµ РєРѕРЅС‚РµР№РЅРµСЂ Рё РЅРµ РїРёРєР°Рї"));
        return;
    }

    if (APickupBase* Pickup = Cast<APickupBase>(Target))
    {
        if (HasAuthority())
        {
            UE_LOG(LogBTZInteract, Log, TEXT("[Interact] РџРѕРґРЅСЏС‚СЊ: СЃРµСЂРІРµСЂ ProcessPickupInteraction(%s)"), *Pickup->GetName());
            ProcessPickupInteraction(Pickup);
            ScheduleInventoryUIRefresh();
        }
        else
        {
            UE_LOG(LogBTZInteract, Log, TEXT("[Interact] РџРѕРґРЅСЏС‚СЊ: РєР»РёРµРЅС‚ в†’ Server_TryPickupPickup(%s)"), *Pickup->GetName());
            Server_TryPickupPickup(Pickup);
        }
    }
}

bool ABTZPlayerController::TargetLooksKnockedDownForHeal(const ABTZBaseCharacter* Target)
{
	if (!Target || Target->IsDead())
	{
		return false;
	}
	if (Target->IsKnockedDown())
	{
		return true;
	}
	const USkeletalMeshComponent* Skel = Target->GetMesh();
	return Skel && Skel->IsSimulatingPhysics();
}

bool ABTZPlayerController::IsInteractSelfCharacter(const ABTZBaseCharacter* Candidate) const
{
	if (!Candidate)
	{
		return true;
	}
	if (Candidate == CachedBaseCharacter.Get())
	{
		return true;
	}
	return Candidate == Cast<ABTZBaseCharacter>(GetPawn());
}

ABTZBaseCharacter* ABTZPlayerController::ResolveKnockedDownNearScreenCenter() const
{
	UWorld* World = GetWorld();
	if (!World || !IsLocalController())
	{
		return nullptr;
	}

	int32 ViewX = 0;
	int32 ViewY = 0;
	GetViewportSize(ViewX, ViewY);
	if (ViewX <= 0 || ViewY <= 0)
	{
		return nullptr;
	}

	const FVector2D ScreenCenter(static_cast<float>(ViewX) * 0.5f, static_cast<float>(ViewY) * 0.5f);
	constexpr float MaxScreenRadiusPx = 280.f;
	const float MaxScreenRadiusSq = MaxScreenRadiusPx * MaxScreenRadiusPx;
	constexpr float MaxWorldDistanceCm = 1200.f;
	const float MaxWorldDistanceSq = MaxWorldDistanceCm * MaxWorldDistanceCm;

	const ABTZBaseCharacter* Rescuer = CachedBaseCharacter.Get();
	if (!Rescuer)
	{
		Rescuer = Cast<ABTZBaseCharacter>(GetPawn());
	}

	FVector ViewLoc = FVector::ZeroVector;
	FRotator ViewRot = FRotator::ZeroRotator;
	GetPlayerViewPoint(ViewLoc, ViewRot);
	const FVector ViewDir = ViewRot.Vector();

	ABTZPlayerController* MutableThis = const_cast<ABTZPlayerController*>(this);

	auto ScoreScreenPoint = [&](const FVector& WorldPoint, float& OutScreenDistSq) -> bool
	{
		FVector2D ScreenPos = FVector2D::ZeroVector;
		if (!MutableThis->ProjectWorldLocationToScreen(WorldPoint, ScreenPos, true))
		{
			return false;
		}
		OutScreenDistSq = FVector2D::DistSquared(ScreenPos, ScreenCenter);
		return OutScreenDistSq <= MaxScreenRadiusSq;
	};

	ABTZBaseCharacter* BestChar = nullptr;
	float BestScore = TNumericLimits<float>::Max();

	for (TActorIterator<ABTZBaseCharacter> It(World); It; ++It)
	{
		ABTZBaseCharacter* Ch = *It;
		if (!IsValid(Ch) || IsInteractSelfCharacter(Ch))
		{
			continue;
		}
		if (!TargetLooksKnockedDownForHeal(Ch))
		{
			continue;
		}

		const FVector TargetPoint = UBTZKnockdownSettings::GetKnockdownInteractPoint(Ch);
		const FVector ToTarget = TargetPoint - ViewLoc;
		if (FVector::DotProduct(ToTarget, ViewDir) <= 0.f)
		{
			continue;
		}
		if (ToTarget.SizeSquared() > MaxWorldDistanceSq)
		{
			continue;
		}

		float ScreenDistSq = 0.f;
		if (!ScoreScreenPoint(TargetPoint, ScreenDistSq))
		{
			if (!ScoreScreenPoint(Ch->GetActorLocation(), ScreenDistSq))
			{
				continue;
			}
		}

		const float Score = ScreenDistSq + ToTarget.SizeSquared() * 0.0001f;
		if (Score < BestScore)
		{
			BestScore = Score;
			BestChar = Ch;
		}
	}

	return BestChar;
}

ABTZBaseCharacter* ABTZPlayerController::ResolveDownedCharacterNearScreenCenter() const
{
	UWorld* World = GetWorld();
	if (!World || !IsLocalController())
	{
		return nullptr;
	}

	int32 ViewX = 0;
	int32 ViewY = 0;
	GetViewportSize(ViewX, ViewY);
	if (ViewX <= 0 || ViewY <= 0)
	{
		return nullptr;
	}

	const FVector2D ScreenCenter(static_cast<float>(ViewX) * 0.5f, static_cast<float>(ViewY) * 0.5f);
	constexpr float MaxScreenRadiusPx = 280.f;
	const float MaxScreenRadiusSq = MaxScreenRadiusPx * MaxScreenRadiusPx;
	constexpr float MaxWorldDistanceCm = 1200.f;
	const float MaxWorldDistanceSq = MaxWorldDistanceCm * MaxWorldDistanceCm;

	const ABTZBaseCharacter* Rescuer = CachedBaseCharacter.Get();
	if (!Rescuer)
	{
		Rescuer = Cast<ABTZBaseCharacter>(GetPawn());
	}

	FVector ViewLoc = FVector::ZeroVector;
	FRotator ViewRot = FRotator::ZeroRotator;
	GetPlayerViewPoint(ViewLoc, ViewRot);
	const FVector ViewDir = ViewRot.Vector();

	ABTZPlayerController* MutableThis = const_cast<ABTZPlayerController*>(this);

	auto ScoreScreenPoint = [&](const FVector& WorldPoint, float& OutScreenDistSq) -> bool
	{
		FVector2D ScreenPos = FVector2D::ZeroVector;
		if (!MutableThis->ProjectWorldLocationToScreen(WorldPoint, ScreenPos, true))
		{
			return false;
		}
		OutScreenDistSq = FVector2D::DistSquared(ScreenPos, ScreenCenter);
		return OutScreenDistSq <= MaxScreenRadiusSq;
	};

	ABTZBaseCharacter* BestChar = nullptr;
	float BestScore = TNumericLimits<float>::Max();

	for (TActorIterator<ABTZBaseCharacter> It(World); It; ++It)
	{
		ABTZBaseCharacter* Ch = *It;
		if (!IsValid(Ch) || IsInteractSelfCharacter(Ch))
		{
			continue;
		}

		const USkeletalMeshComponent* Skel = Ch->GetMesh();
		const bool bLooksDownOrCorpse =
			Ch->IsKnockedDown()
			|| Ch->IsDead()
			|| (Skel && Skel->IsSimulatingPhysics());
		if (!bLooksDownOrCorpse)
		{
			continue;
		}
		if (Ch->IsDead() && !Ch->FindComponentByClass<UInventoryComponent>())
		{
			continue;
		}

		const FVector TargetPoint = UBTZKnockdownSettings::GetKnockdownInteractPoint(Ch);
		const FVector ToTarget = TargetPoint - ViewLoc;
		if (FVector::DotProduct(ToTarget, ViewDir) <= 0.f)
		{
			continue;
		}
		if (ToTarget.SizeSquared() > MaxWorldDistanceSq)
		{
			continue;
		}

		float ScreenDistSq = 0.f;
		if (!ScoreScreenPoint(TargetPoint, ScreenDistSq))
		{
			if (!ScoreScreenPoint(Ch->GetActorLocation(), ScreenDistSq))
			{
				continue;
			}
		}

		const float Score = ScreenDistSq + ToTarget.SizeSquared() * 0.0001f;
		if (Score < BestScore)
		{
			BestScore = Score;
			BestChar = Ch;
		}
	}

	return BestChar;
}

AActor* ABTZPlayerController::ResolveInteractTargetActorFromView() const
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return nullptr;
    }

	auto LooksLikeKnockdownForInteract = [](const ABTZBaseCharacter* Ch) -> bool
	{
		if (!Ch)
		{
			return false;
		}
		if (Ch->IsKnockedDown())
		{
			return true;
		}
		if (const USkeletalMeshComponent* Skel = Ch->GetMesh())
		{
			return Skel->IsSimulatingPhysics();
		}
		return false;
	};

    auto ResolveInteractActor = [&LooksLikeKnockdownForInteract](AActor* InActor) -> AActor*
    {
        AActor* Curr = InActor;
        int32 SafeGuard = 0;
        while (Curr && SafeGuard < 8)
        {
            if (Cast<APickupBase>(Curr) || Cast<AContainerBase>(Curr))
            {
                return Curr;
            }
            if (const ABTZBaseCharacter* Ch = Cast<ABTZBaseCharacter>(Curr))
            {
                if (LooksLikeKnockdownForInteract(Ch))
                {
                    return Curr;
                }
                if (Ch->IsDead() && Ch->FindComponentByClass<UInventoryComponent>())
                {
                    return Curr;
                }
				if (!Ch->IsDead() && !Ch->IsKnockedDown()
					&& Ch->FindComponentByClass<UBTZNarrativeParticipantComponent>())
				{
					return Curr;
				}
            }
            Curr = Curr->GetAttachParentActor();
            ++SafeGuard;
        }
        return nullptr;
    };

	TArray<AActor*> IgnoredInteractActors;
	auto AddIgnoredInteractActor = [&](AActor* Actor)
	{
		if (!Actor || IgnoredInteractActors.Contains(Actor))
		{
			return;
		}
		IgnoredInteractActors.Add(Actor);
	};
	auto AddIgnoredActorAndComponents = [&](AActor* Actor, FCollisionQueryParams& Params)
	{
		if (!Actor)
		{
			return;
		}
		AddIgnoredInteractActor(Actor);
		Params.AddIgnoredActor(Actor);

		TInlineComponentArray<UPrimitiveComponent*> PrimitiveComponents;
		Actor->GetComponents(PrimitiveComponents);
		for (UPrimitiveComponent* Component : PrimitiveComponents)
		{
			if (Component)
			{
				Params.AddIgnoredComponent(Component);
			}
		}
	};

    FCollisionQueryParams SharedParams(SCENE_QUERY_STAT(InteractTraceResolve), false);
    if (APawn* P = GetPawn())
    {
		AddIgnoredActorAndComponents(P, SharedParams);
        TArray<AActor*> Attached;
        P->GetAttachedActors(Attached, true);
        for (AActor* A : Attached)
        {
            if (A)
            {
				AddIgnoredActorAndComponents(A, SharedParams);
            }
        }
    }
	if (ABTZBaseCharacter* CachedChar = CachedBaseCharacter.Get())
	{
		AddIgnoredActorAndComponents(CachedChar, SharedParams);
	}

    FVector ViewLoc;
    FRotator ViewRot;
    GetPlayerViewPoint(ViewLoc, ViewRot);
    const FVector Start = ViewLoc;
    // РћРґРёРЅРѕС‡РЅС‹Р№ Р»СѓС‡ С‡Р°СЃС‚Рѕ СѓРїРёСЂР°РµС‚СЃСЏ РІ РїРѕР»/СЃС‚РµРЅСѓ СЂР°РЅСЊС€Рµ, С‡РµРј РІ РЅРёР·РєРёР№ РїСЂРµРґРјРµС‚ РЅР° Р·РµРјР»Рµ вЂ” РјСѓР»СЊС‚РёС‚СЂР°СЃСЃР°
    // РґР°С‘С‚ РІСЃРµ Р±Р»РѕРєРёСЂСѓСЋС‰РёРµ РїРѕРїР°РґР°РЅРёСЏ РїРѕ РїРѕСЂСЏРґРєСѓ; Р±РµСЂС‘Рј РїРµСЂРІС‹Р№ РїРёРєР°Рї/РєРѕРЅС‚РµР№РЅРµСЂ РІРґРѕР»СЊ Р»СѓС‡Р°.
    constexpr float PickupTraceDistance = 1000.0f;
    const FVector End = Start + ViewRot.Vector() * PickupTraceDistance;
	const FVector ViewDir = ViewRot.Vector();

    AActor* InteractActor = nullptr;
	int32 HitsVis = 0;
	int32 HitsPhys = 0;
	int32 HitsPawn = 0;
	int32 HitsObj = 0;
	FString HitVis0;
	FString HitPhys0;
	FString HitPawn0;
	FString HitObj0;
	bool bHaveFallbackPoint = false;
	FVector FallbackPoint = FVector::ZeroVector;
    {
        TArray<FHitResult> Hits;
        SharedParams.bTraceComplex = true;
        const bool bAnyHit = World->LineTraceMultiByChannel(Hits, Start, End, ECC_Visibility, SharedParams);
        if (bAnyHit)
        {
			HitsVis = Hits.Num();
            Hits.Sort([](const FHitResult& A, const FHitResult& B)
            {
                return A.Distance < B.Distance;
            });
			if (Hits.Num() > 0)
			{
				const FHitResult& H0 = Hits[0];
				bHaveFallbackPoint = true;
				FallbackPoint = H0.ImpactPoint;
				const AActor* A0 = H0.GetActor();
				const UPrimitiveComponent* C0 = H0.GetComponent();
				const AActor* O0 = C0 ? C0->GetOwner() : nullptr;
				const int32 bAIsBTZ = Cast<ABTZBaseCharacter>(const_cast<AActor*>(A0)) ? 1 : 0;
				const int32 bOIsBTZ = Cast<ABTZBaseCharacter>(const_cast<AActor*>(O0)) ? 1 : 0;
				HitVis0 = FString::Printf(TEXT("A=%s(%s) BTZ=%d C=%s O=%s(%s) BTZ=%d"),
					*GetNameSafe(A0), A0 ? *A0->GetClass()->GetName() : TEXT("null"),
					bAIsBTZ,
					*GetNameSafe(C0),
					*GetNameSafe(O0), O0 ? *O0->GetClass()->GetName() : TEXT("null"),
					bOIsBTZ);
			}
            for (const FHitResult& Hit : Hits)
            {
                AActor* const FromActor = ResolveInteractActor(Hit.GetActor());
                if (FromActor)
                {
                    InteractActor = FromActor;
                    break;
                }
                if (Hit.GetComponent())
                {
                    if (AActor* const FromOwner = ResolveInteractActor(Hit.GetComponent()->GetOwner()))
                    {
                        InteractActor = FromOwner;
                        break;
                    }
                }
            }
        }
    }

	// Ragdoll (knockdown/death) often doesn't block Visibility; try PhysicsBody/Pawn channels too.
	if (!InteractActor)
	{
		auto TryResolveWithChannel = [&](ECollisionChannel Channel) -> AActor*
		{
			TArray<FHitResult> Hits;
			SharedParams.bTraceComplex = true;
			if (!World->LineTraceMultiByChannel(Hits, Start, End, Channel, SharedParams))
			{
				return nullptr;
			}
			if (Channel == ECC_PhysicsBody) { HitsPhys = Hits.Num(); }
			if (Channel == ECC_Pawn) { HitsPawn = Hits.Num(); }
			if (Hits.Num() > 0)
			{
				const FHitResult& H0 = Hits[0];
				if (!bHaveFallbackPoint)
				{
					bHaveFallbackPoint = true;
					FallbackPoint = H0.ImpactPoint;
				}
				const AActor* A0 = H0.GetActor();
				const UPrimitiveComponent* C0 = H0.GetComponent();
				const AActor* O0 = C0 ? C0->GetOwner() : nullptr;
				const int32 bAIsBTZ = Cast<ABTZBaseCharacter>(const_cast<AActor*>(A0)) ? 1 : 0;
				const int32 bOIsBTZ = Cast<ABTZBaseCharacter>(const_cast<AActor*>(O0)) ? 1 : 0;
				const FString S = FString::Printf(TEXT("A=%s(%s) BTZ=%d C=%s O=%s(%s) BTZ=%d"),
					*GetNameSafe(A0), A0 ? *A0->GetClass()->GetName() : TEXT("null"),
					bAIsBTZ,
					*GetNameSafe(C0),
					*GetNameSafe(O0), O0 ? *O0->GetClass()->GetName() : TEXT("null"),
					bOIsBTZ);
				if (Channel == ECC_PhysicsBody) { HitPhys0 = S; }
				if (Channel == ECC_Pawn) { HitPawn0 = S; }
			}
			Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Distance < B.Distance; });
			for (const FHitResult& Hit : Hits)
			{
				if (AActor* const FromActor = ResolveInteractActor(Hit.GetActor()))
				{
					return FromActor;
				}
				if (Hit.GetComponent())
				{
					if (AActor* const FromOwner = ResolveInteractActor(Hit.GetComponent()->GetOwner()))
					{
						return FromOwner;
					}
				}
			}
			return nullptr;
		};

		InteractActor = TryResolveWithChannel(ECC_PhysicsBody);
		if (!InteractActor)
		{
			InteractActor = TryResolveWithChannel(ECC_Pawn);
		}
	}

	// Some meshes don't respond to custom trace channels reliably; do an object-type trace as a last resort.
	if (!InteractActor)
	{
		FCollisionObjectQueryParams Obj;
		Obj.AddObjectTypesToQuery(ECC_Pawn);
		Obj.AddObjectTypesToQuery(ECC_PhysicsBody);
		Obj.AddObjectTypesToQuery(ECC_WorldDynamic);

		TArray<FHitResult> Hits;
		SharedParams.bTraceComplex = true;
		if (World->LineTraceMultiByObjectType(Hits, Start, End, Obj, SharedParams))
		{
			HitsObj = Hits.Num();
			if (Hits.Num() > 0)
			{
				const FHitResult& H0 = Hits[0];
				if (!bHaveFallbackPoint)
				{
					bHaveFallbackPoint = true;
					FallbackPoint = H0.ImpactPoint;
				}
				const AActor* A0 = H0.GetActor();
				const UPrimitiveComponent* C0 = H0.GetComponent();
				const AActor* O0 = C0 ? C0->GetOwner() : nullptr;
				const int32 bAIsBTZ = Cast<ABTZBaseCharacter>(const_cast<AActor*>(A0)) ? 1 : 0;
				const int32 bOIsBTZ = Cast<ABTZBaseCharacter>(const_cast<AActor*>(O0)) ? 1 : 0;
				HitObj0 = FString::Printf(TEXT("A=%s(%s) BTZ=%d C=%s O=%s(%s) BTZ=%d"),
					*GetNameSafe(A0), A0 ? *A0->GetClass()->GetName() : TEXT("null"),
					bAIsBTZ,
					*GetNameSafe(C0),
					*GetNameSafe(O0), O0 ? *O0->GetClass()->GetName() : TEXT("null"),
					bOIsBTZ);
			}
			Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Distance < B.Distance; });
			for (const FHitResult& Hit : Hits)
			{
				if (AActor* const FromActor = ResolveInteractActor(Hit.GetActor()))
				{
					InteractActor = FromActor;
					break;
				}
				if (Hit.GetComponent())
				{
					if (AActor* const FromOwner = ResolveInteractActor(Hit.GetComponent()->GetOwner()))
					{
						InteractActor = FromOwner;
						break;
					}
				}
			}
		}
	}

	// If world geometry blocks the line trace, use a sweep against Pawn/PhysicsBody only (ignores Landscape/StaticMesh).
	if (!InteractActor)
	{
		FCollisionObjectQueryParams Obj;
		Obj.AddObjectTypesToQuery(ECC_Pawn);
		Obj.AddObjectTypesToQuery(ECC_PhysicsBody);

		FCollisionQueryParams Q(SCENE_QUERY_STAT(InteractSweepResolve), false);
		if (APawn* P = GetPawn())
		{
			AddIgnoredActorAndComponents(P, Q);
			TArray<AActor*> Attached;
			P->GetAttachedActors(Attached, true);
			for (AActor* A : Attached)
			{
				if (A)
				{
					AddIgnoredActorAndComponents(A, Q);
				}
			}
		}

		TArray<FHitResult> Hits;
		const float Radius = 35.f;
		const bool bAny = World->SweepMultiByObjectType(
			Hits,
			Start,
			End,
			FQuat::Identity,
			Obj,
			FCollisionShape::MakeSphere(Radius),
			Q);
		if (bAny)
		{
			Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Distance < B.Distance; });
			for (const FHitResult& Hit : Hits)
			{
				if (AActor* const FromActor = ResolveInteractActor(Hit.GetActor()))
				{
					InteractActor = FromActor;
					break;
				}
				if (Hit.GetComponent())
				{
					if (AActor* const FromOwner = ResolveInteractActor(Hit.GetComponent()->GetOwner()))
					{
						InteractActor = FromOwner;
						break;
					}
				}
			}
		}
	}

	// Collision can be unreliable for ragdolls lying on uneven landscape; as a final character-only pass,
	// pick the nearest knockdown/dead character in a cone in front of the camera.
	if (!InteractActor)
	{
		constexpr float CharacterConeMaxDistanceCm = 1000.f;
		constexpr float CharacterConeRadiusCm = 650.f;
		float BestScore = TNumericLimits<float>::Max();
		ABTZBaseCharacter* BestChar = nullptr;

		for (TActorIterator<ABTZBaseCharacter> ItCh(World); ItCh; ++ItCh)
		{
			ABTZBaseCharacter* Ch = *ItCh;
			if (!IsValid(Ch) || IgnoredInteractActors.Contains(Ch))
			{
				continue;
			}
			const bool bDownedOrCorpse = LooksLikeKnockdownForInteract(Ch)
				|| (Ch->IsDead() && Ch->FindComponentByClass<UInventoryComponent>());
			const UBTZNarrativeSettings* NarrativeSettings = UBTZNarrativeSettings::Get();
			const float TalkDistance = NarrativeSettings ? NarrativeSettings->TalkInteractDistanceCm : 200.f;
			const bool bTalkableNpc = UBTZNarrativeSubsystem::CanTalkToActor(this, Ch, TalkDistance);
			if (!bDownedOrCorpse && !bTalkableNpc)
			{
				continue;
			}

			const FVector P = bTalkableNpc && !bDownedOrCorpse
				? Ch->GetActorLocation()
				: UBTZKnockdownSettings::GetKnockdownInteractPoint(Ch);
			const FVector ToP = P - Start;
			const float Along = FVector::DotProduct(ToP, ViewDir);
			if (Along < 0.f || Along > CharacterConeMaxDistanceCm)
			{
				continue;
			}
			const FVector ClosestOnRay = Start + ViewDir * Along;
			const float SideDistSq = FVector::DistSquared(P, ClosestOnRay);
			if (SideDistSq > FMath::Square(CharacterConeRadiusCm))
			{
				continue;
			}

			const float Score = SideDistSq + Along * 0.01f;
			if (Score < BestScore)
			{
				BestScore = Score;
				BestChar = Ch;
			}
		}

		if (BestChar)
		{
			InteractActor = BestChar;
		}
	}

	// If the ray hits world geometry first (floor/walls), try to find a knockeddown/dead character near the impact point.
	// This fixes interaction with bodies lying on the ground where the trace frequently resolves to a static mesh.
	if (!InteractActor && bHaveFallbackPoint)
	{
		TArray<FOverlapResult> Overlaps;
		FCollisionObjectQueryParams Obj;
		Obj.AddObjectTypesToQuery(ECC_Pawn);
		Obj.AddObjectTypesToQuery(ECC_PhysicsBody);
		Obj.AddObjectTypesToQuery(ECC_WorldDynamic);
		FCollisionQueryParams Q(SCENE_QUERY_STAT(InteractOverlapKnockdown), false);
		if (APawn* P = GetPawn())
		{
			Q.AddIgnoredActor(P);
		}

		const float Radius = 500.f;
		const bool bAny = World->OverlapMultiByObjectType(
			Overlaps,
			FallbackPoint,
			FQuat::Identity,
			Obj,
			FCollisionShape::MakeSphere(Radius),
			Q);
		if (!bAny)
		{
			UE_LOG(LogBTZInteract, Verbose, TEXT("[InteractResolve] Overlap fallback: none (r=%.0f)"), Radius);
		}
		if (bAny)
		{
			float BestD2 = TNumericLimits<float>::Max();
			AActor* Best = nullptr;
			UE_LOG(LogBTZInteract, Verbose, TEXT("[InteractResolve] Overlap fallback: %d overlaps (r=%.0f)"), Overlaps.Num(), Radius);
			for (const FOverlapResult& R : Overlaps)
			{
				AActor* A = R.GetActor();
				if (!A)
				{
					continue;
				}
				AActor* Resolved = ResolveInteractActor(A);
				if (!Resolved && R.GetComponent())
				{
					Resolved = ResolveInteractActor(R.GetComponent()->GetOwner());
				}
				ABTZBaseCharacter* Ch = Cast<ABTZBaseCharacter>(Resolved);
				if (!Ch || !(LooksLikeKnockdownForInteract(Ch) || (Ch->IsDead() && Ch->FindComponentByClass<UInventoryComponent>())))
				{
					continue;
				}
				const FVector Pnt = UBTZKnockdownSettings::GetKnockdownInteractPoint(Ch);
				const float D2 = FVector::DistSquared(Pnt, FallbackPoint);
				if (D2 < BestD2)
				{
					BestD2 = D2;
					Best = Ch;
				}
			}
			if (Best)
			{
				InteractActor = Best;
			}
		}
	}

    if (!InteractActor)
    {
        // РќРµ РїСЂРёРІСЏР·С‹РІР°РµРјСЃСЏ Рє Hit.ImpactPoint: РїСЂРё РїРѕРїР°РґР°РЅРёРё РІ РїРѕР» РѕРЅ В«СЃРєР°С‡РµС‚В», Рё В«Р±Р»РёР¶Р°Р№С€РёР№ Рє С‚РѕС‡РєРµВ»
        // РїРёРєР°Рї РјРѕР¶РµС‚ РјРµРЅСЏС‚СЊСЃСЏ РєР°РґСЂ РѕС‚ РєР°РґСЂР°. Р’С‹Р±РёСЂР°РµРј РѕР±СЉРµРєС‚ РІ С†РёР»РёРЅРґСЂРµ РІРѕРєСЂСѓРі Р»СѓС‡Р° [Start, End].
        // РўР°РєР¶Рµ РµСЃР»Рё Р»СѓС‡ РЅРё РІРѕ С‡С‚Рѕ РЅРµ РїРѕРїР°Р» (РЅРµР±Рѕ Рё С‚.Рґ.) вЂ” РІСЃС‘ СЂР°РІРЅРѕ РёС‰РµРј Р±Р»РёР¶Р°Р№С€РёР№ РїРёРєР°Рї Сѓ РїСЂРёС†РµР»Р°.
        constexpr float ResolveRadiusCm = 150.0f;
        // Для нокдауна/трупов делаем цилиндр шире: ragdoll часто "уезжает" относительно ActorLocation,
        // поэтому прицельный луч может не проходить точно через центр в моменты до смерти.
        constexpr float CharacterResolveRadiusCm = 650.0f;
        const float ResolveRadiusSq = ResolveRadiusCm * ResolveRadiusCm;
        const float CharacterResolveRadiusSq = CharacterResolveRadiusCm * CharacterResolveRadiusCm;
        float BestDistSq = TNumericLimits<float>::Max();
        float BestAlongT = 2.f;
        AActor* Best = nullptr;

        auto ConsiderCandidate = [&](AActor* Candidate)
        {
            if (!Candidate || Candidate->IsPendingKillPending())
            {
                return;
            }
            // До готовности пикап скрыт — не предлагаем как цель взаимодействия.
            // НО: нокдаун/труп могут быть HiddenInGame из-за deactivation/continuum-suspend; их всё равно надо уметь выбрать.
            if (Candidate->IsHidden())
            {
                const ABTZBaseCharacter* Ch = Cast<ABTZBaseCharacter>(Candidate);
                const bool bAllowHiddenChar = Ch && (LooksLikeKnockdownForInteract(Ch) || Ch->IsDead());
                if (!bAllowHiddenChar)
                {
                    return;
                }
            }
            const FVector P = [&]() -> FVector
            {
                if (const ABTZBaseCharacter* Ch = Cast<ABTZBaseCharacter>(Candidate))
                {
                    if (LooksLikeKnockdownForInteract(Ch) || Ch->IsDead())
                    {
                        return UBTZKnockdownSettings::GetKnockdownInteractPoint(Ch);
                    }
                }
                return Candidate->GetActorLocation();
            }();
            const float MaxRadiusSq = Cast<ABTZBaseCharacter>(Candidate) != nullptr
                ? CharacterResolveRadiusSq
                : ResolveRadiusSq;
            const float D2 = PointToSegmentDistSq(P, Start, End);
            if (D2 > MaxRadiusSq)
            {
                return;
            }
            const float AlongT = PointToSegmentAlongT(P, Start, End);
            if (D2 < BestDistSq - KINDA_SMALL_NUMBER)
            {
                BestDistSq = D2;
                BestAlongT = AlongT;
                Best = Candidate;
            }
            else if (FMath::IsNearlyEqual(D2, BestDistSq, 0.25f) && AlongT < BestAlongT)
            {
                BestAlongT = AlongT;
                Best = Candidate;
            }
        };

        for (TActorIterator<APickupBase> It(World); It; ++It)
        {
            ConsiderCandidate(*It);
        }
        for (TActorIterator<AContainerBase> ItC(World); ItC; ++ItC)
        {
            ConsiderCandidate(*ItC);
        }
        for (TActorIterator<ABTZBaseCharacter> ItCh(World); ItCh; ++ItCh)
        {
            ABTZBaseCharacter* Ch = *ItCh;
            if (!Ch)
            {
                continue;
            }
            if (LooksLikeKnockdownForInteract(Ch)
				|| (Ch->IsDead() && Ch->FindComponentByClass<UInventoryComponent>())
				|| FBTZNarrativeInteractor::CanTalkTo(
					const_cast<ABTZPlayerController*>(this),
					Ch,
					UBTZNarrativeSettings::Get()
						? UBTZNarrativeSettings::Get()->TalkInteractDistanceCm
						: 200.f))
            {
                ConsiderCandidate(Ch);
            }
        }
        InteractActor = Best;
    }

	// Final diagnostics: only if still nullptr after *all* fallbacks.
	if (!InteractActor)
	{
		static double LastNoTargetLogSeconds = 0.0;
		const double Now = FPlatformTime::Seconds();
		if (Now - LastNoTargetLogSeconds > 0.5)
		{
			LastNoTargetLogSeconds = Now;
			int32 DownedCount = 0;
			int32 KnockdownCount = 0;
			for (TActorIterator<ABTZBaseCharacter> ItDiag(World); ItDiag; ++ItDiag)
			{
				const ABTZBaseCharacter* Ch = *ItDiag;
			if (!IsValid(Ch) || IsInteractSelfCharacter(Ch))
			{
				continue;
			}
			if (Ch->IsKnockedDown())
				{
					++KnockdownCount;
				}
				const USkeletalMeshComponent* Skel = Ch->GetMesh();
				if (Ch->IsKnockedDown() || Ch->IsDead() || (Skel && Skel->IsSimulatingPhysics()))
				{
					++DownedCount;
				}
			}
			UE_LOG(LogBTZInteract, Warning,
				TEXT("[InteractResolve] NO TARGET | hits: Vis=%d Phys=%d Pawn=%d Obj=%d | downed=%d knockdown=%d | vis0={%s} phys0={%s} pawn0={%s} obj0={%s}"),
				HitsVis, HitsPhys, HitsPawn, HitsObj,
				DownedCount, KnockdownCount,
				*HitVis0, *HitPhys0, *HitPawn0, *HitObj0);
		}
	}

    return InteractActor;
}

void ABTZPlayerController::MouseWheelUp()
{
	if (bPauseMenuOpen)
	{
		return;
	}
    CycleInteractChoice(+1);
}

void ABTZPlayerController::MouseWheelDown()
{
	if (bPauseMenuOpen)
	{
		return;
	}
    CycleInteractChoice(-1);
}

void ABTZPlayerController::RequestDialogueChoice(const int32 ChoiceIndex)
{
	if (!bDialogueSessionActive || !ActiveDialogueView.bSessionActive || !ActiveDialogueView.bIsChoiceNode)
	{
		return;
	}
	if (ChoiceIndex < 0 || ChoiceIndex >= ActiveDialogueView.ChoiceTexts.Num())
	{
		return;
	}
	Server_SubmitDialogueChoice(ChoiceIndex);
}

void ABTZPlayerController::OnDialogueChoicePressed1() { RequestDialogueChoice(0); }
void ABTZPlayerController::OnDialogueChoicePressed2() { RequestDialogueChoice(1); }
void ABTZPlayerController::OnDialogueChoicePressed3() { RequestDialogueChoice(2); }
void ABTZPlayerController::OnDialogueChoicePressed4() { RequestDialogueChoice(3); }
void ABTZPlayerController::OnDialogueChoicePressed5() { RequestDialogueChoice(4); }
void ABTZPlayerController::OnDialogueChoicePressed6() { RequestDialogueChoice(5); }
void ABTZPlayerController::OnDialogueChoicePressed7() { RequestDialogueChoice(6); }
void ABTZPlayerController::OnDialogueChoicePressed8() { RequestDialogueChoice(7); }
void ABTZPlayerController::OnDialogueChoicePressed9() { RequestDialogueChoice(8); }

void ABTZPlayerController::CycleInteractChoice(int32 Direction)
{
	if (!CenterInteractActor)
	{
		return;
	}

	const bool bDetailsAvailable = (Cast<APickupBase>(CenterInteractActor.Get()) != nullptr);
	TArray<EInteractChoice> Choices;
	if (bCenterCanPickup) Choices.Add(EInteractChoice::Pickup);
	if (bCenterCanOpen) Choices.Add(EInteractChoice::Open);
	if (bDetailsAvailable) Choices.Add(EInteractChoice::Details);
	if (bCenterShowHeal) Choices.Add(EInteractChoice::Heal);
	if (Choices.Num() <= 1)
	{
		return;
	}

	int32 CurrentIdx = 0;
	for (int32 i = 0; i < Choices.Num(); ++i)
	{
		if (Choices[i] == CurrentInteractChoice)
		{
			CurrentIdx = i;
			break;
		}
	}
	const int32 Next = (CurrentIdx + (Direction >= 0 ? 1 : -1) + Choices.Num()) % Choices.Num();
	CurrentInteractChoice = Choices[Next];

	const TCHAR* ChoiceText =
		(CurrentInteractChoice == EInteractChoice::Pickup) ? TEXT("РџРѕРґРЅСЏС‚СЊ")
		: (CurrentInteractChoice == EInteractChoice::Open) ? TEXT("РћС‚РєСЂС‹С‚СЊ")
		: TEXT("РџРѕРґСЂРѕР±РЅРѕ");
	UE_LOG(LogBTZInteract, Log, TEXT("[InteractPrompt] РљРѕР»С‘СЃРёРєРѕ %+d в†’ РІС‹Р±СЂР°РЅРѕ: %s (Р°РєС‚РѕСЂ: %s)"), Direction, ChoiceText,
		*CenterInteractActor->GetName());

	if (InteractionPromptWidget)
	{
		int32 Selected = 0;
		switch (CurrentInteractChoice)
		{
		case EInteractChoice::Pickup: Selected = 0; break;
		case EInteractChoice::Open: Selected = 1; break;
		case EInteractChoice::Details: Selected = 2; break;
		case EInteractChoice::Heal: Selected = 3; break;
		default: Selected = 0; break;
		}
		InteractionPromptWidget->UpdatePrompt(bCenterCanPickup, bCenterCanOpen, bDetailsAvailable, bCenterShowHeal, bCenterCanHeal, Selected);
	}
}

bool ABTZPlayerController::CanPickupFromCenter(APickupBase* Pickup) const
{
    if (!Pickup || !CachedBaseCharacter.IsValid()) return false;
    UInventoryComponent* Inv = CachedBaseCharacter->FindComponentByClass<UInventoryComponent>();
    if (!Inv) return false;
    if (const APickupBackpack* BackpackPickup = Cast<APickupBackpack>(Pickup))
    {
        return BackpackPickup->CanBePickedUp(Inv);
    }
    return true;
}

bool ABTZPlayerController::CanLootCorpseFromCenter(ABTZBaseCharacter* Corpse) const
{
    if (!Corpse || !Corpse->IsDead())
    {
        return false;
    }
    if (!Corpse->FindComponentByClass<UInventoryComponent>())
    {
        return false;
    }
    if (APawn* P = GetPawn())
    {
		const FVector CorpsePoint = UBTZKnockdownSettings::GetKnockdownInteractPoint(Corpse);
        if (FVector::DistSquared(P->GetActorLocation(), CorpsePoint) > FMath::Square(350.f))
        {
            return false;
        }
    }
    return true;
}

bool ABTZPlayerController::CanHealKnockdownFromCenter(ABTZBaseCharacter* Target) const
{
    if (!TargetLooksKnockedDownForHeal(Target))
    {
        return false;
    }

    const ABTZBaseCharacter* Rescuer = CachedBaseCharacter.Get();
    if (!Rescuer)
    {
        Rescuer = Cast<ABTZBaseCharacter>(GetPawn());
    }
    if (!Rescuer || Rescuer == Target)
    {
        return false;
    }

    const UBTZKnockdownSettings* Settings = GetDefault<UBTZKnockdownSettings>();
    const float MaxDist = Settings ? Settings->ReviveMaxDistanceCm : 350.f;
    return UBTZKnockdownSettings::CanReviveKnockdownTarget(Rescuer, Target, MaxDist);
}

bool ABTZPlayerController::CanShowHealKnockdownFromCenter(ABTZBaseCharacter* Target) const
{
    if (!TargetLooksKnockedDownForHeal(Target))
    {
        return false;
    }

    const ABTZBaseCharacter* Rescuer = CachedBaseCharacter.Get();
    if (!Rescuer)
    {
        Rescuer = Cast<ABTZBaseCharacter>(GetPawn());
    }
    if (!Rescuer || Rescuer == Target)
    {
        return false;
    }

	// Show the option whenever we are looking at a knocked-down character (bot or player).
	// Actual permission (friendly/neutral + distance) is enforced by CanHealKnockdownFromCenter().
	return true;
}

void ABTZPlayerController::CancelReviveChannel()
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(ReviveChannelTimerHandle);
    }
    ReviveChannelTarget.Reset();
}

void ABTZPlayerController::TickReviveChannel()
{
    ABTZBaseCharacter* Target = ReviveChannelTarget.Get();
    if (!IsValid(Target))
    {
        CancelReviveChannel();
        return;
    }

    if (HasAuthority() && !CanHealKnockdownFromCenter(Target))
    {
        CancelReviveChannel();
        return;
    }
	if (!HasAuthority() && !CanShowHealKnockdownFromCenter(Target))
	{
		CancelReviveChannel();
		return;
	}

    if (HasAuthority())
    {
        const ABTZBaseCharacter* Rescuer = CachedBaseCharacter.Get();
        if (!Rescuer)
        {
            Rescuer = Cast<ABTZBaseCharacter>(GetPawn());
        }
        if (Rescuer)
        {
            Target->AuthorityReviveFromKnockdown(const_cast<ABTZBaseCharacter*>(Rescuer));
        }
    }
    else
    {
        Server_RequestReviveKnockdown(Target);
    }
    CancelReviveChannel();
}

void ABTZPlayerController::Server_RequestReviveKnockdown_Implementation(ABTZBaseCharacter* Target)
{
    if (!CanHealKnockdownFromCenter(Target))
    {
        return;
    }
    ABTZBaseCharacter* Rescuer = CachedBaseCharacter.Get();
    if (!Rescuer)
    {
        Rescuer = Cast<ABTZBaseCharacter>(GetPawn());
    }
    if (!Rescuer)
    {
        return;
    }
    Target->AuthorityReviveFromKnockdown(Rescuer);
}

UInventoryItemData* ABTZPlayerController::ResolveOpenStorageItem(AActor* Actor) const
{
    if (!Actor) return nullptr;

    if (const ABTZBaseCharacter* Corpse = Cast<ABTZBaseCharacter>(Actor))
    {
        if (Corpse->IsDead())
        {
            return nullptr;
        }
        return nullptr;
    }

    if (const AContainerBase* Container = Cast<AContainerBase>(Actor))
    {
        UEquipModBaseItemData* Data = Container->GetStorageData();
        if (Data && Data->bHasAdditionalStorage && (Data->AdditionalGrids.Num() > 0 || (Data->AdditionalGridSize.X > 0 && Data->AdditionalGridSize.Y > 0)))
        {
            return Data;
        }
        return nullptr;
    }

    APickupBase* Pickup = Cast<APickupBase>(Actor);
    if (!Pickup || !Pickup->ItemInstance) return nullptr;
    if (UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(Pickup->ItemInstance))
    {
        if (Mod->bHasAdditionalStorage && (Mod->AdditionalGrids.Num() > 0 || (Mod->AdditionalGridSize.X > 0 && Mod->AdditionalGridSize.Y > 0)))
        {
            return Mod;
        }
        if (PickupActorHasReplicatedStorageGrids(Pickup))
        {
            return Mod;
        }
        if (Pickup->ItemClass && ItemClassCDOImpliesOpenableWorldStorage(Pickup->ItemClass))
        {
            return Mod;
        }
        return nullptr;
    }
    if (UEquippableItemData* Eq = Cast<UEquippableItemData>(Pickup->ItemInstance))
    {
        if (Eq->bHasAdditionalStorage && (Eq->AdditionalGrids.Num() > 0 || (Eq->AdditionalGridSize.X > 0 && Eq->AdditionalGridSize.Y > 0)))
        {
            return Eq;
        }
        TArray<FIntPoint> ModGridSizes;
        TArray<UInventoryItemData*> ModItems;
        Eq->GetModStorageGrids(ModGridSizes, ModItems);
        if (ModGridSizes.Num() > 0)
        {
            return Eq;
        }
        if (PickupActorHasReplicatedStorageGrids(Pickup))
        {
            return Eq;
        }
        if (Pickup->ItemClass && ItemClassCDOImpliesOpenableWorldStorage(Pickup->ItemClass))
        {
            return Eq;
        }
        return nullptr;
    }
    if (Pickup->ItemClass && ItemClassCDOImpliesOpenableWorldStorage(Pickup->ItemClass))
    {
        return Pickup->ItemInstance;
    }
    return nullptr;
}

bool ABTZPlayerController::CanOpenStorageFromCenter(AActor* Actor) const
{
    if (CanLootCorpseFromCenter(Cast<ABTZBaseCharacter>(Actor)))
    {
        return true;
    }
    if (ContainerActorHasOpenableStorageGeometry(Cast<AContainerBase>(Actor)))
    {
        return true;
    }
    if (ResolveOpenStorageItem(Actor) != nullptr)
    {
        return true;
    }
    const APickupBase* Pickup = Cast<APickupBase>(Actor);
    if (!Pickup)
    {
        return false;
    }
    return LooksLikeOpenableWorldPickupAwaitingItemInstance(Pickup);
}

bool ABTZPlayerController::LooksLikeOpenableWorldPickupAwaitingItemInstance(const APickupBase* Pickup) const
{
    if (!Pickup)
    {
        return false;
    }
    if (PickupActorHasReplicatedStorageGrids(Pickup))
    {
        return true;
    }
    return ItemClassCDOImpliesOpenableWorldStorage(Pickup->ItemClass);
}

void ABTZPlayerController::ScheduleDeferredOpenStorage(AActor* Target)
{
    if (!Target || !IsLocalController())
    {
        return;
    }
    ClearDeferredOpenStorage();
    DeferredOpenStorageTarget = Target;
    DeferredOpenStorageStartTimeSeconds = FPlatformTime::Seconds();
    DeferredOpenStorageLastStillWaitingLogTimeSeconds = DeferredOpenStorageStartTimeSeconds;
    // Р§Р°С‰Рµ РѕРїСЂРѕСЃ вЂ” Р±С‹СЃС‚СЂРµРµ СЂРµР°РіРёСЂСѓРµРј, РєРѕРіРґР° СѓРєР°Р·Р°С‚РµР»СЊ РїСЂРёС€С‘Р» РјРµР¶РґСѓ РєР°РґСЂР°РјРё (max ~6 СЃ).
    DeferredOpenStorageAttemptsRemaining = 300;
    UE_LOG(LogBTZInteract, Log, TEXT("[DeferredOpenStorage] РЎС‚Р°СЂС‚ РѕР¶РёРґР°РЅРёСЏ ItemInstance (С‚Р°Р№РјРµСЂ 20ms, max ~6s) t0=%.6f"), DeferredOpenStorageStartTimeSeconds);
    if (UWorld* W = GetWorld())
    {
        W->GetTimerManager().SetTimer(
            DeferredOpenStorageHandle,
            this,
            &ABTZPlayerController::ProcessDeferredOpenStorageRetry,
            0.02f,
            true);
    }
}

void ABTZPlayerController::TryCompleteDeferredOpenStorageForPickup(APickupBase* Pickup)
{
    if (!Pickup || !IsLocalController())
    {
        return;
    }
    if (!DeferredOpenStorageTarget.IsValid() || DeferredOpenStorageTarget.Get() != Pickup)
    {
        return;
    }
    ProcessDeferredOpenStorageRetry();
}

void ABTZPlayerController::ProcessDeferredOpenStorageRetry()
{
    if (!DeferredOpenStorageTarget.IsValid())
    {
        ClearDeferredOpenStorage();
        return;
    }
    AActor* const T = DeferredOpenStorageTarget.Get();
    UInventoryItemData* OpenTarget = ResolveOpenStorageItem(T);
    if (!OpenTarget)
    {
        if (const APickupBase* Pickup = Cast<APickupBase>(T))
        {
            OpenTarget = Pickup->ItemInstance;
        }
    }
    if (OpenTarget && InventoryWidgetClass)
    {
        const double Now = FPlatformTime::Seconds();
        const double ElapsedMs = DeferredOpenStorageStartTimeSeconds > 0.0 ? (Now - DeferredOpenStorageStartTimeSeconds) * 1000.0 : 0.0;
        UE_LOG(LogBTZInteract, Log, TEXT("[DeferredOpenStorage] РЈСЃРїРµС…: ItemInstance в†’ %s | Р·Р°РґРµСЂР¶РєР° СЂРµРїР»РёРєР°С†РёРё: %.2f ms (%.3f СЃ)"),
            *OpenTarget->GetName(), ElapsedMs, ElapsedMs * 0.001);
        ClearDeferredOpenStorage();
        if (GEngine && IsLocalController())
        {
            GEngine->AddOnScreenDebugMessage(
                91008,
                4.f,
                FColor::Green,
                FString::Printf(TEXT("[BTZ] ItemInstance РїСЂРёС€С‘Р» С‡РµСЂРµР· %.1f ms вЂ” РѕС‚РєСЂС‹РІР°РµРј С…СЂР°РЅРёР»РёС‰Рµ"), ElapsedMs));
        }
        OpenEquipStorageUIForItem(OpenTarget, T);

        // РРЅРѕРіРґР° СЂРµРїР»РёРєР°С†РёСЏ ItemInstance РїСЂРёС…РѕРґРёС‚ С‡СѓС‚СЊ СЂР°РЅСЊС€Рµ РІР»РѕР¶РµРЅРЅС‹С… СЃРІРѕР№СЃС‚РІ (PersistentStorage/РєР°СЂС‚С‹).
        // Р”РµР»Р°РµРј РєРѕСЂРѕС‚РєРёР№ РїРѕРІС‚РѕСЂРЅС‹Р№ Refresh РѕРєРЅР°, С‡С‚РѕР±С‹ UI РіР°СЂР°РЅС‚РёСЂРѕРІР°РЅРЅРѕ РѕС‚СЂРёСЃРѕРІР°Р» СЃРѕРґРµСЂР¶РёРјРѕРµ РіСЂРёРґР°.
        if (UWorld* W = GetWorld())
        {
            W->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
            {
                if (InventoryWidgetInstance)
                {
                    InventoryWidgetInstance->RefreshOpenedEquipModStorage();
                }
            }));
        }
        return;
    }
    const double NowPoll = FPlatformTime::Seconds();
    if (DeferredOpenStorageStartTimeSeconds > 0.0 && (NowPoll - DeferredOpenStorageLastStillWaitingLogTimeSeconds) >= 1.0)
    {
        DeferredOpenStorageLastStillWaitingLogTimeSeconds = NowPoll;
        const double ElapsedMs = (NowPoll - DeferredOpenStorageStartTimeSeconds) * 1000.0;
        UE_LOG(LogBTZInteract, Warning, TEXT("[DeferredOpenStorage] Р’СЃС‘ РµС‰С‘ Р¶РґС‘Рј ItemInstance РґР»СЏ %s (РїСЂРѕС€Р»Рѕ %.0f ms)"),
            T ? *T->GetName() : TEXT("?"), ElapsedMs);
    }
    if (--DeferredOpenStorageAttemptsRemaining <= 0)
    {
        const double ElapsedMs = DeferredOpenStorageStartTimeSeconds > 0.0
            ? (FPlatformTime::Seconds() - DeferredOpenStorageStartTimeSeconds) * 1000.0
            : 0.0;
        UE_LOG(LogBTZInteract, Warning, TEXT("[DeferredOpenStorage] РўР°Р№РјР°СѓС‚: ItemInstance РЅРµ РїСЂРёС€С‘Р» Р·Р° ~6 СЃ РґР»СЏ %s (РѕР¶РёРґР°Р»Рё %.0f ms)"),
            T ? *T->GetName() : TEXT("?"), ElapsedMs);
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(
                91007,
                6.f,
                FColor::Red,
                FString::Printf(TEXT("[BTZ] РўР°Р№РјР°СѓС‚: ItemInstance РЅРµ СЂРµРїР»РёС†РёСЂРѕРІР°Р»СЃСЏ Р·Р° ~6 СЃ (РѕР¶РёРґР°РЅРёРµ %.0f ms)"), ElapsedMs));
        }
        ClearDeferredOpenStorage();
    }
}

void ABTZPlayerController::ClearDeferredOpenStorage()
{
	if (GEngine)
	{
		GEngine->RemoveOnScreenDebugMessage(BTZDebugKeyPendingItemInstance);
	}
    if (UWorld* W = GetWorld())
    {
        W->GetTimerManager().ClearTimer(DeferredOpenStorageHandle);
    }
    DeferredOpenStorageTarget.Reset();
    DeferredOpenStorageAttemptsRemaining = 0;
    DeferredOpenStorageStartTimeSeconds = 0.0;
    DeferredOpenStorageLastStillWaitingLogTimeSeconds = 0.0;
}

void ABTZPlayerController::OpenEquipStorageUIForItem(UInventoryItemData* OpenTarget, AActor* ContextActor)
{
    if (!OpenTarget || !InventoryWidgetClass)
    {
        UE_LOG(LogBTZInteract, Warning, TEXT("[OpenStorageUI] РћС‚РјРµРЅР°: OpenTarget=%s InventoryWidgetClass=%s"),
            OpenTarget ? *OpenTarget->GetName() : TEXT("null"), InventoryWidgetClass ? TEXT("ok") : TEXT("null"));
        return;
    }

    const bool bNeedShowInventory = !InventoryWidgetInstance || !InventoryWidgetInstance->IsInventoryVisible();
    UE_LOG(LogBTZInteract, Log, TEXT("[OpenStorageUI] РџСЂРµРґРјРµС‚ С…СЂР°РЅРёР»РёС‰Р°=%s (%s) | СЃРЅР°С‡Р°Р»Р° РїРѕРєР°Р·Р°С‚СЊ РёРЅРІРµРЅС‚Р°СЂСЊ=%s"),
        *OpenTarget->GetName(), *OpenTarget->GetClass()->GetName(), bNeedShowInventory ? TEXT("РґР° (ToggleInventory)") : TEXT("РЅРµС‚"));
    if (IsLocalController() && GEngine)
    {
        GEngine->AddOnScreenDebugMessage(
            91006,
            3.f,
            FColor::White,
            FString::Printf(TEXT("[BTZ] OpenStorageUI: %s | РёРЅРІРµРЅС‚Р°СЂСЊ=%s"),
                *OpenTarget->GetName(),
                bNeedShowInventory ? TEXT("РѕС‚РєСЂС‹С‚СЊ") : TEXT("СѓР¶Рµ РѕС‚РєСЂС‹С‚")));
    }
    if (bNeedShowInventory)
    {
        ToggleInventory();
    }
    if (InventoryWidgetInstance && InventoryWidgetInstance->IsInventoryVisible())
    {
        UE_LOG(LogBTZInteract, Log, TEXT("[OpenStorageUI] OpenEquipModStorage СЃСЂР°Р·Сѓ"));
        InventoryWidgetInstance->OpenEquipModStorageWithContext(OpenTarget, ContextActor);
        return;
    }
    if (InventoryWidgetInstance && GetWorld())
    {
        UE_LOG(LogBTZInteract, Log, TEXT("[OpenStorageUI] OpenEquipModStorage РЅР° СЃР»РµРґСѓСЋС‰РµРј РєР°РґСЂРµ (РІРёРґР¶РµС‚ РµС‰С‘ РЅРµ РІРёРґРёРј)"));
        UInventoryItemData* Target = OpenTarget;
        AActor* TargetContext = ContextActor;
        GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Target, TargetContext]()
        {
            if (InventoryWidgetInstance && InventoryWidgetInstance->IsInventoryVisible())
            {
                UE_LOG(LogBTZInteract, Log, TEXT("[OpenStorageUI] РћС‚Р»РѕР¶РµРЅРЅС‹Р№ OpenEquipModStorage (%s)"), *Target->GetName());
                // Р’РђР–РќРћ: РєРѕРЅС‚РµРєСЃС‚ РґРѕР»Р¶РµРЅ Р±С‹С‚СЊ С‚РµРј Р¶Рµ Р°РєС‚РѕСЂРѕРј С…СЂР°РЅРёР»РёС‰Р°, С‡С‚Рѕ Рё РїСЂРё РІС‹Р·РѕРІРµ OpenEquipStorageUIForItem.
                // РРЅР°С‡Рµ РїСЂРё РїРµСЂРІРѕРј РѕС‚РєСЂС‹С‚РёРё (С‡РµСЂРµР· ToggleInventory) DnD/RPC РїРѕР»СѓС‡Р°СЋС‚ null-РєРѕРЅС‚РµРєСЃС‚ Рё РїРµСЂРµРЅРѕСЃ РѕС‚РєР»РѕРЅСЏРµС‚СЃСЏ.
                InventoryWidgetInstance->OpenEquipModStorageWithContext(Target, TargetContext);
            }
        }));
    }
}

void ABTZPlayerController::UpdateCenterInteractPrompt()
{
    if (!IsLocalController())
    {
        return;
    }

	if (bDialogueSessionActive && ActiveDialogueView.bSessionActive)
	{
		if (InteractionPromptWidget)
		{
			InteractionPromptWidget->SetPromptVisible(false);
		}
		HideCenterPickupTooltip();
		return;
	}

    if (!CachedBaseCharacter.IsValid())
    {
        CachedBaseCharacter = Cast<ABTZBaseCharacter>(GetPawn());
    }

    if (!InteractionPromptWidget)
    {
        InteractionPromptWidget = CreateWidget<UInteractionPromptWidget>(this, UInteractionPromptWidget::StaticClass());
        if (InteractionPromptWidget)
        {
            InteractionPromptWidget->AddToViewport(12000);
            InteractionPromptWidget->SetPromptVisible(false);
        }
    }
    else if (!InteractionPromptWidget->IsInViewport())
    {
        InteractionPromptWidget->AddToViewport(12000);
    }

    AActor* const PreviousInteractActor = CenterInteractActor;

    if (InventoryWidgetInstance && InventoryWidgetInstance->IsInventoryVisible())
    {
        if (InteractionPromptWidget) InteractionPromptWidget->SetPromptVisible(false);
        CenterInteractActor = nullptr;
        bCenterCanPickup = false;
        bCenterCanOpen = false;
        bCenterCanHeal = false;
        bCenterShowHeal = false;
        CurrentInteractChoice = EInteractChoice::Pickup;
        DebugLastLoggedPromptActor = nullptr;
        DebugLastLoggedCanOpen = false;
        DebugLastLoggedCanPickup = false;
        return;
    }

    AActor* InteractActor = ResolveKnockedDownNearScreenCenter();
	if (!InteractActor)
	{
		InteractActor = ResolveInteractTargetActorFromView();
	}
	if (!InteractActor)
	{
		InteractActor = ResolveDownedCharacterNearScreenCenter();
	}

    if (!InteractActor)
    {
        CenterInteractActor = nullptr;
        bCenterCanPickup = false;
        bCenterCanOpen = false;
        bCenterCanHeal = false;
        bCenterShowHeal = false;
        CurrentInteractChoice = EInteractChoice::Pickup;
        DebugLastLoggedPromptActor = nullptr;
        DebugLastLoggedCanOpen = false;
        DebugLastLoggedCanPickup = false;
        if (InteractionPromptWidget) InteractionPromptWidget->SetPromptVisible(false);
        return;
    }

    if (InteractActor != PreviousInteractActor)
    {
		CurrentInteractChoice = EInteractChoice::Pickup;
    }

    CenterInteractActor = InteractActor;
    APickupBase* Pickup = Cast<APickupBase>(InteractActor);
    bCenterCanPickup = Pickup ? CanPickupFromCenter(Pickup) : false;
    bCenterCanOpen = CanOpenStorageFromCenter(InteractActor);
	const bool bCenterCanDetails = (Pickup != nullptr);
    bCenterShowHeal = CanShowHealKnockdownFromCenter(Cast<ABTZBaseCharacter>(InteractActor));
    bCenterCanHeal = bCenterShowHeal && CanHealKnockdownFromCenter(Cast<ABTZBaseCharacter>(InteractActor));

	if (InteractActor != PreviousInteractActor)
	{
		if (bCenterShowHeal && !bCenterCanPickup && !bCenterCanOpen && !bCenterCanDetails)
		{
			CurrentInteractChoice = EInteractChoice::Heal;
		}
	}

    if (!bCenterCanPickup && bCenterCanOpen)
    {
        CurrentInteractChoice = EInteractChoice::Open;
    }
    else if (!bCenterCanOpen)
    {
		CurrentInteractChoice = bCenterCanPickup ? EInteractChoice::Pickup
			: (bCenterShowHeal ? EInteractChoice::Heal
			: (bCenterCanDetails ? EInteractChoice::Details : EInteractChoice::Pickup));
    }
    else if (bCenterCanPickup && bCenterCanOpen && InteractActor != PreviousInteractActor)
    {
        CurrentInteractChoice = EInteractChoice::Pickup;
    }

    const bool bPromptStateChanged =
        (InteractActor != DebugLastLoggedPromptActor.Get())
        || (bCenterCanOpen != DebugLastLoggedCanOpen)
        || (bCenterCanPickup != DebugLastLoggedCanPickup);
    if (bPromptStateChanged && InteractActor)
    {
        UInventoryItemData* const Resolved = ResolveOpenStorageItem(InteractActor);
        UE_LOG(LogBTZInteract, Log,
            TEXT("[InteractPrompt] Цель=%s (%s) | Можно поднять=%s | Можно открыть=%s | ShowHeal=%s CanHeal=%s | ResolveOpenStorageItem=%s"),
            *InteractActor->GetName(),
            *InteractActor->GetClass()->GetName(),
            bCenterCanPickup ? TEXT("да") : TEXT("нет"),
            bCenterCanOpen ? TEXT("да") : TEXT("нет"),
            bCenterShowHeal ? TEXT("да") : TEXT("нет"),
            bCenterCanHeal ? TEXT("да") : TEXT("нет"),
            Resolved ? *Resolved->GetName() : TEXT("null"));
        DebugLastLoggedPromptActor = InteractActor;
        DebugLastLoggedCanOpen = bCenterCanOpen;
        DebugLastLoggedCanPickup = bCenterCanPickup;
    }

    const bool bAnyCenterInteract = bCenterCanPickup || bCenterCanOpen || bCenterCanDetails || bCenterShowHeal;
	if (!bAnyCenterInteract)
	{
		if (InteractionPromptWidget)
		{
			InteractionPromptWidget->SetPromptVisible(false);
		}
		HideCenterPickupTooltip();
		return;
	}

    if (InteractionPromptWidget)
    {
        InteractionPromptWidget->SetPromptVisible(true);
		int32 Selected = 0;
		switch (CurrentInteractChoice)
		{
		case EInteractChoice::Pickup: Selected = 0; break;
		case EInteractChoice::Open: Selected = 1; break;
		case EInteractChoice::Details: Selected = 2; break;
		case EInteractChoice::Heal: Selected = 3; break;
		default: Selected = 0; break;
		}
        InteractionPromptWidget->UpdatePrompt(bCenterCanPickup, bCenterCanOpen, bCenterCanDetails, bCenterShowHeal, bCenterCanHeal, Selected);
    }

	UpdateCenterPickupTooltip();
}

void ABTZPlayerController::HideCenterPickupTooltip()
{
	if (CenterPickupTooltipWidget)
	{
		CenterPickupTooltipWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void ABTZPlayerController::UpdateCenterPickupTooltip()
{
	APickupBase* PickupLocal = Cast<APickupBase>(CenterInteractActor.Get());
	if (!PickupLocal || !bCenterCanPickup)
	{
		HideCenterPickupTooltip();
		return;
	}

	if (!CenterPickupTooltipWidget)
	{
		CenterPickupTooltipWidget = CreateWidget<UInventoryItemTooltipWidget>(this, UInventoryItemTooltipWidget::StaticClass());
		if (CenterPickupTooltipWidget)
		{
			CenterPickupTooltipWidget->AddToViewport(12001);
			CenterPickupTooltipWidget->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	if (!CenterPickupTooltipWidget)
	{
		return;
	}

	UInventoryItemData* Data = PickupLocal->ItemInstance;
	if (!Data && PickupLocal->ItemClass)
	{
		Data = PickupLocal->ItemClass->GetDefaultObject<UInventoryItemData>();
	}
	if (!Data)
	{
		HideCenterPickupTooltip();
		return;
	}

	CenterPickupTooltipWidget->SetItemData(Data);
	CenterPickupTooltipWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (!CenterPickupTooltipWidget->IsInViewport())
	{
		CenterPickupTooltipWidget->AddToViewport(12001);
	}
	CenterPickupTooltipWidget->ForceLayoutPrepass();
	FVector2D D = CenterPickupTooltipWidget->GetDesiredSize();
	D.X = FMath::Clamp(D.X, 80.f, 1400.f);
	D.Y = FMath::Clamp(D.Y, 32.f, 900.f);
	CenterPickupTooltipWidget->SetDesiredSizeInViewport(D);

	int32 VPX = 0, VPY = 0;
	GetViewportSize(VPX, VPY);
	const FVector2D ViewportSize((float)VPX, (float)VPY);
	const float Offset = 0.f;
	float MX = ViewportSize.X * 0.5f;
	float MY = ViewportSize.Y * 0.5f;
	GetMousePosition(MX, MY);

	float X = MX + Offset;
	float Y = MY + Offset;
	X = FMath::Clamp(X, 0.f, FMath::Max(0.f, ViewportSize.X - D.X));
	Y = FMath::Clamp(Y, 0.f, FMath::Max(0.f, ViewportSize.Y - D.Y));
	CenterPickupTooltipWidget->SetAlignmentInViewport(FVector2D(0.f, 0.f));
	CenterPickupTooltipWidget->SetPositionInViewport(FVector2D(X, Y), false);
}

void ABTZPlayerController::TogglePickupDetailsWindow(APickupBase* Pickup)
{
	if (!IsLocalController() || !Pickup)
	{
		return;
	}

	if (!PickupDetailsWindowWidget)
	{
		PickupDetailsWindowWidget = CreateWidget<UInventoryItemTooltipWidget>(this, UInventoryItemTooltipWidget::StaticClass());
		if (PickupDetailsWindowWidget)
		{
			PickupDetailsWindowWidget->AddToViewport(13000);
			PickupDetailsWindowWidget->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	if (!PickupDetailsWindowWidget)
	{
		return;
	}

	const bool bSameTarget = (PickupDetailsTarget.IsValid() && PickupDetailsTarget.Get() == Pickup);
	const bool bCurrentlyVisible = (PickupDetailsWindowWidget->GetVisibility() != ESlateVisibility::Collapsed);
	if (bSameTarget && bCurrentlyVisible)
	{
		PickupDetailsWindowWidget->SetVisibility(ESlateVisibility::Collapsed);
		PickupDetailsTarget.Reset();
		return;
	}

	UInventoryItemData* Data = Pickup->ItemInstance;
	if (!Data && Pickup->ItemClass)
	{
		Data = Pickup->ItemClass->GetDefaultObject<UInventoryItemData>();
	}
	if (!Data)
	{
		return;
	}

	PickupDetailsTarget = Pickup;
	PickupDetailsWindowWidget->SetItemData(Data, Pickup);
	PickupDetailsWindowWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (!PickupDetailsWindowWidget->IsInViewport())
	{
		PickupDetailsWindowWidget->AddToViewport(13000);
	}

	PickupDetailsWindowWidget->ForceLayoutPrepass();
	FVector2D D = PickupDetailsWindowWidget->GetDesiredSize();
	D.X = FMath::Clamp(D.X, 120.f, 1600.f);
	D.Y = FMath::Clamp(D.Y, 48.f, 1000.f);
	PickupDetailsWindowWidget->SetDesiredSizeInViewport(D);

	int32 VPX = 0, VPY = 0;
	GetViewportSize(VPX, VPY);
	const FVector2D ViewportSize((float)VPX, (float)VPY);
	const FVector2D Center((ViewportSize.X - D.X) * 0.5f, (ViewportSize.Y - D.Y) * 0.5f);
	PickupDetailsWindowWidget->SetAlignmentInViewport(FVector2D(0.f, 0.f));
	PickupDetailsWindowWidget->SetPositionInViewport(Center, false);
}

void ABTZPlayerController::DropItem()
{
    if (!CachedBaseCharacter.IsValid()) return;
    if (HasAuthority())
    {
        ProcessDropFromBackpack();
        RefreshInventoryWidgetFromCharacter();
    }
    else
    {
        Server_DropLastBackpackItem();
    }
}

void ABTZPlayerController::ProcessDropFromBackpack()
{
    if (!CachedBaseCharacter.IsValid()) return;
    UInventoryComponent* Inv = CachedBaseCharacter->FindComponentByClass<UInventoryComponent>();
    if (!Inv) return;
    if (Inv->BackpackItems.Num() == 0) return;
    UInventoryItemData* Item = Inv->BackpackItems.Last();
    if (!Item) return;

    Inv->RemoveSpecificFromBackpack(Item);

    FVector ViewLoc;
    FRotator ViewRot;
    if (APawn* P = GetPawn())
    {
        P->GetActorEyesViewPoint(ViewLoc, ViewRot);
    }
    else
    {
        GetPlayerViewPoint(ViewLoc, ViewRot);
    }
    const FVector SpawnLoc = ViewLoc + ViewRot.Vector() * 80.f;
    FActorSpawnParameters S;
    S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
    S.Owner = GetPawn();
    S.Instigator = Cast<APawn>(GetPawn());

    const TSubclassOf<AActor> DropClass = GetPickupClassForItem_Internal(Item);

    if (AActor* Spawned = GetWorld()->SpawnActor<AActor>(DropClass, SpawnLoc, ViewRot, S))
    {
        StampItemDataFromSpawnedWorldActor(Item, Spawned);
        if (APickupBase* AsPickup = Cast<APickupBase>(Spawned))
        {
            Inv->DetachInventoryItemForWorldActor(Item, AsPickup);
            AsPickup->ItemClass = Item->GetClass();
            AsPickup->ItemInstance = Item;
            AsPickup->ApplyItemInstanceVisuals();
            AsPickup->SyncItemInstanceReplication();
            AsPickup->ForceNetUpdate();
        }
        else if (AEquipmentBase* AsEquip = Cast<AEquipmentBase>(Spawned))
        {
            Inv->DetachInventoryItemForWorldActor(Item, AsEquip);
            AsEquip->ItemClass = Item->GetClass();
            AsEquip->ItemInstance = Item;
            AsEquip->ApplyItemInstanceVisuals();
            AsEquip->ForceNetUpdate();
        }
    }
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Yellow, TEXT("Dropped from backpack"));
    }
}

void ABTZPlayerController::RefreshInventoryWidgetFromCharacter()
{
    if (!InventoryWidgetInstance || !CachedBaseCharacter.IsValid()) return;
    if (UInventoryComponent* Inv2 = CachedBaseCharacter->FindComponentByClass<UInventoryComponent>())
    {
        InventoryWidgetInstance->SyncBackpack(Inv2->BackpackItems);
        InventoryWidgetInstance->RefreshInventoryUI();
    }
}

void ABTZPlayerController::RefreshOpenedEquipModStorageUI()
{
    if (!IsLocalController())
    {
        return;
    }
	if (!InventoryWidgetInstance)
	{
		return;
	}
	InventoryWidgetInstance->RefreshOpenedEquipModStorage();
}

void ABTZPlayerController::ScheduleInventoryUIRefresh()
{
    Client_RefreshInventoryUI();
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimer(
            InventoryRefreshDelayHandle,
            FTimerDelegate::CreateWeakLambda(this, [this]()
            {
                Client_RefreshInventoryUI();
            }),
            0.1f,
            false);
    }
}

bool ABTZPlayerController::ShouldDeferInventoryRefresh() const
{
    if (!IsLocalController())
    {
        return false;
    }
    if (!InventoryWidgetInstance || !InventoryWidgetInstance->IsInventoryVisible())
    {
        return false;
    }
    if (UWidgetBlueprintLibrary::GetDragDroppingContent() != nullptr)
    {
        return true;
    }
    if (IsInputKeyDown(EKeys::LeftMouseButton) || IsInputKeyDown(EKeys::RightMouseButton))
    {
        return true;
    }
    return false;
}

void ABTZPlayerController::QueueDeferredClientInventoryRefresh()
{
    if (UWorld* W = GetWorld())
    {
        W->GetTimerManager().SetTimer(
            InventoryDragDeferRefreshHandle,
            FTimerDelegate::CreateWeakLambda(this, [this]()
            {
                Client_RefreshInventoryUI_Implementation();
            }),
            0.02f,
            false);
    }
}

void ABTZPlayerController::Client_RefreshInventoryUI_Implementation()
{
    if (ShouldDeferInventoryRefresh())
    {
        QueueDeferredClientInventoryRefresh();
        return;
    }
    RefreshInventoryWidgetFromCharacter();
}

void ABTZPlayerController::Client_NotifyAmmoSplitResult_Implementation(bool bSuccess, const FString& Context)
{
	if (GEngine)
	{
		const FColor C = bSuccess ? FColor::Green : FColor::Red;
		GEngine->AddOnScreenDebugMessage(
			-1,
			3.5f,
			C,
			FString::Printf(TEXT("AMMO SPLIT %s: %s"), bSuccess ? TEXT("OK") : TEXT("FAILED"), *Context));
	}
}

void ABTZPlayerController::Client_NotifyFirearmUnloadResult_Implementation(bool bSuccess, const FString& Context)
{
	if (GEngine)
	{
		const FColor C = bSuccess ? FColor::Green : FColor::Red;
		GEngine->AddOnScreenDebugMessage(
			-1,
			3.5f,
			C,
			FString::Printf(TEXT("FIREARM UNLOAD %s: %s"), bSuccess ? TEXT("OK") : TEXT("FAILED"), *Context));
	}
}

void ABTZPlayerController::Client_NotifyFirearmReloadResult_Implementation(bool bSuccess, const FString& Context)
{
	if (GEngine)
	{
		const FColor C = bSuccess ? FColor::Green : FColor::Red;
		GEngine->AddOnScreenDebugMessage(-1, 2.5f, C,
			FString::Printf(TEXT("FIREARM RELOAD %s: %s"), bSuccess ? TEXT("OK") : TEXT("FAILED"), *Context));
	}
}

// Forward declarations (used by local input helpers).
static UFirearmBaseItemData* GetActiveFirearmForPlayer(APlayerCharacter* Char, EEquipmentSlotType& OutSlot);

void ABTZPlayerController::RequestToggleFireMode()
{
	// Don't toggle while inventory UI is open.
	if (InventoryWidgetInstance && InventoryWidgetInstance->IsInventoryVisible())
	{
		return;
	}
	Server_ToggleActiveFireMode();
}

void ABTZPlayerController::RequestFirePressed()
{
	// Don't shoot while inventory UI is open (LMB used for UI).
	if (InventoryWidgetInstance && InventoryWidgetInstance->IsInventoryVisible())
	{
		return;
	}

	bFireHeld = true;
	BurstShotsRemaining = 0;

	// Fire immediately, then decide whether to continue based on fire mode.
	FireHeldTick();
}

void ABTZPlayerController::RequestFireReleased()
{
	bFireHeld = false;
	BurstShotsRemaining = 0;

	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(FireHeldTimerHandle);
	}
}

static float NormalizeRapidityToRPM(float Rapid)
{
	if (Rapid <= 0.f) return 0.f;
	// Convention fix: <=60 looks like shots/second.
	return (Rapid <= 60.f) ? (Rapid * 60.f) : Rapid;
}

void ABTZPlayerController::FireHeldTick()
{
	// If player released, stop.
	if (!bFireHeld)
	{
		return;
	}

	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}

	EEquipmentSlotType Slot = EEquipmentSlotType::None;
	UFirearmBaseItemData* Firearm = GetActiveFirearmForPlayer(Char, Slot);
	if (!Firearm)
	{
		return;
	}

	// One request -> server will accept/reject based on ROF/jam/ammo.
	Server_FireOnce();

	// Decide whether we keep requesting shots.
	const EFirearmFireMode Mode = Firearm->CurrentFireMode;
	if (Mode == EFirearmFireMode::SemiAuto || Mode == EFirearmFireMode::BoltAction)
	{
		// One shot per press.
		bFireHeld = false;
		return;
	}

	// Compute interval from weapon rapidity.
	const float RawRate = (Firearm->FinalStats.Rapidity > 0.f) ? Firearm->FinalStats.Rapidity : Firearm->Rapidity;
	const float RPM = NormalizeRapidityToRPM(RawRate);
	const float Interval = (RPM > 0.f) ? (60.f / FMath::Max(1.f, RPM)) : 0.12f;

	if (Mode == EFirearmFireMode::Burst)
	{
		if (BurstShotsRemaining <= 0)
		{
			// Initialize burst count on first tick after press.
			BurstShotsRemaining = FMath::Max(2, Firearm->BurstShotsPerPull) - 1;
		}
		else
		{
			BurstShotsRemaining -= 1;
		}

		if (BurstShotsRemaining <= 0)
		{
			bFireHeld = false;
			return;
		}
	}

	// Schedule next tick.
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().SetTimer(FireHeldTimerHandle, this, &ABTZPlayerController::FireHeldTick, Interval, false);
	}
}

void ABTZPlayerController::Client_NotifyShotFired_Implementation(EEquipmentSlotType Slot, float VerticalRecoil, float HorizontalRecoil)
{
	// Apply local recoil only for the owning client.
	if (APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn()))
	{
		Char->ApplyLocalRecoil(Slot, VerticalRecoil, HorizontalRecoil);
	}
}

void ABTZPlayerController::RequestRackBolt()
{
	if (InventoryWidgetInstance && InventoryWidgetInstance->IsInventoryVisible())
	{
		return;
	}
	Server_RackBolt();
}

void ABTZPlayerController::RequestReload()
{
	// Don't reload while inventory UI is open (R is rotation in inventory widgets).
	if (InventoryWidgetInstance && InventoryWidgetInstance->IsInventoryVisible())
	{
		return;
	}

	Server_ReloadActiveFirearm();
}

void ABTZPlayerController::Server_TryPickupPickup_Implementation(APickupBase* Pickup)
{
    if (!IsValid(Pickup)) return;
    APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
    if (!Char) return;
    if (FVector::DistSquared(Char->GetActorLocation(), Pickup->GetActorLocation()) > FMath::Square(500.f))
    {
        return;
    }
    ProcessPickupInteraction(Pickup);
    ScheduleInventoryUIRefresh();
}

void ABTZPlayerController::Server_RequestOpenWorldPickupStorage_Implementation(APickupBase* Pickup)
{
    if (!IsValid(Pickup))
    {
        UE_LOG(LogBTZInteract, Warning, TEXT("[OpenStorage RPC] РЎРµСЂРІРµСЂ: Pickup=null (РЅРµ СЂРµР·РѕР»РІРёС‚СЃСЏ РїРѕ СЃРµС‚Рё?)"));
        return;
    }
    APawn* P = GetPawn();
    if (!P) return;
    if (FVector::DistSquared(P->GetActorLocation(), Pickup->GetActorLocation()) > FMath::Square(900.f))
    {
        UE_LOG(LogBTZInteract, Warning, TEXT("[OpenStorage RPC] РЎР»РёС€РєРѕРј РґР°Р»РµРєРѕ РѕС‚ РїРёРєР°РїР° %s"), *Pickup->GetName());
        return;
    }
    Pickup->EnsureServerItemInstanceAndSyncReplication();
    // РќРµ РѕС‚СЃРµРєР°РµРј РїРѕ CanOpenStorageFromCenter: РЅР° СЃРµСЂРІРµСЂРµ СѓСЃР»РѕРІРёСЏ (ItemInstance/РіСЂРёРґС‹/CDO) С‡Р°СЃС‚Рѕ СЂР°СЃС…РѕРґСЏС‚СЃСЏ СЃ РєР»РёРµРЅС‚РѕРј РёР·вЂ‘Р·Р°
    // РїРѕСЂСЏРґРєР° СЂРµРїР»РёРєР°С†РёРё вЂ” РєР»РёРµРЅС‚ СѓР¶Рµ РїРѕРєР°Р·Р°Р» В«РћС‚РєСЂС‹С‚СЊВ». РћСЃС‚Р°СЋС‚СЃСЏ РґРёСЃС‚Р°РЅС†РёСЏ Рё РІР°Р»РёРґРЅРѕСЃС‚СЊ РїРёРєР°РїР°.
    if (!CanOpenStorageFromCenter(Pickup))
    {
        UE_LOG(LogBTZInteract, Warning, TEXT("[OpenStorage RPC] РЎРµСЂРІРµСЂ: CanOpenStorageFromCenter=false РґР»СЏ %s вЂ” РІСЃС‘ СЂР°РІРЅРѕ С€Р»С‘Рј Client (РёСЃРїСЂР°РІР»РµРЅРёРµ СЂР°СЃС…РѕР¶РґРµРЅРёСЏ СЃ РєР»РёРµРЅС‚РѕРј)"), *Pickup->GetName());
    }
    UE_LOG(LogBTZInteract, Log, TEXT("[OpenStorage RPC] РЎРµСЂРІРµСЂ: РїРѕРґРіРѕС‚РѕРІРєР° %s ItemInstance=%s вЂ” РѕС‚Р»РѕР¶РёРј Client RPC (СЂРµРїР»РёРєР°С†РёСЏ СЃСѓР±РѕР±СЉРµРєС‚Р°)"),
        *Pickup->GetName(), Pickup->ItemInstance ? *Pickup->ItemInstance->GetName() : TEXT("null"));

    // РџРѕРґРїРёСЃР°С‚СЊ СЃСѓР±РѕР±СЉРµРєС‚ Рё С‚РѕР»РєРЅСѓС‚СЊ СЂРµРїР»РёРєР°С†РёСЋ РґРѕ Client RPC вЂ” РёРЅР°С‡Рµ Client_OpenWorldPickupStorage С‡Р°СЃС‚Рѕ
    // РІС‹РїРѕР»РЅСЏРµС‚СЃСЏ РЅР° РєР»РёРµРЅС‚Рµ СЂР°РЅСЊС€Рµ, С‡РµРј РІ С‚РѕРј Р¶Рµ СЃРѕРµРґРёРЅРµРЅРёРё РїСЂРёС…РѕРґРёС‚ TObjectPtr ItemInstance.
    Pickup->SyncItemInstanceReplication();
    Pickup->ForceNetUpdate();

    UWorld* const W = GetWorld();
    if (!W)
    {
        return;
    }

	if (UInventoryItemData* StorageRoot = Pickup->ItemInstance)
	{
		if (UBTZLootSearchSubsystem* LootSearch = UBTZLootSearchSubsystem::Get(W))
		{
			LootSearch->AuthorityBeginSearchForOpenStorage(this, Pickup, StorageRoot, EBTZLootSearchScope::ContainerStorage);
		}
	}

    // 50ms РјР°Р»Рѕ РґР»СЏ РѕС‡РµСЂРµРґРё СЂРµРїР»РёРєР°С†РёРё СЃСѓР±РѕР±СЉРµРєС‚Р° РїРѕ NetConnection вЂ” С‚РёРїРёС‡РЅРѕ РЅСѓР¶РЅС‹ 100вЂ“300ms.
    constexpr float ClientOpenStorageAfterReplicationDelay = 0.22f;
    W->GetTimerManager().ClearTimer(PendingClientOpenStorageRpcHandle);
    W->GetTimerManager().SetTimer(
        PendingClientOpenStorageRpcHandle,
        FTimerDelegate::CreateWeakLambda(this, [this, Pickup]()
        {
            if (!IsValid(Pickup))
            {
                return;
            }
            // Р•С‰С‘ СЂР°Р· РїРµСЂРµРґ RPC: BP РјРѕРі РґРѕРЅР°СЃС‚СЂРѕРёС‚СЊ ItemInstance РїРѕСЃР»Рµ РїРµСЂРІРѕРіРѕ Sync.
            Pickup->SyncItemInstanceReplication();
            Pickup->ForceNetUpdate();
            UE_LOG(LogBTZInteract, Log, TEXT("[OpenStorage RPC] РЎРµСЂРІРµСЂ: РѕС‚РїСЂР°РІРєР° Client_OpenWorldPickupStorage(%s)"), *Pickup->GetName());
            Client_OpenWorldPickupStorage(Pickup);
        }),
        ClientOpenStorageAfterReplicationDelay,
        false);
}

void ABTZPlayerController::Server_RequestOpenContainerStorage_Implementation(AContainerBase* Container)
{
    if (!IsValid(Container))
    {
        UE_LOG(LogBTZInteract, Warning, TEXT("[OpenContainer RPC] Server: Container=null"));
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(91120, 3.f, FColor::Red, TEXT("[BTZ] OpenContainer(Server): Container=null"));
        }
        return;
    }

    APawn* P = GetPawn();
    if (!P)
    {
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(91121, 3.f, FColor::Red, TEXT("[BTZ] OpenContainer(Server): Pawn=null"));
        }
        return;
    }
    if (FVector::DistSquared(P->GetActorLocation(), Container->GetActorLocation()) > FMath::Square(900.f))
    {
        UE_LOG(LogBTZInteract, Warning, TEXT("[OpenContainer RPC] Server: too far from %s"), *Container->GetName());
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(91122, 3.f, FColor::Red, FString::Printf(TEXT("[BTZ] OpenContainer(Server): too far (%s)"), *Container->GetName()));
        }
        return;
    }

    UInventoryItemData* StorageRoot = Container->GetStorageData();
    if (!StorageRoot)
    {
        UE_LOG(LogBTZInteract, Warning, TEXT("[OpenContainer RPC] Server: %s StorageData=null"), *Container->GetName());
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(91123, 3.f, FColor::Red, FString::Printf(TEXT("[BTZ] OpenContainer(Server): StorageData=null (%s)"), *Container->GetName()));
        }
        return;
    }

    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(91124, 2.f, FColor::Green,
            FString::Printf(TEXT("[BTZ] OpenContainer(Server): ok (%s) Storage=%s"),
                *Container->GetName(), *StorageRoot->GetName()));
    }

    if (UBTZLootSearchSubsystem* LootSearch = UBTZLootSearchSubsystem::Get(GetWorld()))
    {
        LootSearch->AuthorityBeginSearchForOpenStorage(this, Container, StorageRoot, EBTZLootSearchScope::ContainerStorage);
    }

    Container->FlushNetDormancy();
    Container->ForceNetUpdate();

    UWorld* const W = GetWorld();
    if (!W)
    {
        return;
    }

    constexpr float ClientOpenContainerAfterReplicationDelay = 0.22f;
    W->GetTimerManager().ClearTimer(PendingClientOpenStorageRpcHandle);
    W->GetTimerManager().SetTimer(
        PendingClientOpenStorageRpcHandle,
        FTimerDelegate::CreateWeakLambda(this, [this, Container, StorageRoot]()
        {
            if (!IsValid(Container))
            {
                return;
            }
            Container->ForceNetUpdate();
            UE_LOG(LogBTZInteract, Log, TEXT("[OpenContainer RPC] Server: Client_OpenContainerStorage(%s)"), *Container->GetName());
            if (GEngine)
            {
                GEngine->AddOnScreenDebugMessage(91125, 2.f, FColor::Cyan,
                    FString::Printf(TEXT("[BTZ] OpenContainer(Server): sending Client RPC (%s)"), *Container->GetName()));
            }
            Client_OpenContainerStorage(Container, StorageRoot);
        }),
        ClientOpenContainerAfterReplicationDelay,
        false);
}

void ABTZPlayerController::Client_OpenContainerStorage_Implementation(AContainerBase* Container, UInventoryItemData* StorageRoot)
{
    if (!IsValid(Container) || !InventoryWidgetClass)
    {
        UE_LOG(LogBTZInteract, Warning, TEXT("[OpenContainer RPC] Client: cancelled"));
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(91126, 3.f, FColor::Red, TEXT("[BTZ] OpenContainer(Client): cancelled"));
        }
        return;
    }

    UInventoryItemData* OpenTarget = StorageRoot ? StorageRoot : ResolveOpenStorageItem(Container);
    if (OpenTarget)
    {
        UE_LOG(LogBTZInteract, Log, TEXT("[OpenContainer RPC] Client: OpenEquipStorageUI (%s)"), *OpenTarget->GetName());
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(91127, 2.f, FColor::Green,
                FString::Printf(TEXT("[BTZ] OpenContainer(Client): open UI (%s)"), *OpenTarget->GetName()));
        }
        OpenEquipStorageUIForItem(OpenTarget, Container);
        return;
    }

    UE_LOG(LogBTZInteract, Log, TEXT("[OpenContainer RPC] Client: StorageData not ready for %s, waiting deferred"), *Container->GetName());
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(91128, 2.f, FColor::Orange,
            FString::Printf(TEXT("[BTZ] OpenContainer(Client): wait StorageData (%s)"), *Container->GetName()));
    }
    ScheduleDeferredOpenStorage(Container);
    ProcessDeferredOpenStorageRetry();
}

void ABTZPlayerController::Server_RequestOpenCorpseLoot_Implementation(ABTZBaseCharacter* Corpse)
{
    if (!IsValid(Corpse) || !Corpse->IsDead())
    {
        return;
    }
    APawn* P = GetPawn();
    if (!P)
    {
        return;
    }
    if (FVector::DistSquared(P->GetActorLocation(), Corpse->GetActorLocation()) > FMath::Square(350.f))
    {
        return;
    }
    if (UInventoryComponent* DeadInv = Corpse->FindComponentByClass<UInventoryComponent>())
    {
        DeadInv->AuthorityPrepareCorpseLootReplication();
    }
    Corpse->ForceNetUpdate();

	PrepareLootSearchForCorpseOpen(Corpse);

    UWorld* const W = GetWorld();
    if (!W)
    {
        return;
    }
    constexpr float ClientOpenStorageAfterReplicationDelay = 0.22f;
    W->GetTimerManager().ClearTimer(PendingClientOpenStorageRpcHandle);
    W->GetTimerManager().SetTimer(
        PendingClientOpenStorageRpcHandle,
        FTimerDelegate::CreateWeakLambda(this, [this, Corpse]()
        {
            if (!IsValid(Corpse))
            {
                return;
            }
            Corpse->ForceNetUpdate();
            Client_OpenCorpseLoot(Corpse);
        }),
        ClientOpenStorageAfterReplicationDelay,
        false);
}

void ABTZPlayerController::Client_OpenCorpseLoot_Implementation(ABTZBaseCharacter* Corpse)
{
    if (!IsValid(Corpse) || !InventoryWidgetClass)
    {
        return;
    }
    if (UInventoryComponent* DeadInv = Corpse->FindComponentByClass<UInventoryComponent>())
    {
        DeadInv->ApplyCorpseLootViewerState();
    }
    OpenCorpseLootUIForCharacter(Corpse);
}

void ABTZPlayerController::OpenCorpseLootUIForCharacter(ABTZBaseCharacter* Corpse)
{
    if (!IsValid(Corpse) || !InventoryWidgetClass)
    {
        return;
    }

	PrepareLootSearchForCorpseOpen(Corpse);

    const bool bNeedShowInventory = !InventoryWidgetInstance || !InventoryWidgetInstance->IsInventoryVisible();
    if (bNeedShowInventory)
    {
        ToggleInventory();
    }
    if (InventoryWidgetInstance && InventoryWidgetInstance->IsInventoryVisible())
    {
        InventoryWidgetInstance->OpenCorpseLootView(Corpse);
        return;
    }
    if (InventoryWidgetInstance && GetWorld())
    {
        GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Corpse]()
        {
            if (InventoryWidgetInstance && InventoryWidgetInstance->IsInventoryVisible())
            {
                InventoryWidgetInstance->OpenCorpseLootView(Corpse);
            }
        }));
    }
}

void ABTZPlayerController::Client_OpenWorldPickupStorage_Implementation(APickupBase* Pickup)
{
    if (!IsValid(Pickup) || !InventoryWidgetClass)
    {
        UE_LOG(LogBTZInteract, Warning, TEXT("[OpenStorage RPC] РљР»РёРµРЅС‚: РѕС‚РјРµРЅР° (РїРёРєР°Рї РёР»Рё РєР»Р°СЃСЃ РІРёРґР¶РµС‚Р°)"));
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(91003, 4.f, FColor::Red, TEXT("[BTZ] Client_OpenStorage: РѕС‚РјРµРЅР° (РЅРµС‚ РїРёРєР°РїР° РёР»Рё InventoryWidgetClass)"));
        }
        return;
    }
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(
            91004,
            3.f,
            FColor::Green,
            FString::Printf(TEXT("[BTZ] Client_OpenStorage: %s | ItemInstance=%s"),
                *Pickup->GetName(),
                Pickup->ItemInstance ? *Pickup->ItemInstance->GetName() : TEXT("null")));
    }
    if (Pickup->ItemInstance)
    {
        UE_LOG(LogBTZInteract, Log, TEXT("[OpenStorage RPC] РљР»РёРµРЅС‚: СЃСЂР°Р·Сѓ OpenEquipStorageUI (%s) вЂ” ItemInstance СѓР¶Рµ РЅР° РєР»РёРµРЅС‚Рµ (Р·Р°РґРµСЂР¶РєР° СЂРµРїР»РёРєР°С†РёРё 0 ms)"),
            *Pickup->ItemInstance->GetName());
        if (GEngine)
        {
            GEngine->RemoveOnScreenDebugMessage(BTZDebugKeyPendingItemInstance);
        }
        OpenEquipStorageUIForItem(Pickup->ItemInstance, Pickup);
        return;
    }
    UE_LOG(LogBTZInteract, Log, TEXT("[OpenStorage RPC] РљР»РёРµРЅС‚: ItemInstance=null вЂ” РѕС‚Р»РѕР¶РµРЅРЅРѕРµ РѕС‚РєСЂС‹С‚РёРµ РґР»СЏ %s (Р·Р°РјРµСЂ Р·Р°РґРµСЂР¶РєРё РІ [DeferredOpenStorage])"),
        *Pickup->GetName());
    // РЎСѓР±РѕР±СЉРµРєС‚ РїСЂРёРґС‘С‚ СЃР»РµРґСѓСЋС‰РёРј РїР°РєРµС‚РѕРј вЂ” Р¶РґС‘Рј РєР°Рє РїРѕСЃР»Рµ Server RPC СЃ UObject*, РєРѕС‚РѕСЂС‹Р№ РЅРµ СЂРµР·РѕР»РІРёР»СЃСЏ.
    ScheduleDeferredOpenStorage(Pickup);
    // РЎСЂР°Р·Сѓ РїРµСЂРІР°СЏ РїРѕРїС‹С‚РєР° (С‡Р°СЃС‚Рѕ СЂРµРїР»РёРєР°С†РёСЏ РїСЂРёС…РѕРґРёС‚ РІ С‚РѕРј Р¶Рµ РєР°РґСЂРµ РїРѕСЃР»Рµ RPC).
    ProcessDeferredOpenStorageRetry();
    if (DeferredOpenStorageTarget.IsValid() && GEngine)
    {
        GEngine->AddOnScreenDebugMessage(
            static_cast<int32>(BTZDebugKeyPendingItemInstance),
            1.25f,
            FColor::Orange,
            TEXT("[BTZ] ItemInstance РµС‰С‘ null вЂ” Р¶РґС‘Рј СЂРµРїР»РёРєР°С†РёСЋ (РѕРїСЂРѕСЃ 20ms)"));
    }
}

void ABTZPlayerController::Server_DropLastBackpackItem_Implementation()
{
    ProcessDropFromBackpack();
    ScheduleInventoryUIRefresh();
}

void ABTZPlayerController::Server_RequestInventoryResync_Implementation()
{
    APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
    if (!Char)
    {
        return;
    }
    if (UInventoryComponent* Inv = Char->FindComponentByClass<UInventoryComponent>())
    {
        Inv->FlushInventoryReplication();
    }
    Char->ForceNetUpdate();
}

void ABTZPlayerController::Server_UnequipSlotToWorld_Implementation(EEquipmentSlotType SlotType, bool bDropToWorld)
{
    APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
    if (!Char || !Char->InventoryComponent)
    {
        return;
    }
    Char->InventoryComponent->UnequipItemToInventory(SlotType, bDropToWorld);
    ScheduleInventoryUIRefresh();
}

void ABTZPlayerController::Server_DropItemToWorld_Implementation(
	UInventoryItemData* ItemMaybeNull,
	FInventoryNetDropLocation FallbackLocation,
	ABTZBaseCharacter* LootCorpse)
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	UInventoryComponent* Inv = Char->InventoryComponent;
	if (IsValid(LootCorpse) && LootCorpse->IsDead())
	{
		if (UInventoryComponent* CorpseInv = LootCorpse->FindComponentByClass<UInventoryComponent>())
		{
			Inv = CorpseInv;
		}
	}

	UInventoryItemData* Item = nullptr;
	if (ItemMaybeNull && Inv->NetIsOwnedItem(ItemMaybeNull))
	{
		Item = ItemMaybeNull;
	}
	else
	{
		Item = Inv->ResolveItemFromNetDropLocation(FallbackLocation);
	}
	if (!Item || !Inv->NetIsOwnedItem(Item))
	{
		return;
	}

	if (IsValid(LootCorpse) && LootCorpse->IsDead())
	{
		if (!AuthorityLootTakeAllowed(this, Item, LootCorpse))
		{
			return;
		}
	}

	if (Inv->AuthorityDropItemToWorld(Item))
	{
		if (IsValid(LootCorpse) && LootCorpse->IsDead())
		{
			if (UInventoryComponent* CorpseInv = LootCorpse->FindComponentByClass<UInventoryComponent>())
			{
				CorpseInv->AuthorityPrepareCorpseLootReplication();
			}
		}
		ScheduleInventoryUIRefresh();
	}
}

void ABTZPlayerController::Server_UseMedicalItem_Implementation(UInventoryItemData* Item)
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent || !Char->HealthComponent)
	{
		return;
	}

	if (!Item || !Char->InventoryComponent->ContainsItem(Item))
	{
		return;
	}

	UMedicalItemData* Med = Cast<UMedicalItemData>(Item);
	if (!Med)
	{
		return;
	}

	switch (Med->MedicalType)
	{
	case EBTZMedicalItemType::RegenSyringe:
		Char->HealthComponent->AuthorityApplyRegenBoost(Med->RegenBoostMultiplier, Med->RegenBoostDurationSeconds);
		break;
	case EBTZMedicalItemType::Bandage:
		Char->HealthComponent->AuthorityRemoveMedicalStatus(EBTZMedicalStatus::BleedingWeak);
		break;
	case EBTZMedicalItemType::Tourniquet:
		Char->HealthComponent->AuthorityRemoveMedicalStatus(EBTZMedicalStatus::BleedingStrong);
		break;
	case EBTZMedicalItemType::Splint:
		Char->HealthComponent->AuthorityRemoveMedicalStatus(EBTZMedicalStatus::Fracture);
		break;
	case EBTZMedicalItemType::Painkiller:
		Char->HealthComponent->AuthorityRemoveMedicalStatus(EBTZMedicalStatus::Pain);
		break;
	case EBTZMedicalItemType::DestroyedPartRestoreKit:
		// Must be targeted to a body part.
		return;
	default:
		return;
	}

	Char->InventoryComponent->AuthorityRemoveOwnedItemPermanently(Item);
	ScheduleInventoryUIRefresh();
}

void ABTZPlayerController::Server_UseMedicalItemOnPart_Implementation(UInventoryItemData* Item, const EBTZBodyPart Part)
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent || !Char->HealthComponent)
	{
		return;
	}

	if (!Item || !Char->InventoryComponent->ContainsItem(Item))
	{
		return;
	}

	UMedicalItemData* Med = Cast<UMedicalItemData>(Item);
	if (!Med || Med->MedicalType != EBTZMedicalItemType::DestroyedPartRestoreKit)
	{
		return;
	}

	auto GetPartCurrent = [&](const EBTZBodyPart P) -> float
	{
		const FBTZCharacterBodyHealth& H = Char->HealthComponent->GetBodyHealth();
		switch (P)
		{
		case EBTZBodyPart::Head: return H.Head.Current;
		case EBTZBodyPart::Thorax: return H.Thorax.Current;
		case EBTZBodyPart::Stomach: return H.Stomach.Current;
		case EBTZBodyPart::LeftArm: return H.LeftArm.Current;
		case EBTZBodyPart::RightArm: return H.RightArm.Current;
		case EBTZBodyPart::LeftLeg: return H.LeftLeg.Current;
		case EBTZBodyPart::RightLeg: return H.RightLeg.Current;
		default: return 0.f;
		}
	};

	const bool bLocked = Char->HealthComponent->IsRegenLockedForPart(Part);
	const float Current = GetPartCurrent(Part);
	if (!bLocked || Current > 0.f)
	{
		return;
	}

	Char->HealthComponent->AuthorityRestoreDestroyedPartForRegen(Part, Med->DestroyedPartStartHealthRatio);
	Char->InventoryComponent->AuthorityRemoveOwnedItemPermanently(Item);
	ScheduleInventoryUIRefresh();
}

void ABTZPlayerController::Server_DndEquipToSlot_Implementation(UEquippableItemData* Item)
{
    APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
    if (!Char || !Item)
    {
        return;
    }
    UInventoryComponent* Inv = Char->InventoryComponent;
    if (!Inv)
    {
        return;
    }
	UInventoryComponent* SourceInv = nullptr;
	if (!UInventoryComponent::AuthorityPrepareLootDnDTransfer(Item, Inv, Char, SourceInv))
	{
		return;
	}
    if (!Inv->TryEquipFromDragToSlot(Item))
    {
        return;
    }
    ScheduleInventoryUIRefresh();
}

void ABTZPlayerController::Server_DndCorpseEquipToSlot_Implementation(ABTZBaseCharacter* Corpse, UEquippableItemData* Item)
{
    if (!IsValid(Corpse) || !Corpse->IsDead() || !Item)
    {
        return;
    }
    APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
    UInventoryComponent* Inv = Corpse->FindComponentByClass<UInventoryComponent>();
    if (!Inv)
    {
        return;
    }
	if (Inv->NetIsOwnedItem(Item))
	{
		if (!AuthorityLootTakeAllowed(this, Item, Corpse))
		{
			return;
		}
	}
	UInventoryComponent* SourceInv = nullptr;
	if (!UInventoryComponent::AuthorityPrepareLootDnDTransfer(Item, Inv, Char, SourceInv))
	{
		return;
	}
    if (!Inv->TryEquipFromDragToSlot(Item))
    {
        return;
    }
    ScheduleInventoryUIRefresh();
}

void ABTZPlayerController::Server_DndMovePocketAt_Implementation(ABTZBaseCharacter* LootCorpse, int32 PocketIndex, int32 CellX, int32 CellY, bool bRotated, UInventoryItemData* Item)
{
    if (!Item)
    {
        return;
    }
    UInventoryComponent* Inv = nullptr;
    if (IsValid(LootCorpse) && LootCorpse->IsDead())
    {
        Inv = LootCorpse->FindComponentByClass<UInventoryComponent>();
    }
    else if (APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn()))
    {
        Inv = Char->InventoryComponent;
    }
    if (!Inv)
    {
        return;
    }
	if (IsValid(LootCorpse) && LootCorpse->IsDead())
	{
		if (!AuthorityLootTakeAllowed(this, Item, LootCorpse))
		{
			return;
		}
	}
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	UInventoryComponent* SourceInv = nullptr;
	if (!UInventoryComponent::AuthorityPrepareLootDnDTransfer(Item, Inv, Char, SourceInv))
	{
		const UEquippableItemData* Eq = Cast<UEquippableItemData>(Item);
		UE_LOG(LogTemp, Warning, TEXT("DnD MovePocket rejected: Item=%s stub=%d Pocket=%d Cell=%d,%d rot=%d"),
			Item ? *Item->GetName() : TEXT("null"),
			Eq ? (int32)Eq->bIsClientVisualStub : 0,
			PocketIndex, CellX, CellY, (int32)bRotated);
		return;
	}
	if (Cast<UEquippableItemData>(Item) && Char && Inv == Char->InventoryComponent)
	{
		if (Inv->TryPickupItem(Item))
		{
			ScheduleInventoryUIRefresh();
			return;
		}
	}
	if (!Inv->MoveItemToPocketAt(PocketIndex, CellX, CellY, bRotated, Item))
	{
		UE_LOG(LogTemp, Warning, TEXT("DnD MovePocket rejected: MoveItemToPocketAt failed"));
		return;
	}
    ScheduleInventoryUIRefresh();
}

void ABTZPlayerController::Server_DndApplyVestGridPlacement_Implementation(ABTZBaseCharacter* LootCorpse, int32 VestLocalIdx, int32 LocalCellX, int32 LocalCellY, bool bRotated, UInventoryItemData* Item)
{
    if (!Item)
    {
        return;
    }
    UInventoryComponent* Inv = nullptr;
    if (IsValid(LootCorpse) && LootCorpse->IsDead())
    {
        Inv = LootCorpse->FindComponentByClass<UInventoryComponent>();
    }
    else if (APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn()))
    {
        Inv = Char->InventoryComponent;
    }
    if (!Inv)
    {
        return;
    }
	if (IsValid(LootCorpse) && LootCorpse->IsDead())
	{
		if (!AuthorityLootTakeAllowed(this, Item, LootCorpse))
		{
			return;
		}
	}
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	UInventoryComponent* SourceInv = nullptr;
	if (!UInventoryComponent::AuthorityPrepareLootDnDTransfer(Item, Inv, Char, SourceInv))
	{
		return;
	}
    if (!Inv->TryApplyVestGridPlacement(Item, VestLocalIdx, LocalCellX, LocalCellY, bRotated))
    {
        return;
    }
    ScheduleInventoryUIRefresh();
}

void ABTZPlayerController::Server_DndApplyBackpackGridPlacement_Implementation(
	ABTZBaseCharacter* LootCorpse,
	UInventoryItemData* Item,
	int32 BackpackGridIdx,
	int32 LocalCellX,
	int32 LocalCellY,
	bool bRotated)
{
	if (!Item)
	{
		return;
	}
	UInventoryComponent* Inv = nullptr;
	if (IsValid(LootCorpse) && LootCorpse->IsDead())
	{
		Inv = LootCorpse->FindComponentByClass<UInventoryComponent>();
	}
	else if (APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn()))
	{
		Inv = Char->InventoryComponent;
	}
	if (!Inv)
	{
		return;
	}
	if (IsValid(LootCorpse) && LootCorpse->IsDead())
	{
		if (!AuthorityLootTakeAllowed(this, Item, LootCorpse))
		{
			return;
		}
	}
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	UInventoryComponent* SourceInv = nullptr;
	if (!UInventoryComponent::AuthorityPrepareLootDnDTransfer(Item, Inv, Char, SourceInv))
	{
		return;
	}
	if (Inv->TryApplyBackpackGridPlacement(Item, BackpackGridIdx, LocalCellX, LocalCellY, bRotated))
	{
		ScheduleInventoryUIRefresh();
	}
}

void ABTZPlayerController::Server_InstallArmorMod_Implementation(
	FInventoryNetDropLocation ArmorItemLoc,
	FInventoryNetDropLocation ModItemLoc,
	int32 SideIndex,
	int32 CellX,
	int32 CellY)
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	if (Char->InventoryComponent->AuthorityInstallArmorMod(ArmorItemLoc, ModItemLoc, SideIndex, CellX, CellY))
	{
		// РќСѓР¶РµРЅ РЅРµРјРµРґР»РµРЅРЅС‹Р№ Р°РїРґРµР№С‚ РѕРєРЅР° РјРѕРґРёС„РёРєР°С†РёРё Сѓ РІР»Р°РґРµР»СЊС†Р° (РґРѕ Р·Р°РєСЂС‹С‚РёСЏ/РїРѕРІС‚РѕСЂРЅРѕРіРѕ РѕС‚РєСЂС‹С‚РёСЏ РёРЅРІРµРЅС‚Р°СЂСЏ).
		Client_RefreshInventoryUI();
		ScheduleInventoryUIRefresh();
	}
}

void ABTZPlayerController::Server_UninstallArmorMod_Implementation(FInventoryNetDropLocation ArmorItemLoc, int32 InstalledModIndex)
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	if (Char->InventoryComponent->AuthorityUninstallArmorMod(ArmorItemLoc, InstalledModIndex))
	{
		Client_RefreshInventoryUI();
		ScheduleInventoryUIRefresh();
	}
}

void ABTZPlayerController::Server_InstallWeaponMod_Implementation(
	FInventoryNetDropLocation WeaponItemLoc,
	FInventoryNetDropLocation ModItemLoc,
	FName SocketName)
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	if (Char->InventoryComponent->AuthorityInstallWeaponMod(WeaponItemLoc, ModItemLoc, SocketName))
	{
		Client_RefreshInventoryUI();
		ScheduleInventoryUIRefresh();
	}
}

void ABTZPlayerController::Server_UninstallWeaponMod_Implementation(
	FInventoryNetDropLocation WeaponItemLoc,
	int32 InstalledWeaponModIndex)
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	if (Char->InventoryComponent->AuthorityUninstallWeaponMod(WeaponItemLoc, InstalledWeaponModIndex))
	{
		Client_RefreshInventoryUI();
		ScheduleInventoryUIRefresh();
	}
}

void ABTZPlayerController::Server_DndApplyEquipModStoragePlacement_Implementation(
	AActor* StorageContextActor,
	FInventoryNetDropLocation StorageOwnerFallbackLoc,
	int32 MiniGridIdx,
	int32 CellX,
	int32 CellY,
	bool bRotated,
	UInventoryItemData* ItemMaybeNull,
	FInventoryNetDropLocation ItemFallbackLoc)
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	UInventoryComponent* TargetInv = Char->InventoryComponent;
	if (ABTZBaseCharacter* CorpseCtx = Cast<ABTZBaseCharacter>(StorageContextActor))
	{
		if (CorpseCtx->IsDead())
		{
			if (UInventoryComponent* CInv = CorpseCtx->FindComponentByClass<UInventoryComponent>())
			{
				TargetInv = CInv;
			}
		}
	}

	if (ItemMaybeNull && !Char->InventoryComponent->NetIsOwnedItem(ItemMaybeNull))
	{
		UInventoryComponent* SourceContextInv = TargetInv;
		if (TargetInv == Char->InventoryComponent)
		{
			if (ABTZBaseCharacter* CorpseCtx = Cast<ABTZBaseCharacter>(StorageContextActor))
			{
				if (CorpseCtx->IsDead())
				{
					if (UInventoryComponent* CInv = CorpseCtx->FindComponentByClass<UInventoryComponent>())
					{
						SourceContextInv = CInv;
					}
				}
			}
		}
		const UInventoryItemData* StorageRoot = SourceContextInv
			? SourceContextInv->ResolveItemFromNetDropLocation(StorageOwnerFallbackLoc)
			: nullptr;
		if (!AuthorityLootTakeAllowed(this, ItemMaybeNull, StorageContextActor, const_cast<UInventoryItemData*>(StorageRoot)))
		{
			return;
		}
	}

	// Р”Р»СЏ С‚СЂСѓРїР°: РµСЃР»Рё РїРµСЂРµС‚Р°СЃРєРёРІР°РµРј РїСЂРµРґРјРµС‚ РёРіСЂРѕРєР° РІ РµРіРѕ С…СЂР°РЅРёР»РёС‰Рµ вЂ” СЃРїРµСЂРІР° РїРµСЂРµРЅРѕСЃРёРј РІР»Р°РґРµРЅРёРµ/СЂРµРїР»РёРєР°С†РёСЋ РЅР° РёРЅРІРµРЅС‚Р°СЂСЊ С‚СЂСѓРїР°.
	UInventoryComponent* SourceInv = nullptr;
	if (TargetInv != Char->InventoryComponent && ItemMaybeNull)
	{
		if (!UInventoryComponent::AuthorityPrepareLootDnDTransfer(ItemMaybeNull, TargetInv, Char, SourceInv))
		{
			return;
		}
	}

	const bool bPlaced = TargetInv && TargetInv->AuthorityApplyEquipModStoragePlacement(
		StorageContextActor,
		StorageOwnerFallbackLoc,
		MiniGridIdx,
		CellX,
		CellY,
		bRotated,
		ItemMaybeNull,
		ItemFallbackLoc);

	if (!bPlaced)
	{
		// Р•СЃР»Рё РїСЂРµРґРІР°СЂРёС‚РµР»СЊРЅРѕ Р·Р°Р±СЂР°Р»Рё РїСЂРµРґРјРµС‚ РёР· РёРЅРІРµРЅС‚Р°СЂСЏ РёРіСЂРѕРєР°, РЅРѕ placement РЅРµ РїСЂРѕС€С‘Р»
		// (РЅР°РїСЂРёРјРµСЂ, РЅРµРІРµСЂРЅС‹Р№ StorageOwnerFallbackLoc/Р·Р°РЅСЏС‚Р°СЏ РѕР±Р»Р°СЃС‚СЊ), РІРѕР·РІСЂР°С‰Р°РµРј РїСЂРµРґРјРµС‚ РёРіСЂРѕРєСѓ.
		if (SourceInv == Char->InventoryComponent && ItemMaybeNull && TargetInv && TargetInv != SourceInv)
		{
			TargetInv->RemoveFromAnyStorage(ItemMaybeNull);
			SourceInv->TryPickupItem(ItemMaybeNull);
			TargetInv->PushInventoryReplicationNow();
			SourceInv->PushInventoryReplicationNow();
			ScheduleInventoryUIRefresh();
		}
		return;
	}

	{
		ScheduleInventoryUIRefresh();
	}
}

void ABTZPlayerController::Server_DndMergeAmmoStacks_Implementation(
	UInventoryItemData* TargetMaybeNull,
	FInventoryNetDropLocation TargetFallbackLoc,
	UInventoryItemData* SourceMaybeNull,
	FInventoryNetDropLocation SourceFallbackLoc)
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	if (Char->InventoryComponent->AuthorityMergeAmmoStacks(TargetMaybeNull, TargetFallbackLoc, SourceMaybeNull, SourceFallbackLoc))
	{
		ScheduleInventoryUIRefresh();
	}
}

void ABTZPlayerController::Server_DndSplitAmmoStackToBackpackCell_Implementation(
	UInventoryItemData* SourceMaybeNull,
	FInventoryNetDropLocation SourceFallbackLoc,
	int32 BackpackGridIdx,
	int32 CellX,
	int32 CellY,
	bool bRotated,
	int32 SplitAmount)
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	const bool bOk = Char->InventoryComponent->AuthoritySplitAmmoStackToBackpackCell(
		SourceMaybeNull, SourceFallbackLoc, BackpackGridIdx, CellX, CellY, bRotated, SplitAmount);
	Client_NotifyAmmoSplitResult(bOk, FString::Printf(TEXT("Backpack grid=%d cell=(%d,%d) amount=%d"), BackpackGridIdx, CellX, CellY, SplitAmount));
	if (bOk)
	{
		ScheduleInventoryUIRefresh();
	}
}

void ABTZPlayerController::Server_DndSplitAmmoStackToPocketCell_Implementation(
	UInventoryItemData* SourceMaybeNull,
	FInventoryNetDropLocation SourceFallbackLoc,
	int32 PocketIndex,
	int32 CellX,
	int32 CellY,
	bool bRotated,
	int32 SplitAmount)
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	const bool bOk = Char->InventoryComponent->AuthoritySplitAmmoStackToPocketCell(
		SourceMaybeNull, SourceFallbackLoc, PocketIndex, CellX, CellY, bRotated, SplitAmount);
	Client_NotifyAmmoSplitResult(bOk, FString::Printf(TEXT("Pocket idx=%d cell=(%d,%d) amount=%d"), PocketIndex, CellX, CellY, SplitAmount));
	if (bOk)
	{
		ScheduleInventoryUIRefresh();
	}
}

void ABTZPlayerController::Server_DndSplitAmmoStackToVestCell_Implementation(
	UInventoryItemData* SourceMaybeNull,
	FInventoryNetDropLocation SourceFallbackLoc,
	int32 VestLocalIdx,
	int32 CellX,
	int32 CellY,
	bool bRotated,
	int32 SplitAmount)
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	const bool bOk = Char->InventoryComponent->AuthoritySplitAmmoStackToVestCell(
		SourceMaybeNull, SourceFallbackLoc, VestLocalIdx, CellX, CellY, bRotated, SplitAmount);
	Client_NotifyAmmoSplitResult(bOk, FString::Printf(TEXT("Vest localIdx=%d cell=(%d,%d) amount=%d"), VestLocalIdx, CellX, CellY, SplitAmount));
	if (bOk)
	{
		ScheduleInventoryUIRefresh();
	}
}

void ABTZPlayerController::Server_DndSplitAmmoStackToEquipModStorageCell_Implementation(
	AActor* StorageContextActor,
	FInventoryNetDropLocation StorageOwnerFallbackLoc,
	int32 MiniGridIdx,
	int32 CellX,
	int32 CellY,
	bool bRotated,
	UInventoryItemData* SourceMaybeNull,
	FInventoryNetDropLocation SourceFallbackLoc,
	int32 SplitAmount)
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	const bool bOk = Char->InventoryComponent->AuthoritySplitAmmoStackToEquipModStorageCell(
		StorageContextActor,
		StorageOwnerFallbackLoc,
		MiniGridIdx,
		CellX,
		CellY,
		bRotated,
		SourceMaybeNull,
		SourceFallbackLoc,
		SplitAmount);
	Client_NotifyAmmoSplitResult(bOk, FString::Printf(TEXT("Storage miniGrid=%d cell=(%d,%d) amount=%d source=%d"), MiniGridIdx, CellX, CellY, SplitAmount, (int32)StorageOwnerFallbackLoc.Source));
	if (bOk)
	{
		ScheduleInventoryUIRefresh();
	}
}

void ABTZPlayerController::Server_DndSplitAmmoStackToEquipModStorageCell_ByIndex_Implementation(
	AActor* StorageContextActor,
	FInventoryNetDropLocation StorageOwnerFallbackLoc,
	int32 SourceIndexInStorageOwner,
	int32 MiniGridIdx,
	int32 CellX,
	int32 CellY,
	bool bRotated,
	int32 SplitAmount)
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	const bool bOk = Char->InventoryComponent->AuthoritySplitAmmoStackToEquipModStorageCell_ByIndex(
		StorageContextActor,
		StorageOwnerFallbackLoc,
		SourceIndexInStorageOwner,
		MiniGridIdx,
		CellX,
		CellY,
		bRotated,
		SplitAmount);
	Client_NotifyAmmoSplitResult(bOk, FString::Printf(TEXT("Storage(byIndex) srcIdx=%d miniGrid=%d cell=(%d,%d) amount=%d source=%d"),
		SourceIndexInStorageOwner, MiniGridIdx, CellX, CellY, SplitAmount, (int32)StorageOwnerFallbackLoc.Source));
	if (bOk)
	{
		ScheduleInventoryUIRefresh();
	}
}

void ABTZPlayerController::Server_SplitStackAutoPlace_Implementation(
	UInventoryItemData* SourceMaybeNull,
	FInventoryNetDropLocation SourceFallbackLoc,
	int32 SplitAmount)
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	const bool bOk = Char->InventoryComponent->AuthoritySplitStackAutoPlace(
		SourceMaybeNull, SourceFallbackLoc, SplitAmount);
	Client_NotifyAmmoSplitResult(bOk, FString::Printf(TEXT("AutoPlace amount=%d"), SplitAmount));
	if (bOk)
	{
		ScheduleInventoryUIRefresh();
	}
}

void ABTZPlayerController::Server_StartLoadMagazine_Implementation(
	UInventoryItemData* MagazineMaybeNull,
	FInventoryNetDropLocation MagazineFallbackLoc,
	UInventoryItemData* SourceAmmoMaybeNull,
	FInventoryNetDropLocation SourceAmmoFallbackLoc)
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	if (Char->InventoryComponent->AuthorityStartLoadMagazine(
		Cast<UWpnModMagBaseItemData>(MagazineMaybeNull),
		MagazineFallbackLoc,
		Cast<UAmmoBaseItemData>(SourceAmmoMaybeNull),
		SourceAmmoFallbackLoc))
	{
		ScheduleInventoryUIRefresh();
	}
}

void ABTZPlayerController::Server_StartUnloadMagazine_Implementation(
	UInventoryItemData* MagazineMaybeNull,
	FInventoryNetDropLocation MagazineFallbackLoc)
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	if (Char->InventoryComponent->AuthorityStartUnloadMagazine(Cast<UWpnModMagBaseItemData>(MagazineMaybeNull), MagazineFallbackLoc))
	{
		ScheduleInventoryUIRefresh();
	}
}

void ABTZPlayerController::Server_LoadAmmoIntoFirearmChambers_Implementation(
	UInventoryItemData* FirearmMaybeNull,
	FInventoryNetDropLocation FirearmFallbackLoc,
	UInventoryItemData* SourceAmmoMaybeNull,
	FInventoryNetDropLocation SourceAmmoFallbackLoc)
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	if (Char->InventoryComponent->AuthorityLoadAmmoIntoFirearmChambers(
		Cast<UFirearmBaseItemData>(FirearmMaybeNull),
		FirearmFallbackLoc,
		Cast<UAmmoBaseItemData>(SourceAmmoMaybeNull),
		SourceAmmoFallbackLoc))
	{
		ScheduleInventoryUIRefresh();
	}
}

void ABTZPlayerController::Server_UnloadFirearmChambers_Implementation(
	UInventoryItemData* FirearmMaybeNull,
	FInventoryNetDropLocation FirearmFallbackLoc)
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	FString Reason;
	const bool bOk = Char->InventoryComponent->AuthorityUnloadFirearmChambers_Debug(
		Cast<UFirearmBaseItemData>(FirearmMaybeNull),
		FirearmFallbackLoc,
		Reason);
	Client_NotifyFirearmUnloadResult(bOk, Reason);
	if (bOk)
	{
		ScheduleInventoryUIRefresh();
	}
}

void ABTZPlayerController::Server_ExtractFirearmMagazine_Implementation(
	UInventoryItemData* FirearmMaybeNull,
	FInventoryNetDropLocation FirearmFallbackLoc,
	ABTZBaseCharacter* LootCorpse)
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}

	UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(FirearmMaybeNull);
	if (IsValid(LootCorpse) && LootCorpse->IsDead())
	{
		if (UInventoryComponent* CorpseInv = LootCorpse->FindComponentByClass<UInventoryComponent>())
		{
			if (!Firearm || !CorpseInv->ContainsItem(Firearm))
			{
				Firearm = Cast<UFirearmBaseItemData>(CorpseInv->ResolveItemFromNetDropLocation(FirearmFallbackLoc));
			}
		}
	}
	else if (!Firearm)
	{
		Firearm = Cast<UFirearmBaseItemData>(
			Char->InventoryComponent->ResolveItemFromNetDropLocation(FirearmFallbackLoc));
	}

	if (Char->InventoryComponent->AuthorityExtractFirearmMagazine(Firearm, FirearmFallbackLoc))
	{
		if (IsValid(LootCorpse) && LootCorpse->IsDead())
		{
			if (UInventoryComponent* CorpseInv = LootCorpse->FindComponentByClass<UInventoryComponent>())
			{
				CorpseInv->AuthorityPrepareCorpseLootReplication();
			}
		}
		ScheduleInventoryUIRefresh();
	}
}

static UFirearmBaseItemData* GetActiveFirearmForPlayer(APlayerCharacter* Char, EEquipmentSlotType& OutSlot)
{
	OutSlot = EEquipmentSlotType::None;
	if (!Char || !Char->InventoryComponent)
	{
		return nullptr;
	}
	UInventoryComponent* Inv = Char->InventoryComponent;

	// Priority: primary weapon, holster (if any), weapon back.
	if (UFirearmBaseItemData* F = Cast<UFirearmBaseItemData>(Inv->GetEquippedItem(PrimaryWeapon)))
	{
		OutSlot = PrimaryWeapon;
		return F;
	}
	if (UFirearmBaseItemData* F = Cast<UFirearmBaseItemData>(Inv->GetEquippedItem(Holster)))
	{
		OutSlot = Holster;
		return F;
	}
	if (UFirearmBaseItemData* F = Cast<UFirearmBaseItemData>(Inv->GetEquippedItem(WeaponBack)))
	{
		OutSlot = WeaponBack;
		return F;
	}
	return nullptr;
}

static UWpnModMagBaseItemData* FindInstalledMagazine(UFirearmBaseItemData* Firearm)
{
	if (!Firearm)
	{
		return nullptr;
	}
	for (const FInstalledWeaponMod& Iw : Firearm->InstalledWeaponMods)
	{
		if (UWpnModMagBaseItemData* Mag = Cast<UWpnModMagBaseItemData>(Iw.ModItemData))
		{
			return Mag;
		}
	}
	return nullptr;
}

void ABTZPlayerController::Server_ToggleActiveFireMode_Implementation()
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	EEquipmentSlotType Slot = EEquipmentSlotType::None;
	UFirearmBaseItemData* Firearm = GetActiveFirearmForPlayer(Char, Slot);
	if (!Firearm)
	{
		return;
	}

	// Build allowed list in a stable order.
	TArray<EFirearmFireMode> Allowed;
	if (Firearm->bBoltAction)
	{
		Allowed.Add(EFirearmFireMode::BoltAction);
	}
	else
	{
		if (Firearm->bSemiAuto) Allowed.Add(EFirearmFireMode::SemiAuto);
		if (Firearm->bBurstFire) Allowed.Add(EFirearmFireMode::Burst);
		if (Firearm->bFullAuto) Allowed.Add(EFirearmFireMode::FullAuto);
		if (Allowed.Num() == 0)
		{
			Allowed.Add(EFirearmFireMode::SemiAuto);
		}
	}

	const int32 CurIdx = Allowed.IndexOfByKey(Firearm->CurrentFireMode);
	const int32 NextIdx = (CurIdx == INDEX_NONE) ? 0 : ((CurIdx + 1) % Allowed.Num());
	Firearm->CurrentFireMode = Allowed[NextIdx];
	Char->InventoryComponent->PushInventoryReplicationNow();
	ScheduleInventoryUIRefresh();
}

static void ApplyAmmoSnapshotFromMagazineToFirearm(UFirearmBaseItemData* Firearm, const UWpnModMagBaseItemData* Mag)
{
	if (!Firearm || !Mag)
	{
		return;
	}
	if (Mag->LoadedAmmoItemDataClassPath.IsValid())
	{
		Firearm->LoadedAmmoItemDataClassPath = Mag->LoadedAmmoItemDataClassPath;
	}
	Firearm->LoadedAmmo_AddRecoil = Mag->LoadedAmmo_AddRecoil;
	Firearm->LoadedAmmo_AddAccuracy = Mag->LoadedAmmo_AddAccuracy;
	Firearm->LoadedAmmo_AddRapidity = Mag->LoadedAmmo_AddRapidity;
	Firearm->LoadedAmmo_MuzzleVelocity = Mag->LoadedAmmo_MuzzleVelocity;
	Firearm->LoadedAmmo_AddHeat = Mag->LoadedAmmo_AddHeat;
	Firearm->LoadedAmmo_WearoutFactor = Mag->LoadedAmmo_WearoutFactor;
	Firearm->LoadedAmmo_WearoutChance = Mag->LoadedAmmo_WearoutChance;
	Firearm->LoadedAmmo_JamChance = Mag->LoadedAmmo_JamChance;
	Firearm->LoadedAmmo_RicochetChance = Mag->LoadedAmmo_RicochetChance;
	Firearm->LoadedAmmo_RicochetMinAngleDeg = Mag->LoadedAmmo_RicochetMinAngleDeg;
	Firearm->LoadedAmmo_RicochetMaxAngleDeg = Mag->LoadedAmmo_RicochetMaxAngleDeg;
	Firearm->LoadedAmmo_RicochetEnergyLoss = Mag->LoadedAmmo_RicochetEnergyLoss;
	Firearm->LoadedAmmo_DamageHuman = Mag->LoadedAmmo_DamageHuman;
	Firearm->LoadedAmmo_WeightKg = Mag->LoadedAmmo_WeightKg;
	Firearm->LoadedAmmo_BulletDiameterMm = Mag->LoadedAmmo_BulletDiameterMm;
	Firearm->LoadedAmmo_BulletLengthMm = Mag->LoadedAmmo_BulletLengthMm;
	Firearm->LoadedAmmo_MagnusCoef = Mag->LoadedAmmo_MagnusCoef;
	Firearm->LoadedAmmo_BallisticModel = Mag->LoadedAmmo_BallisticModel;
	Firearm->LoadedAmmo_BallisticCoefficient = Mag->LoadedAmmo_BallisticCoefficient;
	Firearm->LoadedAmmo_PenetrationMmRHA = Mag->LoadedAmmo_PenetrationMmRHA;
	Firearm->LoadedAmmo_PenetrationEnergyLossPerCm = Mag->LoadedAmmo_PenetrationEnergyLossPerCm;
}

void ABTZPlayerController::Server_FireOnce_Implementation()
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	UInventoryComponent* Inv = Char->InventoryComponent;
	EEquipmentSlotType Slot = EEquipmentSlotType::None;
	UFirearmBaseItemData* Firearm = GetActiveFirearmForPlayer(Char, Slot);
	if (!Firearm)
	{
		return;
	}

	// Rate of fire + jam gate (server authoritative).
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	float FinalRate = (Firearm->FinalStats.Rapidity > 0.f) ? Firearm->FinalStats.Rapidity : Firearm->Rapidity;
	// Data convention fix: some items store rapidity as shots/second (<=60), not RPM.
	// Normalize to RPM for gating.
	const float EffectiveRPM = (FinalRate > 0.f && FinalRate <= 60.f) ? (FinalRate * 60.f) : FinalRate;
	if (EffectiveRPM > 0.f)
	{
		const float MinInterval = 60.f / FMath::Max(1.f, EffectiveRPM);
		if ((Now - Firearm->LastShotServerTimeSeconds) < MinInterval)
		{
			return;
		}
	}
	if (Firearm->bJammed)
	{
		// Must rack bolt to clear.
		return;
	}

	// Pre-check chamber.
	const int32 Chambers = FMath::Max(0, Firearm->Chambers);
	const int32 ChamberCap = FMath::Max(1, Firearm->ChamberCapacity);
	const int32 TotalCap = Chambers * ChamberCap;
	Firearm->CurrentChamberCapacity = FMath::Clamp(Firearm->CurrentChamberCapacity, 0, TotalCap);
	if (Firearm->CurrentChamberCapacity <= 0)
	{
		if ((Now - LastDryFireServerTimeSeconds) >= 0.2f)
		{
			LastDryFireServerTimeSeconds = Now;
			Char->Multicast_PlayWeaponDryFireSound(Slot);
		}
		return;
	}

	// Malfunction (jam) chance increases with wear and heat.
	{
		const float WearNorm = 1.f - (FMath::Clamp((float)Firearm->ConditionPercent, 0.f, 100.f) / 100.f);
		const float HeatNorm = FMath::Clamp(Firearm->CurrentHeat / 100.f, 0.f, 1.f);
		const float BaseJam = FMath::Clamp((Firearm->FinalStats.JamChance > 0.f) ? Firearm->FinalStats.JamChance : Firearm->JamRate, 0.f, 1.f);

		const float EffectiveJam = FMath::Clamp(BaseJam + WearNorm * 0.25f + HeatNorm * 0.15f, 0.f, 0.95f);
		if (EffectiveJam > 0.f)
		{
			static uint32 JamCounter = 0;
			++JamCounter;
			FRandomStream JamRand((uint32)GetUniqueID() ^ (uint32)Firearm->GetUniqueID() ^ JamCounter);
			if (JamRand.FRand() <= EffectiveJam)
			{
				Firearm->bJammed = true;
				Inv->PushInventoryReplicationNow();
				ScheduleInventoryUIRefresh();
				return;
			}
		}
	}

	// Consume one round.
	const FSoftClassPath ShotedAmmo = Firearm->LoadedAmmoItemDataClassPath;
	Firearm->CurrentChamberCapacity -= 1;
	Firearm->LastShotServerTimeSeconds = Now;

	// Notify owning client: shot was accepted -> apply recoil (resulting stats).
	{
		const float V = (Firearm->FinalStats.VerticalRecoil > 0.f) ? Firearm->FinalStats.VerticalRecoil : Firearm->VerticalRecoil;
		const float H = (Firearm->FinalStats.HorizontalRecoil > 0.f) ? Firearm->FinalStats.HorizontalRecoil : Firearm->HorizontalRecoil;
		Client_NotifyShotFired(Slot, V, H);
	}
	Char->Multicast_PlayWeaponShotSound(Slot);

	// Heat per shot: use final heat factor when available (weapon+ammo+mods).
	{
		const float HeatAdd = FMath::Clamp((Firearm->FinalStats.HeatFactor > 0.f) ? Firearm->FinalStats.HeatFactor : Firearm->HeatFactor, 0.f, 100.f);
		Firearm->CurrentHeat = FMath::Clamp(Firearm->CurrentHeat + HeatAdd, 0.f, 100.f);
	}

	// Wearout: increases with heat.
	{
		const float HeatNorm = FMath::Clamp(Firearm->CurrentHeat / 100.f, 0.f, 1.f);
		const float BaseChance = FMath::Clamp((Firearm->FinalStats.WearoutChance > 0.f) ? Firearm->FinalStats.WearoutChance : Firearm->WearoutChance, 0.f, 1.f);
		const float BaseFactor = FMath::Max(0.f, (Firearm->FinalStats.WearoutFactor > 0.f) ? Firearm->FinalStats.WearoutFactor : Firearm->WearoutFactor);
		const float EffectiveChance = FMath::Clamp(BaseChance * (1.f + HeatNorm * 1.5f), 0.f, 1.f);

		if (EffectiveChance > 0.f && BaseFactor > 0.f)
		{
			static uint32 WearCounter = 0;
			++WearCounter;
			FRandomStream WearRand((uint32)GetUniqueID() ^ (uint32)Firearm->GetUniqueID() ^ WearCounter);
			if (WearRand.FRand() <= EffectiveChance)
			{
				// Decrease condition in percent points.
				const float Delta = BaseFactor * (1.f + HeatNorm);
				const int32 DeltaInt = FMath::Max(1, FMath::RoundToInt(Delta));
				Firearm->ConditionPercent = FMath::Clamp(Firearm->ConditionPercent - DeltaInt, 0, 100);
			}
		}
	}

	// Feed from magazine after shot.
	if (UWpnModMagBaseItemData* Mag = FindInstalledMagazine(Firearm))
	{
		if (Mag->CurrentCapacity > 0)
		{
			Mag->CurrentCapacity -= 1;
			Firearm->CurrentChamberCapacity = FMath::Clamp(Firearm->CurrentChamberCapacity + 1, 0, TotalCap);

			// Communicate ammo type to firearm.
			ApplyAmmoSnapshotFromMagazineToFirearm(Firearm, Mag);
		}
	}

	// Debug draw at muzzle.
	if (UEquipmentComponent* Eq = Char->FindComponentByClass<UEquipmentComponent>())
	{
		if (USceneComponent* Visual = Eq->GetEquipmentVisualComponent(Slot))
		{
			FVector Loc = Visual->GetComponentLocation();
			FVector Fwd = Visual->GetForwardVector().GetSafeNormal();
			FVector Right = Visual->GetRightVector().GetSafeNormal();
			bool bHasShotSocket = false;
			FTransform ShotSockXf = FTransform::Identity;
			if (USkeletalMeshComponent* Sk = Cast<USkeletalMeshComponent>(Visual))
			{
				// Socket priority:
				// - try "barrel" first (matches DebugDrawWeaponRay)
				// - then try muzzleDevice / muzzle variants
				//
				// Direction rule (must match DebugDrawWeaponRay):
				//   Dir = -SocketTransform.GetUnitAxis(EAxis::Y)
				// This aligns the bullet with the "decreasing local Y" muzzle forward.
				const FName Candidates[] = {
					FName(TEXT("barrel")), FName(TEXT("Barrel")),
					FName(TEXT("muzzleDevice")), FName(TEXT("MuzzleDevice")),
					FName(TEXT("Muzzle")), FName(TEXT("muzzle")),
					FName(TEXT("MuzzleSocket")), FName(TEXT("muzzle_socket"))
				};
				for (FName SName : Candidates)
				{
					if (Sk->DoesSocketExist(SName))
					{
						ShotSockXf = Sk->GetSocketTransform(SName, RTS_World);
						Loc = ShotSockXf.GetLocation();

						const FQuat Q = ShotSockXf.GetRotation();
						Fwd = Q.GetForwardVector().GetSafeNormal();
						Right = Q.GetRightVector().GetSafeNormal();

						bHasShotSocket = true;
						break;
					}
				}
			}

			// Start position at the socket location (matches DebugDrawWeaponRay's Start).
			const FVector StartCm = bHasShotSocket ? ShotSockXf.GetLocation() : (Loc + Fwd * 3.f);

			DrawDebugSphere(GetWorld(), StartCm, 10.f, 12, FColor::Red, false, 1.25f, 0, 1.0f);

			// --- Bullet flight debug (drag + gravity + first hit) ---
			// Bullet direction:
			// - when socket exists: same as DebugDrawWeaponRay (green line)
			// - fallback: component forward
			FVector ShotDir = bHasShotSocket
				? (-ShotSockXf.GetUnitAxis(EAxis::Y)).GetSafeNormal()
				: (Fwd).GetSafeNormal();

			// Apply accuracy (MOA) as a random cone around the barrel direction.
			// Use final stats when available (weapon+ammo+mods), fallback to base value.
			{
				float FinalMoa = (Firearm->FinalStats.AccuracyMoa > 0.f) ? Firearm->FinalStats.AccuracyMoa : Firearm->AccuracyMoa;
				// Wear degrades accuracy: lower condition => worse MOA.
				{
					const float CondNorm = FMath::Clamp((float)Firearm->ConditionPercent, 0.f, 100.f) / 100.f;
					const float Wear = 1.f - CondNorm;
					FinalMoa *= (1.f + Wear * 2.0f);
				}
				if (FinalMoa > 0.f)
				{
					// 1 MOA = 1/60 deg. Convert to radians.
					// MOA is typically a group diameter; use half-angle cone.
					const float ConeHalfAngleRad = FMath::Clamp((FinalMoa * PI / 10800.f) * 0.5f, 0.f, FMath::DegreesToRadians(15.f));

					// Deterministic-ish seed per shot (server).
					static uint32 ShotCounter = 0;
					++ShotCounter;
					FRandomStream SpreadRand((uint32)GetUniqueID() ^ (uint32)Firearm->GetUniqueID() ^ ShotCounter);

					ShotDir = SpreadRand.VRandCone(ShotDir, ConeHalfAngleRad).GetSafeNormal();
				}
			}

			// Visualize initial velocity direction (useful when barrel axis mapping differs).
			DrawDebugLine(GetWorld(), StartCm, StartCm + ShotDir * 25.f, FColor::Yellow, false, 1.25f, 0, 2.f);

			// Snapshot ammo parameters at shot time.
			FShotAmmoProperties ShotProps;
			float AmmoCDO_MuzzleVel = 0.f;
			if (UClass* AmmoCls = Cast<UClass>(ShotedAmmo.TryLoad()))
			{
				if (const UAmmoBaseItemData* AmmoCDO = Cast<UAmmoBaseItemData>(AmmoCls->GetDefaultObject()))
				{
					ShotProps = AmmoCDO->MakeShotAmmoProperties();
					AmmoCDO_MuzzleVel = ShotProps.MuzzleVelocity;
				}
			}

			// Override ricochet parameters from currently loaded ammo instance on the firearm.
			// (Weapon-side replicated "LoadedAmmo_*" fields represent runtime instance overrides.)
			ShotProps.RicochetChance = Firearm->LoadedAmmo_RicochetChance;
			ShotProps.RicochetMinAngleDeg = Firearm->LoadedAmmo_RicochetMinAngleDeg;
			ShotProps.RicochetMaxAngleDeg = Firearm->LoadedAmmo_RicochetMaxAngleDeg;
			ShotProps.RicochetEnergyLoss = Firearm->LoadedAmmo_RicochetEnergyLoss;

			// Override damage from loaded ammo instance (CDO does not reflect runtime overrides from AAmmoBase details).
			if (Firearm->LoadedAmmo_DamageHuman > 0.f)
			{
				ShotProps.DamageHuman = Firearm->LoadedAmmo_DamageHuman;
			}

			// Override full ballistics snapshot from loaded ammo instance (CDO may be generic AmmoBaseItemData).
			if (Firearm->LoadedAmmo_WeightKg > 0.f) { ShotProps.WeightKg = Firearm->LoadedAmmo_WeightKg; }
			if (Firearm->LoadedAmmo_BulletDiameterMm > 0.f) { ShotProps.BulletDiameterMm = Firearm->LoadedAmmo_BulletDiameterMm; }
			if (Firearm->LoadedAmmo_BulletLengthMm > 0.f) { ShotProps.BulletLengthMm = Firearm->LoadedAmmo_BulletLengthMm; }
			if (Firearm->LoadedAmmo_MagnusCoef > 0.f) { ShotProps.MagnusCoef = Firearm->LoadedAmmo_MagnusCoef; }
			ShotProps.BallisticModel = Firearm->LoadedAmmo_BallisticModel;
			if (Firearm->LoadedAmmo_BallisticCoefficient > 0.f) { ShotProps.BallisticCoefficient = Firearm->LoadedAmmo_BallisticCoefficient; }
			if (Firearm->LoadedAmmo_PenetrationMmRHA > 0.f) { ShotProps.PenetrationMmRHA = Firearm->LoadedAmmo_PenetrationMmRHA; }
			if (Firearm->LoadedAmmo_PenetrationEnergyLossPerCm > 0.f) { ShotProps.PenetrationEnergyLossPerCm = Firearm->LoadedAmmo_PenetrationEnergyLossPerCm; }

			// Quick sanity: value taken from ammo CDO into the shot struct.
			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(
					80006,
					4.0f,
					FColor::Yellow,
					FString::Printf(TEXT("AmmoCDO MuzzleVelocity=%.2f"), AmmoCDO_MuzzleVel),
					true,
					FVector2D(1.25f, 1.25f));
			}

			// Fallbacks to avoid "0 ballistic params" producing degenerate physics.
			// Use final muzzle velocity like tooltip does (weapon + ammo loaded modifiers + muzzle device mods).
			{
				// Base vel (weapon)
				const int32 BaseVel = FMath::Max(0, Firearm->MuzzleVelocityMps);

				// Ammo muzzle modifier already replicated into LoadedAmmo_MuzzleVelocity.
				float Ammo_MuzzleVelocity = Firearm->LoadedAmmo_MuzzleVelocity;

				// If replication hasn't arrived yet (or no ammo mods): fall back to ammo CDO we already loaded into ShotProps.
				if (FMath::IsNearlyZero(Ammo_MuzzleVelocity))
				{
					Ammo_MuzzleVelocity = ShotProps.MuzzleVelocity;
				}

				int32 Vel = BaseVel;
				if (Ammo_MuzzleVelocity > 0.f)
				{
					if (BaseVel > 0)
					{
						const float Scaled = (float)BaseVel * (Ammo_MuzzleVelocity / (float)BaseVel);
						Vel = FMath::Max(0, FMath::RoundToInt(Scaled));
					}
					else
					{
						Vel = FMath::Max(0, FMath::RoundToInt(Ammo_MuzzleVelocity));
					}
				}

				// Add muzzle-velocity modifiers from installed weapon mods.
				int32 Mod_AddMuzzleVelocity = 0;
				for (const FInstalledWeaponMod& Iw : Firearm->InstalledWeaponMods)
				{
					const UWpnModMuzzleDeviceBaseItemData* Base = Cast<UWpnModMuzzleDeviceBaseItemData>(Iw.ModItemData);
					const UWpnModMuzzleDeviceBaseItemData* Muzzle = Base;
					if (!Muzzle && Iw.ModItemData)
					{
						Muzzle = Cast<UWpnModMuzzleDeviceBaseItemData>(Iw.ModItemData->GetClass()->GetDefaultObject());
					}
					if (Muzzle)
					{
						Mod_AddMuzzleVelocity += Muzzle->AddMuzzleVelocity;
					}
				}

				Vel = FMath::Max(0, Vel + Mod_AddMuzzleVelocity);
				if (Vel > 0)
				{
					ShotProps.MuzzleVelocity = (float)Vel;
				}

				// Debug: what is actually used as initial speed for the bullet.
				if (GEngine)
				{
					GEngine->AddOnScreenDebugMessage(
						80007,
						4.0f,
						FColor::Cyan,
						FString::Printf(
							TEXT("Muzzle: weapon=%d loadedAmmo=%.2f modAdd=%d => initialSpeed(ShotProps)=%.2f"),
							Firearm->MuzzleVelocityMps,
							Firearm->LoadedAmmo_MuzzleVelocity,
							Mod_AddMuzzleVelocity,
							ShotProps.MuzzleVelocity),
						true,
						FVector2D(1.25f, 1.25f));
				}
			}

			if (ShotProps.WeightKg <= 0.f)
			{
				ShotProps.WeightKg = 0.001f;
			}
			if (ShotProps.BulletDiameterMm <= 0.f)
			{
				ShotProps.BulletDiameterMm = 8.f;
			}
			if (ShotProps.BallisticCoefficient <= 0.f)
			{
				ShotProps.BallisticCoefficient = 1.f;
			}

			FBallisticsAtmosphere Atmos;
			// Wind direction is not modeled in FBallisticsAtmosphere yet (only magnitude).
			Atmos.WindSpeedMps = 0.f;

			FActorSpawnParameters SpawnParams;
			SpawnParams.Owner = Char;
			SpawnParams.Instigator = Char;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

			const FTransform SpawnTM(ShotDir.Rotation(), StartCm);
			if (ABTZDebugBulletFlight* Bullet = GetWorld()->SpawnActor<ABTZDebugBulletFlight>(
				ABTZDebugBulletFlight::StaticClass(),
				SpawnTM,
				SpawnParams))
			{
				// Explicitly pass the same MuzzleVelocity value we stored inside the shot struct.
				const float InitialSpeedMps = ShotProps.MuzzleVelocity;
				Bullet->InitFromShotServer(StartCm, ShotDir, InitialSpeedMps, ShotProps, Firearm->TwistRateMmPerTurn, Atmos, ECC_Visibility, Char);
			}

			// Extra on-screen debug: values actually used by sim.
			if (GEngine)
			{
				const float DebugMoa = (Firearm->FinalStats.AccuracyMoa > 0.f) ? Firearm->FinalStats.AccuracyMoa : Firearm->AccuracyMoa;
				GEngine->AddOnScreenDebugMessage(
					80005,
					2.0f,
					FColor::Cyan,
					FString::Printf(
						TEXT("Shot v=%.1f (weapon=%d ammoLoaded=%.2f) BC=%.3f W=%.3f Dia=%.2f | MOA=%.2f | Ric=%.2f ang=%.1f..%.1f ELoss=%.2f | Dir=(%.2f,%.2f,%.2f)"),
						ShotProps.MuzzleVelocity,
						Firearm->MuzzleVelocityMps,
						Firearm->LoadedAmmo_MuzzleVelocity,
						ShotProps.BallisticCoefficient,
						ShotProps.WeightKg,
						ShotProps.BulletDiameterMm,
						DebugMoa,
						ShotProps.RicochetChance,
						ShotProps.RicochetMinAngleDeg,
						ShotProps.RicochetMaxAngleDeg,
						ShotProps.RicochetEnergyLoss,
						ShotDir.X,
						ShotDir.Y,
						ShotDir.Z));
			}
		}
	}

	// On-screen debug.
	if (GEngine)
	{
		auto ToAmmoBlueprintClassName = [](const FSoftClassPath& AmmoItemDataPath) -> FString
		{
			if (!AmmoItemDataPath.IsValid())
			{
				return TEXT("None");
			}
			UObject* Resolved = AmmoItemDataPath.ResolveObject();
			if (!Resolved)
			{
				Resolved = AmmoItemDataPath.TryLoad();
			}
			UClass* ItemDataCls = Cast<UClass>(Resolved);
			if (!ItemDataCls)
			{
				return AmmoItemDataPath.ToString();
			}

			// We store ItemData class path. For debug, show the Blueprint pickup actor class if configured.
			if (ItemDataCls->IsChildOf(UInventoryItemData::StaticClass()))
			{
				if (const UInventoryItemData* CDO = Cast<UInventoryItemData>(ItemDataCls->GetDefaultObject()))
				{
					if (CDO->AuthoritativePickupActorClass)
					{
						return CDO->AuthoritativePickupActorClass->GetName();
					}
				}
			}

			return ItemDataCls->GetName();
		};

		GEngine->AddOnScreenDebugMessage(80001, 2.0f, FColor::Red, TEXT("SHOT"));
		GEngine->AddOnScreenDebugMessage(80002, 2.0f, FColor::White,
			FString::Printf(TEXT("Shoted ammo: %s"), *ToAmmoBlueprintClassName(ShotedAmmo)));
		GEngine->AddOnScreenDebugMessage(80003, 2.0f, FColor::White,
			FString::Printf(TEXT("Next ammo: %s"), *ToAmmoBlueprintClassName(Firearm->LoadedAmmoItemDataClassPath)));
		const UWpnModMagBaseItemData* Mag = FindInstalledMagazine(Firearm);
		const int32 Cap = Mag ? Mag->CurrentCapacity : -1;
		GEngine->AddOnScreenDebugMessage(80004, 2.0f, FColor::White,
			FString::Printf(TEXT("Current mag capacity: %d"), Cap));
	}

	Inv->PushInventoryReplicationNow();
	ScheduleInventoryUIRefresh();
}

void ABTZPlayerController::Server_RackBolt_Implementation()
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		return;
	}
	UInventoryComponent* Inv = Char->InventoryComponent;
	EEquipmentSlotType Slot = EEquipmentSlotType::None;
	UFirearmBaseItemData* Firearm = GetActiveFirearmForPlayer(Char, Slot);
	if (!Firearm)
	{
		return;
	}

	// Clear jams first.
	if (Firearm->bJammed)
	{
		Firearm->bJammed = false;
		Inv->PushInventoryReplicationNow();
		ScheduleInventoryUIRefresh();
		Char->Multicast_PlayWeaponBoltSound(Slot);
		return;
	}
	const int32 Chambers = FMath::Max(0, Firearm->Chambers);
	const int32 ChamberCap = FMath::Max(1, Firearm->ChamberCapacity);
	const int32 TotalCap = Chambers * ChamberCap;
	Firearm->CurrentChamberCapacity = FMath::Clamp(Firearm->CurrentChamberCapacity, 0, TotalCap);
	if (Firearm->CurrentChamberCapacity > 0)
	{
		return;
	}
	UWpnModMagBaseItemData* Mag = FindInstalledMagazine(Firearm);
	if (!Mag || Mag->CurrentCapacity <= 0)
	{
		return;
	}
	Mag->CurrentCapacity -= 1;
	Firearm->CurrentChamberCapacity = FMath::Clamp(Firearm->CurrentChamberCapacity + 1, 0, TotalCap);
	ApplyAmmoSnapshotFromMagazineToFirearm(Firearm, Mag);
	Inv->PushInventoryReplicationNow();
	ScheduleInventoryUIRefresh();
	Char->Multicast_PlayWeaponBoltSound(Slot);
}

void ABTZPlayerController::Server_ReloadActiveFirearm_Implementation()
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		Client_NotifyFirearmReloadResult(false, TEXT("no character/inventory"));
		return;
	}
	UInventoryComponent* Inv = Char->InventoryComponent;
	if (bReloadInProgress)
	{
		Client_NotifyFirearmReloadResult(false, TEXT("reload in progress"));
		return;
	}

	EEquipmentSlotType Slot = EEquipmentSlotType::None;
	UFirearmBaseItemData* Firearm = GetActiveFirearmForPlayer(Char, Slot);
	if (!Firearm || !Firearm->bIsModdable)
	{
		Client_NotifyFirearmReloadResult(false, TEXT("no active firearm"));
		return;
	}

	// Prefer matching by actual weapon mesh sockets (requested behavior).
	USkeletalMeshComponent* WeaponSk = nullptr;
	if (UEquipmentComponent* Eq = Char->FindComponentByClass<UEquipmentComponent>())
	{
		if (USceneComponent* Visual = Eq->GetEquipmentVisualComponent(Slot))
		{
			WeaponSk = Cast<USkeletalMeshComponent>(Visual);
		}
	}

	// Gather candidate magazines from: Vest (incl. storage grids), Armor (incl.), Belt (incl.), and legacy BeltStorageItems.
	struct FCandidate
	{
		UWpnModMagBaseItemData* Mag = nullptr;
		FName Socket = NAME_None;
		bool bFull = false;
		int32 Cur = 0;
		int32 Cap = 0;
	};
	FCandidate Best;

	auto ConsiderMag = [&](UWpnModMagBaseItemData* Mag)
	{
		if (!Mag) return;
		if (Mag->CurrentCapacity <= 0) return; // empty ignored
		if (Mag->AmmoCapacity <= 0) return;

		FName Sock = NAME_None;
		if (WeaponSk)
		{
			// Required: at least one socket name overlaps between weapon mesh sockets and mag AvailableSocketNames.
			for (const FName& N : Mag->AvailableSocketNames)
			{
				if (!N.IsNone() && WeaponSk->DoesSocketExist(N))
				{
					Sock = N;
					break;
				}
			}
		}

		// Fallback path (if no mesh or no overlap): accept common names via CanInstallWeaponMod.
		if (Sock.IsNone())
		{
			for (const FName& N : Mag->AvailableSocketNames)
			{
				if (!N.IsNone() && Firearm->CanInstallWeaponMod(N, Mag))
				{
					Sock = N;
					break;
				}
			}
			if (Sock.IsNone())
			{
				static const FName FallbackSockets[] = {
					FName(TEXT("mag")), FName(TEXT("Mag")),
					FName(TEXT("magazine")), FName(TEXT("Magazine"))
				};
				for (FName N : FallbackSockets)
				{
					if (Firearm->CanInstallWeaponMod(N, Mag))
					{
						Sock = N;
						break;
					}
				}
			}
		}
		if (Sock.IsNone())
		{
			return;
		}

		const bool bFull = (Mag->CurrentCapacity >= Mag->AmmoCapacity);
		const int32 Cur = Mag->CurrentCapacity;
		const int32 Cap = Mag->AmmoCapacity;

		const bool bBestValid = (Best.Mag != nullptr);
		if (!bBestValid ||
			(bFull && !Best.bFull) ||
			(bFull == Best.bFull && Cur > Best.Cur))
		{
			Best.Mag = Mag;
			Best.Socket = Sock;
			Best.bFull = bFull;
			Best.Cur = Cur;
			Best.Cap = Cap;
		}
	};

	auto ScanEquipStorage = [&](EEquipmentSlotType EquipSlot)
	{
		if (UEquippableItemData* Eq = Inv->GetEquippedItem(EquipSlot))
		{
			for (UInventoryItemData* It : Inv->GetEquipmentStorageItems(Eq))
			{
				ConsiderMag(Cast<UWpnModMagBaseItemData>(It));
			}
		}
	};
	ScanEquipStorage(Vest);
	ScanEquipStorage(Armor);
	ScanEquipStorage(Belt);
	for (UInventoryItemData* It : Inv->BeltStorageItems)
	{
		ConsiderMag(Cast<UWpnModMagBaseItemData>(It));
	}

	if (!Best.Mag || Best.Socket.IsNone())
	{
		Client_NotifyFirearmReloadResult(false, TEXT("no suitable magazines (vest/armor/belt only)"));
		return; // no suitable mags available
	}

	// Find currently installed magazine (if any).
	int32 InstalledMagIndex = INDEX_NONE;
	for (int32 i = 0; i < Firearm->InstalledWeaponMods.Num(); ++i)
	{
		const FInstalledWeaponMod& Iw = Firearm->InstalledWeaponMods[i];
		if (Iw.ModItemData && Iw.ModItemData->IsA(UWpnModMagBaseItemData::StaticClass()))
		{
			InstalledMagIndex = i;
			break;
		}
	}

	const bool bHasRoundInChamber = (Firearm->CurrentChamberCapacity > 0);
	EFirearmAnimEvent AnimEvent = EFirearmAnimEvent::ReloadFull;

	if (InstalledMagIndex == INDEX_NONE)
	{
		AnimEvent = bHasRoundInChamber ? EFirearmAnimEvent::InsertMagPartly : EFirearmAnimEvent::InsertMagFull;
	}
	else
	{
		AnimEvent = bHasRoundInChamber ? EFirearmAnimEvent::ReloadPartly : EFirearmAnimEvent::ReloadFull;
	}

	// Detach installed mag if present.
	if (InstalledMagIndex != INDEX_NONE)
	{
		if (UInventoryItemData* Removed = Firearm->UninstallWeaponMod(InstalledMagIndex))
		{
			// Never let it disappear: if placement fails for any reason, drop to world.
			if (!Inv->AuthorityPlaceItem_ReloadPriority(Removed))
			{
				Inv->AuthorityDropItemToWorld(Removed);
				Inv->PushInventoryReplicationNow();
			}
		}
	}

	// Install the selected mag.
	Inv->RemoveFromAnyStorage(Best.Mag);
	if (!Firearm->InstallWeaponMod(Best.Mag, Best.Socket))
	{
		// Failed to install -> try to put mag back (reload priority), else drop.
		if (!Inv->AuthorityPlaceItem_ReloadPriority(Best.Mag))
		{
			Inv->AuthorityDropItemToWorld(Best.Mag);
		}
		Inv->PushInventoryReplicationNow();
		ScheduleInventoryUIRefresh();
		Client_NotifyFirearmReloadResult(false, TEXT("install mag failed"));
		return;
	}

	// Refresh weapon mods visual if equipped.
	Inv->PushInventoryReplicationNow();
	if (UWeaponBaseItemData* EqEquipped = Cast<UWeaponBaseItemData>(Inv->GetEquippedItem(Firearm->EquipmentSlot)))
	{
		if (EqEquipped == Firearm)
		{
			if (UEquipmentComponent* Eq = Char->FindComponentByClass<UEquipmentComponent>())
			{
				Eq->RefreshEquippedItemMods(Firearm->EquipmentSlot);
			}
		}
	}

	// Start anim now; consider reload completed only after anim finishes.
	Char->Multicast_PlayFirearmAnim(Slot, AnimEvent);

	// Setup finalize after anim: if chamber was empty before reload, feed 1 round from the newly installed mag.
	const int32 Chambers = FMath::Max(0, Firearm->Chambers);
	const int32 ChamberCap = FMath::Max(1, Firearm->ChamberCapacity);
	const int32 TotalCap = Chambers * ChamberCap;
	PendingReloadFirearm = Firearm;
	PendingReloadInstalledMag = Best.Mag;
	PendingReloadTotalChamberCap = TotalCap;
	bPendingReloadChamberWasEmpty = !bHasRoundInChamber;

	// Compute anim duration from firearm CDO (fallback 0.65s).
	float AnimDur = 0.65f;
	if (Firearm->PickupActorClass)
	{
		if (UClass* WCls = Firearm->PickupActorClass.Get())
		{
			if (WCls->IsChildOf(AFirearmBase::StaticClass()))
			{
				if (const AFirearmBase* CDO = Cast<AFirearmBase>(WCls->GetDefaultObject()))
				{
					const UAnimSequence* Seq = nullptr;
					switch (AnimEvent)
					{
					case EFirearmAnimEvent::InsertMagFull: Seq = CDO->AnimInsertMagFull; break;
					case EFirearmAnimEvent::InsertMagPartly: Seq = CDO->AnimInsertMagPartly; break;
					case EFirearmAnimEvent::ReloadFull: Seq = CDO->AnimReloadFull; break;
					case EFirearmAnimEvent::ReloadPartly: Seq = CDO->AnimReloadPartly; break;
					default: break;
					}
					if (Seq)
					{
						AnimDur = FMath::Max(0.05f, Seq->GetPlayLength());
					}
				}
			}
		}
	}

	bReloadInProgress = true;
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(ReloadFinalizeTimerHandle);
		W->GetTimerManager().SetTimer(ReloadFinalizeTimerHandle, this, &ABTZPlayerController::AuthorityFinalizeReloadAfterAnim, AnimDur, false);
	}

	// Immediate UI refresh so player sees mag swapped; chambering will happen at finalize.
	ScheduleInventoryUIRefresh();
	Client_NotifyFirearmReloadResult(true, FString::Printf(TEXT("started (%.2fs) slot=%d"), AnimDur, (int32)Slot));
}

void ABTZPlayerController::AuthorityFinalizeReloadAfterAnim()
{
	APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn());
	if (!Char || !Char->InventoryComponent)
	{
		bReloadInProgress = false;
		return;
	}
	UInventoryComponent* Inv = Char->InventoryComponent;

	UFirearmBaseItemData* Firearm = PendingReloadFirearm.Get();
	UWpnModMagBaseItemData* Mag = PendingReloadInstalledMag.Get();
	const int32 TotalCap = FMath::Max(0, PendingReloadTotalChamberCap);
	const bool bWasEmpty = bPendingReloadChamberWasEmpty;

	PendingReloadFirearm.Reset();
	PendingReloadInstalledMag.Reset();
	PendingReloadTotalChamberCap = 0;
	bPendingReloadChamberWasEmpty = false;
	bReloadInProgress = false;

	if (!Firearm || !Mag)
	{
		Inv->PushInventoryReplicationNow();
		ScheduleInventoryUIRefresh();
		return;
	}

	// If chamber was empty before reload, auto-chamber one round from the installed magazine.
	if (bWasEmpty && TotalCap > 0)
	{
		Firearm->CurrentChamberCapacity = FMath::Clamp(Firearm->CurrentChamberCapacity, 0, TotalCap);
		if (Firearm->CurrentChamberCapacity <= 0 && Mag->CurrentCapacity > 0)
		{
			Mag->CurrentCapacity -= 1;
			Firearm->CurrentChamberCapacity = FMath::Clamp(Firearm->CurrentChamberCapacity + 1, 0, TotalCap);
			ApplyAmmoSnapshotFromMagazineToFirearm(Firearm, Mag);
		}
	}

	Inv->PushInventoryReplicationNow();
	ScheduleInventoryUIRefresh();
	Client_NotifyFirearmReloadResult(true, TEXT("completed"));
}

void ABTZPlayerController::MoveForward(float Value)
{
	// CachedBaseCharacter РёРЅРѕРіРґР° РјРѕР¶РµС‚ Р±С‹С‚СЊ РЅРµРґРѕСЃС‚СѓРїРµРЅ РІ PIE/РїРµСЂРІС‹С… РєР°РґСЂР°С….
	// ensure Р·РґРµСЃСЊ РЅРµ РґРѕР»Р¶РµРЅ РІР°Р»РёС‚СЊ СЃРµСЃСЃРёСЋ вЂ” РїСЂРѕСЃС‚Рѕ РїСЂРѕРїСѓСЃРєР°РµРј РІРІРѕРґ.
	if (CachedBaseCharacter.IsValid())
	{
		CachedBaseCharacter->MoveForward(Value);
	}
}

void ABTZPlayerController::MoveRight(float Value)
{
	if (CachedBaseCharacter.IsValid())
	{
		CachedBaseCharacter->MoveRight(Value);
	}
}

void ABTZPlayerController::Turn(float Value)
{
	if (bIsFreeLooking) 
	{
		// FreeLook РёРјРµРµС‚ РїСЂРёРѕСЂРёС‚РµС‚ - РѕР±СЂР°Р±Р°С‚С‹РІР°РµРј РєР°Рє СЃРІРѕР±РѕРґРЅРѕРµ РІСЂР°С‰РµРЅРёРµ РєР°РјРµСЂС‹
		FreeLookX(Value);
		return;
	}
	
	// РћР±С‹С‡РЅРѕРµ РІСЂР°С‰РµРЅРёРµ РїРµСЂСЃРѕРЅР°Р¶Р°
	if (CachedBaseCharacter.IsValid())
	{
		CachedBaseCharacter->Turn(Value);
	}
}

void ABTZPlayerController::LookUp(float Value)
{
	if (bIsFreeLooking) 
	{
		// FreeLook РёРјРµРµС‚ РїСЂРёРѕСЂРёС‚РµС‚ - РѕР±СЂР°Р±Р°С‚С‹РІР°РµРј РєР°Рє СЃРІРѕР±РѕРґРЅРѕРµ РІСЂР°С‰РµРЅРёРµ РєР°РјРµСЂС‹
		FreeLookY(Value);
		return;
	}
	
	// РћР±С‹С‡РЅРѕРµ РІСЂР°С‰РµРЅРёРµ РєР°РјРµСЂС‹
	if (CachedBaseCharacter.IsValid())
	{
		CachedBaseCharacter->LookUp(Value);
	}
}

void ABTZPlayerController::Jump()
{
	if (CachedBaseCharacter.IsValid())
	{
        CachedBaseCharacter->Jump();
	}
}
void ABTZPlayerController::ChangeCrouchState()
{
	if (CachedBaseCharacter.IsValid())
	{
		CachedBaseCharacter->ChangeCrouchState();
	}

}

void ABTZPlayerController::StartSprint()
{
	if (CachedBaseCharacter.IsValid())
	{
		CachedBaseCharacter->StartSprint();
	}
}

void ABTZPlayerController::StopSprint()
{
	if (CachedBaseCharacter.IsValid())
	{
		CachedBaseCharacter->StopSprint();
	}
}

void ABTZPlayerController::ChangeProneState()
{
	if (CachedBaseCharacter.IsValid())
	{
		CachedBaseCharacter->ChangeProneState();
	}
}

void ABTZPlayerController::ToggleInventory()
{
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Cyan, TEXT("ToggleInventory pressed"));
    }
    if (!InventoryWidgetInstance)
    {
        TSubclassOf<UInventoryWidget> ClassToUse = InventoryWidgetClass;
        if (!ClassToUse)
        {
            ClassToUse = UInventoryWidget::StaticClass();
        }
        InventoryWidgetInstance = CreateWidget<UInventoryWidget>(this, ClassToUse);
        if (InventoryWidgetInstance)
        {
            // РЎС‚Р°РЅРґР°СЂС‚РЅС‹Р№ СЃРїРѕСЃРѕР± UMG вЂ” AddToViewport (СѓСЃС‚РѕР№С‡РёРІРѕ РґР»СЏ PIE)
            InventoryWidgetInstance->AddToViewport(10000);
            InventoryWidgetInstance->SetVisible(false);
            if (GEngine)
            {
                GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Green, TEXT("Inventory widget created"));
            }
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("ToggleInventory: Failed to create inventory widget"));
            if (GEngine)
            {
                GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Red, TEXT("Failed to create inventory widget"));
            }
        }
    }

    if (InventoryWidgetInstance)
    {
        const bool bShow = !InventoryWidgetInstance->IsInventoryVisible();
        InventoryWidgetInstance->SetVisible(bShow);
        if (bShow)
        {
            // Р РµР¶РёРј РРіСЂР°+UI: РєР»Р°РІРёС€Р° I, Ctrl, Shift РґРѕС…РѕРґСЏС‚ РґРѕ РєРѕРЅС‚СЂРѕР»Р»РµСЂР°; Р±Р»РѕРєРёСЂСѓРµРј С‚РѕР»СЊРєРѕ Look
            FInputModeGameAndUI Mode;
            Mode.SetWidgetToFocus(InventoryWidgetInstance->TakeWidget());
            Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            Mode.SetHideCursorDuringCapture(false);
            SetInputMode(Mode);
            SetIgnoreLookInput(true);
            SetShowMouseCursor(true);
            // Р“Р°СЂР°РЅС‚РёСЂСѓРµРј, С‡С‚Рѕ РІРѕ РІСЊСЋРїРѕСЂС‚Рµ РІРєР»СЋС‡С‘РЅ РїРѕРєР°Р· UI РІ PIE
            ConsoleCommand(TEXT("showflag.ui 1"), true);
            // РџСЂРёРЅСѓРґРёС‚РµР»СЊРЅС‹Р№ СЂРµС„СЂРµС€ UI РёРЅРІРµРЅС‚Р°СЂСЏ
            if (CachedBaseCharacter.IsValid())
            {
                if (UInventoryComponent* Inv = CachedBaseCharacter->FindComponentByClass<UInventoryComponent>())
                {
                    InventoryWidgetInstance->RefreshInventoryUI();
                }
            }
            // Р Р°Р·РѕРІС‹Р№ СЂРµСЃРёРЅРє СЃ СЃРµСЂРІРµСЂРѕРј РїСЂРё РѕС‚РєСЂС‹С‚РёРё РёРЅРІРµРЅС‚Р°СЂСЏ (РґР»СЏ СЂРµРґРєРёС… СЃР»СѓС‡Р°РµРІ РїРѕСЂСЏРґРєР° СЂРµРїР»РёРєР°С†РёРё).
            Server_RequestInventoryResync();
            RequestInventoryUIRefreshAfterReplication();
            if (GEngine)
            {
                GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Yellow, TEXT("Inventory OPENED"));
            }
        }
        else
        {
            UWidgetBlueprintLibrary::SetInputMode_GameOnly(this);
            SetIgnoreLookInput(false);
            SetShowMouseCursor(false);
            if (GEngine)
            {
                GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Yellow, TEXT("Inventory CLOSED"));
            }
        }
    }
}

void ABTZPlayerController::TryClimbObstacle()
{
    if (ensure(CachedBaseCharacter.IsValid()))
    {
        // РџСЂРѕРІРµСЂСЏРµРј, С‡С‚Рѕ РїРµСЂСЃРѕРЅР°Р¶ РґРІРёР¶РµС‚СЃСЏ РІРїРµСЂРµРґ (РЅР°Р¶Р°С‚Р° W)
        float VelocitySize = CachedBaseCharacter->GetVelocity().Size();
#if BTZ_OBSTACLE_CLIMB_DEBUG
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(-1, 1.0f, FColor::White, 
                FString::Printf(TEXT("Climb Input: Velocity = %.2f"), VelocitySize));
        }
#endif
        
        if (VelocitySize > 0.0f)
        {
#if BTZ_OBSTACLE_CLIMB_DEBUG
            if (GEngine)
            {
                GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Cyan, TEXT("Climb Input: Attempting obstacle climb..."));
            }
#endif
            CachedBaseCharacter->TryClimbObstacle();
        }
        else
        {
#if BTZ_OBSTACLE_CLIMB_DEBUG
            if (GEngine)
            {
                GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Orange, TEXT("Climb Input: Character not moving - climb cancelled"));
            }
#endif
        }
    }
    else
    {
#if BTZ_OBSTACLE_CLIMB_DEBUG
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Red, TEXT("Climb Input: No valid character!"));
        }
#endif
    }
}

void ABTZPlayerController::CancelClimbObstacle()
{
    if (APlayerCharacter* PC = Cast<APlayerCharacter>(CachedBaseCharacter.Get()))
    {
        PC->CancelClimbObstacle();
    }
}

void ABTZPlayerController::ToggleHolsterWeaponCarry()
{
	Server_ToggleHolsterWeaponCarry();
}

void ABTZPlayerController::Server_ToggleHolsterWeaponCarry_Implementation()
{
	if (APawn* ControlledPawn = GetPawn())
	{
		if (APlayerCharacter* PC = Cast<APlayerCharacter>(ControlledPawn))
		{
			PC->ServerAuthorityToggleHolsterWeaponCarry();
		}
	}
}

void ABTZPlayerController::ToggleHolsterWeaponAnimAlt()
{
	Server_ToggleHolsterWeaponAnimAlt();
}

void ABTZPlayerController::Server_ToggleHolsterWeaponAnimAlt_Implementation()
{
	if (APawn* ControlledPawn = GetPawn())
	{
		if (APlayerCharacter* PC = Cast<APlayerCharacter>(ControlledPawn))
		{
			PC->ServerAuthorityToggleHolsterWeaponAnimAlt();
		}
	}
}

void ABTZPlayerController::Server_SetLeanTarget_Implementation(float AngleDeg)
{
	if (APlayerCharacter* PC = Cast<APlayerCharacter>(GetPawn()))
	{
		PC->AuthoritySetLeanTarget(AngleDeg);
	}
}

void ABTZPlayerController::StartLeanLeft()
{
    if (ensure(CachedBaseCharacter.IsValid()))
    {
        if (APlayerCharacter* PC = Cast<APlayerCharacter>(CachedBaseCharacter.Get()))
        {
            PC->SetLeanTarget(-PC->MaxLeanAngleDeg);
        }
    }
}

void ABTZPlayerController::StopLeanLeft()
{
    if (ensure(CachedBaseCharacter.IsValid()))
    {
        if (APlayerCharacter* PC = Cast<APlayerCharacter>(CachedBaseCharacter.Get()))
        {
            PC->ResetLean();
        }
    }
}

void ABTZPlayerController::StartLeanRight()
{
    if (ensure(CachedBaseCharacter.IsValid()))
    {
        if (APlayerCharacter* PC = Cast<APlayerCharacter>(CachedBaseCharacter.Get()))
        {
            PC->SetLeanTarget(PC->MaxLeanAngleDeg);
        }
    }
}

void ABTZPlayerController::StopLeanRight()
{
    if (ensure(CachedBaseCharacter.IsValid()))
    {
        if (APlayerCharacter* PC = Cast<APlayerCharacter>(CachedBaseCharacter.Get()))
        {
            PC->ResetLean();
        }
    }
}

// РРЎРџР РђР’Р›Р•РќРћ: Р”РѕР±Р°РІР»РµРЅС‹ С„СѓРЅРєС†РёРё СЃС‚СЂРµР№С„Р° РІ PlayerController
void ABTZPlayerController::StartStrafeLeft()
{
    if (ensure(CachedBaseCharacter.IsValid()))
    {
        if (APlayerCharacter* PC = Cast<APlayerCharacter>(CachedBaseCharacter.Get()))
        {
            PC->HandleAInput(true);
        }
    }
}

void ABTZPlayerController::StopStrafeLeft()
{
    if (ensure(CachedBaseCharacter.IsValid()))
    {
        if (APlayerCharacter* PC = Cast<APlayerCharacter>(CachedBaseCharacter.Get()))
        {
            PC->HandleAInput(false);
        }
    }
}

void ABTZPlayerController::StartStrafeRight()
{
    if (ensure(CachedBaseCharacter.IsValid()))
    {
        if (APlayerCharacter* PC = Cast<APlayerCharacter>(CachedBaseCharacter.Get()))
        {
            PC->HandleDInput(true);
        }
    }
}

void ABTZPlayerController::StopStrafeRight()
{
    if (ensure(CachedBaseCharacter.IsValid()))
    {
        if (APlayerCharacter* PC = Cast<APlayerCharacter>(CachedBaseCharacter.Get()))
        {
            PC->HandleDInput(false);
        }
    }
}

void ABTZPlayerController::StartStrafeSpace()
{
    if (ensure(CachedBaseCharacter.IsValid()))
    {
        if (APlayerCharacter* PC = Cast<APlayerCharacter>(CachedBaseCharacter.Get()))
        {
            PC->HandleSpaceInput(true);
        }
    }
}

void ABTZPlayerController::StopStrafeSpace()
{
    if (ensure(CachedBaseCharacter.IsValid()))
    {
        if (APlayerCharacter* PC = Cast<APlayerCharacter>(CachedBaseCharacter.Get()))
        {
            PC->HandleSpaceInput(false);
        }
    }
}

// РЎРІРѕР±РѕРґРЅРѕРµ РІСЂР°С‰РµРЅРёРµ РєР°РјРµСЂС‹ СЃСЂРµРґРЅРµР№ РєРЅРѕРїРєРѕР№ РјС‹С€Рё
void ABTZPlayerController::StartFreeLook()
{
    if (bIsFreeLooking) return;
    
    bIsFreeLooking = true;
    
    // РРЅРёС†РёР°Р»РёР·РёСЂСѓРµРј РїРѕРІРѕСЂРѕС‚ РіРѕР»РѕРІС‹
    if (CachedBaseCharacter.IsValid())
    {
        // Р—Р°РїРѕРјРёРЅР°РµРј С‚РµРєСѓС‰СѓСЋ СЂРѕС‚Р°С†РёСЋ РєР°РјРµСЂС‹ РєР°Рє Р±Р°Р·РѕРІСѓСЋ
        BodyRotation = GetControlRotation();
        
        // РЎР±СЂР°СЃС‹РІР°РµРј РїРѕРІРѕСЂРѕС‚ РіРѕР»РѕРІС‹
        CachedBaseCharacter->ResetHeadRotation();
        
        // Р‘Р»РѕРєРёСЂСѓРµРј РїРѕРІРѕСЂРѕС‚ С‚РµР»Р°
        CachedBaseCharacter->SetRotationBlocked(true);
        
        // РћС‚РєР»СЋС‡Р°РµРј РїРѕРІРѕСЂРѕС‚ РїРµСЂСЃРѕРЅР°Р¶Р° РЅР° СѓСЂРѕРІРЅРµ РґРІРёР¶РµРЅРёСЏ
        if (UCharacterMovementComponent* CharMovement = CachedBaseCharacter->GetCharacterMovement())
        {
            CharMovement->bOrientRotationToMovement = false;
            CharMovement->bUseControllerDesiredRotation = false;
        }
    }
    
    // РРЅРёС†РёР°Р»РёР·РёСЂСѓРµРј РїРµСЂРµРјРµРЅРЅС‹Рµ РїРѕРІРѕСЂРѕС‚Р° РіРѕР»РѕРІС‹
    HeadRotation = FRotator::ZeroRotator;
    InitialHeadRotation = FRotator::ZeroRotator;
    
    // Р‘Р»РѕРєРёСЂСѓРµРј СЃС‚Р°РЅРґР°СЂС‚РЅРѕРµ СѓРїСЂР°РІР»РµРЅРёРµ РєР°РјРµСЂРѕР№
    SetIgnoreLookInput(true);
    SetIgnoreMoveInput(false); // Р”РІРёР¶РµРЅРёРµ СЂР°Р·СЂРµС€РµРЅРѕ
    
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Cyan, TEXT("FreeLook: Started - Head rotation only"));
    }
}

void ABTZPlayerController::StopFreeLook()
{
    if (!bIsFreeLooking) return;
    
    bIsFreeLooking = false;
    
    // Р’РѕСЃСЃС‚Р°РЅР°РІР»РёРІР°РµРј СЃС‚Р°РЅРґР°СЂС‚РЅРѕРµ СѓРїСЂР°РІР»РµРЅРёРµ
    SetIgnoreLookInput(false);
    
    // РЎРЅРёРјР°РµРј Р±Р»РѕРєРёСЂРѕРІРєСѓ РЅР° СѓСЂРѕРІРЅРµ РїРµСЂСЃРѕРЅР°Р¶Р°
    if (CachedBaseCharacter.IsValid())
    {
        CachedBaseCharacter->SetRotationBlocked(false);
        
        // РЎР±СЂР°СЃС‹РІР°РµРј РїРѕРІРѕСЂРѕС‚ РіРѕР»РѕРІС‹
        CachedBaseCharacter->ResetHeadRotation();
        
        // Р’РѕСЃСЃС‚Р°РЅР°РІР»РёРІР°РµРј РЅР°СЃС‚СЂРѕР№РєРё РґРІРёР¶РµРЅРёСЏ РїРµСЂСЃРѕРЅР°Р¶Р°
        if (UCharacterMovementComponent* CharMovement = CachedBaseCharacter->GetCharacterMovement())
        {
            CharMovement->bOrientRotationToMovement = true;
            CharMovement->bUseControllerDesiredRotation = true;
        }
    }
    
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Cyan, TEXT("FreeLook: Stopped - Head reset to body"));
    }
}

void ABTZPlayerController::FreeLookX(float Value)
{
    if (!bIsFreeLooking) return;
    
    // Р“РѕСЂРёР·РѕРЅС‚Р°Р»СЊРЅРѕРµ РІСЂР°С‰РµРЅРёРµ РіРѕР»РѕРІС‹ РґР»СЏ Transform (Modify) Bone (РІ РіСЂР°РґСѓСЃР°С…)
    HeadRotation.Yaw += Value * 2.0f; // Р§СѓРІСЃС‚РІРёС‚РµР»СЊРЅРѕСЃС‚СЊ РїРѕРІРѕСЂРѕС‚Р° РіРѕР»РѕРІС‹
    
    // РћРіСЂР°РЅРёС‡РёРІР°РµРј РїРѕРІРѕСЂРѕС‚ РіРѕР»РѕРІС‹ РІР»РµРІРѕ/РІРїСЂР°РІРѕ (В±120 РіСЂР°РґСѓСЃРѕРІ)
    HeadRotation.Yaw = FMath::Clamp(HeadRotation.Yaw, -120.0f, 120.0f);
    
    // РџСЂРёРјРµРЅСЏРµРј РїРѕРІРѕСЂРѕС‚ РіРѕР»РѕРІС‹ С‡РµСЂРµР· Transform (Modify) Bone
    if (CachedBaseCharacter.IsValid())
    {
        CachedBaseCharacter->SetHeadRotation(HeadRotation.Yaw, HeadRotation.Pitch);
    }
    
    // РћР±РЅРѕРІР»СЏРµРј РєР°РјРµСЂСѓ - РѕРЅР° РґРѕР»Р¶РЅР° СЃР»РµРґРѕРІР°С‚СЊ Р·Р° РіРѕР»РѕРІРѕР№
    // РџРѕРІРѕСЂР°С‡РёРІР°РµРј РєР°РјРµСЂСѓ РЅР° HeadRotation РѕС‚РЅРѕСЃРёС‚РµР»СЊРЅРѕ BodyRotation
    FRotator CombinedRotation = FRotator(
        BodyRotation.Pitch + HeadRotation.Pitch,
        BodyRotation.Yaw + HeadRotation.Yaw,
        BodyRotation.Roll + HeadRotation.Roll
    );
    SetControlRotation(CombinedRotation);
}

void ABTZPlayerController::FreeLookY(float Value)
{
    if (!bIsFreeLooking) return;
    
    // Р’РµСЂС‚РёРєР°Р»СЊРЅРѕРµ РІСЂР°С‰РµРЅРёРµ РіРѕР»РѕРІС‹ РґР»СЏ Transform (Modify) Bone (РІ РіСЂР°РґСѓСЃР°С…)
    HeadRotation.Pitch -= Value * 2.0f; // Р§СѓРІСЃС‚РІРёС‚РµР»СЊРЅРѕСЃС‚СЊ РЅР°РєР»РѕРЅР° РіРѕР»РѕРІС‹
    
    // РћРіСЂР°РЅРёС‡РёРІР°РµРј РЅР°РєР»РѕРЅ РіРѕР»РѕРІС‹ РІРІРµСЂС…/РІРЅРёР· (В±60 РіСЂР°РґСѓСЃРѕРІ)
    HeadRotation.Pitch = FMath::Clamp(HeadRotation.Pitch, -60.0f, 60.0f);
    
    // РџСЂРёРјРµРЅСЏРµРј РїРѕРІРѕСЂРѕС‚ РіРѕР»РѕРІС‹ С‡РµСЂРµР· Transform (Modify) Bone
    if (CachedBaseCharacter.IsValid())
    {
        CachedBaseCharacter->SetHeadRotation(HeadRotation.Yaw, HeadRotation.Pitch);
    }
    
    // РћР±РЅРѕРІР»СЏРµРј РєР°РјРµСЂСѓ - РѕРЅР° РґРѕР»Р¶РЅР° СЃР»РµРґРѕРІР°С‚СЊ Р·Р° РіРѕР»РѕРІРѕР№
    // РџРѕРІРѕСЂР°С‡РёРІР°РµРј РєР°РјРµСЂСѓ РЅР° HeadRotation РѕС‚РЅРѕСЃРёС‚РµР»СЊРЅРѕ BodyRotation
    FRotator CombinedRotation = FRotator(
        BodyRotation.Pitch + HeadRotation.Pitch,
        BodyRotation.Yaw + HeadRotation.Yaw,
        BodyRotation.Roll + HeadRotation.Roll
    );
    SetControlRotation(CombinedRotation);
}

void ABTZPlayerController::ProcessPickupInteraction(APickupBase* Pickup)
{
    if (!Pickup)
    {
        return;
    }
    if (APlayerCharacter* Char = Cast<APlayerCharacter>(GetPawn()))
    {
        UBTZInventoryAuthorityService::AuthorityPickupWorldActor(this, Char, Pickup, 500.f);
    }
}

bool ABTZPlayerController::HasCenterLootInteractActions() const
{
	const bool bDetailsAvailable = CenterInteractActor && Cast<APickupBase>(CenterInteractActor.Get()) != nullptr;
	return bCenterCanPickup || bCenterCanOpen || bDetailsAvailable || bCenterShowHeal;
}

bool ABTZPlayerController::IsLootInteractChoiceActive() const
{
	if (!HasCenterLootInteractActions())
	{
		return false;
	}

	switch (CurrentInteractChoice)
	{
	case EInteractChoice::Pickup:
		return bCenterCanPickup;
	case EInteractChoice::Open:
		return bCenterCanOpen;
	case EInteractChoice::Details:
		return Cast<APickupBase>(CenterInteractActor.Get()) != nullptr;
	case EInteractChoice::Heal:
		return bCenterShowHeal;
	default:
		return false;
	}
}

void ABTZPlayerController::EnsureDialogueWidget()
{
	if (!IsLocalController())
	{
		return;
	}

	if (!DialogueWidget)
	{
		DialogueWidget = CreateWidget<UBTZDialogueWidget>(this, UBTZDialogueWidget::StaticClass());
		if (DialogueWidget)
		{
			DialogueWidget->AddToViewport(13000);
			DialogueWidget->OnAdvanceRequested.AddDynamic(this, &ABTZPlayerController::HandleDialogueAdvanceRequested);
			DialogueWidget->OnChoiceRequested.AddDynamic(this, &ABTZPlayerController::HandleDialogueChoiceRequested);
			DialogueWidget->SetDialogueVisible(false);
		}
	}
	else if (!DialogueWidget->IsInViewport())
	{
		DialogueWidget->AddToViewport(13000);
	}
}

void ABTZPlayerController::HandleDialogueAdvanceRequested()
{
	Server_RequestAdvanceDialogue();
}

void ABTZPlayerController::HandleDialogueChoiceRequested(const int32 ChoiceIndex)
{
	Server_SubmitDialogueChoice(ChoiceIndex);
}

void ABTZPlayerController::Server_RequestStartDialogue_Implementation(AActor* TargetNpc)
{
	if (!IsValid(TargetNpc))
	{
		UE_LOG(LogBTZInteract, Warning, TEXT("[Dialogue] Server_RequestStartDialogue: invalid TargetNpc"));
		return;
	}

	if (UBTZNarrativeSubsystem* Narrative = UBTZNarrativeSubsystem::Get(GetWorld()))
	{
		const bool bStarted = Narrative->AuthorityTryStartDialogue(this, TargetNpc);
		UE_LOG(LogBTZInteract, Log, TEXT("[Dialogue] Server start %s with %s"),
			bStarted ? TEXT("OK") : TEXT("FAILED"),
			*TargetNpc->GetName());
	}
}

void ABTZPlayerController::Server_RequestAdvanceDialogue_Implementation()
{
	if (UBTZNarrativeSubsystem* Narrative = UBTZNarrativeSubsystem::Get(GetWorld()))
	{
		Narrative->AuthorityAdvanceDialogue(this);
	}
}

void ABTZPlayerController::Server_SubmitDialogueChoice_Implementation(const int32 ChoiceIndex)
{
	if (UBTZNarrativeSubsystem* Narrative = UBTZNarrativeSubsystem::Get(GetWorld()))
	{
		Narrative->AuthoritySubmitDialogueChoice(this, ChoiceIndex);
	}
}

void ABTZPlayerController::Client_UpdateDialogueView_Implementation(const FBTZDialogueClientView& View)
{
	ActiveDialogueView = View;
	bDialogueSessionActive = View.bSessionActive;

	if (View.bSessionActive && !View.bIsChoiceNode && !View.CurrentLineId.IsNone())
	{
		if (LastDialogueVoiceSessionId != View.SessionId || LastDialogueVoiceLineId != View.CurrentLineId)
		{
			LastDialogueVoiceSessionId = View.SessionId;
			LastDialogueVoiceLineId = View.CurrentLineId;
			UBTZNarrativePresentationLibrary::ClientPlayLineVoice(this, View.CurrentLineId);
		}
	}
	else if (!View.bSessionActive)
	{
		LastDialogueVoiceSessionId = FGuid();
		LastDialogueVoiceLineId = NAME_None;
	}

	// Диалог рисуется через ABTZHUD (DebugCanvas), UMG-виджет не используем.
	if (DialogueWidget)
	{
		DialogueWidget->SetDialogueVisible(false);
	}
}

void ABTZPlayerController::RequestBuyShopItem(const FName RowId, const int32 Count)
{
	Server_RequestBuyShopItem(RowId, Count);
}

void ABTZPlayerController::RequestBarterExchange(const FName RowId)
{
	Server_RequestBarterExchange(RowId);
}

void ABTZPlayerController::RequestCloseShop()
{
	Server_RequestCloseShop();
}

void ABTZPlayerController::RequestSellShopItems(const TArray<FBTZShopSellItemRequest>& SellRequests)
{
	Server_RequestSellShopItems(SellRequests);
}

void ABTZPlayerController::Server_RequestSellShopItems_Implementation(
	const TArray<FBTZShopSellItemRequest>& SellRequests)
{
	if (UBTZShopSubsystem* Shop = UBTZShopSubsystem::Get(GetWorld()))
	{
		if (Shop->AuthoritySellItems(this, SellRequests))
		{
			ScheduleInventoryUIRefresh();
		}
		else
		{
			Client_ShopTradeMessage(FText::FromString(
				TEXT("Продажа не удалась: торговец не принимает эти предметы или сделка недоступна")));
		}
	}
}

void ABTZPlayerController::Server_RequestBuyShopItem_Implementation(const FName RowId, const int32 Count)
{
	if (UBTZShopSubsystem* Shop = UBTZShopSubsystem::Get(GetWorld()))
	{
		if (Shop->AuthorityBuyItem(this, RowId, Count))
		{
			ScheduleInventoryUIRefresh();
		}
		else
		{
			Client_ShopTradeMessage(FText::FromString(
				TEXT("Покупка не удалась: мало денег, нет места в инвентаре или товар недоступен")));
		}
	}
}

void ABTZPlayerController::Server_RequestBarterExchange_Implementation(const FName RowId)
{
	if (UBTZShopSubsystem* Shop = UBTZShopSubsystem::Get(GetWorld()))
	{
		if (Shop->AuthorityBarterExchange(this, RowId))
		{
			ScheduleInventoryUIRefresh();
		}
		else
		{
			Client_ShopTradeMessage(FText::FromString(
				TEXT("Обмен не удался: не хватает предметов или лимит исчерпан")));
		}
	}
}

void ABTZPlayerController::Server_RequestCloseShop_Implementation()
{
	if (UBTZShopSubsystem* Shop = UBTZShopSubsystem::Get(GetWorld()))
	{
		Shop->AuthorityCloseShop(this);
	}
}

void ABTZPlayerController::Client_OpenShop_Implementation(const FBTZShopClientView& View)
{
	ActiveShopView = View;
	bShopSessionActive = View.bSessionActive;
	OpenShopUI();
}

void ABTZPlayerController::Client_UpdateShopView_Implementation(const FBTZShopClientView& View)
{
	ActiveShopView = View;
	bShopSessionActive = View.bSessionActive;
	if (ShopWidgetInstance && ShopWidgetInstance->IsOpen())
	{
		ShopWidgetInstance->Refresh(View);
	}
}

void ABTZPlayerController::Client_CloseShop_Implementation()
{
	bShopSessionActive = false;
	ActiveShopView = FBTZShopClientView();
	CloseShopUI();
}

void ABTZPlayerController::Client_ShopTradeMessage_Implementation(const FText& Message)
{
	if (ShopWidgetInstance)
	{
		ShopWidgetInstance->ShowStatusMessage(Message);
	}
}

void ABTZPlayerController::OpenShopUI()
{
	if (!ShopWidgetInstance)
	{
		ShopWidgetInstance = CreateWidget<UBTZShopWidget>(this, UBTZShopWidget::StaticClass());
		if (ShopWidgetInstance)
		{
			ShopWidgetInstance->AddToViewport(10001);
		}
	}

	if (ShopWidgetInstance)
	{
		ShopWidgetInstance->Open(ActiveShopView);
	}
}

void ABTZPlayerController::CloseInventoryUI()
{
	if (!IsLocalController() || !InventoryWidgetInstance || !InventoryWidgetInstance->IsInventoryVisible())
	{
		return;
	}

	InventoryWidgetInstance->SetVisible(false);
	UWidgetBlueprintLibrary::SetInputMode_GameOnly(this);
	SetIgnoreLookInput(false);
	SetShowMouseCursor(false);
}

void ABTZPlayerController::CloseShopUI()
{
	if (ShopWidgetInstance)
	{
		ShopWidgetInstance->Close();
	}
}
