#include "EquipmentComponent.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "BackToZaraysk/GameData/Items/ArmorModSideGrid.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/Actor.h"
#include "Components/ActorComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Components/CapsuleComponent.h"
#include "BackToZaraysk/Inventory/InventoryBlueprintLibrary.h"
#include "BackToZaraysk/GameData/Items/EquipmentBase.h"
#include "BackToZaraysk/GameData/Items/WeaponBase.h"
#include "Components/PrimitiveComponent.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Characters/PlayerCharacter.h"

static constexpr float ArmorModCellSize = 5.0f;

namespace
{
	/** Подбор сокета на меш персонажа: имена в дефолтах AWeaponBase могут не совпасть с ретаргетированным скелетом. */
	static FName PickExistingSocket(USkeletalMeshComponent* CharMesh, std::initializer_list<FName> Candidates)
	{
		if (!CharMesh)
		{
			return NAME_None;
		}
		for (FName N : Candidates)
		{
			if (!N.IsNone() && N != FName(TEXT("None")) && CharMesh->DoesSocketExist(N))
			{
				return N;
			}
		}
		return NAME_None;
	}

    static UObject* ResolveWpnModWorldMesh(UInventoryItemData* ModItemData)
    {
        if (!ModItemData)
        {
            return nullptr;
        }
        UObject* M = ModItemData->WorldMesh;
        if (M && M->IsValidLowLevel())
        {
            return M;
        }
        if (const UInventoryItemData* CDO = GetDefault<UInventoryItemData>(ModItemData->GetClass()))
        {
            if (CDO->WorldMesh && CDO->WorldMesh->IsValidLowLevel())
            {
                return CDO->WorldMesh;
            }
        }
        return nullptr;
    }

    static void FreezeWeaponModSkeletalPose(USkeletalMeshComponent* SkComp)
    {
        if (!SkComp)
        {
            return;
        }
        SkComp->ClearAnimScriptInstance();
        SkComp->SetAnimationMode(EAnimationMode::AnimationSingleNode, true);
        SkComp->RefreshBoneTransforms();
    }

    static void ForceDroppedActorUnitScale(AActor* Actor)
    {
        if (!Actor) return;

        Actor->SetActorScale3D(FVector(1.f, 1.f, 1.f));

        if (AEquipmentBase* Equip = Cast<AEquipmentBase>(Actor))
        {
            if (Equip->Mesh)
            {
                Equip->Mesh->SetWorldScale3D(FVector(1.f, 1.f, 1.f));
            }
            if (Equip->SkeletalMesh)
            {
                Equip->SkeletalMesh->SetWorldScale3D(FVector(1.f, 1.f, 1.f));
            }
            return;
        }

        if (APickupBase* Pickup = Cast<APickupBase>(Actor))
        {
            if (Pickup->Mesh)
            {
                Pickup->Mesh->SetWorldScale3D(FVector(1.f, 1.f, 1.f));
            }
        }
    }

	/** Экипированный меш отключает коллизию (см. CreateEquipmentMeshComponent), из‑за этого LineTraceComponent не попадает в геометрию и «прилипание к поверхности» деградирует в плоскую сетку. */
	struct FScopedEnableQueryCollisionIfNone
	{
		UPrimitiveComponent* Prim = nullptr;
		bool bChanged = false;
		uint8 PrevCollisionRaw = 0;

		explicit FScopedEnableQueryCollisionIfNone(UPrimitiveComponent* InPrim)
			: Prim(InPrim)
		{
			if (!Prim)
			{
				return;
			}
			const ECollisionEnabled::Type PreviousMode = Prim->GetCollisionEnabled();
			PrevCollisionRaw = static_cast<uint8>(PreviousMode);
			if (PreviousMode == ECollisionEnabled::NoCollision)
			{
				Prim->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
				bChanged = true;
			}
		}

		~FScopedEnableQueryCollisionIfNone()
		{
			if (Prim && bChanged)
			{
				Prim->SetCollisionEnabled(static_cast<ECollisionEnabled::Type>(PrevCollisionRaw));
			}
		}
	};
}

UEquipmentComponent::UEquipmentComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    SetComponentTickEnabled(false); // включаем только когда нужно (Helmet follow)
    SetIsReplicatedByDefault(true);
}

void UEquipmentComponent::BeginPlay()
{
    Super::BeginPlay();
    
    // Получаем меш персонажа
    if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
    {
        CharacterMesh = Character->GetMesh();
    }
    
    if (!CharacterMesh)
    {
        UE_LOG(LogTemp, Error, TEXT("EquipmentComponent: Character mesh not found!"));
    }
}

void UEquipmentComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (BoneFollowBySlot.Num() == 0 || !CharacterMesh)
    {
        if (IsComponentTickEnabled())
        {
            SetComponentTickEnabled(false);
        }
        return;
    }

    // Ручное следование сокетам (нужно, когда меш персонажа скрыт и аттач к нему визуально "не работает")
    for (const TPair<TEnumAsByte<EEquipmentSlotType>, FBoneFollowEntry>& Pair : BoneFollowBySlot)
    {
        const EEquipmentSlotType Slot = Pair.Key;
        const FBoneFollowEntry& Entry = Pair.Value;

        USceneComponent* const* CompPtr = EquipmentMeshComponents.Find(Slot);
        USceneComponent* Comp = CompPtr ? *CompPtr : nullptr;
        if (!Comp) continue;

        const FName Socket = Entry.SocketName;
        if (Socket == NAME_None) continue;

        FTransform SocketWorld = CharacterMesh->GetComponentTransform();
        if (CharacterMesh->DoesSocketExist(Socket))
        {
            SocketWorld = CharacterMesh->GetSocketTransform(Socket, RTS_World);
        }

        const FTransform DesiredWorld = Entry.RelativeToSocket * SocketWorld;
        Comp->SetWorldTransform(DesiredWorld, false, nullptr, ETeleportType::TeleportPhysics);
    }
}

bool UEquipmentComponent::EquipItem(UEquippableItemData* ItemData)
{
    if (!ItemData)
    {
        if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("❌ EquipmentComponent: ItemData is null"));
        return false;
    }
    
    // Проверяем валидность слота
    if (ItemData->EquipmentSlot == EEquipmentSlotType::None)
    {
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, 
                FString::Printf(TEXT("❌ EquipmentComponent: Invalid slot type for item '%s'"), *ItemData->DisplayName.ToString()));
        }
        return false;
    }
    
    // Проверяем, что предмет не экипирован уже
    if (ItemData->bIsEquipped)
    {
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow, 
                FString::Printf(TEXT("⚠️ Item '%s' is already equipped"), *ItemData->DisplayName.ToString()));
        }
        return false;
    }
    
    // Проверяем валидность меша для экипировки
    if (!ItemData->EquippedMesh || !ItemData->EquippedMesh->IsValidLowLevel())
    {
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, 
                FString::Printf(TEXT("❌ Item '%s' has invalid EquippedMesh - cannot equip"), *ItemData->DisplayName.ToString()));
        }
        return false;
    }
    
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Cyan, 
            FString::Printf(TEXT("🔍 EquipmentComponent::EquipItem called for: %s, Slot: %d"), 
                *ItemData->DisplayName.ToString(), (int32)ItemData->EquipmentSlot));
    }
    
    if (!CharacterMesh)
    {
        UE_LOG(LogTemp, Error, TEXT("EquipmentComponent: CharacterMesh is null"));
        return false;
    }
    
    EEquipmentSlotType SlotType = ItemData->EquipmentSlot;
    
    // Проверяем, не занят ли слот
    if (IsSlotOccupied(SlotType))
    {
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow, 
                TEXT("⚠️ Слот уже занят! Сначала снимите предмет."));
        }
        return false;
    }
    
    // Создаем и прикрепляем визуальный компонент (skeletal/static)
    USceneComponent* MeshComp = CreateEquipmentMeshComponent(SlotType, ItemData);
    if (!MeshComp)
    {
        UE_LOG(LogTemp, Error, TEXT("EquipmentComponent: Failed to create mesh component"));
        return false;
    }
    
    // Сохраняем данные
    EquippedItems.Add(SlotType, ItemData);
    EquipmentMeshComponents.Add(SlotType, MeshComp);
    ItemData->bIsEquipped = true;

    // Если экипирован модифицируемый предмет с установленными модами — прикрепить визуалы модов к его мешу.
    if (ItemData->bIsModdable && ItemData->InstalledMods.Num() > 0 && ItemData->ModSideGrids.Num() > 0)
    {
        RefreshArmorModAttachments(MeshComp, ItemData);
    }
    if (UWeaponBaseItemData* WData = Cast<UWeaponBaseItemData>(ItemData))
    {
        if (WData->InstalledWeaponMods.Num() > 0)
        {
            AttachWeaponModsToMesh(GetOwner(), MeshComp, WData);
        }
    }

    if (SlotType == Holster && ItemData->IsA(UWeaponBaseItemData::StaticClass()))
    {
        if (APlayerCharacter* PC = Cast<APlayerCharacter>(GetOwner()))
        {
            PC->AuthorityResetHolsterWeaponCarryState();
            // Important for simulated proxies: carry-state OnRep can arrive before holster mesh exists,
            // so we must apply the current replicated carry state after creating the mesh component.
            ApplyWeaponCarryVisual(Holster, PC->GetHolsterWeaponCarryState());
        }
    }
    
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green, 
            FString::Printf(TEXT("✅ Экипировано: %s"), *ItemData->DisplayName.ToString()));
        
        // Дополнительная диагностика
        GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Cyan, 
            FString::Printf(TEXT("🔧 EquipmentMeshComponents count: %d"), EquipmentMeshComponents.Num()));
        
    if (USceneComponent** MeshPtr = EquipmentMeshComponents.Find(SlotType))
        {
        USceneComponent* Mesh = *MeshPtr;
            if (Mesh)
            {
                GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Cyan, 
                    FString::Printf(TEXT("🔧 Mesh component exists: %s, Visible: %s"), 
                        *Mesh->GetName(), Mesh->IsVisible() ? TEXT("Yes") : TEXT("No")));
            }
        }
    }
    
    return true;
}

