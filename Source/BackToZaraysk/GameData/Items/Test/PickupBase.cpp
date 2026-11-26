#include "PickupBase.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "BackToZaraysk/Characters/Controllers/BTZPlayerController.h"
#include "BackToZaraysk/GameData/Items/EquipmentBase.h"
#include "BackToZaraysk/Components/EquipmentComponent.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "BackToZaraysk/Inventory/PickupReplicationUtils.h"
#include "BackToZaraysk/Save/BTZWorldStateSubsystem.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/WorldSettings.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/UObjectGlobals.h"

APickupBase::APickupBase()
{
	bReplicates = true;
	// ItemInstance (UInventoryItemData) is replicated as a registered subobject.
	bReplicateUsingRegisteredSubObjectList = true;
	// Явная 30+ Гц синхронизация через AuthoritativeSnapshot; стандартная репликация движения отключена, чтобы не дублировать и не спорить с сервером.
	SetReplicateMovement(false);
	SetNetDormancy(DORM_Never);
	SetNetUpdateFrequency(PickupNetSyncHz);
	SetMinNetUpdateFrequency(PickupNetSyncHz);
	NetPriority = 3.f;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Mesh->SetSimulatePhysics(true);
	Mesh->SetEnableGravity(true);
}

void APickupBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APickupBase, ItemClass);
	DOREPLIFETIME(APickupBase, ItemInstance);
	DOREPLIFETIME(APickupBase, PickupDisplayName);
	DOREPLIFETIME(APickupBase, PickupDescription);
	DOREPLIFETIME(APickupBase, DropVisualSoftPath);
	DOREPLIFETIME(APickupBase, AuthoritativeSnapshot);
	DOREPLIFETIME(APickupBase, bPickupReadyForClients);
}

UPrimitiveComponent* APickupBase::GetPickupPhysicsSyncComponent() const
{
	return Mesh;
}

FVector APickupBase::GetWorldInteractionLocation() const
{
	if (const UPrimitiveComponent* Prim = GetPickupPhysicsSyncComponent())
	{
		return Prim->GetComponentLocation();
	}
	return GetActorLocation();
}

void APickupBase::ApplyWorldPickupPhysicsToComponent(UPrimitiveComponent* Prim, const bool bSimulatePhysics) const
{
	if (!Prim)
	{
		return;
	}

	Prim->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Prim->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	if (HasAuthority())
	{
		const bool bShouldSimulate = bSimulatePhysics && bEnablePhysics;
		if (bShouldSimulate)
		{
			Prim->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			Prim->SetUseCCD(true);
			Prim->SetMaxDepenetrationVelocity(NAME_None, 400.f);
			Prim->SetEnableGravity(true);
			Prim->SetSimulatePhysics(true);
		}
		else
		{
			Prim->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Prim->SetSimulatePhysics(false);
			Prim->SetEnableGravity(false);
		}
	}
	else
	{
		Prim->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Prim->SetSimulatePhysics(false);
		Prim->SetEnableGravity(false);
	}
}

