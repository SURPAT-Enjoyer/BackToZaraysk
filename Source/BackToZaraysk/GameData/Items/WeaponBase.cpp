#include "WeaponBase.h"
#include "EquipmentBase.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"

namespace
{
	bool IsMeaningfulAttachSocketName(FName Socket)
	{
		return !Socket.IsNone() && Socket != FName(TEXT("None"));
	}

	void SyncWeaponItemDataAttachInHand(UEquippableItemData* Eq, const AEquipmentBase* OptionalActor)
	{
		UWeaponBaseItemData* WData = Cast<UWeaponBaseItemData>(Eq);
		if (!WData)
		{
			return;
		}
		const AWeaponBase* WSrc = OptionalActor ? Cast<AWeaponBase>(OptionalActor) : nullptr;
		if (!WSrc && Eq->PickupActorClass && Eq->PickupActorClass->IsChildOf(AWeaponBase::StaticClass()))
		{
			WSrc = Cast<AWeaponBase>(Eq->PickupActorClass->GetDefaultObject());
		}
		if (WSrc)
		{
			WData->AttachInHandSocketName = WSrc->AttachInHandSocketName;
		}
	}
}

AWeaponBase::AWeaponBase()
{
	UpdateWeaponPickupMeshFromComponents();

	ItemClass = UWeaponBaseItemData::StaticClass();

	bIsModdable = true;
	bModsFront = true;
	bModsFrontAttachOnGrid = true;
	ModsFrontMaxGridSize = FIntPoint(2, 2);
}

FName AWeaponBase::GetDefaultAttachSocketForWeaponSlot(EEquipmentSlotType Slot)
{
	switch (Slot)
	{
	case PrimaryWeapon:
		return FName(TEXT("spine_02"));
	case WeaponBack:
		return FName(TEXT("spine_03"));
	case Holster:
		return FName(TEXT("thigh_r"));
	case Melee:
		return FName(TEXT("spine_02"));
	default:
		return FName(TEXT("spine_02"));
	}
}

FName AWeaponBase::GetEffectiveEquipSocketName() const
{
	if (IsMeaningfulAttachSocketName(AttachIdleSocketName))
	{
		return AttachIdleSocketName;
	}
	if (IsMeaningfulAttachSocketName(AttachSocketName))
	{
		return AttachSocketName;
	}
	return NAME_None;
}

FName AWeaponBase::ResolveAttachSocketForItemData(const UEquippableItemData* Eq)
{
	if (!Eq)
	{
		return NAME_None;
	}
	if (Eq->PickupActorClass && Eq->PickupActorClass->IsChildOf(AWeaponBase::StaticClass()))
	{
		const AWeaponBase* const WeaponCDO = Cast<AWeaponBase>(Eq->PickupActorClass->GetDefaultObject());
		if (WeaponCDO)
		{
			if (IsMeaningfulAttachSocketName(WeaponCDO->AttachIdleSocketName))
			{
				return WeaponCDO->AttachIdleSocketName;
			}
			if (IsMeaningfulAttachSocketName(WeaponCDO->AttachSocketName))
			{
				return WeaponCDO->AttachSocketName;
			}
		}
	}
	if (IsMeaningfulAttachSocketName(Eq->AttachSocketName))
	{
		return Eq->AttachSocketName;
	}
	return GetDefaultAttachSocketForWeaponSlot((EEquipmentSlotType)Eq->EquipmentSlot);
}

FName AWeaponBase::GetAttachSocketForCarryState(const UEquippableItemData* ItemData, EWeaponCarryState State)
{
	if (!ItemData)
	{
		return NAME_None;
	}
	const UWeaponBaseItemData* const W = Cast<const UWeaponBaseItemData>(ItemData);
	if (!W)
	{
		return ItemData->AttachSocketName;
	}
	if (State == EWeaponCarryState::InHands)
	{
		if (IsMeaningfulAttachSocketName(W->AttachInHandSocketName))
		{
			return W->AttachInHandSocketName;
		}
		// Не подставлять ResolveAttachSocketForItemData (кобура/idle): иначе при пустом Attach In Hand
		// оружие остаётся на бедре, а AnimBP уже переключается на пистолетную позу.
		// UEquipmentComponent::ApplyWeaponCarryVisual подберёт hand_r / WeaponSocket и т.д.
		return NAME_None;
	}
	return ResolveAttachSocketForItemData(ItemData);
}