bool UEquipmentComponent::UnequipItem(EEquipmentSlotType SlotType, bool bDropToWorld)
{
    if (!IsSlotOccupied(SlotType))
    {
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow, 
                TEXT("⚠️ Слот пуст!"));
        }
        return false;
    }
    
    // Получаем данные предмета
    UEquippableItemData* ItemData = EquippedItems[SlotType];
    if (ItemData)
    {
        ItemData->bIsEquipped = false;
        
        // Если нужно выбросить в мир — спавним правильный pickup и переносим в него текущий экземпляр ItemData
        if (bDropToWorld)
        {
            if (SlotType != Vest) // Vest спавнится в InventoryComponent (там своя логика/диагностика)
            {
                if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
                {
                    FVector ViewLoc; FRotator ViewRot;
                    Character->GetActorEyesViewPoint(ViewLoc, ViewRot);
                    FVector SpawnLoc = ViewLoc + ViewRot.Vector() * 80.f + FVector(0.f, 0.f, 100.f);
                    // Для рюкзаков — дропаем стабильно от позиции персонажа, не от камеры
                    if (SlotType == Backpack)
                    {
                        SpawnLoc = Character->GetActorLocation() + Character->GetActorForwardVector() * 80.f;
                    }
                    // Для бронежилета — спавним от позиции кости груди (spine_03), чтобы дроп был примерно на уровне груди
                    if (SlotType == Armor)
                    {
                        if (USkeletalMeshComponent* M = Character->GetMesh())
                        {
                            const FName ChestSocket(TEXT("spine_03"));
                            const FName RootSocket(TEXT("root"));
                            if (M->DoesSocketExist(ChestSocket))
                            {
                                SpawnLoc = M->GetSocketLocation(ChestSocket) + Character->GetActorForwardVector() * 80.f;
                            }
                            else if (M->DoesSocketExist(RootSocket))
                            {
                                SpawnLoc = M->GetSocketLocation(RootSocket) + Character->GetActorForwardVector() * 80.f;
                            }
                            else
                            {
                                SpawnLoc = Character->GetActorLocation() + Character->GetActorForwardVector() * 80.f;
                            }
                        }
                    }
                    // Для головных уборов — также спавним от root, чтобы дроп был стабильным (без зависимости от камеры)
                    else if (SlotType == Helmet)
                    {
                        if (USkeletalMeshComponent* M = Character->GetMesh())
                        {
                            const FName RootSocket(TEXT("root"));
                            if (M->DoesSocketExist(RootSocket))
                            {
                                SpawnLoc = M->GetSocketLocation(RootSocket) + Character->GetActorForwardVector() * 80.f;
                            }
                            else
                            {
                                SpawnLoc = Character->GetActorLocation() + Character->GetActorForwardVector() * 80.f;
                            }
                        }
                    }
                    const FRotator SpawnRot = ViewRot;
                    FActorSpawnParameters Params;
                    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
                    Params.Owner = Character;
                    Params.Instigator = Character;
                    if (UWorld* World = GetWorld())
                    {
                        TSubclassOf<AActor> DropClass = GetPickupClassForItem_Internal(ItemData);
                        if (DropClass)
                        {
                            if (AActor* SpawnedActor = World->SpawnActor<AActor>(DropClass, SpawnLoc, SpawnRot, Params))
                            {
                                if (AEquipmentBase* AsEquip = Cast<AEquipmentBase>(SpawnedActor))
                                {
                                    ForceDroppedActorUnitScale(AsEquip);
                                    if (UInventoryComponent* Inv = Character->FindComponentByClass<UInventoryComponent>())
                                    {
                                        Inv->DetachInventoryItemForWorldActor(ItemData, AsEquip);
                                    }
                                    AsEquip->ItemClass = ItemData->GetClass();
                                    AsEquip->ItemInstance = ItemData;
                                    // Для брони сразу гасим статический меш (плейсхолдер/куб), чтобы не было фантома и деформации
                                    if (SlotType == Armor && AsEquip->Mesh)
                                    {
                                        // Не propagate — иначе скрывается дочерний SkeletalMesh до ApplyItemInstanceVisuals.
                                        AsEquip->Mesh->SetVisibility(false, false);
                                        AsEquip->Mesh->SetHiddenInGame(true, false);
                                        AsEquip->Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                                        AsEquip->Mesh->SetSimulatePhysics(false);
                                    }
                                    AsEquip->ApplyItemInstanceVisuals();
                                    ForceDroppedActorUnitScale(AsEquip);
                                    AsEquip->SetActorHiddenInGame(false);
                                    if (SlotType == Armor)
                                    {
                                        UEquippableItemData* EqData = Cast<UEquippableItemData>(ItemData);
                                        const bool bArmorWithModsEarly = (EqData && EqData->InstalledMods.Num() > 0);
                                        // Повторно фиксируем: только скелетный меш виден; у брони с модами статический Mesh — оболочка физики, не очищаем.
                                        if (AsEquip->SkeletalMesh && AsEquip->SkeletalMesh->GetSkeletalMeshAsset() && !bArmorWithModsEarly)
                                        {
                                            AsEquip->ClearRootStaticMeshForSkeletalWorldVisual();
                                        }
                                        else if (AsEquip->Mesh)
                                        {
                                            AsEquip->Mesh->SetVisibility(false, false);
                                            AsEquip->Mesh->SetHiddenInGame(true, false);
                                            AsEquip->Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                                            AsEquip->Mesh->SetSimulatePhysics(false);
                                        }
                                    }
                                    if (UEquippableItemData* EqData = Cast<UEquippableItemData>(ItemData))
                                    {
                                        if (EqData->bIsModdable && EqData->InstalledMods.Num() > 0 && EqData->ModSideGrids.Num() > 0)
                                        {
                                            USceneComponent* MeshToAttach = (AsEquip->SkeletalMesh && AsEquip->SkeletalMesh->GetSkeletalMeshAsset())
                                                ? (USceneComponent*)AsEquip->SkeletalMesh
                                                : (USceneComponent*)AsEquip->Mesh;
                                            if (MeshToAttach)
                                            {
                                                AttachArmorModsToMesh(AsEquip, MeshToAttach, EqData);
                                            }
                                        }
                                    }
                                    // Включаем физику только у видимого меша. Для брони с модами НЕ включаем симуляцию скелета —
                                    // иначе по-костная физика (Physics Asset) даёт рэгдолл и сильную деформацию меша (чёрная масса, растягивание).
                                    UEquippableItemData* EqDataForPhysics = Cast<UEquippableItemData>(ItemData);
                                    const bool bArmorWithMods = (SlotType == Armor && EqDataForPhysics && EqDataForPhysics->InstalledMods.Num() > 0);
                                    const bool bHasSkeletalMeshForPhysics = AsEquip->SkeletalMesh && AsEquip->SkeletalMesh->GetSkeletalMeshAsset();
                                    if (bHasSkeletalMeshForPhysics)
                                    {
                                        AsEquip->SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
                                        AsEquip->SkeletalMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
                                        AsEquip->SkeletalMesh->SetUseCCD(true);
                                        if (!bArmorWithMods && AsEquip->SkeletalMesh->GetPhysicsAsset())
                                        {
                                            AsEquip->SkeletalMesh->SetSimulatePhysics(true);
                                            AsEquip->SkeletalMesh->SetEnableGravity(true);
                                            AsEquip->SkeletalMesh->AddImpulse(FVector(0.f, 0.f, 150.f), NAME_None, true);
                                        }
                                        else if (bArmorWithMods && AsEquip->Mesh)
                                        {
                                            // Как в SetupDroppedEquipmentVisual: без рэгдолла скелета, падает оболочка StaticMesh.
                                            AsEquip->SkeletalMesh->SetSimulatePhysics(false);
                                            AsEquip->SkeletalMesh->SetEnableGravity(false);
                                            AsEquip->Mesh->SetVisibility(false, false);
                                            AsEquip->Mesh->SetHiddenInGame(false, true);
                                            AsEquip->Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
                                            AsEquip->Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
                                            AsEquip->Mesh->SetSimulatePhysics(true);
                                            AsEquip->Mesh->SetEnableGravity(true);
                                            AsEquip->Mesh->SetUseCCD(true);
                                            AsEquip->Mesh->AddImpulse(FVector(0.f, 0.f, 150.f), NAME_None, true);
                                        }
                                        if (!bArmorWithMods)
                                        {
                                            AsEquip->ClearRootStaticMeshForSkeletalWorldVisual();
                                        }
                                        AsEquip->SkeletalMesh->SetVisibility(true, true);
                                        AsEquip->SkeletalMesh->SetHiddenInGame(false, true);
                                    }
                                    else if (AsEquip->Mesh)
                                    {
                                        AsEquip->Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
                                        AsEquip->Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
                                        AsEquip->Mesh->SetSimulatePhysics(true);
                                        AsEquip->Mesh->SetEnableGravity(true);
                                        AsEquip->Mesh->SetUseCCD(true);
                                        AsEquip->Mesh->AddImpulse(FVector(0.f, 0.f, 150.f), NAME_None, true);
                                        if (AsEquip->SkeletalMesh)
                                        {
                                            AsEquip->SkeletalMesh->SetVisibility(false, false);
                                            AsEquip->SkeletalMesh->SetHiddenInGame(true, false);
                                            AsEquip->SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                                            AsEquip->SkeletalMesh->SetSimulatePhysics(false);
                                        }
                                    }
                                    if (AsEquip->HasAuthority())
                                    {
                                        AsEquip->MarkServerPickupReadyForClients();
                                        AsEquip->SyncItemInstanceReplication();
                                        AsEquip->ForceNetUpdate();
                                        AsEquip->AuthoritySetDropVisualSoftPathFromItem(ItemData);
                                    }
                                }
                                else if (APickupBase* Spawned = Cast<APickupBase>(SpawnedActor))
                                {
                                    ForceDroppedActorUnitScale(Spawned);
                                    if (UInventoryComponent* Inv = Character->FindComponentByClass<UInventoryComponent>())
                                    {
                                        Inv->DetachInventoryItemForWorldActor(ItemData, Spawned);
                                    }
                                    Spawned->ItemClass = ItemData->GetClass();
                                    Spawned->ItemInstance = ItemData;
                                    Spawned->ApplyItemInstanceVisuals();
                                    ForceDroppedActorUnitScale(Spawned);
                                    if (Spawned->Mesh)
                                    {
                                        Spawned->Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
                                        Spawned->Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
                                        Spawned->Mesh->SetSimulatePhysics(true);
                                        Spawned->Mesh->SetEnableGravity(true);
                                        Spawned->Mesh->SetUseCCD(true);
                                        Spawned->Mesh->AddImpulse(FVector(0.f, 0.f, 150.f), NAME_None, true);
                                    }
                                }
                            }
                        }
                    }
                }
            }
            else
            {
                if (GEngine)
                {
                    GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Orange, 
                        FString::Printf(TEXT("🗑️ Предмет %s будет выброшен в мир"), 
                            *ItemData->DisplayName.ToString()));
                }
            }
        }
    }
    
    // Удаляем меш
    RemoveEquipmentMeshComponent(SlotType);
    
    // Удаляем из карты
    EquippedItems.Remove(SlotType);
    EquipmentMeshComponents.Remove(SlotType);
    
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green, 
            FString::Printf(TEXT("✅ Снято: %s"), 
                ItemData ? *ItemData->DisplayName.ToString() : TEXT("Предмет")));
    }
    
    return true;
}