void APickupBase::UpdateLastValidPhysicsLocation(const FVector& WorldLocation)
{
	if (!HasAuthority())
	{
		return;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const AWorldSettings* Settings = World->GetWorldSettings();
	const float KillZ = Settings ? Settings->KillZ : -10000.f;
	if (WorldLocation.Z > KillZ + 100.f)
	{
		LastValidPhysicsLocation = WorldLocation;
		bHasLastValidPhysicsLocation = true;
	}
}

void APickupBase::FellOutOfWorld(const UDamageType& DmgType)
{
	if (HasAuthority() && bHasLastValidPhysicsLocation)
	{
		if (UPrimitiveComponent* Phys = GetPickupPhysicsSyncComponent())
		{
			Phys->SetWorldLocation(LastValidPhysicsLocation, false, nullptr, ETeleportType::TeleportPhysics);
			Phys->SetPhysicsLinearVelocity(FVector::ZeroVector);
			Phys->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
			ForceNetUpdate();
			return;
		}
	}

	Super::FellOutOfWorld(DmgType);
}

float APickupBase::GetPickupWeightKg() const
{
	if (ItemInstance)
	{
		return ItemInstance->WeightKg;
	}
	return 1.0f;
}

void APickupBase::ApplyPickupMassFromWeightKg()
{
	if (!HasAuthority())
	{
		return;
	}
	UPrimitiveComponent* const Prim = GetPickupPhysicsSyncComponent();
	if (!Prim)
	{
		return;
	}
	const float W = GetPickupWeightKg();
	if (W > KINDA_SMALL_NUMBER)
	{
		Prim->SetMassOverrideInKg(NAME_None, W, true);
	}
	else
	{
		Prim->SetMassOverrideInKg(NAME_None, 0.0f, false);
	}
}

void APickupBase::ApplyRemotePhysicsReplicationPolicy()
{
	if (HasAuthority())
	{
		return;
	}
	if (Mesh)
	{
		Mesh->SetSimulatePhysics(false);
		Mesh->SetEnableGravity(false);
	}
}

void APickupBase::PostNetInit()
{
	Super::PostNetInit();
	if (HasAuthority())
	{
		SyncItemInstanceReplication();
	}
	if (!HasAuthority())
	{
		ApplyReplicatedDropVisualPath();
	}
	ApplyPickupReadyVisibility();
}

void APickupBase::MarkServerPickupReadyForClients()
{
	if (!HasAuthority() || !IsValid(this))
	{
		return;
	}
	if (bPickupReadyForClients)
	{
		return;
	}
	bPickupReadyForClients = true;
	ApplyPickupReadyVisibility();
	ForceNetUpdate();
}

void APickupBase::EnsureServerItemInstanceAndSyncReplication()
{
	if (!HasAuthority() || !IsValid(this))
	{
		return;
	}
	if (!ItemClass)
	{
		return;
	}
	if (!ItemInstance)
	{
		ItemInstance = NewObject<UInventoryItemData>(this, ItemClass);
		OnServerItemInstanceLazyCreated();
	}
	if (ItemInstance && LastNetSyncedItemInstance.Get() == ItemInstance)
	{
		RemoveReplicatedSubObject(ItemInstance);
		LastNetSyncedItemInstance.Reset();
	}
	SyncItemInstanceReplication();
	ForceNetUpdate();
}

void APickupBase::OnRep_PickupReadyForClients()
{
	ApplyReplicatedDropVisualPath();
	ApplyPickupReadyVisibility();
}

bool APickupBase::ShouldShowPickupVisuals() const
{
	if (bPickupReadyForClients)
	{
		return true;
	}
	// Клиент: ItemInstance часто реплицируется раньше bPickupReadyForClients; иначе ApplyPickupReadyVisibility
	// оставляет SkeletalMesh скрытым (см. EquipmentBase), хотя взаимодействие уже возможно.
	if (!HasAuthority() && ItemInstance)
	{
		return true;
	}
	if (!HasAuthority() && !DropVisualSoftPath.IsNull())
	{
		return true;
	}
	return false;
}

void APickupBase::ApplyPickupReadyVisibility()
{
	const bool bShow = ShouldShowPickupVisuals();
	SetActorHiddenInGame(!bShow);
	SetActorEnableCollision(bShow);

	if (UPrimitiveComponent* Phys = GetPickupPhysicsSyncComponent())
	{
		Phys->SetVisibility(bShow, true);
		if (!bShow)
		{
			Phys->SetSimulatePhysics(false);
			Phys->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		else
		{
			ApplyWorldPickupPhysicsToComponent(Phys, bEnablePhysics);
		}
	}

	if (Mesh && Mesh != GetPickupPhysicsSyncComponent())
	{
		Mesh->SetVisibility(bShow, true);
		if (!bShow)
		{
			Mesh->SetSimulatePhysics(false);
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}

	ApplyPickupMassFromWeightKg();
	ApplyRemotePhysicsReplicationPolicy();
}

void APickupBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (ItemInstance)
	{
		ApplyPickupInfoToItemInstance();
	}
}

#if WITH_EDITOR
void APickupBase::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	if (ItemInstance)
	{
		ApplyPickupInfoToItemInstance();
	}
}
#endif

void APickupBase::ApplyPickupInfoToItemInstance(UInventoryItemData* TargetItem)
{
	if (WasItemInstanceInjectedFromInventory())
	{
		return;
	}

	UInventoryItemData* const Inst = TargetItem ? TargetItem : ItemInstance.Get();
	if (!Inst)
	{
		return;
	}

	if (!PickupDisplayName.IsEmpty())
	{
		Inst->DisplayName = PickupDisplayName;
	}
	Inst->ItemDescription = PickupDescription;
}

void APickupBase::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		if (UBTZWorldStateSubsystem* WorldState = GetWorld() ? GetWorld()->GetSubsystem<UBTZWorldStateSubsystem>() : nullptr)
		{
			if (WorldState->ShouldDestroyLevelPickup(this))
			{
				Destroy();
				return;
			}
		}

		UpdateLastValidPhysicsLocation(GetWorldInteractionLocation());
	}
	ApplyPickupReadyVisibility();
	SyncItemInstanceReplication();

	if (!HasAuthority() && GetWorld())
	{
		// RepNotify/порядок репликации: путь и флаги могут прийти после первого ApplyPickupReadyVisibility.
		GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (!IsValid(this))
			{
				return;
			}
			ApplyReplicatedDropVisualPath();
			ApplyPickupReadyVisibility();
		}));
	}

	if (GetWorld())
	{
		// После BeginPlay наследников: ItemInstance создан и заполнен полями актора.
		GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (IsValid(this))
			{
				ApplyPickupInfoToItemInstance();
			}
		}));
	}

	if (HasAuthority() && GetWorld())
	{
		GetWorld()->GetTimerManager().SetTimer(
			AuthSnapshotTimerHandle,
			this,
			&APickupBase::ServerPushAuthoritativeSnapshot,
			PickupNetSyncIntervalSeconds,
			true);

		// После полного BeginPlay наследников (тот же кадр): ItemInstance и Sync на сервере готовы.
		GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (IsValid(this) && HasAuthority())
			{
				MarkServerPickupReadyForClients();
			}
		}));
	}
}

void APickupBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(AuthSnapshotTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void APickupBase::ServerPushAuthoritativeSnapshot()
{
	if (!HasAuthority() || !IsValid(this))
	{
		return;
	}

	FPickupAuthoritativeSnapshot NewSnap;
	NewSnap.Sequence = AuthoritativeSnapshot.Sequence + 1;

	if (UPrimitiveComponent* Phys = GetPickupPhysicsSyncComponent())
	{
		NewSnap.Location = Phys->GetComponentLocation();
		NewSnap.Rotation = Phys->GetComponentRotation();
		if (Phys->IsSimulatingPhysics())
		{
			// Защита от редких "катапульт" из-за депенетрации/коллизий на спавне (особенно у предметов с модами).
			// Капим скорость, чтобы клиент не получил гигантское ускорение по снапшоту.
			static constexpr float MaxLin = 5000.f;    // cm/s
			static constexpr float MaxAng = 7200.f;    // deg/s
			const FVector Lin = Phys->GetPhysicsLinearVelocity().GetClampedToMaxSize(MaxLin);
			const FVector Ang = Phys->GetPhysicsAngularVelocityInDegrees().GetClampedToMaxSize(MaxAng);
			NewSnap.LinearVelocityCmPerSec = Lin;
			NewSnap.AngularVelocityDegPerSec = Ang;
		}
	}
	else
	{
		NewSnap.Location = GetActorLocation();
		NewSnap.Rotation = GetActorRotation();
	}

	UpdateLastValidPhysicsLocation(NewSnap.Location);

	if (AEquipmentBase* Eq = Cast<AEquipmentBase>(this))
	{
		NewSnap.bEquipped = Eq->bIsEquipped;
	}

	if (ItemInstance)
	{
		NewSnap.StorageContentVersion = PickupReplicationUtils::ComputeStorageContentVersion(ItemInstance);
		NewSnap.ItemInstanceServerKey = PickupReplicationUtils::ComputeServerItemInstanceId(ItemInstance);
	}

	AuthoritativeSnapshot = NewSnap;
	ForceNetUpdate();
}

void APickupBase::OnRep_AuthoritativeSnapshot()
{
	if (HasAuthority())
	{
		return;
	}
	ApplyAuthoritativeSnapshotFromNet(AuthoritativeSnapshot);
}

void APickupBase::ApplyAuthoritativeSnapshotFromNet(const FPickupAuthoritativeSnapshot& Snap)
{
	if (Snap.Sequence == 0)
	{
		return;
	}
	if (Snap.Sequence <= ClientLastAppliedSnapshotSequence)
	{
		return;
	}
	ClientLastAppliedSnapshotSequence = Snap.Sequence;

	if (UPrimitiveComponent* Phys = GetPickupPhysicsSyncComponent())
	{
		const ETeleportType Tele = ETeleportType::TeleportPhysics;
		Phys->SetWorldLocationAndRotation(FVector(Snap.Location), Snap.Rotation, false, nullptr, Tele);
		if (Phys->IsSimulatingPhysics())
		{
			Phys->SetPhysicsLinearVelocity(FVector(Snap.LinearVelocityCmPerSec));
			Phys->SetPhysicsAngularVelocityInDegrees(FVector(Snap.AngularVelocityDegPerSec));
		}
	}
	else
	{
		SetActorLocationAndRotation(FVector(Snap.Location), Snap.Rotation, false, nullptr, ETeleportType::TeleportPhysics);
	}

	const bool bStorageChanged = (Snap.StorageContentVersion != ClientLastStorageContentVersion);
	ClientLastStorageContentVersion = Snap.StorageContentVersion;

	if (bStorageChanged && ItemInstance)
	{
		ApplyItemInstanceVisuals();
	}
}

void APickupBase::SyncItemInstanceReplication()
{
	if (!HasAuthority())
	{
		return;
	}
	if (!ItemInstance)
	{
		LastNetSyncedItemInstance.Reset();
		return;
	}

	UInventoryItemData* const Inst = ItemInstance;
	if (LastNetSyncedItemInstance.Get() == Inst)
	{
		// Субобъект уже зарегистрирован (например DetachInventoryItemForWorldActor + NoteServerRegisteredItemInstance),
		// но TObjectPtr ItemInstance на акторе мог задаться после ForceNetUpdate — толкаем снова.
		ForceNetUpdate();
		return;
	}
	if (LastNetSyncedItemInstance.IsValid())
	{
		RemoveReplicatedSubObject(LastNetSyncedItemInstance.Get());
		LastNetSyncedItemInstance.Reset();
	}

	if (Inst->GetOuter() != this)
	{
		const FName UniqueName = MakeUniqueObjectName(this, Inst->GetClass(), TEXT("ItemInstance"));
		Inst->Rename(*UniqueName.ToString(), this, REN_DoNotDirty | REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
	}

	AddReplicatedSubObject(Inst);
	LastNetSyncedItemInstance = Inst;
	ForceNetUpdate();
	ServerPushAuthoritativeSnapshot();
}

void APickupBase::NoteServerRegisteredItemInstance(UInventoryItemData* Inst)
{
	if (!HasAuthority() || !Inst)
	{
		return;
	}
	LastNetSyncedItemInstance = Inst;
	bItemInstanceInjectedFromInventory = true;
	AuthorityEnsureRuntimeDropId();
}

void APickupBase::AuthorityEnsureRuntimeDropId()
{
	if (!HasAuthority())
	{
		return;
	}
	if (!RuntimeDropId.IsValid())
	{
		RuntimeDropId = FGuid::NewGuid();
	}
}

void APickupBase::AuthoritySetRuntimeDropId(const FGuid& Id)
{
	if (!HasAuthority())
	{
		return;
	}
	RuntimeDropId = Id;
}

void APickupBase::AuthorityRestoreRuntimeDropFromSave(const FGuid& DropId, UInventoryItemData* Item)
{
	if (!HasAuthority() || !DropId.IsValid() || !Item)
	{
		return;
	}

	RuntimeDropId = DropId;
	bItemInstanceInjectedFromInventory = true;
	Item->Rename(nullptr, this);
	ItemClass = Item->GetClass();
	ItemInstance = Item;
	NoteServerRegisteredItemInstance(Item);

	if (AEquipmentBase* Equip = Cast<AEquipmentBase>(this))
	{
		UEquipmentComponent::SetupDroppedEquipmentVisual(Equip, Item);
	}
	else
	{
		ApplyItemInstanceVisuals();
	}

	MarkServerPickupReadyForClients();
	SyncItemInstanceReplication();
	AuthoritySetDropVisualSoftPathFromItem(Item);
	if (UPrimitiveComponent* Prim = GetPickupPhysicsSyncComponent())
	{
		ApplyWorldPickupPhysicsToComponent(Prim, false);
		Prim->SetSimulatePhysics(false);
		Prim->SetEnableGravity(false);
	}
	SetActorEnableCollision(true);
	ForceNetUpdate();
}

void APickupBase::OnRep_ItemClass()
{
	if (ItemInstance)
	{
		ApplyItemInstanceVisuals();
	}
}

void APickupBase::OnRep_ItemInstance()
{
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(ClientReapplyVisualsHandle);
	}
	if (!ItemInstance)
	{
		return;
	}
	ApplyItemInstanceVisuals();
	ApplyReplicatedDropVisualPath();
	if (!HasAuthority())
	{
		ApplyPickupReadyVisibility();
	}
	if (!HasAuthority() && GetWorld())
	{
		FTimerManager& TM = GetWorld()->GetTimerManager();
		TM.SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (IsValid(this) && ItemInstance)
			{
				ApplyItemInstanceVisuals();
				ApplyReplicatedDropVisualPath();
			}
		}));
		TM.SetTimer(ClientReapplyVisualsHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (IsValid(this) && ItemInstance)
			{
				ApplyItemInstanceVisuals();
				ApplyReplicatedDropVisualPath();
			}
		}), 0.15f, false);
	}

	// Client_OpenWorldPickupStorage часто приходит в том же кадре, что и RPC с сервера, а TObjectPtr ItemInstance
	// реплицируется чуть позже — сразу после прихода указателя дооткрываем отложенное хранилище.
	if (!HasAuthority() && ItemInstance && GetWorld())
	{
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(It->Get()))
			{
				PC->TryCompleteDeferredOpenStorageForPickup(this);
			}
		}
	}
}