void AWeaponBase::ApplyWeaponSlotToEquippableData(UEquippableItemData* Eq, EEquipmentSlotType Slot,
	const AEquipmentBase* OptionalAttachFromActor)
{
	if (!Eq)
	{
		return;
	}
	Eq->EquipmentSlot = Slot;

	bool bUsedActorSocket = false;
	if (OptionalAttachFromActor)
	{
		FName ActorSocket = NAME_None;
		if (const AWeaponBase* W = Cast<AWeaponBase>(OptionalAttachFromActor))
		{
			ActorSocket = W->GetEffectiveEquipSocketName();
		}
		else
		{
			ActorSocket = OptionalAttachFromActor->AttachSocketName;
		}
		if (IsMeaningfulAttachSocketName(ActorSocket))
		{
			Eq->AttachSocketName = ActorSocket;
			bUsedActorSocket = true;
		}
	}
	if (!bUsedActorSocket)
	{
		Eq->AttachSocketName = ResolveAttachSocketForItemData(Eq);
	}

	SyncWeaponItemDataAttachInHand(Eq, OptionalAttachFromActor);

	FVector Loc = Eq->RelativeTransform.GetLocation();
	FRotator Rot = Eq->RelativeTransform.Rotator();
	Eq->RelativeTransform = FTransform(Rot, Loc, FVector(1.f, 1.f, 1.f));
}

void AWeaponBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// Старые BP могли задавать только AttachSocketName (AEquipmentBase) — переносим в Attach Idle Socket Name.
	if (!IsMeaningfulAttachSocketName(AttachIdleSocketName) && IsMeaningfulAttachSocketName(AttachSocketName))
	{
		AttachIdleSocketName = AttachSocketName;
	}
	UpdateWeaponPickupMeshFromComponents();
	ApplyEditorOverridesToItemInstance();
	ApplyInventoryIconOverride();
	RebuildModSideGrids();
}

void AWeaponBase::BeginPlay()
{
	Super::BeginPlay();

	bool bCreatedItemInstanceHere = false;
	if (!ItemInstance && ItemClass && HasAuthority())
	{
		if (UInventoryItemData* NewData = NewObject<UInventoryItemData>(this, ItemClass))
		{
			ItemInstance = NewData;
			bCreatedItemInstanceHere = true;
		}
	}

	ApplyEditorOverridesToItemInstance();

	if (UEquippableItemData* Eq = Cast<UEquippableItemData>(ItemInstance))
	{
		if (bCreatedItemInstanceHere && SkeletalMesh && SkeletalMesh->GetSkeletalMeshAsset())
		{
			Eq->EquippedMesh = SkeletalMesh->GetSkeletalMeshAsset();
		}
		else if (!Eq->EquippedMesh && Mesh && Mesh->GetStaticMesh())
		{
			Eq->EquippedMesh = Mesh->GetStaticMesh();
		}
	}

	ApplyInventoryIconOverride();

	if (ItemInstance)
	{
		ApplyItemInstanceVisuals();
	}

	SyncItemInstanceReplication();
}