UEquippableItemData* UEquipmentComponent::GetEquippedItem(EEquipmentSlotType SlotType) const
{
    const UEquippableItemData* const* ItemPtr = EquippedItems.Find(SlotType);
    if (ItemPtr)
    {
        return const_cast<UEquippableItemData*>(*ItemPtr);
    }
    return nullptr;
}

bool UEquipmentComponent::IsSlotOccupied(EEquipmentSlotType SlotType) const
{
    return EquippedItems.Contains(SlotType);
}

USceneComponent* UEquipmentComponent::GetEquipmentVisualComponent(EEquipmentSlotType SlotType) const
{
	USceneComponent* const* Ptr = EquipmentMeshComponents.Find(SlotType);
	return Ptr ? *Ptr : nullptr;
}

void UEquipmentComponent::RefreshEquippedArmorMods()
{
    // Legacy-имя метода сохраняем, но обновляем моды у всех экипированных модифицируемых предметов.
    for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : EquippedItems)
    {
        if (Pair.Value && Pair.Value->bIsModdable)
        {
            RefreshEquippedItemMods(Pair.Key.GetValue());
        }
    }
}

void UEquipmentComponent::RefreshEquippedItemMods(EEquipmentSlotType SlotType)
{
    UEquippableItemData* ItemData = GetEquippedItem(SlotType);
    USceneComponent** MeshPtr = EquipmentMeshComponents.Find(SlotType);
    if (ItemData && MeshPtr && *MeshPtr)
    {
        RefreshArmorModAttachments(*MeshPtr, ItemData);
        if (UWeaponBaseItemData* WData = Cast<UWeaponBaseItemData>(ItemData))
        {
            AttachWeaponModsToMesh(GetOwner(), *MeshPtr, WData);
        }
    }
}

