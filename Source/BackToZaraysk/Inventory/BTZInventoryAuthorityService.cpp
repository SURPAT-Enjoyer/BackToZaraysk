#include "BackToZaraysk/Inventory/BTZInventoryAuthorityService.h"

#include "BackToZaraysk/Save/BTZWorldStateSubsystem.h"
#include "BackToZaraysk/Actors/ContainerBase.h"
#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Characters/PlayerCharacter.h"
#include "BackToZaraysk/Components/EquipmentComponent.h"
#include "BackToZaraysk/GameData/Items/ArmorModSideGrid.h"
#include "BackToZaraysk/GameData/Items/WpnModBase.h"
#include "GameFramework/Character.h"
#include "EngineUtils.h"
#include "BackToZaraysk/GameData/Items/ArmorBase.h"
#include "BackToZaraysk/GameData/Items/BackpackBase.h"
#include "BackToZaraysk/GameData/Items/EquipmentBase.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/EquipmentSlotType.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "Engine/SkeletalMesh.h"
#include "BackToZaraysk/GameData/Items/FirearmBase.h"
#include "BackToZaraysk/GameData/Items/HelmetBase.h"
#include "BackToZaraysk/GameData/Items/ItemBase.h"
#include "BackToZaraysk/GameData/Items/TacticalVest.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBackpack.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"
#include "BackToZaraysk/GameData/Items/VestBase.h"
#include "BackToZaraysk/GameData/Items/WeaponBase.h"
#include "BackToZaraysk/GameData/Items/PistolBase.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "BackToZaraysk/Inventory/InventoryNetTypes.h"
#include "BackToZaraysk/GameData/Items/EquipModBase.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/Texture2D.h"

namespace BTZLootPriority
{
	static bool IsInventoryExpanderEquippable(const UEquippableItemData* Eq)
	{
		if (!Eq || !Eq->bHasAdditionalStorage)
		{
			return false;
		}
		return Eq->EquipmentSlot == Backpack || Eq->EquipmentSlot == Vest || Eq->EquipmentSlot == Belt;
	}

	static bool IsInventoryExpanderPickup(const APickupBase* Pickup)
	{
		if (!Pickup)
		{
			return false;
		}
		if (Cast<ABackpackBase>(Pickup) || Cast<AVestBase>(Pickup))
		{
			return true;
		}
		if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(Pickup->ItemInstance))
		{
			return IsInventoryExpanderEquippable(Eq);
		}
		if (Pickup->ItemClass)
		{
			const UEquippableItemData* CDO = Cast<UEquippableItemData>(Pickup->ItemClass->GetDefaultObject());
			return IsInventoryExpanderEquippable(CDO);
		}
		return false;
	}
}

int32 UBTZInventoryAuthorityService::GetLootItemPriority(const UInventoryItemData* Item)
{
	if (!Item)
	{
		return 0;
	}
	if (Cast<UWeaponBaseItemData>(Item))
	{
		return 100;
	}
	if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
	{
		if (BTZLootPriority::IsInventoryExpanderEquippable(Eq))
		{
			return 85;
		}
		if (Eq->EquipmentSlot == PrimaryWeapon || Eq->EquipmentSlot == SecondaryWeapon
			|| Eq->EquipmentSlot == Holster || Eq->EquipmentSlot == WeaponBack || Eq->EquipmentSlot == Melee)
		{
			return 95;
		}
	}
	if (Cast<UWpnModBaseItemData>(Item))
	{
		return 70;
	}
	if (Cast<UEquipModBaseItemData>(Item))
	{
		return 60;
	}
	if (Cast<UEquippableItemData>(Item))
	{
		return 50;
	}
	return 10;
}

int32 UBTZInventoryAuthorityService::GetWorldPickupLootPriority(const APickupBase* Pickup)
{
	if (!Pickup)
	{
		return 0;
	}
	if (Pickup->ItemInstance)
	{
		const int32 FromData = GetLootItemPriority(Pickup->ItemInstance);
		if (FromData >= 80)
		{
			return FromData;
		}
	}
	if (Cast<AWeaponBase>(Pickup) || Cast<AFirearmBase>(Pickup))
	{
		return 100;
	}
	if (BTZLootPriority::IsInventoryExpanderPickup(Pickup))
	{
		return 85;
	}
	if (const AEquipmentBase* Eq = Cast<AEquipmentBase>(Pickup))
	{
		if (Eq->ItemClass && Eq->ItemClass->IsChildOf(UWeaponBaseItemData::StaticClass()))
		{
			return 100;
		}
		if (Eq->ItemClass && Eq->ItemClass->IsChildOf(UFirearmBaseItemData::StaticClass()))
		{
			return 100;
		}
	}
	if (Cast<AWpnModBase>(Pickup))
	{
		return 70;
	}
	if (Cast<AEquipModBase>(Pickup))
	{
		return 60;
	}
	if (Pickup->ItemInstance)
	{
		return GetLootItemPriority(Pickup->ItemInstance);
	}
	if (Pickup->ItemClass)
	{
		if (Pickup->ItemClass->IsChildOf(UWeaponBaseItemData::StaticClass())
			|| Pickup->ItemClass->IsChildOf(UFirearmBaseItemData::StaticClass()))
		{
			return 100;
		}
		if (Pickup->ItemClass->IsChildOf(UWpnModBaseItemData::StaticClass()))
		{
			return 70;
		}
		if (Pickup->ItemClass->IsChildOf(UEquipModBaseItemData::StaticClass()))
		{
			return 60;
		}
		const UEquippableItemData* EqCDO = Cast<UEquippableItemData>(Pickup->ItemClass->GetDefaultObject());
		if (BTZLootPriority::IsInventoryExpanderEquippable(EqCDO))
		{
			return 85;
		}
	}
	return 10;
}

bool UBTZInventoryAuthorityService::BotCanAcceptLootItem(UInventoryComponent* Inv, const UInventoryItemData* Item)
{
	if (!Inv || !Item)
	{
		return false;
	}
	if (Inv->CanAcceptPickupItem(Item))
	{
		return true;
	}
	if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
	{
		if (!Eq->bIsEquipped && BTZLootPriority::IsInventoryExpanderEquippable(Eq))
		{
			if (Eq->EquipmentSlot == Vest)
			{
				if (const UEquippableItemData* EquippedArmor = Inv->GetEquippedItem(Armor))
				{
					if (EquippedArmor->InstalledMods.Num() > 0)
					{
						return Inv->CanAcceptPickupItem(Item);
					}
				}
				return !Inv->GetEquippedItem(Vest);
			}
			return !Inv->GetEquippedItem(Eq->EquipmentSlot);
		}
	}
	return false;
}

bool UBTZInventoryAuthorityService::BotCanAcceptWorldPickup(UInventoryComponent* Inv, const APickupBase* Pickup)
{
	if (!Inv || !IsValid(Pickup))
	{
		return false;
	}
	const UInventoryItemData* Data = Pickup->ItemInstance;
	if (!Data && Pickup->ItemClass)
	{
		Data = Pickup->ItemClass->GetDefaultObject<UInventoryItemData>();
	}
	if (!Data)
	{
		return false;
	}
	return BotCanAcceptLootItem(Inv, Data);
}

bool UBTZInventoryAuthorityService::IsWithinPickupReach(
	const FVector& ActorLocation,
	const FVector& PickupLocation,
	const float MaxHorizontalCm,
	const float MaxVerticalCm)
{
	const float MaxHoriz = FMath::Max(10.f, MaxHorizontalCm);
	const float MaxVert = FMath::Max(10.f, MaxVerticalCm);
	return FVector::DistSquared2D(ActorLocation, PickupLocation) <= FMath::Square(MaxHoriz)
		&& FMath::Abs(ActorLocation.Z - PickupLocation.Z) <= MaxVert;
}