void AWeaponBase::UpdateWeaponPickupMeshFromComponents()
{
	if (!Mesh || !SkeletalMesh)
	{
		return;
	}

	// Скелет без Physics Asset в мире не симулируется нормально — если на Mesh задан Static, используем его для пикапа.
	if (USkeletalMesh* SkelAsset = SkeletalMesh->GetSkeletalMeshAsset())
	{
		const bool bSkelCanSim = SkelAsset->GetPhysicsAsset() != nullptr;
		if (bSkelCanSim)
		{
			ApplyResolvedMeshAssetForWorldPickup(SkelAsset);
			return;
		}
		if (UStaticMesh* St = Mesh->GetStaticMesh())
		{
			Mesh->SetRelativeScale3D(FVector(1.f, 1.f, 1.f));
			ApplyResolvedMeshAssetForWorldPickup(St);
			return;
		}
		UE_LOG(LogTemp, Warning, TEXT("%s: Skeletal mesh has no Physics Asset and Static Mesh is empty — add Physics Asset or a static mesh for world pickup."), *GetName());
		ApplyResolvedMeshAssetForWorldPickup(SkelAsset);
		return;
	}

	if (Mesh->GetStaticMesh())
	{
		SkeletalMesh->SetVisibility(false, true);
		SkeletalMesh->SetHiddenInGame(true, true);
		SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetRelativeScale3D(FVector(1.f, 1.f, 1.f));
		Mesh->SetVisibility(true, true);
		Mesh->SetHiddenInGame(false, true);
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		return;
	}

	if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
	{
		Mesh->SetStaticMesh(Cube);
	}
	Mesh->SetRelativeScale3D(FVector(1.f, 1.f, 1.f));
	Mesh->SetVisibility(true, true);
	Mesh->SetHiddenInGame(false, true);
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	SkeletalMesh->SetVisibility(false, true);
	SkeletalMesh->SetHiddenInGame(true, true);
	SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AWeaponBase::ApplyInventoryIconOverride()
{
	if (!ItemInstance)
	{
		return;
	}
	if (InventoryIconTexture && InventoryIconTexture->IsValidLowLevel())
	{
		ItemInstance->Icon = InventoryIconTexture;
	}
	else
	{
		ItemInstance->Icon = nullptr;
	}
}

void AWeaponBase::SyncActorDefaultsToItemInstance_Impl()
{
	ApplyEditorOverridesToItemInstance();
}

void AWeaponBase::ApplyEditorOverridesToItemInstance()
{
	if (!ItemInstance)
	{
		return;
	}

	ItemInstance->SizeInCellsX = FMath::Max(1, InventorySizeX);
	ItemInstance->SizeInCellsY = FMath::Max(1, InventorySizeY);
	ItemInstance->WeightKg = FMath::Max(0.01f, WeightKg);
	ApplyInventoryIconOverride();

	if (UEquippableItemData* Eq = Cast<UEquippableItemData>(ItemInstance))
	{
		EEquipmentSlotType Slot = (EEquipmentSlotType)Eq->EquipmentSlot;
		if (Slot != PrimaryWeapon && Slot != WeaponBack && Slot != Holster && Slot != Melee)
		{
			Slot = PrimaryWeapon;
			Eq->EquipmentSlot = Slot;
		}
		AWeaponBase::ApplyWeaponSlotToEquippableData(Eq, Slot, this);

		Eq->bIsModdable = bIsModdable;
		Eq->ModSideGrids = ModSideGrids;
		if (UWeaponBaseItemData* WData = Cast<UWeaponBaseItemData>(Eq))
		{
			WData->ModSocketsHiddenFromModWindow = ModSocketsHiddenFromModWindow;
			WData->WeaponInventoryBaseCellsX = FMath::Max(1, InventorySizeX);
			WData->WeaponInventoryBaseCellsY = FMath::Max(1, InventorySizeY);
			WData->WeaponBaseWeightKg = FMath::Max(0.01f, WeightKg);
			WData->Solidity = FMath::Max(0.f, Solidity);
			WData->RecomputeInventoryCellsWithWeaponMods();
		}
		Eq->bHasAdditionalStorage = false;
		Eq->AdditionalGridSize = FIntPoint(0, 0);
		Eq->AdditionalGrids.Reset();
		Eq->AdditionalGridOffsets.Reset();

		// If EquippedMesh is unset OR left as the default fallback cube, prefer the actual weapon mesh from the pickup CDO.
		UStaticMesh* const Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		const bool bIsFallbackCube = (Cube && Eq->EquippedMesh == Cube);
		if (!Eq->EquippedMesh || bIsFallbackCube)
		{
			if (SkeletalMesh && SkeletalMesh->GetSkeletalMeshAsset())
			{
				Eq->EquippedMesh = SkeletalMesh->GetSkeletalMeshAsset();
			}
			else if (Mesh && Mesh->GetStaticMesh())
			{
				Eq->EquippedMesh = Mesh->GetStaticMesh();
			}
			else if (Cube)
			{
				Eq->EquippedMesh = Cube;
			}
		}
	}
}
