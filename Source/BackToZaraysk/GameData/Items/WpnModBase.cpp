#include "WpnModBase.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"
#include "BackToZaraysk/GameData/Items/AmmoBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"

AWpnModBase::AWpnModBase()
{
	ItemClass = UWpnModBaseItemData::StaticClass();
}

void AWpnModBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWpnModBase, AvailableSocketNames);
	DOREPLIFETIME(AWpnModBase, AdditionalGridsLeft);
	DOREPLIFETIME(AWpnModBase, AdditionalGridsRight);
	DOREPLIFETIME(AWpnModBase, AdditionalGridsTop);
	DOREPLIFETIME(AWpnModBase, AdditionalGridsBottom);
	DOREPLIFETIME(AWpnModBase, ModSocketVisualOffset);
	DOREPLIFETIME(AWpnModBase, AddMaxRange);
	DOREPLIFETIME(AWpnModBase, AddSightingRange);
	DOREPLIFETIME(AWpnModBase, AddEffectiveRange);
	DOREPLIFETIME(AWpnModBase, AddHeat);
	DOREPLIFETIME(AWpnModBase, AddJamChance);
	DOREPLIFETIME(AWpnModBase, AddWearoutFactor);
	DOREPLIFETIME(AWpnModBase, AddWearoutChance);
}

AWpnModMuzzleDeviceBase::AWpnModMuzzleDeviceBase()
{
	ItemClass = UWpnModMuzzleDeviceBaseItemData::StaticClass();
}

void AWpnModMuzzleDeviceBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWpnModMuzzleDeviceBase, Caliber);
	DOREPLIFETIME(AWpnModMuzzleDeviceBase, Suppression);
	DOREPLIFETIME(AWpnModMuzzleDeviceBase, AddAccuracyMoa);
	DOREPLIFETIME(AWpnModMuzzleDeviceBase, AddErgonomics);
	DOREPLIFETIME(AWpnModMuzzleDeviceBase, AddRecoilVertical);
	DOREPLIFETIME(AWpnModMuzzleDeviceBase, AddRecoilHorizontal);
	DOREPLIFETIME(AWpnModMuzzleDeviceBase, AddRapidity);
	DOREPLIFETIME(AWpnModMuzzleDeviceBase, AddMuzzleVelocity);
	DOREPLIFETIME(AWpnModMuzzleDeviceBase, AddSolidity);
	DOREPLIFETIME(AWpnModMuzzleDeviceBase, AddRange);
}

AWpnModMagBase::AWpnModMagBase()
{
	ItemClass = UWpnModMagBaseItemData::StaticClass();
}

void AWpnModMagBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWpnModMagBase, Caliber);
	DOREPLIFETIME(AWpnModMagBase, AddErgonomics);
	DOREPLIFETIME(AWpnModMagBase, AddSolidity);
	DOREPLIFETIME(AWpnModMagBase, AddJamRate);
	DOREPLIFETIME(AWpnModMagBase, AmmoCapacity);
	DOREPLIFETIME(AWpnModMagBase, LoadSpeed);
	DOREPLIFETIME(AWpnModMagBase, CurrentCapacity);
	DOREPLIFETIME(AWpnModMagBase, bIsEmpty);
}

void AWpnModMagBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// NOTE: for placed actors in-editor, ItemInstance can be null until play.
	// Still want instance CurrentCapacity edits to immediately update visuals + inventory icon override.
	NormalizeMagazineStateAndApplyOverrides();

	if (bIsEmpty)
	{
		return;
	}

	if (NotEmptyIcon)
	{
		InventoryIconTexture = NotEmptyIcon;
	}

	if (!NotEmptyMesh)
	{
		return;
	}

	if (USkeletalMesh* SK = Cast<USkeletalMesh>(NotEmptyMesh))
	{
		if (SkeletalMesh)
		{
			SkeletalMesh->SetSkeletalMesh(SK);
			SkeletalMesh->SetVisibility(true);
		}
		if (Mesh)
		{
			Mesh->SetStaticMesh(nullptr);
			Mesh->SetVisibility(false);
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mesh->SetSimulatePhysics(false);
		}
	}
	else if (UStaticMesh* SM = Cast<UStaticMesh>(NotEmptyMesh))
	{
		if (Mesh)
		{
			Mesh->SetStaticMesh(SM);
			Mesh->SetVisibility(true);
		}
		if (SkeletalMesh)
		{
			SkeletalMesh->SetSkeletalMesh(nullptr);
			SkeletalMesh->SetVisibility(false);
			SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			SkeletalMesh->SetSimulatePhysics(false);
		}
	}

	ApplyPickupReadyVisibility();
}

void AWpnModBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (ItemInstance)
	{
		ApplyEditorOverridesToItemInstance();
	}
}

void AWpnModBase::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		// ItemBase уже создаёт ItemInstance из ItemClass (в т.ч. Blueprint ItemData). Здесь только:
		// — если ItemClass не задан: создать экземпляр данных мода;
		// — если тип не наследует UWpnModBaseItemData: заменить, используя ItemClass при возможности.
		UClass* const WpnDataClass = UWpnModBaseItemData::StaticClass();
		auto CreateWpnItemData = [&]() -> UInventoryItemData*
		{
			if (ItemClass && ItemClass->IsChildOf(WpnDataClass))
			{
				return NewObject<UInventoryItemData>(this, ItemClass);
			}
			return NewObject<UWpnModBaseItemData>(this, WpnDataClass);
		};

		if (!ItemInstance)
		{
			ItemInstance = CreateWpnItemData();
		}
		else if (!ItemInstance->IsA(WpnDataClass))
		{
			UInventoryItemData* const Old = ItemInstance;
			if (UInventoryItemData* const NewData = CreateWpnItemData())
			{
				NewData->DisplayName = Old->DisplayName;
				NewData->Icon = Old->Icon;
				NewData->WeightKg = Old->WeightKg;
				NewData->SizeInCellsX = Old->SizeInCellsX;
				NewData->SizeInCellsY = Old->SizeInCellsY;
				NewData->bRotatable = Old->bRotatable;
				ItemInstance = NewData;
			}
		}
	}
	if (ItemInstance)
	{
		ApplyEditorOverridesToItemInstance();
	}
	SyncItemInstanceReplication();
}

void AWpnModBase::ApplyItemInstanceVisuals()
{
	if (ItemInstance)
	{
		ApplyEditorOverridesToItemInstance();
	}
	Super::ApplyItemInstanceVisuals();
}

#if WITH_EDITOR
void AWpnModBase::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	if (ItemInstance)
	{
		ApplyEditorOverridesToItemInstance();
	}
}
#endif

void AWpnModBase::SyncWpnModPropertiesToItemInstance()
{
	ApplyEditorOverridesToItemInstance();
}

void AWpnModBase::SyncActorDefaultsToItemInstance_Impl()
{
	Super::SyncActorDefaultsToItemInstance_Impl();
	ApplyEditorOverridesToItemInstance();
}

void AWpnModMuzzleDeviceBase::SyncActorDefaultsToItemInstance_Impl()
{
	Super::SyncActorDefaultsToItemInstance_Impl();
	ApplyEditorOverridesToItemInstance();
}

void AWpnModMagBase::SyncActorDefaultsToItemInstance_Impl()
{
	Super::SyncActorDefaultsToItemInstance_Impl();
	ApplyEditorOverridesToItemInstance();
}

void AWpnModBase::ApplyEditorOverridesToItemInstance()
{
	if (!ItemInstance)
	{
		return;
	}
	UWpnModBaseItemData* D = Cast<UWpnModBaseItemData>(ItemInstance);
	if (!D)
	{
		return;
	}
	D->AvailableSocketNames = AvailableSocketNames;
	D->AdditionalGridsLeft = FMath::Max(0, AdditionalGridsLeft);
	D->AdditionalGridsRight = FMath::Max(0, AdditionalGridsRight);
	D->AdditionalGridsTop = FMath::Max(0, AdditionalGridsTop);
	D->AdditionalGridsBottom = FMath::Max(0, AdditionalGridsBottom);
	D->ModSocketVisualOffset = ModSocketVisualOffset;
	D->AddMaxRange = AddMaxRange;
	D->AddSightingRange = AddSightingRange;
	D->AddEffectiveRange = AddEffectiveRange;
	D->AddHeat = AddHeat;
	D->AddJamChance = AddJamChance;
	D->AddWearoutFactor = AddWearoutFactor;
	D->AddWearoutChance = AddWearoutChance;
}