void APickupBase::AuthoritySetDropVisualSoftPathFromItem(UInventoryItemData* ItemData)
{
	if (!HasAuthority() || !ItemData)
	{
		return;
	}
	auto PathFromObject = [](UObject* Obj) -> FSoftObjectPath
	{
		if (!Obj || !Obj->IsValidLowLevel())
		{
			return FSoftObjectPath();
		}
		return FSoftObjectPath::GetOrCreateIDForObject(Obj);
	};
	FSoftObjectPath Path;
	if (UEquippableItemData* Eq = Cast<UEquippableItemData>(ItemData))
	{
		Path = PathFromObject(Eq->EquippedMesh);
	}
	if (Path.IsNull())
	{
		Path = PathFromObject(ItemData->WorldMesh);
	}
	if (Path.IsNull() && ItemData->GetClass()->IsChildOf(UEquippableItemData::StaticClass()))
	{
		if (const UEquippableItemData* EqCDO = GetDefault<UEquippableItemData>(ItemData->GetClass()))
		{
			Path = PathFromObject(EqCDO->EquippedMesh);
		}
	}
	if (Path.IsNull())
	{
		if (const UInventoryItemData* InvCDO = GetDefault<UInventoryItemData>(ItemData->GetClass()))
		{
			Path = PathFromObject(InvCDO->WorldMesh);
		}
	}
	if (!Path.IsNull())
	{
		DropVisualSoftPath = Path;
		ForceNetUpdate();
	}
}