namespace BTZInventoryAuthorityPrivate
{
	bool AuthorityTryPickupOrEquip(UInventoryComponent* Inv, UInventoryItemData* Item, APickupBase* SourcePickup);
	void AuthorityBotOptimizeMagazines(UInventoryComponent* Inv);
}

namespace
{
	static constexpr float BotArmorModCellWorldSize = 5.0f;

	/** Экипированный меш без коллизии — временно QueryOnly для LineTraceComponent (как в EquipmentComponent). */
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

	void CopyEquipmentModMetadataFromPickup(const APickupBase* Pickup, UInventoryItemData* Data)
	{
		const AEquipmentBase* EqActor = Cast<AEquipmentBase>(Pickup);
		UEquippableItemData* Eq = Cast<UEquippableItemData>(Data);
		if (!EqActor || !Eq)
		{
			return;
		}
		Eq->bIsModdable = EqActor->bIsModdable;
		if (EqActor->ModSideGrids.Num() > 0)
		{
			Eq->ModSideGrids = EqActor->ModSideGrids;
		}
		if (UWeaponBaseItemData* WData = Cast<UWeaponBaseItemData>(Eq))
		{
			if (const AWeaponBase* WActor = Cast<AWeaponBase>(EqActor))
			{
				WData->ModSocketsHiddenFromModWindow = WActor->ModSocketsHiddenFromModWindow;
			}
		}
	}

	void EnsureEquippableModSideGrids(UEquippableItemData* Eq)
	{
		if (!Eq || Eq->ModSideGrids.Num() > 0)
		{
			return;
		}
		TSubclassOf<AActor> PickupCls = Eq->PickupActorClass;
		if (!PickupCls && Eq->AuthoritativePickupActorClass)
		{
			PickupCls = Eq->AuthoritativePickupActorClass;
		}
		if (const AEquipmentBase* CDO = PickupCls ? Cast<AEquipmentBase>(PickupCls->GetDefaultObject()) : nullptr)
		{
			if (CDO->ModSideGrids.Num() > 0)
			{
				Eq->ModSideGrids = CDO->ModSideGrids;
			}
			if (CDO->bIsModdable)
			{
				Eq->bIsModdable = true;
			}
		}
	}

	static void CollectWeaponMeshSocketNames(const UWeaponBaseItemData* Weapon, TArray<FName>& OutSortedUnique)
	{
		OutSortedUnique.Reset();
		if (!Weapon)
		{
			return;
		}
		const UObject* MeshObj = Weapon->WorldMesh;
		if (!MeshObj)
		{
			return;
		}
		if (const USkeletalMesh* Sk = Cast<USkeletalMesh>(MeshObj))
		{
			for (const USkeletalMeshSocket* Soc : Sk->GetActiveSocketList())
			{
				if (Soc)
				{
					OutSortedUnique.AddUnique(Soc->SocketName);
				}
			}
		}
		else if (const UStaticMesh* St = Cast<UStaticMesh>(MeshObj))
		{
			for (const UStaticMeshSocket* Soc : St->Sockets)
			{
				if (Soc)
				{
					OutSortedUnique.AddUnique(Soc->SocketName);
				}
			}
		}
		OutSortedUnique.Sort([](const FName& A, const FName& B) { return A.ToString() < B.ToString(); });
	}

	static bool WpnModAllowsSocket(const UWpnModBaseItemData* Mod, FName SocketName)
	{
		if (!Mod || SocketName.IsNone())
		{
			return false;
		}
		for (const FName N : Mod->AvailableSocketNames)
		{
			if (N == SocketName)
			{
				return true;
			}
		}
		return false;
	}

	static FName BotFindMagazineSocketForWeapon(UWeaponBaseItemData* Weapon, UWpnModBaseItemData* Mag)
	{
		if (!Weapon || !Mag)
		{
			return NAME_None;
		}
		TArray<FName> CandidateSockets;
		CollectWeaponMeshSocketNames(Weapon, CandidateSockets);
		if (CandidateSockets.Num() == 0)
		{
			CandidateSockets = Mag->AvailableSocketNames;
		}
		for (const FName SocketName : CandidateSockets)
		{
			if (Weapon->ModSocketsHiddenFromModWindow.Contains(SocketName))
			{
				continue;
			}
			if (!WpnModAllowsSocket(Mag, SocketName))
			{
				continue;
			}
			if (Weapon->CanInstallWeaponMod(SocketName, Mag))
			{
				return SocketName;
			}
		}
		return NAME_None;
	}

	static bool BotIsMagazineInstalledOnWeapon(UInventoryComponent* Inv, const UInventoryItemData* MagItem)
	{
		if (!Inv || !MagItem)
		{
			return false;
		}
		for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : Inv->EquipmentSlots)
		{
			const UWeaponBaseItemData* Weapon = Cast<UWeaponBaseItemData>(Pair.Value);
			if (!Weapon)
			{
				continue;
			}
			for (const FInstalledWeaponMod& Im : Weapon->InstalledWeaponMods)
			{
				if (Im.ModItemData == MagItem)
				{
					return true;
				}
			}
		}
		return false;
	}

	/** Для сторон с bAttachOnGrid=false — ячейка должна попадать на геометрию меша (как при визуальном «прилипании»). */
	static bool BotArmorModFootprintOnMeshSurface(
		UPrimitiveComponent* ArmorMesh,
		const FArmorModSideGrid& G,
		int32 CellX,
		int32 CellY,
		FIntPoint Footprint)
	{
		if (G.bAttachOnGrid || !ArmorMesh)
		{
			return true;
		}

		const int32 SizeX = FMath::Max(1, Footprint.X);
		const int32 SizeY = FMath::Max(1, Footprint.Y);
		const FVector NormalL = FVector::CrossProduct(G.AxisRight, G.AxisUp).GetSafeNormal();
		const float CS = BotArmorModCellWorldSize;

		FScopedEnableQueryCollisionIfNone CollisionForTrace(ArmorMesh);
		FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(BotArmorModAttachTrace), true);
		TraceParams.bTraceComplex = true;
		TraceParams.bReturnPhysicalMaterial = false;

		const float CellX0 = static_cast<float>(CellX);
		const float CellX1 = static_cast<float>(CellX + SizeX);
		const float CellY0 = static_cast<float>(CellY);
		const float CellY1 = static_cast<float>(CellY + SizeY);

		const FVector LocalP00 = G.Origin + CellX0 * CS * G.AxisRight + CellY0 * CS * G.AxisUp;
		const FVector LocalP10 = G.Origin + CellX1 * CS * G.AxisRight + CellY0 * CS * G.AxisUp;
		const FVector LocalP01 = G.Origin + CellX0 * CS * G.AxisRight + CellY1 * CS * G.AxisUp;
		const FVector LocalP11 = G.Origin + CellX1 * CS * G.AxisRight + CellY1 * CS * G.AxisUp;

		const FTransform MeshToWorld = ArmorMesh->GetComponentTransform();
		const FVector WorldNormal = MeshToWorld.TransformVector(NormalL).GetSafeNormal();

		auto TraceCornerHitsMesh = [&](const FVector& LocalPoint) -> bool
		{
			const FVector WorldPoint = MeshToWorld.TransformPosition(LocalPoint);
			FHitResult Hit;
			const FVector Start = WorldPoint + WorldNormal * 10.f;
			const FVector End = WorldPoint - WorldNormal * 30.f;
			return ArmorMesh->LineTraceComponent(Hit, Start, End, TraceParams);
		};

		int32 HitCount = 0;
		if (TraceCornerHitsMesh(LocalP00)) { ++HitCount; }
		if (TraceCornerHitsMesh(LocalP10)) { ++HitCount; }
		if (TraceCornerHitsMesh(LocalP01)) { ++HitCount; }
		if (TraceCornerHitsMesh(LocalP11)) { ++HitCount; }
		return HitCount >= 2;
	}

	void StampPickupClassFromWorldActor(const APickupBase* Pickup, UInventoryItemData* Data)
	{
		if (!Pickup || !Data)
		{
			return;
		}
		Data->AuthoritativePickupActorClass = Pickup->GetClass();
		if (UEquippableItemData* Eq = Cast<UEquippableItemData>(Data))
		{
			Eq->PickupActorClass = Pickup->GetClass();
		}
	}

	void CopyEquipAttachSocketFromPickupActor(const APickupBase* Pickup, UInventoryItemData* Data)
	{
		if (!Pickup || !Data)
		{
			return;
		}
		UEquippableItemData* Eq = Cast<UEquippableItemData>(Data);
		if (!Eq)
		{
			return;
		}
		if (const AEquipmentBase* EqActor = Cast<AEquipmentBase>(Pickup))
		{
			if (const AWeaponBase* WActor = Cast<AWeaponBase>(EqActor))
			{
				const FName Sock = WActor->GetEffectiveEquipSocketName();
				if (!Sock.IsNone() && Sock != FName(TEXT("None")))
				{
					Eq->AttachSocketName = Sock;
				}
				if (UWeaponBaseItemData* WData = Cast<UWeaponBaseItemData>(Eq))
				{
					WData->AttachInHandSocketName = WActor->AttachInHandSocketName;
				}
			}
			else
			{
				const FName Sock = EqActor->AttachSocketName;
				if (!Sock.IsNone() && Sock != FName(TEXT("None")))
				{
					Eq->AttachSocketName = Sock;
				}
			}
		}
	}

	bool TryPickupAndDestroy(APickupBase* Pickup, UInventoryComponent* Inv, UInventoryItemData* Data, APlayerCharacter* BotForOptimize)
	{
		if (!Inv || !Data || !Pickup)
		{
			return false;
		}
		if (!BTZInventoryAuthorityPrivate::AuthorityTryPickupOrEquip(Inv, Data, Pickup))
		{
			return false;
		}
		if (UWorld* World = Pickup->GetWorld())
		{
			if (UBTZWorldStateSubsystem* WorldState = World->GetSubsystem<UBTZWorldStateSubsystem>())
			{
				WorldState->AuthorityMarkLevelPickupRemoved(Pickup);
			}
		}
		if (Pickup->ItemInstance == Data)
		{
			Pickup->ItemInstance = nullptr;
		}
		Pickup->Destroy();
		Inv->PushInventoryReplicationNow();
		if (BotForOptimize)
		{
			UBTZInventoryAuthorityService::AuthorityOptimizeBotInventory(BotForOptimize, BotForOptimize);
		}
		return true;
	}
}