void UEquipmentComponent::SetupDroppedEquipmentVisual(AEquipmentBase* Equip, UInventoryItemData* ItemData)
{
    if (!Equip || !ItemData) return;
    ForceDroppedActorUnitScale(Equip);
    Equip->ItemClass = ItemData->GetClass();
    Equip->ItemInstance = ItemData;
    UEquippableItemData* EqData = Cast<UEquippableItemData>(ItemData);
    const bool bIsArmor = (EqData && EqData->EquipmentSlot == Armor);
    const bool bArmorWithMods = (bIsArmor && EqData->InstalledMods.Num() > 0);

    if (bIsArmor && Equip->Mesh)
    {
        // Для брони в мире статический Mesh — часто оболочка; визуал у SkeletalMesh (дочерний). Без propagate — иначе скрывается скелет.
        Equip->Mesh->SetVisibility(false, false);
        Equip->Mesh->SetHiddenInGame(true, false);
        Equip->Mesh->SetSimulatePhysics(false);
        // Коллизию не отключаем полностью: для варианта "броня с модами" используем Mesh как физику.
        Equip->Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    Equip->ApplyItemInstanceVisuals();
    if (bIsArmor && Equip->Mesh)
    {
        Equip->Mesh->SetVisibility(false, false);
        Equip->Mesh->SetHiddenInGame(true, false);
        Equip->Mesh->SetSimulatePhysics(false);
        // Коллизию для Mesh окончательно настраиваем ниже, в зависимости от наличия модов.
    }
    if (EqData && EqData->bIsModdable && EqData->InstalledMods.Num() > 0 && EqData->ModSideGrids.Num() > 0)
    {
        USceneComponent* MeshToAttach = (Equip->SkeletalMesh && Equip->SkeletalMesh->GetSkeletalMeshAsset()) ? (USceneComponent*)Equip->SkeletalMesh : (USceneComponent*)Equip->Mesh;
        if (MeshToAttach)
            AttachArmorModsToMesh(Equip, MeshToAttach, EqData);
    }
    if (UWeaponBaseItemData* WData = Cast<UWeaponBaseItemData>(EqData))
    {
        if (WData->InstalledWeaponMods.Num() > 0)
        {
            USceneComponent* MeshToAttach = (Equip->SkeletalMesh && Equip->SkeletalMesh->GetSkeletalMeshAsset()) ? (USceneComponent*)Equip->SkeletalMesh : (USceneComponent*)Equip->Mesh;
            if (MeshToAttach)
            {
                AttachWeaponModsToMesh(Equip, MeshToAttach, WData);
            }
        }
    }
    if (bIsArmor)
    {
        Equip->SetActorHiddenInGame(false);

        if (Equip->SkeletalMesh && Equip->SkeletalMesh->GetSkeletalMeshAsset())
        {
            // Всегда даём коллизию для визуала брони
            Equip->SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
            Equip->SkeletalMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
            Equip->SkeletalMesh->SetUseCCD(true);

            if (!bArmorWithMods && Equip->SkeletalMesh->GetPhysicsAsset())
            {
                // Обычная броня без модов – используем физику скелетного меша
                Equip->SkeletalMesh->SetSimulatePhysics(true);
                Equip->SkeletalMesh->SetEnableGravity(true);
                Equip->SkeletalMesh->AddImpulse(FVector(0.f, 0.f, 150.f), NAME_None, true);
            }
            else
            {
                // Для брони с модами отключаем рэгдолл, но не даём провалиться:
                // визуал – SkeletalMesh без симуляции, физика – через статический Mesh.
                Equip->SkeletalMesh->SetSimulatePhysics(false);
                Equip->SkeletalMesh->SetEnableGravity(false);

                if (Equip->Mesh)
                {
                    Equip->Mesh->SetVisibility(false, false);
                    Equip->Mesh->SetHiddenInGame(false, true); // невидимый рендер у корня, дочерний скелет не гасим
                    Equip->Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
                    Equip->Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
                    Equip->Mesh->SetSimulatePhysics(true);
                    Equip->Mesh->SetEnableGravity(true);
                    Equip->Mesh->SetUseCCD(true);
                    Equip->Mesh->AddImpulse(FVector(0.f, 0.f, 150.f), NAME_None, true);
                }
            }
        }
    }
    else
    {
        Equip->SetActorHiddenInGame(false);
        if (Equip->Mesh)
        {
            Equip->Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
            Equip->Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
            Equip->Mesh->SetSimulatePhysics(true);
            Equip->Mesh->SetEnableGravity(true);
            Equip->Mesh->SetUseCCD(true);
            Equip->Mesh->AddImpulse(FVector(0.f, 0.f, 150.f), NAME_None, true);
        }
        if (Equip->SkeletalMesh)
        {
            Equip->SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
            Equip->SkeletalMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
            Equip->SkeletalMesh->SetUseCCD(true);
            if (Equip->SkeletalMesh->GetPhysicsAsset())
            {
                Equip->SkeletalMesh->SetSimulatePhysics(true);
                Equip->SkeletalMesh->SetEnableGravity(true);
            }
        }
        if (EqData && EqData->EquipmentSlot == Vest && Equip->SkeletalMesh)
        {
            USkeletalMesh* ForcedMesh = nullptr;
            if (const UTacticalVestItemData* VestCDO = GetDefault<UTacticalVestItemData>())
                ForcedMesh = Cast<USkeletalMesh>(VestCDO->EquippedMesh);
            if (!ForcedMesh)
                ForcedMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Insurgent_2/Mesh/Separate_Parts/SK_ChestRigSmall.SK_ChestRigSmall"));
            if (ForcedMesh)
            {
                Equip->SkeletalMesh->SetSkeletalMesh(ForcedMesh);
                Equip->SkeletalMesh->SetVisibility(true, true);
                Equip->SkeletalMesh->SetHiddenInGame(false, true);
                Equip->SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
                Equip->SkeletalMesh->SetSimulatePhysics(true);
                Equip->SkeletalMesh->SetEnableGravity(true);
            }
            if (Equip->Mesh)
            {
                Equip->Mesh->SetVisibility(false, false);
                Equip->Mesh->SetHiddenInGame(true, false);
                Equip->Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Equip->Mesh->SetSimulatePhysics(false);
            }
        }
    }

    // Финально фиксируем единичный масштаб для любого дропа экипировки.
    ForceDroppedActorUnitScale(Equip);
    if (Equip->HasAuthority())
    {
        // До этого DetachInventoryItemForWorldActor уже зарегистрировал субобъект; ItemInstance на акторе выставлен выше.
        // Явно помечаем готовность и толкаем репликацию — иначе на клиенте долго/никогда не приходит TObjectPtr ItemInstance.
        Equip->MarkServerPickupReadyForClients();
        Equip->SyncItemInstanceReplication();
        Equip->ForceNetUpdate();
        Equip->AuthoritySetDropVisualSoftPathFromItem(ItemData);
    }
}

USceneComponent* UEquipmentComponent::CreateEquipmentMeshComponent(EEquipmentSlotType SlotType, UEquippableItemData* ItemData)
{
    if (!ItemData)
    {
        if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("❌ CreateEquipmentMeshComponent: ItemData is null"));
        return nullptr;
    }
    
    if (!ItemData->EquippedMesh)
    {
        if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, 
            FString::Printf(TEXT("❌ CreateEquipmentMeshComponent: EquippedMesh is null for %s"), *ItemData->DisplayName.ToString()));
        return nullptr;
    }
    
    // Проверяем, что меш валиден
    if (!IsValid(ItemData->EquippedMesh))
    {
        if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, 
            FString::Printf(TEXT("❌ CreateEquipmentMeshComponent: EquippedMesh is invalid for %s"), *ItemData->DisplayName.ToString()));
        return nullptr;
    }
    
    // Дополнительная проверка на существование меша
    if (!ItemData->EquippedMesh->IsValidLowLevel())
    {
        if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, 
            FString::Printf(TEXT("❌ CreateEquipmentMeshComponent: EquippedMesh is not valid low level for %s"), *ItemData->DisplayName.ToString()));
        return nullptr;
    }
    
    if (!CharacterMesh)
    {
        if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("❌ CreateEquipmentMeshComponent: CharacterMesh is null"));
        return nullptr;
    }
    
    if (!GetOwner())
    {
        if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("❌ CreateEquipmentMeshComponent: Owner is null"));
        return nullptr;
    }

    FName EquipAttachSocket = ItemData->AttachSocketName;
    if (ItemData->IsA(UWeaponBaseItemData::StaticClass()))
    {
        EquipAttachSocket = AWeaponBase::ResolveAttachSocketForItemData(ItemData);
    }
    
    // Создаем новый компонент меша
    FString ComponentName = FString::Printf(TEXT("EquipmentMesh_%d"), (int32)SlotType);
    USceneComponent* Created = nullptr;
    if (USkeletalMesh* Sk = Cast<USkeletalMesh>(ItemData->EquippedMesh))
    {
        USkeletalMeshComponent* SkComp = NewObject<USkeletalMeshComponent>(GetOwner(), FName(*ComponentName));
        if (!SkComp) return nullptr;
        SkComp->SetSkeletalMesh(Sk);
        Created = SkComp;
    }
    else if (UStaticMesh* St = Cast<UStaticMesh>(ItemData->EquippedMesh))
    {
        UStaticMeshComponent* StComp = NewObject<UStaticMeshComponent>(GetOwner(), FName(*ComponentName));
        if (!StComp) return nullptr;
        StComp->SetStaticMesh(St);
        Created = StComp;
    }
    else
    {
        return nullptr;
    }
    
    // Устанавливаем материал для лучшей видимости (только для скелетных)
    if (USkeletalMeshComponent* AsSk = Cast<USkeletalMeshComponent>(Created))
    {
        AsSk->SetMaterial(0, nullptr); // Используем материал по умолчанию
    }

    // Регистрируем компонент ПЕРЕД прикреплением
    Created->RegisterComponent();
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green, TEXT("🔧 Mesh component registered"));
    }
    
    // Прикрепляем к персонажу.
    // ВАЖНО: для Helmet используем ручное следование сокету, чтобы визуал работал даже если CharacterMesh скрыт (OwnerNoSee/Visibility).
    if (SlotType == Helmet)
    {
        USceneComponent* Root = GetOwner() ? GetOwner()->GetRootComponent() : nullptr;
        if (!Root)
        {
            Root = CharacterMesh;
        }

        // Чтобы сокеты считались, даже если меш скрыт
        CharacterMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

        // Ставим в правильное место в мире и аттачим к Root с KeepWorld
        FTransform SocketWorld = CharacterMesh->GetComponentTransform();
        const FName SocketName = (ItemData->AttachSocketName != NAME_None) ? ItemData->AttachSocketName : FName(TEXT("head"));
        if (CharacterMesh->DoesSocketExist(SocketName))
        {
            SocketWorld = CharacterMesh->GetSocketTransform(SocketName, RTS_World);
        }
        const FTransform DesiredWorld = ItemData->RelativeTransform * SocketWorld;
        Created->AttachToComponent(Root, FAttachmentTransformRules::KeepWorldTransform);
        Created->SetWorldTransform(DesiredWorld);

        BoneFollowBySlot.Add(SlotType, FBoneFollowEntry{SocketName, ItemData->RelativeTransform});
        SetComponentTickEnabled(true);

        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green,
                FString::Printf(TEXT("🧢 Helmet visual: root-attached + bone-follow socket=%s"), *SocketName.ToString()));
        }
    }
    else
    {
        FName SocketToUse = NAME_None;
        if (EquipAttachSocket != NAME_None && EquipAttachSocket != FName(TEXT("None"))
            && CharacterMesh->DoesSocketExist(EquipAttachSocket))
        {
            SocketToUse = EquipAttachSocket;
        }
        else if (SlotType == Holster && ItemData->IsA(UWeaponBaseItemData::StaticClass()))
        {
            SocketToUse = PickExistingSocket(CharacterMesh, {
                EquipAttachSocket,
                ItemData->AttachSocketName,
                FName(TEXT("thigh_r")),
                FName(TEXT("Thigh_R")),
                FName(TEXT("c_thigh_r")),
                FName(TEXT("RightUpLeg")),
                FName(TEXT("spine_03")),
            });
        }

        if (!SocketToUse.IsNone() && CharacterMesh->DoesSocketExist(SocketToUse))
        {
            Created->AttachToComponent(CharacterMesh,
                FAttachmentTransformRules::SnapToTargetNotIncludingScale,
                SocketToUse);
        }
        else
        {
            if (!EquipAttachSocket.IsNone() && EquipAttachSocket != FName(TEXT("None")))
            {
                UE_LOG(LogTemp, Warning, TEXT("CreateEquipmentMeshComponent: socket '%s' missing on '%s' (slot Holster). Weapon may be inside mesh — fix sockets on skeleton or item."),
                    *EquipAttachSocket.ToString(),
                    CharacterMesh->GetSkeletalMeshAsset() ? *GetNameSafe(CharacterMesh->GetSkeletalMeshAsset()) : TEXT("<none>"));
            }
            Created->AttachToComponent(CharacterMesh,
                FAttachmentTransformRules::SnapToTargetNotIncludingScale);
        }
    }
    
    // LeaderPose для экипировки: общий кейс (броня и т.д.). Для оружия (UWeaponBaseItemData) не используем —
    // иначе в FSkinnedMeshSceneProxyDynamicData подтягиваются BoneVisibilityStates лидера (тело персонажа).
    // У локального игрока тело часто с FP-скрытием костей / OwnerNoSee, и ствол «наследует» невидимость,
    // тогда как удалённые клиенты видят чужого персонажа без этого — отсюда «в своём окне нет, во втором есть».
    if (USkeletalMeshComponent* AsSk = Cast<USkeletalMeshComponent>(Created))
    {
        USkeletalMesh* SkeletalMeshForSkeleton = Cast<USkeletalMesh>(ItemData->EquippedMesh);
        if (SkeletalMeshForSkeleton && SkeletalMeshForSkeleton->GetSkeleton())
        {
            if (ItemData->IsA(UWeaponBaseItemData::StaticClass()))
            {
                AsSk->SetAnimationMode(EAnimationMode::AnimationSingleNode, true);
            }
            else
            {
                AsSk->SetLeaderPoseComponent(CharacterMesh);
            }
        }
    }
    
    // Применяем относительный трансформ
    if (USceneComponent* C = Created)
    {
        // Для Helmet мы уже выставили WorldTransform относительно сокета, а компонент может быть не на CharacterMesh.
        if (SlotType != Helmet)
        {
            C->SetRelativeTransform(ItemData->RelativeTransform);
        }
    }
    
    if (GEngine)
    {
        FTransform AppliedTransform = Created->GetRelativeTransform();
        GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Cyan, 
            FString::Printf(TEXT("🔧 Applied RelativeTransform: Loc(%.2f,%.2f,%.2f) Rot(%.2f,%.2f,%.2f) Scale(%.2f,%.2f,%.2f)"), 
                AppliedTransform.GetLocation().X, AppliedTransform.GetLocation().Y, AppliedTransform.GetLocation().Z,
                AppliedTransform.Rotator().Pitch, AppliedTransform.Rotator().Yaw, AppliedTransform.Rotator().Roll,
                AppliedTransform.GetScale3D().X, AppliedTransform.GetScale3D().Y, AppliedTransform.GetScale3D().Z));
    }
    
    // Отключаем коллизию для экипированного предмета
    if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(Created))
    {
        // Копируем флаги видимости, чтобы не попадать в "не видно вообще" из-за OwnerNoSee/OnlyOwnerSee на CharacterMesh
        if (CharacterMesh)
        {
            Prim->SetOnlyOwnerSee(CharacterMesh->bOnlyOwnerSee);
            Prim->SetOwnerNoSee(CharacterMesh->bOwnerNoSee);
        }
        // FP: тело часто с OwnerNoSee — иначе снаряжение на том же скелете тоже невидимо владельцу.
        Prim->SetOwnerNoSee(false);
        Prim->SetOnlyOwnerSee(false);
        Prim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Prim->SetVisibility(true, true);
        Prim->SetHiddenInGame(false, true);
        Prim->UpdateBounds();
        Prim->MarkRenderTransformDirty();
    }
    
    // Финальная диагностика
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green, 
            FString::Printf(TEXT("✅ Mesh component created successfully for slot %d"), (int32)SlotType));
        
        // Проверяем видимость
        if (Created && Created->IsVisible())
        {
            GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green, TEXT("✅ Mesh component is visible"));
        }
        else
        {
            GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("❌ Mesh component is not visible"));
        }
        
        // Дополнительная диагностика трансформа
        FTransform RelativeTransform = Created->GetRelativeTransform();
        FTransform WorldTransform = Created->GetComponentTransform();
        GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Cyan, 
            FString::Printf(TEXT("🔧 RelativeTransform: Location(%s), Rotation(%s), Scale(%s)"), 
                *RelativeTransform.GetLocation().ToString(),
                *RelativeTransform.GetRotation().Rotator().ToString(),
                *RelativeTransform.GetScale3D().ToString()));
        GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Cyan, 
            FString::Printf(TEXT("🌍 WorldTransform: Location(%s), Rotation(%s), Scale(%s)"), 
                *WorldTransform.GetLocation().ToString(),
                *WorldTransform.GetRotation().Rotator().ToString(),
                *WorldTransform.GetScale3D().ToString()));
    }
    
    UE_LOG(LogTemp, Log, TEXT("EquipmentComponent: Created mesh component for slot %d"), (int32)SlotType);
    
    return Created;
}