void APickupBase::ApplyReplicatedDropVisualPath()
{
	if (HasAuthority() || DropVisualSoftPath.IsNull())
	{
		return;
	}
	UObject* Obj = DropVisualSoftPath.ResolveObject();
	if (!Obj)
	{
		Obj = DropVisualSoftPath.TryLoad();
	}
	if (!Obj || !Obj->IsValidLowLevel())
	{
		return;
	}
	if (AEquipmentBase* Equip = Cast<AEquipmentBase>(this))
	{
		Equip->ApplyResolvedMeshAssetForWorldPickup(Obj);
	}
	else
	{
		ApplyItemInstanceVisuals();
	}
}

void APickupBase::OnRep_DropVisualSoftPath()
{
	ApplyReplicatedDropVisualPath();
	if (!HasAuthority())
	{
		ApplyPickupReadyVisibility();
	}
}

void APickupBase::ApplyItemInstanceVisuals()
{
}

void APickupBase::SyncActorDefaultsToItemInstance(UInventoryItemData* TargetItem)
{
	if (!TargetItem)
	{
		return;
	}
	UInventoryItemData* const SavedInstance = ItemInstance;
	ItemInstance = TargetItem;
	SyncActorDefaultsToItemInstance_Impl();
	ItemInstance = SavedInstance;
}

void APickupBase::SyncActorDefaultsToItemInstance_Impl()
{
	ApplyPickupInfoToItemInstance(ItemInstance);
}