void UBTZInventoryAuthorityService::ApplyItemDataOverridesFromPickup(const APickupBase* Pickup, UInventoryItemData* Data)
{
	if (!Pickup || !Data)
	{
		return;
	}
	StampPickupClassFromWorldActor(Pickup, Data);
	CopyEquipmentModMetadataFromPickup(Pickup, Data);

	if (const AItemBase* ItemActor = Cast<AItemBase>(Pickup))
	{
		Data->SizeInCellsX = FMath::Max(1, ItemActor->InventorySizeX);
		Data->SizeInCellsY = FMath::Max(1, ItemActor->InventorySizeY);
		if (ItemActor->InventoryIconTexture)
		{
			Data->Icon = ItemActor->InventoryIconTexture;
		}
		Data->WeightKg = ItemActor->WeightKg;
		return;
	}

	if (const ABackpackBase* Backpack = Cast<ABackpackBase>(Pickup))
	{
		Data->SizeInCellsX = FMath::Max(1, Backpack->InventorySizeX);
		Data->SizeInCellsY = FMath::Max(1, Backpack->InventorySizeY);
		if (Backpack->InventoryIconTexture)
		{
			Data->Icon = Backpack->InventoryIconTexture;
		}
		return;
	}

	if (const AVestBase* Vest = Cast<AVestBase>(Pickup))
	{
		Data->SizeInCellsX = FMath::Max(1, Vest->InventorySizeX);
		Data->SizeInCellsY = FMath::Max(1, Vest->InventorySizeY);
		if (Vest->InventoryIconTexture)
		{
			Data->Icon = Vest->InventoryIconTexture;
		}
		return;
	}

	if (const AArmorBase* Armor = Cast<AArmorBase>(Pickup))
	{
		Data->SizeInCellsX = FMath::Max(1, Armor->InventorySizeX);
		Data->SizeInCellsY = FMath::Max(1, Armor->InventorySizeY);
		if (Armor->InventoryIconTexture)
		{
			Data->Icon = Armor->InventoryIconTexture;
		}
		return;
	}

	if (const AFirearmBase* Firearm = Cast<AFirearmBase>(Pickup))
	{
		if (UFirearmBaseItemData* Fd = Cast<UFirearmBaseItemData>(Data))
		{
			Fd->Caliber = Firearm->Caliber;
			Fd->VerticalRecoil = Firearm->VerticalRecoil;
			Fd->HorizontalRecoil = Firearm->HorizontalRecoil;
			Fd->AccuracyMoa = Firearm->AccuracyMoa;
			Fd->Ergonomics = Firearm->Ergonomics;
			Fd->Rapidity = Firearm->Rapidity;
			Fd->SightingRangeM = Firearm->SightingRangeM;
			Fd->EffectiveRangeM = Firearm->EffectiveRangeM;
			Fd->MuzzleVelocityMps = Firearm->MuzzleVelocityMps;
			Fd->ConditionPercent = Firearm->ConditionPercent;
			Fd->bBoltAction = Firearm->bBoltAction;
			Fd->bSemiAuto = Firearm->bSemiAuto;
			Fd->bFullAuto = Firearm->bFullAuto;
			Fd->bBurstFire = Firearm->bBurstFire;
			Fd->BurstShotsPerPull = Firearm->BurstShotsPerPull;
		}
		Data->SizeInCellsX = FMath::Max(1, Firearm->InventorySizeX);
		Data->SizeInCellsY = FMath::Max(1, Firearm->InventorySizeY);
		Data->WeightKg = FMath::Max(0.01f, Firearm->WeightKg);
		if (Firearm->InventoryIconTexture)
		{
			Data->Icon = Firearm->InventoryIconTexture;
		}
		CopyEquipAttachSocketFromPickupActor(Pickup, Data);
		return;
	}

	if (const AWeaponBase* Weapon = Cast<AWeaponBase>(Pickup))
	{
		Data->SizeInCellsX = FMath::Max(1, Weapon->InventorySizeX);
		Data->SizeInCellsY = FMath::Max(1, Weapon->InventorySizeY);
		Data->WeightKg = FMath::Max(0.01f, Weapon->WeightKg);
		if (Weapon->InventoryIconTexture)
		{
			Data->Icon = Weapon->InventoryIconTexture;
		}
		CopyEquipAttachSocketFromPickupActor(Pickup, Data);
		return;
	}

	if (const AHelmetBase* Helmet = Cast<AHelmetBase>(Pickup))
	{
		Data->SizeInCellsX = FMath::Max(1, Helmet->InventoryGridSize.X);
		Data->SizeInCellsY = FMath::Max(1, Helmet->InventoryGridSize.Y);
		if (Helmet->InventoryIconTexture)
		{
			Data->Icon = Helmet->InventoryIconTexture;
		}
		return;
	}

	Data->SizeInCellsX = FMath::Max(1, Data->SizeInCellsX);
	Data->SizeInCellsY = FMath::Max(1, Data->SizeInCellsY);
}