void UEquipmentComponent::RefreshArmorModAttachments(USceneComponent* ArmorMeshComponent, UEquippableItemData* ArmorItemData)
{
    if (!ArmorMeshComponent || !ArmorItemData) return;

    // Удаляем старые визуалы модов (дочерние компоненты с именем ArmorMod_*)
    TArray<USceneComponent*> Children = ArmorMeshComponent->GetAttachChildren();
    for (USceneComponent* Child : Children)
    {
        if (Child && Child->GetName().StartsWith(TEXT("ArmorMod_")))
            Child->DestroyComponent();
    }

    if (ArmorItemData->ModSideGrids.Num() == 0) return;

    for (int32 i = 0; i < ArmorItemData->InstalledMods.Num(); ++i)
    {
        const FInstalledArmorMod& Inst = ArmorItemData->InstalledMods[i];
        if (!Inst.ModItemData || Inst.SideIndex < 0 || Inst.SideIndex >= ArmorItemData->ModSideGrids.Num()) continue;

        UObject* ModMeshObj = Inst.ModItemData->WorldMesh;
        if (!ModMeshObj || !ModMeshObj->IsValidLowLevel()) continue;

        const FArmorModSideGrid& G = ArmorItemData->ModSideGrids[Inst.SideIndex];
        const FIntPoint Foot = UEquippableItemData::GetModFootprint(Inst.ModItemData);
        const int32 SizeX = FMath::Max(1, Foot.X);
        const int32 SizeY = FMath::Max(1, Foot.Y);
        const float GridCenterX = (Inst.CellX + SizeX * 0.5f) * ArmorModCellSize;
        const float GridCenterY = (Inst.CellY + SizeY * 0.5f) * ArmorModCellSize;
        const FVector GridCenterPos = G.Origin + GridCenterX * G.AxisRight + GridCenterY * G.AxisUp;
        const FVector GridNormal = FVector::CrossProduct(G.AxisRight, G.AxisUp).GetSafeNormal();

        // attachOnGrid=true: как раньше. attachOnGrid=false: пытаемся “прилипнуть” к поверхности через трассировку по компоненту.
        FTransform LocalTM;
        {
            FVector RightL = G.AxisRight.GetSafeNormal();
            FVector UpL = G.AxisUp.GetSafeNormal();
            FVector NormalL = GridNormal.GetSafeNormal();
            FVector PivotLocal = GridCenterPos;

            if (!G.bAttachOnGrid)
            {
                if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(ArmorMeshComponent))
                {
                    FScopedEnableQueryCollisionIfNone CollisionForTrace(Prim);
                    FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(ArmorModAttachTrace), true);
                    TraceParams.bTraceComplex = true;
                    TraceParams.bReturnPhysicalMaterial = false;

                    const float CS = ArmorModCellSize;
                    const float CellX0 = (float)Inst.CellX;
                    const float CellX1 = (float)(Inst.CellX + SizeX);
                    const float CellY0 = (float)Inst.CellY;
                    const float CellY1 = (float)(Inst.CellY + SizeY);

                    const FVector LocalP00 = G.Origin + CellX0 * CS * G.AxisRight + CellY0 * CS * G.AxisUp;
                    const FVector LocalP10 = G.Origin + CellX1 * CS * G.AxisRight + CellY0 * CS * G.AxisUp;
                    const FVector LocalP01 = G.Origin + CellX0 * CS * G.AxisRight + CellY1 * CS * G.AxisUp;
                    const FVector LocalP11 = G.Origin + CellX1 * CS * G.AxisRight + CellY1 * CS * G.AxisUp;

                    const FTransform MeshToWorld = Prim->GetComponentTransform();
                    const FVector WorldNormal = MeshToWorld.TransformVector(NormalL).GetSafeNormal();

                    auto TracePointToSurface = [&](const FVector& LocalPoint) -> FVector
                    {
                        const FVector WorldPoint = MeshToWorld.TransformPosition(LocalPoint);
                        FHitResult Hit;
                        const FVector Start = WorldPoint + WorldNormal * 10.f;
                        const FVector End = WorldPoint - WorldNormal * 30.f;
                        const bool bHit = Prim->LineTraceComponent(Hit, Start, End, TraceParams);
                        return bHit ? Hit.ImpactPoint : WorldPoint;
                    };

                    const FVector P00 = TracePointToSurface(LocalP00);
                    const FVector P10 = TracePointToSurface(LocalP10);
                    const FVector P01 = TracePointToSurface(LocalP01);
                    const FVector P11 = TracePointToSurface(LocalP11);

                    FVector RightW = (P10 - P00).GetSafeNormal();
                    FVector UpW = (P01 - P00).GetSafeNormal();
                    FVector NormalW = FVector::CrossProduct(RightW, UpW).GetSafeNormal();
                    if (!RightW.IsNearlyZero() && !UpW.IsNearlyZero() && !NormalW.IsNearlyZero())
                    {
                        if (FVector::DotProduct(NormalW, WorldNormal) < 0.f) NormalW *= -1.f;
                        // World -> Local basis
                        const FQuat MeshWorldRot = MeshToWorld.GetRotation();
                        RightL = MeshWorldRot.Inverse().RotateVector(RightW).GetSafeNormal();
                        UpL = MeshWorldRot.Inverse().RotateVector(UpW).GetSafeNormal();
                        NormalL = MeshWorldRot.Inverse().RotateVector(NormalW).GetSafeNormal();

                        const FVector CenterW = (P00 + P10 + P01 + P11) * 0.25f;
                        PivotLocal = MeshToWorld.InverseTransformPosition(CenterW);
                    }
                }
            }

            if (const UEquipModBaseItemData* ModData = Cast<UEquipModBaseItemData>(Inst.ModItemData))
            {
                if (!ModData->AttachmentGridOrigin.IsNearlyZero())
                {
                    const FVector OriginOffset = ModData->AttachmentGridOrigin.X * RightL + ModData->AttachmentGridOrigin.Y * UpL + ModData->AttachmentGridOrigin.Z * NormalL;
                    PivotLocal = PivotLocal - OriginOffset;
                }
            }

            FMatrix RotMat(RightL, UpL, NormalL, FVector::ZeroVector);
            const FRotator LocalRot = RotMat.Rotator();
            LocalTM = FTransform(LocalRot, PivotLocal, FVector(1.f, 1.f, 1.f));
        }

        USceneComponent* ModComp = nullptr;
        if (USkeletalMesh* Sk = Cast<USkeletalMesh>(ModMeshObj))
        {
            USkeletalMeshComponent* SkComp = NewObject<USkeletalMeshComponent>(GetOwner(), FName(*FString::Printf(TEXT("ArmorMod_%d"), i)));
            if (SkComp) { SkComp->SetSkeletalMesh(Sk); ModComp = SkComp; }
        }
        else if (UStaticMesh* St = Cast<UStaticMesh>(ModMeshObj))
        {
            UStaticMeshComponent* StComp = NewObject<UStaticMeshComponent>(GetOwner(), FName(*FString::Printf(TEXT("ArmorMod_%d"), i)));
            if (StComp) { StComp->SetStaticMesh(St); ModComp = StComp; }
        }
        if (!ModComp) continue;

        ModComp->RegisterComponent();
        ModComp->AttachToComponent(ArmorMeshComponent, FAttachmentTransformRules::KeepRelativeTransform);
        ModComp->SetRelativeTransform(LocalTM);
        if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(ModComp))
        {
            Prim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Prim->SetVisibility(true, true);
            Prim->SetHiddenInGame(false, true);
        }
    }
}