void AWpnModMuzzleDeviceBase::ApplyEditorOverridesToItemInstance()
{
	Super::ApplyEditorOverridesToItemInstance();

	UWpnModMuzzleDeviceBaseItemData* D = Cast<UWpnModMuzzleDeviceBaseItemData>(ItemInstance);
	if (!D)
	{
		return;
	}
	D->Caliber = Caliber;
	D->Suppression = FMath::Max(0.f, Suppression);
	D->AddAccuracyMoa = AddAccuracyMoa;
	D->AddErgonomics = AddErgonomics;
	D->AddRecoilVertical = AddRecoilVertical;
	D->AddRecoilHorizontal = AddRecoilHorizontal;
	D->AddRapidity = AddRapidity;
	D->AddMuzzleVelocity = AddMuzzleVelocity;
	D->AddSolidity = AddSolidity;
	D->AddRange = AddRange;
}

void AWpnModMagBase::ApplyEditorOverridesToItemInstance()
{
	Super::ApplyEditorOverridesToItemInstance();

	UWpnModMagBaseItemData* D = Cast<UWpnModMagBaseItemData>(ItemInstance);
	if (!D)
	{
		return;
	}
	D->Caliber = Caliber;
	D->AddErgonomics = AddErgonomics;
	D->AddSolidity = AddSolidity;
	D->AddJamRate = FMath::Max(0.f, AddJamRate);
	D->AmmoCapacity = FMath::Max(0, AmmoCapacity);
	D->LoadSpeed = FMath::Max(0.001f, LoadSpeed);

	// IMPORTANT:
	// When a magazine is dropped, InventoryComponent moves an existing runtime ItemInstance onto the world actor
	// and then calls ApplyItemInstanceVisuals(). In that case we must NOT overwrite runtime CurrentCapacity
	// with this actor's default CurrentCapacity (often 0), otherwise ammo "disappears" on drop/pickup.
	if (const APickupBase* PB = Cast<APickupBase>(this))
	{
		if (PB->WasItemInstanceInjectedFromInventory())
		{
			CurrentCapacity = D->CurrentCapacity;
			NormalizeMagazineStateAndApplyOverrides();
			// Magazines should be rotatable in inventory.
			D->bRotatable = true;
			return;
		}
	}

	NormalizeMagazineStateAndApplyOverrides();

	// Editor / placed-actor override path: actor properties drive the item instance.
	D->CurrentCapacity = CurrentCapacity;

	// If this magazine is preloaded in the level (CurrentCapacity > 0), make sure the ItemInstance
	// knows what ammo type is inside; otherwise unloading can't materialize ammo stacks.
	if (D->CurrentCapacity > 0)
	{
		// Prefer using a concrete pickup actor class (AAmmoBase BP) as source of truth for visuals/stackability.
		if (DefaultLoadedAmmoPickupActorClass)
		{
			const AAmmoBase* AmmoPickupCDO = Cast<AAmmoBase>(DefaultLoadedAmmoPickupActorClass->GetDefaultObject());
			if (AmmoPickupCDO)
			{
				// Use the same ItemData class that this pickup would create, but ALSO copy all runtime ammo
				// modifiers from the pickup actor defaults (it can override ammo stats even if ItemClass is AmmoBase).
				if (AmmoPickupCDO->ItemClass && AmmoPickupCDO->ItemClass->IsChildOf(UAmmoBaseItemData::StaticClass()))
				{
					D->LoadedAmmoItemDataClassPath = FSoftClassPath(AmmoPickupCDO->ItemClass);

					UAmmoBaseItemData* TempAmmo =
						NewObject<UAmmoBaseItemData>(GetTransientPackage(), AmmoPickupCDO->ItemClass);
					if (TempAmmo)
					{
						// SyncActorDefaultsToItemInstance is non-const because it temporarily swaps ItemInstance on the actor.
						// It's safe here: we operate on the pickup CDO only to copy its configured defaults into TempAmmo.
						AAmmoBase* AmmoPickupCDOMutable = const_cast<AAmmoBase*>(AmmoPickupCDO);
						AmmoPickupCDOMutable->SyncActorDefaultsToItemInstance(TempAmmo);

						D->LoadedAmmoMaxStack = FMath::Max(1, TempAmmo->MaxStack);
						D->LoadedAmmoIcon = TempAmmo->Icon;
						D->LoadedAmmoWorldMesh = TempAmmo->WorldMesh;
						D->LoadedAmmoAuthoritativePickupActorClass = TempAmmo->AuthoritativePickupActorClass
							? TempAmmo->AuthoritativePickupActorClass
							: DefaultLoadedAmmoPickupActorClass;

						// Ammo runtime properties snapshot.
						D->LoadedAmmo_AddRecoil = TempAmmo->AddRecoil;
						D->LoadedAmmo_AddAccuracy = TempAmmo->AddAccuracy;
						D->LoadedAmmo_AddRapidity = TempAmmo->AddRapidity;
						D->LoadedAmmo_MuzzleVelocity = TempAmmo->MuzzleVelocity;
						D->LoadedAmmo_AddHeat = TempAmmo->AddHeat;
						D->LoadedAmmo_WearoutFactor = TempAmmo->WearoutFactor;
						D->LoadedAmmo_WearoutChance = TempAmmo->WearoutChance;
						D->LoadedAmmo_JamChance = TempAmmo->JamChance;
						D->LoadedAmmo_RicochetChance = TempAmmo->RicochetChance;
						D->LoadedAmmo_RicochetMinAngleDeg = TempAmmo->RicochetMinAngleDeg;
						D->LoadedAmmo_RicochetMaxAngleDeg = TempAmmo->RicochetMaxAngleDeg;
						D->LoadedAmmo_RicochetEnergyLoss = TempAmmo->RicochetEnergyLoss;
						D->LoadedAmmo_DamageHuman = TempAmmo->DamageHuman;
						D->LoadedAmmo_WeightKg = TempAmmo->WeightKg;
						D->LoadedAmmo_BulletDiameterMm = TempAmmo->BulletDiameterMm;
						D->LoadedAmmo_BulletLengthMm = TempAmmo->BulletLengthMm;
						D->LoadedAmmo_MagnusCoef = TempAmmo->MagnusCoef;
						D->LoadedAmmo_BallisticModel = TempAmmo->BallisticModel;
						D->LoadedAmmo_BallisticCoefficient = TempAmmo->BallisticCoefficient;
						D->LoadedAmmo_PenetrationMmRHA = TempAmmo->PenetrationMmRHA;
						D->LoadedAmmo_PenetrationEnergyLossPerCm = TempAmmo->PenetrationEnergyLossPerCm;
					}
				}
			}
		}

		if (!D->LoadedAmmoItemDataClassPath.IsValid())
		{
			UClass* AmmoDataClass = nullptr;
			if (!DefaultLoadedAmmoItemDataClass.IsNull())
			{
				AmmoDataClass = DefaultLoadedAmmoItemDataClass.LoadSynchronous();
			}
			if (!AmmoDataClass || !AmmoDataClass->IsChildOf(UAmmoBaseItemData::StaticClass()))
			{
				AmmoDataClass = UAmmoBaseItemData::StaticClass();
			}
			D->LoadedAmmoItemDataClassPath = FSoftClassPath(AmmoDataClass);
		}

		// Populate missing ammo metadata for proper stacking/visuals on unload.
		// If DefaultLoadedAmmoPickupActorClass was provided above, it already set the important fields.
		if (UClass* AmmoCls = Cast<UClass>(D->LoadedAmmoItemDataClassPath.TryLoad()))
		{
			if (const UAmmoBaseItemData* AmmoCDO = Cast<UAmmoBaseItemData>(AmmoCls->GetDefaultObject()))
			{
				if (D->LoadedAmmoMaxStack <= 1)
				{
					D->LoadedAmmoMaxStack = FMath::Max(1, AmmoCDO->MaxStack);
				}
				if (!D->LoadedAmmoIcon)
				{
					D->LoadedAmmoIcon = AmmoCDO->Icon;
				}
				if (!D->LoadedAmmoWorldMesh)
				{
					D->LoadedAmmoWorldMesh = AmmoCDO->WorldMesh;
				}
				if (!D->LoadedAmmoAuthoritativePickupActorClass)
				{
					D->LoadedAmmoAuthoritativePickupActorClass = AmmoCDO->AuthoritativePickupActorClass;
				}
			}
		}
	}
	else
	{
		// Not loaded: clear ammo identity (keeps data consistent for clients).
		D->LoadedAmmoItemDataClassPath = FSoftClassPath();
		D->LoadedAmmo_AddRecoil = 0.f;
		D->LoadedAmmo_AddAccuracy = 0.f;
		D->LoadedAmmo_AddRapidity = 0.f;
		D->LoadedAmmo_MuzzleVelocity = 0;
		D->LoadedAmmo_AddHeat = 0.f;
		D->LoadedAmmo_WearoutFactor = 0.f;
		D->LoadedAmmo_WearoutChance = 0.f;
		D->LoadedAmmo_JamChance = 0.f;
		D->LoadedAmmo_RicochetChance = 0.f;
		D->LoadedAmmo_RicochetMinAngleDeg = 0.f;
		D->LoadedAmmo_RicochetMaxAngleDeg = 0.f;
		D->LoadedAmmo_RicochetEnergyLoss = 0.f;
		D->LoadedAmmo_DamageHuman = 0.f;
		D->LoadedAmmo_WeightKg = 0.f;
		D->LoadedAmmo_BulletDiameterMm = 0.f;
		D->LoadedAmmo_BulletLengthMm = 0.f;
		D->LoadedAmmo_MagnusCoef = 0.f;
		D->LoadedAmmo_BallisticModel = EBallisticModel::G7;
		D->LoadedAmmo_BallisticCoefficient = 0.f;
		D->LoadedAmmo_PenetrationMmRHA = 0.f;
		D->LoadedAmmo_PenetrationEnergyLossPerCm = 0.f;
		D->LoadedAmmoMaxStack = 1;
		D->LoadedAmmoIcon = nullptr;
		D->LoadedAmmoWorldMesh = nullptr;
		D->LoadedAmmoAuthoritativePickupActorClass = nullptr;
	}

	// Magazines should be rotatable in inventory.
	D->bRotatable = true;
}

#if WITH_EDITOR
void AWpnModMagBase::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	// Keep state consistent while editing defaults in BP children.
	NormalizeMagazineStateAndApplyOverrides();
}
#endif

void AWpnModMagBase::NormalizeMagazineStateAndApplyOverrides()
{
	// Clamp to capacity.
	AmmoCapacity = FMath::Max(0, AmmoCapacity);
	LoadSpeed = FMath::Max(0.001f, LoadSpeed);
	CurrentCapacity = FMath::Clamp(CurrentCapacity, 0, AmmoCapacity);

	// isEmpty is derived from CurrentCapacity (as requested).
	bIsEmpty = (CurrentCapacity <= 0);
	if (bIsEmpty)
	{
		CurrentCapacity = 0;
	}

	// Apply optional icon override for "not empty" state.
	if (ItemInstance && !bIsEmpty && NotEmptyIcon)
	{
		ItemInstance->Icon = NotEmptyIcon;
	}

	// Apply optional mesh override for "not empty" state.
	if (ItemInstance && !bIsEmpty && NotEmptyMesh)
	{
		ItemInstance->WorldMesh = NotEmptyMesh;
	}
}