bool UBTZInventoryAuthorityService::AuthorityPickupWorldActor(
	UObject* WorldContextObject,
	APlayerCharacter* Character,
	APickupBase* Pickup,
	float MaxDistanceCm)
{
	(void)WorldContextObject;

	if (!IsValid(Pickup) || !IsValid(Character))
	{
		return false;
	}
	if (!Character->HasAuthority())
	{
		return false;
	}

	UInventoryComponent* Inv = Character->InventoryComponent;
	if (!Inv)
	{
		return false;
	}

	// Important: inventory optimization (auto-install mags, top-off, etc.) must not run for real players.
	// It is intended only for AI-controlled human bots.
	const bool bAllowOptimizeAfterPickup = !Character->IsPlayerControlled();

	const FVector PickupLoc = Pickup->GetWorldInteractionLocation();
	const float MaxHoriz = FMath::Max(50.f, MaxDistanceCm);
	const float MaxVert = FMath::Max(MaxHoriz * 0.75f, 120.f);
	if (!IsWithinPickupReach(Character->GetActorLocation(), PickupLoc, MaxHoriz, MaxVert))
	{
		return false;
	}

	if (APickupBackpack* BackpackPickup = Cast<APickupBackpack>(Pickup))
	{
		BackpackPickup->OnPickedUp(Inv);
		Inv->PushInventoryReplicationNow();
		return true;
	}

	if (Pickup->ItemInstance)
	{
		UInventoryItemData* Existing = Pickup->ItemInstance;
		ApplyItemDataOverridesFromPickup(Pickup, Existing);
		Existing->SizeInCellsX = FMath::Max(1, Existing->SizeInCellsX);
		Existing->SizeInCellsY = FMath::Max(1, Existing->SizeInCellsY);
		return TryPickupAndDestroy(Pickup, Inv, Existing, bAllowOptimizeAfterPickup ? Character : nullptr);
	}

	UInventoryItemData* Data = nullptr;
	if (Pickup->ItemClass)
	{
		if (Pickup->ItemClass->IsChildOf(UEquipModBaseItemData::StaticClass()))
		{
			Data = NewObject<UEquipModBaseItemData>(Inv, Pickup->ItemClass);
		}
		else
		{
			Data = Cast<UInventoryItemData>(NewObject<UObject>(Inv, Pickup->ItemClass));
		}

		ApplyItemDataOverridesFromPickup(Pickup, Data);
		if (Data)
		{
			if (Data->SizeInCellsX <= 0) { Data->SizeInCellsX = 1; }
			if (Data->SizeInCellsY <= 0) { Data->SizeInCellsY = 1; }
			Pickup->SyncActorDefaultsToItemInstance(Data);
		}

		if (TryPickupAndDestroy(Pickup, Inv, Data, bAllowOptimizeAfterPickup ? Character : nullptr))
		{
			return true;
		}

		if (Cast<ATacticalVest>(Pickup))
		{
			const FString DataAssetPath = TEXT("/Game/BackToZaraysk/Core/Items/Equipment/DA_TacticalVest.DA_TacticalVest");
			if (UObject* LoadedDataAsset = LoadObject<UObject>(nullptr, *DataAssetPath))
			{
				if (const UEquippableItemData* SourceData = Cast<UEquippableItemData>(LoadedDataAsset))
				{
					if (UEquippableItemData* EquipData = Cast<UEquippableItemData>(Data))
					{
						EquipData->DisplayName = SourceData->DisplayName;
						EquipData->SizeInCellsX = SourceData->SizeInCellsX;
						EquipData->SizeInCellsY = SourceData->SizeInCellsY;
						EquipData->EquipmentSlot = SourceData->EquipmentSlot;
						EquipData->AttachSocketName = FName(TEXT("spine_02"));
						EquipData->EquippedMesh = SourceData->EquippedMesh;
						EquipData->RelativeTransform = FTransform(
							FRotator::ZeroRotator,
							FVector(5.f, 0.f, -2.f),
							FVector::OneVector);
						EquipData->bRotatable = SourceData->bRotatable;
					}
					if (TryPickupAndDestroy(Pickup, Inv, Data, bAllowOptimizeAfterPickup ? Character : nullptr))
					{
						return true;
					}
				}
			}
		}
	}
	else if (Cast<ATacticalVest>(Pickup))
	{
		const FString DataAssetPath = TEXT("/Game/BackToZaraysk/Core/Items/Equipment/DA_TacticalVest.DA_TacticalVest");
		if (UObject* LoadedDataAsset = LoadObject<UObject>(nullptr, *DataAssetPath))
		{
			Data = Cast<UInventoryItemData>(NewObject<UObject>(Inv, LoadedDataAsset->GetClass()));
			if (const UEquippableItemData* SourceData = Cast<UEquippableItemData>(LoadedDataAsset))
			{
				if (UEquippableItemData* EquipData = Cast<UEquippableItemData>(Data))
				{
					EquipData->DisplayName = SourceData->DisplayName;
					EquipData->SizeInCellsX = SourceData->SizeInCellsX;
					EquipData->SizeInCellsY = SourceData->SizeInCellsY;
					EquipData->EquipmentSlot = SourceData->EquipmentSlot;
					EquipData->AttachSocketName = FName(TEXT("spine_02"));
					EquipData->EquippedMesh = SourceData->EquippedMesh;
					EquipData->RelativeTransform = FTransform(
						FRotator::ZeroRotator,
						FVector(5.f, 0.f, -2.f),
						FVector::OneVector);
					EquipData->bRotatable = SourceData->bRotatable;
				}
			}
			if (TryPickupAndDestroy(Pickup, Inv, Data, bAllowOptimizeAfterPickup ? Character : nullptr))
			{
				return true;
			}
		}
		else
		{
			Data = NewObject<UEquippableItemData>(Inv);
			if (UEquippableItemData* EquipData = Cast<UEquippableItemData>(Data))
			{
				EquipData->DisplayName = FText::FromString(TEXT("Тактический жилет"));
				EquipData->SizeInCellsX = 3;
				EquipData->SizeInCellsY = 3;
				EquipData->EquipmentSlot = Vest;
				EquipData->AttachSocketName = FName(TEXT("spine_02"));
				EquipData->bRotatable = false;
				const FString MeshPath = TEXT("/Game/insurgent_2/Characters/SK_ChestRigSmall.SK_ChestRigSmall");
				if (USkeletalMesh* VestMesh = LoadObject<USkeletalMesh>(nullptr, *MeshPath))
				{
					EquipData->EquippedMesh = VestMesh;
				}
				if (TryPickupAndDestroy(Pickup, Inv, Data, bAllowOptimizeAfterPickup ? Character : nullptr))
				{
					return true;
				}
			}
		}
	}
	else
	{
		Data = NewObject<UInventoryItemData>(Inv);
	}

	if (!Data)
	{
		return false;
	}

	ApplyItemDataOverridesFromPickup(Pickup, Data);
	if (Data->SizeInCellsX <= 0) { Data->SizeInCellsX = 1; }
	if (Data->SizeInCellsY <= 0) { Data->SizeInCellsY = 1; }
	if (!Data->Icon)
	{
		if (UTexture2D* White = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture")))
		{
			Data->Icon = White;
		}
	}

	return TryPickupAndDestroy(Pickup, Inv, Data, bAllowOptimizeAfterPickup ? Character : nullptr);
}

namespace BTZInventoryAuthorityPrivate
{
	static bool IsWeaponEquipmentSlot(EEquipmentSlotType Slot)
	{
		return Slot == PrimaryWeapon || Slot == SecondaryWeapon || Slot == Holster || Slot == WeaponBack || Slot == Melee;
	}

	static bool HasFreeWeaponSlot(UInventoryComponent* Inv)
	{
		if (!Inv)
		{
			return false;
		}
		static const EEquipmentSlotType WeaponSlotOrder[] = {
			PrimaryWeapon,
			SecondaryWeapon,
			WeaponBack,
			Holster,
			Melee,
		};
		for (const EEquipmentSlotType TrySlot : WeaponSlotOrder)
		{
			if (!Inv->GetEquippedItem(TrySlot))
			{
				return true;
			}
		}
		return false;
	}

	static bool ShouldTryEquipBeforeInventory(UInventoryComponent* Inv, const UEquippableItemData* Eq)
	{
		if (!Inv || !Eq)
		{
			return false;
		}
		if (Cast<UPistolBaseItemData>(Eq))
		{
			return !Inv->GetEquippedItem(Holster);
		}
		if (Eq->IsA(UWeaponBaseItemData::StaticClass()))
		{
			return HasFreeWeaponSlot(Inv);
		}
		if (Eq->EquipmentSlot == Vest)
		{
			if (!Inv->GetEquippedItem(Vest))
			{
				// Нельзя экипировать разгрузку, если на броне стоят моды
				if (const UEquippableItemData* EquippedArmor = Inv->GetEquippedItem(Armor))
				{
					if (EquippedArmor->InstalledMods.Num() > 0)
					{
						return false;
					}
				}
				return true;
			}
			return false;
		}
		if (Eq->EquipmentSlot == Armor && Eq->InstalledMods.Num() > 0)
		{
			// Бронежилет с модами нельзя надеть поверх разгрузки
			if (Inv->GetEquippedItem(Vest))
			{
				return false;
			}
		}
		if (Eq->EquipmentSlot == Backpack || Eq->EquipmentSlot == Belt)
		{
			return !Inv->GetEquippedItem(Eq->EquipmentSlot);
		}
		return !Inv->GetEquippedItem(Eq->EquipmentSlot);
	}

	static bool AssignFirstFreeWeaponSlot(
		UInventoryComponent* Inv,
		UEquippableItemData* Eq,
		const AEquipmentBase* AttachFromPickup)
	{
		if (!Inv || !Eq || !Eq->IsA(UWeaponBaseItemData::StaticClass()))
		{
			return false;
		}
		if (Cast<UPistolBaseItemData>(Eq))
		{
			if (!Inv->GetEquippedItem(Holster))
			{
				AWeaponBase::ApplyWeaponSlotToEquippableData(Eq, Holster, AttachFromPickup);
				return true;
			}
			return false;
		}
		if (!Inv->GetEquippedItem(Eq->EquipmentSlot))
		{
			return true;
		}
		static const EEquipmentSlotType WeaponSlotOrder[] = {
			PrimaryWeapon,
			SecondaryWeapon,
			WeaponBack,
			Holster,
			Melee,
		};
		for (const EEquipmentSlotType TrySlot : WeaponSlotOrder)
		{
			if (!Inv->GetEquippedItem(TrySlot))
			{
				AWeaponBase::ApplyWeaponSlotToEquippableData(Eq, TrySlot, AttachFromPickup);
				return true;
			}
		}
		return false;
	}

	static bool AuthorityTryEquipEquippable(
		UInventoryComponent* Inv,
		UEquippableItemData* Item,
		const AEquipmentBase* AttachFromPickup)
	{
		if (!Inv || !Item || Item->bIsEquipped)
		{
			return false;
		}

		AssignFirstFreeWeaponSlot(Inv, Item, AttachFromPickup);

		const EEquipmentSlotType Slot = Item->EquipmentSlot;

		// Если разгрузка, а на броне стоят моды — нельзя экипировать
		if (Slot == Vest)
		{
			if (const UEquippableItemData* EquippedArmor = Inv->GetEquippedItem(Armor))
			{
				if (EquippedArmor->InstalledMods.Num() > 0)
				{
					return false;
				}
			}
		}

		// Если бронежилет с модами, а разгрузка надета — нельзя экипировать
		if (Slot == Armor && Item->InstalledMods.Num() > 0)
		{
			if (Inv->GetEquippedItem(Vest))
			{
				return false;
			}
		}

		if (Inv->GetEquippedItem(Slot))
		{
			// Бот не снимает уже надетое для замены — только свободные слоты
			// (для оружия AssignFirstFreeWeaponSlot уже переназначил слот)
			if (!IsWeaponEquipmentSlot(Slot))
			{
				return false;
			}
			// Оружие: слот был переназначен на свободный, но если всё равно занят — пропустить
			return false;
		}

		return Inv->TryEquipFromDragToSlot(Item);
	}

	/** Сначала экипировка (если есть слот), иначе размещение в гридах. */
	bool AuthorityTryPickupOrEquip(UInventoryComponent* Inv, UInventoryItemData* Item, APickupBase* SourcePickup)
	{
		if (!Inv || !Item)
		{
			return false;
		}

		const AEquipmentBase* AttachFromPickup = Cast<AEquipmentBase>(SourcePickup);

		if (UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
		{
			if (!Eq->bIsEquipped)
			{
				Inv->AuthorityRegisterPickupItem(Eq);
				if (ShouldTryEquipBeforeInventory(Inv, Eq)
					&& AuthorityTryEquipEquippable(Inv, Eq, AttachFromPickup))
				{
					Inv->PushInventoryReplicationNow();
					return true;
				}
			}
		}

		return Inv->TryPickupItem(Item);
	}

	static void SortLootItemsByPriority(TArray<UInventoryItemData*>& Items)
	{
		Items.Sort([](const UInventoryItemData& A, const UInventoryItemData& B)
		{
			return UBTZInventoryAuthorityService::GetLootItemPriority(&A)
				> UBTZInventoryAuthorityService::GetLootItemPriority(&B);
		});
	}

	static void AddUniqueItem(TArray<UInventoryItemData*>& List, UInventoryItemData* Item)
	{
		if (Item && !List.Contains(Item))
		{
			List.Add(Item);
		}
	}

	static void CollectNestedStorageItems(UInventoryItemData* Container, TArray<UInventoryItemData*>& OutItems)
	{
		if (!Container)
		{
			return;
		}
		const TArray<TObjectPtr<UInventoryItemData>>* StorageList = nullptr;
		if (UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(Container))
		{
			StorageList = &Mod->PersistentStorage;
		}
		else if (UEquippableItemData* Eq = Cast<UEquippableItemData>(Container))
		{
			StorageList = &Eq->PersistentStorage;
		}
		if (!StorageList)
		{
			return;
		}
		for (UInventoryItemData* Inner : *StorageList)
		{
			if (!Inner || OutItems.Contains(Inner))
			{
				continue;
			}
			OutItems.Add(Inner);
			CollectNestedStorageItems(Inner, OutItems);
		}
	}

	void CollectCorpseLootItems(UInventoryComponent* Inv, TArray<UInventoryItemData*>& OutItems)
	{
		if (!Inv)
		{
			return;
		}
		for (UInventoryItemData* It : Inv->Pocket1Items) { AddUniqueItem(OutItems, It); }
		for (UInventoryItemData* It : Inv->Pocket2Items) { AddUniqueItem(OutItems, It); }
		for (UInventoryItemData* It : Inv->Pocket3Items) { AddUniqueItem(OutItems, It); }
		for (UInventoryItemData* It : Inv->Pocket4Items) { AddUniqueItem(OutItems, It); }
		for (UInventoryItemData* It : Inv->BeltStorageItems) { AddUniqueItem(OutItems, It); }
		for (UInventoryItemData* It : Inv->BackpackItems) { AddUniqueItem(OutItems, It); }

		for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : Inv->EquipmentSlots)
		{
			UEquippableItemData* Eq = Pair.Value;
			if (!Eq)
			{
				continue;
			}
			CollectNestedStorageItems(Eq, OutItems);
			if (const TArray<TObjectPtr<UInventoryItemData>>* StorageItems = Inv->EquipmentStorage.Find(Eq))
			{
				for (UInventoryItemData* It : *StorageItems)
				{
					AddUniqueItem(OutItems, It);
				}
			}
		}
		for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : Inv->EquipmentSlots)
		{
			AddUniqueItem(OutItems, Pair.Value);
		}
		if (const ABTZBaseCharacter* Corpse = Cast<ABTZBaseCharacter>(Inv->GetOwner()))
		{
			if (const UEquipModBaseItemData* CorpseStorage = Corpse->GetCorpseLootStorage())
			{
				for (UInventoryItemData* It : CorpseStorage->PersistentStorage)
				{
					AddUniqueItem(OutItems, It);
					CollectNestedStorageItems(It, OutItems);
				}
			}
		}
		SortLootItemsByPriority(OutItems);
	}

	void CollectContainerLootItems(AContainerBase* Container, TArray<UInventoryItemData*>& OutItems)
	{
		if (!Container)
		{
			return;
		}
		UEquipModBaseItemData* Storage = Container->GetStorageData();
		if (!Storage)
		{
			return;
		}
		for (UInventoryItemData* It : Storage->PersistentStorage)
		{
			AddUniqueItem(OutItems, It);
			CollectNestedStorageItems(It, OutItems);
		}
		SortLootItemsByPriority(OutItems);
	}
}