void UEquipmentComponent::AttachArmorModsToMesh(AActor* Owner, USceneComponent* ArmorMeshComponent, UEquippableItemData* ArmorItemData)
{
    if (!Owner || !ArmorMeshComponent || !ArmorItemData || ArmorItemData->ModSideGrids.Num() == 0) return;
    if (!ArmorItemData->bIsModdable || ArmorItemData->InstalledMods.Num() == 0) return;

    TArray<USceneComponent*> Children = ArmorMeshComponent->GetAttachChildren();
    for (USceneComponent* Child : Children)
        if (Child && Child->GetName().StartsWith(TEXT("ArmorMod_")))
            Child->DestroyComponent();

    for (int32 i = 0; i < ArmorItemData->InstalledMods.Num(); ++i)
    {
        const FInstalledArmorMod& Inst = ArmorItemData->InstalledMods[i];
        if (!Inst.ModItemData || Inst.SideIndex < 0 || Inst.SideIndex >= ArmorItemData->ModSideGrids.Num()) continue;

        UObject* ModMeshObj = Inst.ModItemData->WorldMesh;
        if (!ModMeshObj || !ModMeshObj->IsValidLowLevel()) continue;

        const FArmorModSideGrid& G = ArmorItemData->ModSideGrids[Inst.SideIndex];
        const FIntPoint Foot = UEquippableItemData::GetModFootprint(Inst.ModItemData);
        const int32 SizeX = FMath::Max(1, Foot.X);
        const int32 SizeY = FMath::Max(1, Foot.Y);
        const float GridCenterX = (Inst.CellX + SizeX * 0.5f) * ArmorModCellSize;
        const float GridCenterY = (Inst.CellY + SizeY * 0.5f) * ArmorModCellSize;
        const FVector GridCenterPos = G.Origin + GridCenterX * G.AxisRight + GridCenterY * G.AxisUp;
        const FVector GridNormal = FVector::CrossProduct(G.AxisRight, G.AxisUp).GetSafeNormal();

        FTransform LocalTM;
        {
            FVector RightL = G.AxisRight.GetSafeNormal();
            FVector UpL = G.AxisUp.GetSafeNormal();
            FVector NormalL = GridNormal.GetSafeNormal();
            FVector PivotLocal = GridCenterPos;

            if (!G.bAttachOnGrid)
            {
                if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(ArmorMeshComponent))
                {
                    FScopedEnableQueryCollisionIfNone CollisionForTrace(Prim);
                    FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(ArmorModAttachTrace), true);
                    TraceParams.bTraceComplex = true;
                    TraceParams.bReturnPhysicalMaterial = false;

                    const float CS = ArmorModCellSize;
                    const float CellX0 = (float)Inst.CellX;
                    const float CellX1 = (float)(Inst.CellX + SizeX);
                    const float CellY0 = (float)Inst.CellY;
                    const float CellY1 = (float)(Inst.CellY + SizeY);

                    const FVector LocalP00 = G.Origin + CellX0 * CS * G.AxisRight + CellY0 * CS * G.AxisUp;
                    const FVector LocalP10 = G.Origin + CellX1 * CS * G.AxisRight + CellY0 * CS * G.AxisUp;
                    const FVector LocalP01 = G.Origin + CellX0 * CS * G.AxisRight + CellY1 * CS * G.AxisUp;
                    const FVector LocalP11 = G.Origin + CellX1 * CS * G.AxisRight + CellY1 * CS * G.AxisUp;

                    const FTransform MeshToWorld = Prim->GetComponentTransform();
                    const FVector WorldNormal = MeshToWorld.TransformVector(NormalL).GetSafeNormal();

                    auto TracePointToSurface = [&](const FVector& LocalPoint) -> FVector
                    {
                        const FVector WorldPoint = MeshToWorld.TransformPosition(LocalPoint);
                        FHitResult Hit;
                        const FVector Start = WorldPoint + WorldNormal * 10.f;
                        const FVector End = WorldPoint - WorldNormal * 30.f;
                        const bool bHit = Prim->LineTraceComponent(Hit, Start, End, TraceParams);
                        return bHit ? Hit.ImpactPoint : WorldPoint;
                    };

                    const FVector P00 = TracePointToSurface(LocalP00);
                    const FVector P10 = TracePointToSurface(LocalP10);
                    const FVector P01 = TracePointToSurface(LocalP01);
                    const FVector P11 = TracePointToSurface(LocalP11);

                    FVector RightW = (P10 - P00).GetSafeNormal();
                    FVector UpW = (P01 - P00).GetSafeNormal();
                    FVector NormalW = FVector::CrossProduct(RightW, UpW).GetSafeNormal();
                    if (!RightW.IsNearlyZero() && !UpW.IsNearlyZero() && !NormalW.IsNearlyZero())
                    {
                        if (FVector::DotProduct(NormalW, WorldNormal) < 0.f) NormalW *= -1.f;
                        const FQuat MeshWorldRot = MeshToWorld.GetRotation();
                        RightL = MeshWorldRot.Inverse().RotateVector(RightW).GetSafeNormal();
                        UpL = MeshWorldRot.Inverse().RotateVector(UpW).GetSafeNormal();
                        NormalL = MeshWorldRot.Inverse().RotateVector(NormalW).GetSafeNormal();
                        const FVector CenterW = (P00 + P10 + P01 + P11) * 0.25f;
                        PivotLocal = MeshToWorld.InverseTransformPosition(CenterW);
                    }
                }
            }

            if (const UEquipModBaseItemData* ModData = Cast<UEquipModBaseItemData>(Inst.ModItemData))
            {
                if (!ModData->AttachmentGridOrigin.IsNearlyZero())
                {
                    const FVector OriginOffset = ModData->AttachmentGridOrigin.X * RightL + ModData->AttachmentGridOrigin.Y * UpL + ModData->AttachmentGridOrigin.Z * NormalL;
                    PivotLocal = PivotLocal - OriginOffset;
                }
            }

            FMatrix RotMat(RightL, UpL, NormalL, FVector::ZeroVector);
            const FRotator LocalRot = RotMat.Rotator();
            LocalTM = FTransform(LocalRot, PivotLocal, FVector(1.f, 1.f, 1.f));
        }

        USceneComponent* ModComp = nullptr;
        if (USkeletalMesh* Sk = Cast<USkeletalMesh>(ModMeshObj))
        {
            USkeletalMeshComponent* SkComp = NewObject<USkeletalMeshComponent>(Owner, FName(*FString::Printf(TEXT("ArmorMod_%d"), i)));
            if (SkComp) { SkComp->SetSkeletalMesh(Sk); ModComp = SkComp; }
        }
        else if (UStaticMesh* St = Cast<UStaticMesh>(ModMeshObj))
        {
            UStaticMeshComponent* StComp = NewObject<UStaticMeshComponent>(Owner, FName(*FString::Printf(TEXT("ArmorMod_%d"), i)));
            if (StComp) { StComp->SetStaticMesh(St); ModComp = StComp; }
        }
        if (!ModComp) continue;

        ModComp->SetupAttachment(ArmorMeshComponent);
        ModComp->SetRelativeTransform(LocalTM);
        ModComp->RegisterComponent();
        if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(ModComp))
        {
            // В дропе (мир) мод должен блокировать статические поверхности (стены/пол),
            // иначе визуальная геометрия клипает через коллизию основного корпуса.
            //
            // Но чтобы не получить "взрыв" скорости из-за самопроникновения с физическим корпусом
            // (часто это WorldDynamic / PhysicsBody), игнорируем WorldDynamic.
            Prim->SetSimulatePhysics(false);
            Prim->SetEnableGravity(false);
            Prim->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
            Prim->SetCollisionResponseToAllChannels(ECR_Ignore);
            Prim->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
            Prim->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Ignore);
            Prim->SetVisibility(true, true);
            Prim->SetHiddenInGame(false, true);
        }
    }
}