bool UBTZInventoryAuthorityService::BotCanLootActor(UInventoryComponent* Inv, AActor* SourceActor)
{
	if (!Inv || !IsValid(SourceActor))
	{
		return false;
	}
	TArray<UInventoryItemData*> Items;
	if (ABTZBaseCharacter* Corpse = Cast<ABTZBaseCharacter>(SourceActor))
	{
		if (!Corpse->IsDead())
		{
			return false;
		}
		if (UInventoryComponent* CorpseInv = Corpse->FindComponentByClass<UInventoryComponent>())
		{
			BTZInventoryAuthorityPrivate::CollectCorpseLootItems(CorpseInv, Items);
		}
	}
	else if (AContainerBase* Container = Cast<AContainerBase>(SourceActor))
	{
		BTZInventoryAuthorityPrivate::CollectContainerLootItems(Container, Items);
	}
	else
	{
		return false;
	}
	for (UInventoryItemData* It : Items)
	{
		if (BotCanAcceptLootItem(Inv, It))
		{
			return true;
		}
	}
	return false;
}

namespace BTZInventoryAuthorityPrivate
{
	static void CollectLooseBotItems(UInventoryComponent* Inv, TArray<UInventoryItemData*>& OutItems)
	{
		if (!Inv)
		{
			return;
		}
		for (UInventoryItemData* It : Inv->Pocket1Items) { AddUniqueItem(OutItems, It); }
		for (UInventoryItemData* It : Inv->Pocket2Items) { AddUniqueItem(OutItems, It); }
		for (UInventoryItemData* It : Inv->Pocket3Items) { AddUniqueItem(OutItems, It); }
		for (UInventoryItemData* It : Inv->Pocket4Items) { AddUniqueItem(OutItems, It); }
		for (UInventoryItemData* It : Inv->BeltStorageItems) { AddUniqueItem(OutItems, It); }
		for (UInventoryItemData* It : Inv->BackpackItems) { AddUniqueItem(OutItems, It); }
		for (const TPair<TObjectPtr<UEquippableItemData>, TArray<TObjectPtr<UInventoryItemData>>>& Pair : Inv->EquipmentStorage)
		{
			for (UInventoryItemData* It : Pair.Value)
			{
				AddUniqueItem(OutItems, It);
			}
		}
		for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& SlotPair : Inv->EquipmentSlots)
		{
			if (UEquippableItemData* Eq = SlotPair.Value)
			{
				CollectNestedStorageItems(Eq, OutItems);
			}
		}
	}

	struct FBotPartialMagSlot
	{
		UWeaponBaseItemData* Weapon = nullptr;
		FName SocketName = NAME_None;
		int32 InstalledIndex = INDEX_NONE;
	};

	void AuthorityBotOptimizeMagazines(UInventoryComponent* Inv)
	{
		if (!Inv)
		{
			return;
		}

		TArray<UInventoryItemData*> Loose;
		CollectLooseBotItems(Inv, Loose);

		TArray<FBotPartialMagSlot> PartialSlots;
		for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : Inv->EquipmentSlots)
		{
			UWeaponBaseItemData* Weapon = Cast<UWeaponBaseItemData>(Pair.Value);
			if (!Weapon || !Weapon->bIsModdable)
			{
				continue;
			}
			for (int32 Idx = 0; Idx < Weapon->InstalledWeaponMods.Num(); ++Idx)
			{
				const UWpnModMagBaseItemData* Installed = Cast<UWpnModMagBaseItemData>(Weapon->InstalledWeaponMods[Idx].ModItemData);
				if (!Installed || Installed->AmmoCapacity <= 0)
				{
					continue;
				}
				if (Installed->CurrentCapacity >= Installed->AmmoCapacity)
				{
					continue;
				}
				FBotPartialMagSlot Slot;
				Slot.Weapon = Weapon;
				Slot.SocketName = Weapon->InstalledWeaponMods[Idx].SocketName;
				Slot.InstalledIndex = Idx;
				PartialSlots.Add(Slot);
			}
		}

		for (const FBotPartialMagSlot& Slot : PartialSlots)
		{
			UWeaponBaseItemData* Weapon = Slot.Weapon;
			if (!Weapon || !Weapon->InstalledWeaponMods.IsValidIndex(Slot.InstalledIndex))
			{
				continue;
			}
			const FInstalledWeaponMod& Im = Weapon->InstalledWeaponMods[Slot.InstalledIndex];
			UWpnModMagBaseItemData* InstalledMag = Cast<UWpnModMagBaseItemData>(Im.ModItemData);
			if (!InstalledMag)
			{
				continue;
			}

			const int32 InstalledCap = InstalledMag->CurrentCapacity;
			UWpnModMagBaseItemData* BestLoose = nullptr;
			int32 BestCap = InstalledCap;

			Loose.Reset();
			CollectLooseBotItems(Inv, Loose);
			for (UInventoryItemData* It : Loose)
			{
				UWpnModMagBaseItemData* Candidate = Cast<UWpnModMagBaseItemData>(It);
				if (!Candidate || BotIsMagazineInstalledOnWeapon(Inv, Candidate))
				{
					continue;
				}
				if (InstalledMag->Caliber != EFirearmCaliber::None && Candidate->Caliber != InstalledMag->Caliber)
				{
					continue;
				}
				const FName TrySocket = Im.SocketName.IsNone()
					? BotFindMagazineSocketForWeapon(Weapon, Candidate)
					: Im.SocketName;
				if (TrySocket.IsNone() || !Weapon->CanInstallWeaponMod(TrySocket, Candidate))
				{
					continue;
				}
				if (Candidate->CurrentCapacity > BestCap)
				{
					BestLoose = Candidate;
					BestCap = Candidate->CurrentCapacity;
				}
			}

			if (!BestLoose || BestCap <= InstalledCap)
			{
				continue;
			}

			FInventoryNetDropLocation WeaponLoc;
			if (!Inv->TryBuildNetDropLocationFromItem(Weapon, WeaponLoc))
			{
				continue;
			}

			UInventoryItemData* RemovedPartial = Weapon->UninstallWeaponMod(Slot.InstalledIndex);
			if (!RemovedPartial)
			{
				continue;
			}
			Inv->RemoveFromAnyStorage(RemovedPartial);
			Inv->TryPickupItem(RemovedPartial);
			if (ACharacter* Ch = Cast<ACharacter>(Inv->GetOwner()))
			{
				if (UEquipmentComponent* EqComp = Ch->FindComponentByClass<UEquipmentComponent>())
				{
					EqComp->RefreshEquippedItemMods(Weapon->EquipmentSlot);
				}
			}

			const FName InstallSocket = Im.SocketName.IsNone()
				? BotFindMagazineSocketForWeapon(Weapon, BestLoose)
				: Im.SocketName;
			if (InstallSocket.IsNone())
			{
				continue;
			}

			FInventoryNetDropLocation ModLoc;
			if (!Inv->TryBuildNetDropLocationFromItem(BestLoose, ModLoc))
			{
				continue;
			}
			Inv->AuthorityInstallWeaponMod(WeaponLoc, ModLoc, InstallSocket);
		}
	}

	static void NotifyCorpseReplication(UInventoryComponent* SourceInv)
	{
		if (!SourceInv)
		{
			return;
		}
		if (const ABTZBaseCharacter* Corpse = Cast<ABTZBaseCharacter>(SourceInv->GetOwner()))
		{
			if (Corpse->IsDead())
			{
				SourceInv->AuthorityPrepareCorpseLootReplication();
			}
		}
	}

	static bool IsWithinDistance(const APlayerCharacter* Bot, const AActor* Target, float MaxDistanceCm)
	{
		if (!Bot || !Target)
		{
			return false;
		}
		return FVector::DistSquared(Bot->GetActorLocation(), Target->GetActorLocation()) <= FMath::Square(FMath::Max(50.f, MaxDistanceCm));
	}
}

bool UBTZInventoryAuthorityService::AuthorityTakeItemToBot(
	UObject* WorldContextObject,
	APlayerCharacter* Bot,
	UInventoryItemData* Item,
	float MaxDistanceCm)
{
	(void)WorldContextObject;
	if (!IsValid(Bot) || !Item || !Bot->HasAuthority())
	{
		return false;
	}
	UInventoryComponent* BotInv = Bot->InventoryComponent;
	if (!BotInv)
	{
		return false;
	}

	AActor* SourceActor = nullptr;
	if (UInventoryComponent* CorpseInv = UInventoryComponent::FindCorpseInventoryOwningItem(Bot->GetWorld(), Item))
	{
		SourceActor = CorpseInv->GetOwner();
	}
	else
	{
		for (UObject* Outer = Item->GetOuter(); Outer; Outer = Outer->GetOuter())
		{
			if (AActor* A = Cast<AActor>(Outer))
			{
				SourceActor = A;
				break;
			}
		}
	}
	if (SourceActor && !BTZInventoryAuthorityPrivate::IsWithinDistance(Bot, SourceActor, MaxDistanceCm))
	{
		return false;
	}

	UInventoryComponent* SourceInv = nullptr;
	if (!UInventoryComponent::AuthorityPrepareLootDnDTransfer(Item, BotInv, Bot, SourceInv))
	{
		return false;
	}

	if (!BTZInventoryAuthorityPrivate::AuthorityTryPickupOrEquip(BotInv, Item, nullptr))
	{
		return false;
	}

	BotInv->PushInventoryReplicationNow();
	UBTZInventoryAuthorityService::AuthorityOptimizeBotInventory(Bot, Bot);
	BTZInventoryAuthorityPrivate::NotifyCorpseReplication(SourceInv);
	if (AContainerBase* Container = Cast<AContainerBase>(SourceActor))
	{
		Container->ForceNetUpdate();
	}
	return true;
}