void UEquipmentComponent::AttachWeaponModsToMesh(AActor* Owner, USceneComponent* WeaponMeshComponent, UWeaponBaseItemData* WeaponItemData)
{
	if (!Owner || !WeaponMeshComponent || !WeaponItemData)
	{
		return;
	}

	TArray<USceneComponent*> Children = WeaponMeshComponent->GetAttachChildren();
	for (USceneComponent* Child : Children)
	{
		if (Child && Child->GetName().StartsWith(TEXT("WeaponMod_")))
		{
			Child->DestroyComponent();
		}
	}

	if (WeaponItemData->InstalledWeaponMods.Num() == 0)
	{
		return;
	}

	for (int32 i = 0; i < WeaponItemData->InstalledWeaponMods.Num(); ++i)
	{
		const FInstalledWeaponMod& Inst = WeaponItemData->InstalledWeaponMods[i];
		if (!Inst.ModItemData || Inst.SocketName.IsNone())
		{
			continue;
		}
		const UWpnModBaseItemData* WM = Cast<UWpnModBaseItemData>(Inst.ModItemData);
		UObject* ModMeshObj = ResolveWpnModWorldMesh(Inst.ModItemData);
		if (!ModMeshObj || !ModMeshObj->IsValidLowLevel())
		{
			continue;
		}

		USceneComponent* ModComp = nullptr;
		if (USkeletalMesh* Sk = Cast<USkeletalMesh>(ModMeshObj))
		{
			if (USkeletalMeshComponent* SkComp = NewObject<USkeletalMeshComponent>(Owner, FName(*FString::Printf(TEXT("WeaponMod_%d"), i))))
			{
				SkComp->SetSkeletalMesh(Sk);
				FreezeWeaponModSkeletalPose(SkComp);
				ModComp = SkComp;
			}
		}
		else if (UStaticMesh* St = Cast<UStaticMesh>(ModMeshObj))
		{
			if (UStaticMeshComponent* StComp = NewObject<UStaticMeshComponent>(Owner, FName(*FString::Printf(TEXT("WeaponMod_%d"), i))))
			{
				StComp->SetStaticMesh(St);
				ModComp = StComp;
			}
		}
		if (!ModComp)
		{
			continue;
		}

		ModComp->RegisterComponent();
		const FVector Offset = WM ? WM->ModSocketVisualOffset : FVector::ZeroVector;
		ModComp->AttachToComponent(WeaponMeshComponent, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Inst.SocketName);
		ModComp->SetRelativeLocation(Offset);
		if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(ModComp))
		{
			Prim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			// Дочерние компоненты созданы после меша оружия — копируем видимость с оружия (как в CreateEquipmentMeshComponent для самого ствола).
			if (UPrimitiveComponent* WpnPrim = Cast<UPrimitiveComponent>(WeaponMeshComponent))
			{
				Prim->SetVisibility(WpnPrim->GetVisibleFlag(), true);
				Prim->SetHiddenInGame(WpnPrim->bHiddenInGame, true);
			}
			else
			{
				Prim->SetVisibility(true, true);
				Prim->SetHiddenInGame(false, true);
			}
			Prim->SetOwnerNoSee(false);
			Prim->SetOnlyOwnerSee(false);
		}
	}
}