bool UBTZInventoryAuthorityService::AuthorityTakeOneItemFromCorpse(
	UObject* WorldContextObject,
	APlayerCharacter* Bot,
	ABTZBaseCharacter* Corpse,
	float MaxDistanceCm)
{
	(void)WorldContextObject;
	if (!IsValid(Bot) || !IsValid(Corpse) || !Corpse->IsDead() || !Bot->HasAuthority())
	{
		return false;
	}
	if (!BTZInventoryAuthorityPrivate::IsWithinDistance(Bot, Corpse, MaxDistanceCm))
	{
		return false;
	}

	UInventoryComponent* CorpseInv = Corpse->FindComponentByClass<UInventoryComponent>();
	if (!CorpseInv)
	{
		return false;
	}

	TArray<UInventoryItemData*> Items;
	BTZInventoryAuthorityPrivate::CollectCorpseLootItems(CorpseInv, Items);
	UInventoryComponent* BotInv = Bot->InventoryComponent;
	for (UInventoryItemData* It : Items)
	{
		if (BotInv && !BotCanAcceptLootItem(BotInv, It))
		{
			continue;
		}
		if (AuthorityTakeItemToBot(WorldContextObject, Bot, It, MaxDistanceCm))
		{
			return true;
		}
	}
	return false;
}

bool UBTZInventoryAuthorityService::AuthorityTakeOneItemFromContainer(
	UObject* WorldContextObject,
	APlayerCharacter* Bot,
	AContainerBase* Container,
	float MaxDistanceCm)
{
	(void)WorldContextObject;
	if (!IsValid(Bot) || !IsValid(Container) || !Bot->HasAuthority())
	{
		return false;
	}
	if (!BTZInventoryAuthorityPrivate::IsWithinDistance(Bot, Container, MaxDistanceCm))
	{
		return false;
	}

	TArray<UInventoryItemData*> Items;
	BTZInventoryAuthorityPrivate::CollectContainerLootItems(Container, Items);
	UInventoryComponent* BotInv = Bot->InventoryComponent;
	for (UInventoryItemData* It : Items)
	{
		if (BotInv && !BotCanAcceptLootItem(BotInv, It))
		{
			continue;
		}
		if (AuthorityTakeItemToBot(WorldContextObject, Bot, It, MaxDistanceCm))
		{
			return true;
		}
	}
	return false;
}

bool UBTZInventoryAuthorityService::ActorHasRemainingLoot(AActor* SourceActor)
{
	if (!IsValid(SourceActor))
	{
		return false;
	}
	if (ABTZBaseCharacter* Corpse = Cast<ABTZBaseCharacter>(SourceActor))
	{
		if (!Corpse->IsDead())
		{
			return false;
		}
		if (UInventoryComponent* Inv = Corpse->FindComponentByClass<UInventoryComponent>())
		{
			TArray<UInventoryItemData*> Items;
			BTZInventoryAuthorityPrivate::CollectCorpseLootItems(Inv, Items);
			return Items.Num() > 0;
		}
		return false;
	}
	if (AContainerBase* Container = Cast<AContainerBase>(SourceActor))
	{
		TArray<UInventoryItemData*> Items;
		BTZInventoryAuthorityPrivate::CollectContainerLootItems(Container, Items);
		return Items.Num() > 0;
	}
	return false;
}

bool UBTZInventoryAuthorityService::ActorHasRemainingBotLoot(
	APlayerCharacter* Bot,
	AActor* SourceActor)
{
	if (!IsValid(Bot) || !IsValid(SourceActor))
	{
		return false;
	}
	UInventoryComponent* BotInv = Bot->InventoryComponent;
	if (!BotInv)
	{
		return false;
	}
	return BotCanLootActor(BotInv, SourceActor);
}

void UBTZInventoryAuthorityService::AuthorityOptimizeBotInventory(UObject* WorldContextObject, APlayerCharacter* Bot)
{
	(void)WorldContextObject;
	if (!IsValid(Bot) || !Bot->HasAuthority())
	{
		return;
	}
	UInventoryComponent* Inv = Bot->InventoryComponent;
	if (!Inv)
	{
		return;
	}

	TArray<UInventoryItemData*> Loose;
	BTZInventoryAuthorityPrivate::CollectLooseBotItems(Inv, Loose);
	BTZInventoryAuthorityPrivate::SortLootItemsByPriority(Loose);

	for (UInventoryItemData* Item : Loose)
	{
		if (UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
		{
			if (!Eq->bIsEquipped)
			{
				BTZInventoryAuthorityPrivate::AuthorityTryEquipEquippable(Inv, Eq, nullptr);
			}
		}
	}

	Loose.Reset();
	BTZInventoryAuthorityPrivate::CollectLooseBotItems(Inv, Loose);
	BTZInventoryAuthorityPrivate::SortLootItemsByPriority(Loose);

	// Перекладываем предметы из карманов в рюкзак / разгрузку / гриды модов, если появилось место.
	for (UInventoryItemData* Item : Loose)
	{
		if (!Item || Cast<UEquippableItemData>(Item))
		{
			continue;
		}
		Inv->TryPickupItem(Item);
	}

	Loose.Reset();
	BTZInventoryAuthorityPrivate::CollectLooseBotItems(Inv, Loose);
	BTZInventoryAuthorityPrivate::SortLootItemsByPriority(Loose);

	UEquipmentComponent* EqComp = Bot->FindComponentByClass<UEquipmentComponent>();

	for (UInventoryItemData* Item : Loose)
	{
		UEquipModBaseItemData* ArmorMod = Cast<UEquipModBaseItemData>(Item);
		if (!ArmorMod || Cast<UWpnModBaseItemData>(Item))
		{
			continue;
		}
		const FIntPoint Footprint = UEquippableItemData::GetModFootprint(ArmorMod);
		const bool bVestEquipped = Inv->GetEquippedItem(Vest) != nullptr;
		for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : Inv->EquipmentSlots)
		{
			UEquippableItemData* Armor = Pair.Value;
			// Не ставим моды на броню, если надета разгрузка
			if (Armor && Armor->EquipmentSlot == EEquipmentSlotType::Armor && bVestEquipped)
			{
				continue;
			}
			if (!Armor || !Armor->bIsModdable)
			{
				continue;
			}
			EnsureEquippableModSideGrids(Armor);
			if (Armor->ModSideGrids.Num() == 0)
			{
				continue;
			}

			UPrimitiveComponent* ArmorMeshPrim = nullptr;
			if (EqComp)
			{
				if (USceneComponent* Visual = EqComp->GetEquipmentVisualComponent(Pair.Key))
				{
					ArmorMeshPrim = Cast<UPrimitiveComponent>(Visual);
				}
			}

			for (int32 Side = 0; Side < Armor->ModSideGrids.Num(); ++Side)
			{
				const FArmorModSideGrid& Grid = Armor->ModSideGrids[Side];
				if (Grid.CellsX <= 0 || Grid.CellsY <= 0)
				{
					continue;
				}
				for (int32 CellY = 0; CellY < Grid.CellsY; ++CellY)
				{
					for (int32 CellX = 0; CellX < Grid.CellsX; ++CellX)
					{
						if (!Armor->CanInstallModAt(Side, CellX, CellY, Footprint))
						{
							continue;
						}
						if (!BotArmorModFootprintOnMeshSurface(ArmorMeshPrim, Grid, CellX, CellY, Footprint))
						{
							continue;
						}
						FInventoryNetDropLocation ArmorLoc;
						FInventoryNetDropLocation ModLoc;
						if (!Inv->TryBuildNetDropLocationFromItem(Armor, ArmorLoc)
							|| !Inv->TryBuildNetDropLocationFromItem(ArmorMod, ModLoc))
						{
							continue;
						}
						if (Inv->AuthorityInstallArmorMod(ArmorLoc, ModLoc, Side, CellX, CellY))
						{
							goto NextArmorMod;
						}
					}
				}
			}
		}
		NextArmorMod:;
	}

	BTZInventoryAuthorityPrivate::AuthorityBotOptimizeMagazines(Inv);

	Loose.Reset();
	BTZInventoryAuthorityPrivate::CollectLooseBotItems(Inv, Loose);
	BTZInventoryAuthorityPrivate::SortLootItemsByPriority(Loose);
	Loose.Sort([](const UInventoryItemData& A, const UInventoryItemData& B)
	{
		const UWpnModMagBaseItemData* MagA = Cast<UWpnModMagBaseItemData>(&A);
		const UWpnModMagBaseItemData* MagB = Cast<UWpnModMagBaseItemData>(&B);
		if (MagA && !MagB)
		{
			return true;
		}
		if (!MagA && MagB)
		{
			return false;
		}
		if (MagA && MagB)
		{
			return MagA->CurrentCapacity > MagB->CurrentCapacity;
		}
		return false;
	});

	for (UInventoryItemData* Item : Loose)
	{
		UWpnModBaseItemData* WpnMod = Cast<UWpnModBaseItemData>(Item);
		if (!WpnMod)
		{
			continue;
		}
		if (UWpnModMagBaseItemData* Mag = Cast<UWpnModMagBaseItemData>(WpnMod))
		{
			(void)Mag;
		}
		for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : Inv->EquipmentSlots)
		{
			UWeaponBaseItemData* Weapon = Cast<UWeaponBaseItemData>(Pair.Value);
			if (!Weapon || !Weapon->bIsModdable)
			{
				continue;
			}

			TArray<FName> CandidateSockets;
			if (const UWpnModMagBaseItemData* MagMod = Cast<UWpnModMagBaseItemData>(WpnMod))
			{
				const FName MagSocket = BotFindMagazineSocketForWeapon(Weapon, const_cast<UWpnModMagBaseItemData*>(MagMod));
				if (!MagSocket.IsNone())
				{
					CandidateSockets.Add(MagSocket);
				}
			}
			if (CandidateSockets.Num() == 0)
			{
				CollectWeaponMeshSocketNames(Weapon, CandidateSockets);
				if (CandidateSockets.Num() == 0)
				{
					CandidateSockets = WpnMod->AvailableSocketNames;
				}
			}

			for (const FName SocketName : CandidateSockets)
			{
				if (Weapon->ModSocketsHiddenFromModWindow.Contains(SocketName))
				{
					continue;
				}
				if (!WpnModAllowsSocket(WpnMod, SocketName))
				{
					continue;
				}
				if (!Weapon->CanInstallWeaponMod(SocketName, WpnMod))
				{
					continue;
				}
				FInventoryNetDropLocation WeaponLoc;
				FInventoryNetDropLocation ModLoc;
				if (!Inv->TryBuildNetDropLocationFromItem(Weapon, WeaponLoc)
					|| !Inv->TryBuildNetDropLocationFromItem(WpnMod, ModLoc))
				{
					continue;
				}
				if (Inv->AuthorityInstallWeaponMod(WeaponLoc, ModLoc, SocketName))
				{
					goto NextWpnMod;
				}
			}
		}
		NextWpnMod:;
	}

	Inv->PushInventoryReplicationNow();
	if (EqComp)
	{
		EqComp->RefreshEquippedItemMods(PrimaryWeapon);
		EqComp->RefreshEquippedItemMods(SecondaryWeapon);
		EqComp->RefreshEquippedItemMods(Holster);
		EqComp->RefreshEquippedItemMods(WeaponBack);
		EqComp->RefreshEquippedItemMods(Melee);
		EqComp->RefreshEquippedItemMods(Armor);
		EqComp->RefreshEquippedItemMods(Vest);
		EqComp->RefreshEquippedItemMods(Helmet);
	}
}