void UEquipmentComponent::RemoveEquipmentMeshComponent(EEquipmentSlotType SlotType)
{
    AActor* Owner = GetOwner();
    if (!Owner) return;

    // Сначала уничтожаем все компоненты с визуалами модов (ArmorMod_*) на владельце — и дочерние к мешу, и «забытые» на персонаже
    TArray<UActorComponent*> AllComps;
    Owner->GetComponents(AllComps);
    TArray<UActorComponent*> ToDestroy;
    for (UActorComponent* Comp : AllComps)
    {
        if (Comp && Comp->GetName().StartsWith(TEXT("ArmorMod_")))
            ToDestroy.Add(Comp);
    }
    for (UActorComponent* Comp : ToDestroy)
    {
        if (IsValid(Comp))
            Comp->DestroyComponent();
    }

    if (USceneComponent** MeshCompPtr = EquipmentMeshComponents.Find(SlotType))
    {
        USceneComponent* MeshComp = *MeshCompPtr;
        if (MeshComp)
        {
            // Дочерние к мешу (на случай если не попали в обход по владельцу)
            TArray<USceneComponent*> Children = MeshComp->GetAttachChildren();
            for (USceneComponent* Child : Children)
            {
                if (Child && IsValid(Child) && Child->GetName().StartsWith(TEXT("ArmorMod_")))
                    Child->DestroyComponent();
            }
            MeshComp->DestroyComponent();
        }
    }

    BoneFollowBySlot.Remove(SlotType);
    if (BoneFollowBySlot.Num() == 0)
    {
        SetComponentTickEnabled(false);
    }
}

void UEquipmentComponent::SyncFromInventoryEquipmentSlots(UInventoryComponent* Inv)
{
    if (!Inv)
    {
        return;
    }
    static const EEquipmentSlotType SlotOrder[] = {
        Helmet, Vest, Belt, Backpack, PrimaryWeapon, SecondaryWeapon, Melee, Armor, WeaponBack, Holster
    };
    for (EEquipmentSlotType Slot : SlotOrder)
    {
        UEquippableItemData* Want = Inv->GetEquippedItem(Slot);
        UEquippableItemData* Have = GetEquippedItem(Slot);
        if (Want == Have)
        {
            continue;
        }

		// Hot-swap: when owning client rebuilds visual stubs (e.g. weapon mods change),
		// pointers differ but the equipped visual mesh should NOT be destroyed/recreated.
		// If the slot already has a mesh component, keep it and just swap the ItemData pointer.
		if (Have && Want)
		{
			USceneComponent* const* MeshPtr = EquipmentMeshComponents.Find(Slot);
			USceneComponent* MeshComp = MeshPtr ? *MeshPtr : nullptr;
			const bool bCanHotSwap =
				MeshComp &&
				Have->IsA(Want->GetClass()) &&
				((Want->EquippedMesh != nullptr) || (Have->EquippedMesh != nullptr));

			if (bCanHotSwap)
			{
				// Preserve mesh reference if new stub didn't resolve it on this frame.
				if (!Want->EquippedMesh && Have->EquippedMesh)
				{
					Want->EquippedMesh = Have->EquippedMesh;
				}

				Have->bIsEquipped = false;
				Want->bIsEquipped = true;
				EquippedItems.Add(Slot, Want);

				// Refresh mod attachments for moddable equipment.
				if (Want->bIsModdable)
				{
					RefreshEquippedItemMods(Slot);
				}
				continue;
			}
		}

        if (Have)
        {
            UnequipItem(Slot, false);
        }
        if (Want)
        {
            Want->bIsEquipped = false;
            EquipItem(Want);
        }
    }
}

void UEquipmentComponent::ApplyWeaponCarryVisual(EEquipmentSlotType SlotType, EWeaponCarryState State)
{
	if (SlotType == Helmet)
	{
		return;
	}
	USceneComponent** MeshPtr = EquipmentMeshComponents.Find(SlotType);
	if (!MeshPtr || !*MeshPtr)
	{
		return;
	}
	UEquippableItemData* ItemData = GetEquippedItem(SlotType);
	if (!ItemData || !ItemData->IsA(UWeaponBaseItemData::StaticClass()))
	{
		return;
	}
	if (!CharacterMesh)
	{
		return;
	}
	UWeaponBaseItemData* const WpnData = Cast<UWeaponBaseItemData>(ItemData);
	const FName Requested = AWeaponBase::GetAttachSocketForCarryState(ItemData, State);

	FName SocketName = NAME_None;
	if (!Requested.IsNone() && Requested != FName(TEXT("None")) && CharacterMesh->DoesSocketExist(Requested))
	{
		SocketName = Requested;
	}
	else if (SlotType == Holster)
	{
		if (State == EWeaponCarryState::InHands)
		{
			SocketName = PickExistingSocket(CharacterMesh, {
				Requested,
				WpnData ? WpnData->AttachInHandSocketName : NAME_None,
				FName(TEXT("hand_r")),
				FName(TEXT("Hand_r")),
				FName(TEXT("GunSocket")),
				FName(TEXT("weapon_r")),
				FName(TEXT("WeaponSocket")),
			});
		}
		else
		{
			SocketName = PickExistingSocket(CharacterMesh, {
				Requested,
				ItemData->AttachSocketName,
				FName(TEXT("thigh_r")),
				FName(TEXT("Thigh_R")),
				FName(TEXT("c_thigh_r")),
				FName(TEXT("RightUpLeg")),
				FName(TEXT("spine_03")),
			});
		}
	}
	else
	{
		SocketName = PickExistingSocket(CharacterMesh, { Requested });
	}

	USceneComponent* MeshComp = *MeshPtr;
	if (!SocketName.IsNone() && CharacterMesh->DoesSocketExist(SocketName))
	{
		MeshComp->AttachToComponent(CharacterMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, SocketName);
	}
	else
	{
		if (!Requested.IsNone() && Requested != FName(TEXT("None")))
		{
			UE_LOG(LogTemp, Warning, TEXT("ApplyWeaponCarryVisual: socket '%s' not found on character mesh '%s' (slot=%d carry=%d). Set sockets on weapon/item data or skeleton."),
				*Requested.ToString(),
				CharacterMesh->GetSkeletalMeshAsset() ? *GetNameSafe(CharacterMesh->GetSkeletalMeshAsset()) : TEXT("<none>"),
				(int32)SlotType,
				(int32)State);
		}
		MeshComp->AttachToComponent(CharacterMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	}
	MeshComp->SetRelativeTransform(ItemData->RelativeTransform);
	if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(MeshComp))
	{
		Prim->SetHiddenInGame(false);
		Prim->SetVisibility(true, true);
		Prim->SetOnlyOwnerSee(false);
		Prim->SetOwnerNoSee(false);
		Prim->UpdateBounds();
		Prim->MarkRenderTransformDirty();
	}
}
