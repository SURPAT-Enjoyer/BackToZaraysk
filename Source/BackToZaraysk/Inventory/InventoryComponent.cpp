#include "InventoryComponent.h"
#include "EquippableItemData.h"
#include "EquipmentSlotType.h"
#include "BackToZaraysk/GameData/Items/WeaponBase.h"
#include "BackToZaraysk/GameData/Items/PistolBase.h"
#include "InventoryItemData.h"
#include "BackToZaraysk/Inventory/InventoryStackSplit.h"
#include "BackToZaraysk/GameData/Items/WpnModBase.h"
#include "BackToZaraysk/GameData/Items/ItemBase.h"
#include "BackToZaraysk/Components/EquipmentComponent.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"
#include "BackToZaraysk/GameData/Items/EquipmentBase.h"
#include "BackToZaraysk/GameData/Items/EquipModBase.h"
#include "BackToZaraysk/Actors/ContainerBase.h"
#include "BackToZaraysk/Inventory/InventoryBlueprintLibrary.h"
#include "EngineUtils.h"
#include "BackToZaraysk/Characters/PlayerCharacter.h"
#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Characters/Controllers/BTZPlayerController.h"
#include "GameFramework/Character.h"
#include "GameFramework/Actor.h"
#include "UObject/UObjectGlobals.h"
#include "DrawDebugHelpers.h"
#include "Net/UnrealNetwork.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Components/SkeletalMeshComponent.h"
#include "BackToZaraysk/AI/Loadout/BTZBotLoadoutBuilder.h"
#include "BackToZaraysk/AI/Loadout/BTZBotLoadoutProfile.h"
#include "BackToZaraysk/Inventory/PickupReplicationUtils.h"

/** Сервер: как часто пересобирать RepEquipmentMirror / RepItemPositions (Гц). Репликация UE шлёт дельты; это гарантирует актуальность зеркал у владельца. */
static constexpr float InventoryMirrorFlushHz = 30.f;

// Forward declarations for helpers defined later in this file.
namespace InventoryStorageNet
{
	static bool RemoveFromContainerStorage(UWorld* World, UInventoryItemData* Item, AContainerBase*& OutContainer);
}
static void RefreshOpenedEquipModStorageUIForAllLocalControllers(UWorld* World);

namespace CorpseLootNet
{
	static bool IsItemInAnyCorpseInventory(UWorld* World, UInventoryItemData* Item)
	{
		if (!World || !Item)
		{
			return false;
		}
		for (TActorIterator<ABTZBaseCharacter> It(World); It; ++It)
		{
			ABTZBaseCharacter* Corpse = *It;
			if (!Corpse || !Corpse->IsDead())
			{
				continue;
			}
			if (const UInventoryComponent* Inv = Corpse->FindComponentByClass<UInventoryComponent>())
			{
				if (Inv->ContainsItem(Item))
				{
					return true;
				}
			}
		}
		return false;
	}

	static bool RemoveItemFromEverywhere(UWorld* World, UInventoryItemData* Item)
	{
		if (!World || !Item)
		{
			return false;
		}
		bool bRemoved = false;
		for (TActorIterator<ABTZBaseCharacter> It(World); It; ++It)
		{
			ABTZBaseCharacter* Corpse = *It;
			if (!Corpse || !Corpse->IsDead())
			{
				continue;
			}
			if (UInventoryComponent* Inv = Corpse->FindComponentByClass<UInventoryComponent>())
			{
				if (Inv->ContainsItem(Item))
				{
					// RemoveFromAnyStorage on a dead owner must not call back into this function.
					bRemoved |= Inv->RemoveFromAnyStorage(Item);
				}
			}
		}
		return bRemoved;
	}
}

namespace
{
	static void SnapActorToGround(UWorld* World, AActor* Actor, const FVector& DesiredLoc)
	{
		if (!World || !Actor)
		{
			return;
		}
		FCollisionQueryParams Params(SCENE_QUERY_STAT(InventoryDropSnap), false, Actor);
		FHitResult Hit;
		const FVector Start = DesiredLoc + FVector(0.f, 0.f, 200.f);
		const FVector End = DesiredLoc - FVector(0.f, 0.f, 5000.f);
		if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, Params))
		{
			const FVector Loc = Hit.ImpactPoint + FVector(0.f, 0.f, 2.f);
			Actor->SetActorLocation(Loc, false, nullptr, ETeleportType::TeleportPhysics);
		}
		else
		{
			Actor->SetActorLocation(DesiredLoc, false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	static void DisableDropPhysicsAndCollisions(AActor* SpawnedActor)
	{
		if (!SpawnedActor)
		{
			return;
		}
		// Цель: предмет просто "лежит" на земле, без физики и без депенетрации.
		if (AEquipmentBase* Equip = Cast<AEquipmentBase>(SpawnedActor))
		{
			if (Equip->Mesh)
			{
				Equip->Mesh->SetSimulatePhysics(false);
				Equip->Mesh->SetEnableGravity(false);
				Equip->Mesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
				Equip->Mesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
				Equip->Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
				Equip->Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
			}
			if (Equip->SkeletalMesh)
			{
				Equip->SkeletalMesh->SetSimulatePhysics(false);
				Equip->SkeletalMesh->SetEnableGravity(false);
				Equip->SkeletalMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
				Equip->SkeletalMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
				Equip->SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
				Equip->SkeletalMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
			}
			SpawnedActor->SetActorEnableCollision(true);
			return;
		}
		if (APickupBase* PB = Cast<APickupBase>(SpawnedActor))
		{
			PB->bEnablePhysics = false;
			// Use the actor's chosen physics component (Static or Skeletal).
			// Some pickups (e.g. AItemBase with SkeletalMesh) don't use PB->Mesh for collision.
			if (UPrimitiveComponent* Prim = PB->GetPickupPhysicsSyncComponent())
			{
				Prim->SetSimulatePhysics(false);
				Prim->SetEnableGravity(false);
				Prim->SetPhysicsLinearVelocity(FVector::ZeroVector);
				Prim->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
				Prim->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
				Prim->SetCollisionProfileName(TEXT("BlockAllDynamic"));
				Prim->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
			}
			PB->SetActorEnableCollision(true);
			return;
		}
		// Fallback
		SpawnedActor->SetActorEnableCollision(false);
	}

	static void NormalizeDropPhysics(UPrimitiveComponent* Prim)
	{
		if (!Prim)
		{
			return;
		}
		// Защита от "катапульты" при депенетрации (особенно для предметов с модами/большим мешем).
		Prim->SetUseCCD(true);
		Prim->SetEnableGravity(true);
		Prim->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Prim->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Prim->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		Prim->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

		// Сбрасываем накопленную скорость перед первым тиком физики.
		Prim->SetPhysicsLinearVelocity(FVector::ZeroVector);
		Prim->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);

		// Ограничим скорость депенетрации: иначе UE может "вытолкнуть" объект на огромной скорости.
		Prim->SetMaxDepenetrationVelocity(NAME_None, 400.f);
	}

	static void EnsureDroppedActorHasPhysics(AActor* SpawnedActor)
	{
		if (!SpawnedActor) return;
		if (AEquipmentBase* Equip = Cast<AEquipmentBase>(SpawnedActor))
		{
			Equip->SetActorHiddenInGame(false);
			if (Equip->Mesh)
			{
				NormalizeDropPhysics(Equip->Mesh);
				Equip->Mesh->SetSimulatePhysics(true);
				Equip->Mesh->AddImpulse(FVector(0.f, 0.f, 150.f), NAME_None, true);
			}
			if (Equip->SkeletalMesh)
			{
				NormalizeDropPhysics(Equip->SkeletalMesh);
				if (Equip->SkeletalMesh->GetPhysicsAsset())
				{
					Equip->SkeletalMesh->SetSimulatePhysics(true);
				}
			}
			return;
		}
		if (APickupBase* PB = Cast<APickupBase>(SpawnedActor))
		{
			if (UPrimitiveComponent* Prim = PB->GetPickupPhysicsSyncComponent())
			{
				Prim->SetPhysicsLinearVelocity(FVector::ZeroVector);
				Prim->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
				PB->ApplyWorldPickupPhysicsToComponent(Prim, true);
				Prim->AddImpulse(FVector(0.f, 0.f, 150.f), NAME_None, true);
			}
			PB->SetActorEnableCollision(true);
			return;
		}
	}

	static void StampItemPickupClassFromSpawnedActor(UInventoryItemData* ItemData, AActor* SpawnedActor)
	{
		if (!ItemData || !SpawnedActor)
		{
			return;
		}
		ItemData->AuthoritativePickupActorClass = SpawnedActor->GetClass();
		if (UEquippableItemData* Eq = Cast<UEquippableItemData>(ItemData))
		{
			Eq->PickupActorClass = SpawnedActor->GetClass();
		}
	}

	static void ApplyDroppedPickupVisuals(UInventoryComponent* Inv, AActor* SpawnedActor, UInventoryItemData* ItemData)
	{
		if (!SpawnedActor || !ItemData) return;
		if (AEquipmentBase* Equip = Cast<AEquipmentBase>(SpawnedActor))
		{
			if (Inv)
			{
				Inv->DetachInventoryItemForWorldActor(ItemData, Equip);
			}
			Equip->ItemClass = ItemData->GetClass();
			UEquipmentComponent::SetupDroppedEquipmentVisual(Equip, ItemData);
			// Важно: оборудование наследуется от PickupBase, но для него раньше не вызывались
			// sync/ready-флаги. Поэтому на клиенте ItemInstance/InstalledMods могли не приехать,
			// и моды визуально не отображались.
			Equip->MarkServerPickupReadyForClients();
			Equip->SyncItemInstanceReplication();
			Equip->AuthoritySetDropVisualSoftPathFromItem(ItemData);
			Equip->ForceNetUpdate();
			return;
		}
		if (APickupBase* Pickup = Cast<APickupBase>(SpawnedActor))
		{
			if (Inv)
			{
				Inv->DetachInventoryItemForWorldActor(ItemData, Pickup);
			}
			Pickup->ItemClass = ItemData->GetClass();
			Pickup->ItemInstance = ItemData;
			Pickup->ApplyItemInstanceVisuals();
			Pickup->MarkServerPickupReadyForClients();
			Pickup->SyncItemInstanceReplication();
			Pickup->ForceNetUpdate();
			Pickup->AuthoritySetDropVisualSoftPathFromItem(ItemData);
		}
	}

	static UClass* ResolveSoftClassPathToClass(const FSoftClassPath& Path, UClass* RequiredBase)
	{
		if (!Path.IsValid())
		{
			return nullptr;
		}
		if (UClass* C = Cast<UClass>(Path.ResolveObject()))
		{
			if (C && (!RequiredBase || C->IsChildOf(RequiredBase)))
			{
				return C;
			}
		}
		if (UObject* Loaded = Path.TryLoad())
		{
			if (UClass* C = Cast<UClass>(Loaded))
			{
				if (!RequiredBase || C->IsChildOf(RequiredBase))
				{
					return C;
				}
			}
		}
		return nullptr;
	}

	static uint32 ComputeEquipmentMirrorSignature(const TArray<FRepEquipmentMirrorSlot>& Mirror)
	{
		uint32 H = GetTypeHash(Mirror.Num());
		for (const FRepEquipmentMirrorSlot& R : Mirror)
		{
			H = HashCombine(H, GetTypeHash(R.Slot));
			H = HashCombine(H, GetTypeHash(R.DisplayName.ToString()));
			H = HashCombine(H, GetTypeHash(R.ItemDataClassPath.ToString()));
			H = HashCombine(H, GetTypeHash(R.PickupActorClassPath.ToString()));
			H = HashCombine(H, GetTypeHash(R.bHasAdditionalStorage));
			H = HashCombine(H, GetTypeHash(R.AdditionalGridSize));
			H = HashCombine(H, GetTypeHash(R.AdditionalGrids.Num()));
			for (const FIntPoint& P : R.AdditionalGrids)
			{
				H = HashCombine(H, GetTypeHash(P.X));
				H = HashCombine(H, GetTypeHash(P.Y));
			}
			H = HashCombine(H, GetTypeHash(R.AdditionalGridOffsets.Num()));
			for (const FIntPoint& P : R.AdditionalGridOffsets)
			{
				H = HashCombine(H, GetTypeHash(P.X));
				H = HashCombine(H, GetTypeHash(P.Y));
			}
			H = HashCombine(H, GetTypeHash(R.WeightKg));
			H = HashCombine(H, GetTypeHash(R.bRotatable));
			H = HashCombine(H, GetTypeHash(R.bIsModdable));
			H = HashCombine(H, GetTypeHash(R.EquippedMeshPath.ToString()));
			H = HashCombine(H, GetTypeHash(R.WorldMeshPath.ToString()));
			H = HashCombine(H, GetTypeHash(R.IconPath.ToString()));
			H = HashCombine(H, GetTypeHash(R.AttachSocketName));
			H = HashCombine(H, GetTypeHash(R.AttachInHandSocketName));
			H = HashCombine(H, GetTypeHash(R.RelativeTransform.GetTranslation()));
			{
				const FRotator Rr = R.RelativeTransform.Rotator();
				H = HashCombine(H, GetTypeHash(Rr.Pitch));
				H = HashCombine(H, GetTypeHash(Rr.Yaw));
				H = HashCombine(H, GetTypeHash(Rr.Roll));
			}
			H = HashCombine(H, GetTypeHash(R.SizeInCellsX));
			H = HashCombine(H, GetTypeHash(R.SizeInCellsY));
			H = HashCombine(H, GetTypeHash(R.WeaponInventoryBaseCellsX));
			H = HashCombine(H, GetTypeHash(R.WeaponInventoryBaseCellsY));
			H = HashCombine(H, GetTypeHash(R.ModSideGridsMirror.Num()));
			H = HashCombine(H, GetTypeHash(R.InstalledModsMirror.Num()));
			for (const FRepMirrorInstalledMod& M : R.InstalledModsMirror)
			{
				H = HashCombine(H, GetTypeHash(M.SideIndex));
				H = HashCombine(H, GetTypeHash(M.CellX));
				H = HashCombine(H, GetTypeHash(M.CellY));
				H = HashCombine(H, GetTypeHash(M.FootprintX));
				H = HashCombine(H, GetTypeHash(M.FootprintY));
				H = HashCombine(H, GetTypeHash(M.ModItemClassPath.ToString()));
				H = HashCombine(H, GetTypeHash(M.ModWorldMeshPath.ToString()));
				H = HashCombine(H, GetTypeHash(M.AttachmentGridOrigin));
				H = HashCombine(H, GetTypeHash(M.bHasAdditionalStorage));
				H = HashCombine(H, GetTypeHash(M.AdditionalGridSize));
				H = HashCombine(H, GetTypeHash(M.AdditionalGrids.Num()));
				for (const FIntPoint& P : M.AdditionalGrids)
				{
					H = HashCombine(H, GetTypeHash(P.X));
					H = HashCombine(H, GetTypeHash(P.Y));
				}
				H = HashCombine(H, GetTypeHash(M.AdditionalGridOffsets.Num()));
				for (const FIntPoint& P : M.AdditionalGridOffsets)
				{
					H = HashCombine(H, GetTypeHash(P.X));
					H = HashCombine(H, GetTypeHash(P.Y));
				}
			}
			H = HashCombine(H, GetTypeHash(R.InstalledWeaponModsMirror.Num()));
			for (const FRepMirrorInstalledWeaponMod& Wm : R.InstalledWeaponModsMirror)
			{
				H = HashCombine(H, GetTypeHash(Wm.SocketName));
				H = HashCombine(H, GetTypeHash(Wm.ModItemClassPath.ToString()));
				H = HashCombine(H, GetTypeHash(Wm.ModWorldMeshPath.ToString()));
				H = HashCombine(H, GetTypeHash(Wm.AddMaxRange));
				H = HashCombine(H, GetTypeHash(Wm.AddSightingRange));
				H = HashCombine(H, GetTypeHash(Wm.AddEffectiveRange));
				H = HashCombine(H, GetTypeHash(Wm.AddHeat));
				H = HashCombine(H, GetTypeHash(Wm.AddJamChance));
				H = HashCombine(H, GetTypeHash(Wm.AddWearoutFactor));
				H = HashCombine(H, GetTypeHash(Wm.AddWearoutChance));
				H = HashCombine(H, GetTypeHash(Wm.Muzzle_AddAccuracyMoa));
				H = HashCombine(H, GetTypeHash(Wm.Muzzle_AddErgonomics));
				H = HashCombine(H, GetTypeHash(Wm.Muzzle_AddRecoilVertical));
				H = HashCombine(H, GetTypeHash(Wm.Muzzle_AddRecoilHorizontal));
				H = HashCombine(H, GetTypeHash(Wm.Muzzle_AddRapidity));
				H = HashCombine(H, GetTypeHash(Wm.Muzzle_AddMuzzleVelocity));
				H = HashCombine(H, GetTypeHash(Wm.Muzzle_Suppression));
				H = HashCombine(H, GetTypeHash(Wm.Mag_AddErgonomics));
			}
			H = HashCombine(H, GetTypeHash(R.AdditionalStorageItemsMirror.Num()));
			for (const FRepAdditionalStorageItemRow& A : R.AdditionalStorageItemsMirror)
			{
				H = HashCombine(H, GetTypeHash(A.Item));
				H = HashCombine(H, GetTypeHash(A.GridIdx));
				H = HashCombine(H, GetTypeHash(A.CellX));
				H = HashCombine(H, GetTypeHash(A.CellY));
				H = HashCombine(H, GetTypeHash(A.bRot));
			}

			// Firearm state must affect signature so client rebuilds stubs when chambers change.
			H = HashCombine(H, GetTypeHash(R.FirearmCurrentChamberCapacity));
			H = HashCombine(H, GetTypeHash(R.FirearmLoadedAmmoItemDataClassPath.ToString()));

			H = HashCombine(H, GetTypeHash(R.Firearm_VerticalRecoil));
			H = HashCombine(H, GetTypeHash(R.Firearm_HorizontalRecoil));
			H = HashCombine(H, GetTypeHash(R.Firearm_AccuracyMoa));
			H = HashCombine(H, GetTypeHash(R.Firearm_MuzzleVelocityMps));
			H = HashCombine(H, GetTypeHash(R.Firearm_Ergonomics));
			H = HashCombine(H, GetTypeHash(R.Firearm_Rapidity));
			H = HashCombine(H, GetTypeHash(R.Firearm_SightingRangeM));
			H = HashCombine(H, GetTypeHash(R.Firearm_EffectiveRangeM));
			H = HashCombine(H, GetTypeHash(R.Firearm_MaxRangeM));
			H = HashCombine(H, GetTypeHash(R.Firearm_HeatFactor));
			H = HashCombine(H, GetTypeHash(R.Firearm_WearoutFactor));
			H = HashCombine(H, GetTypeHash(R.Firearm_WearoutChance));
			H = HashCombine(H, GetTypeHash(R.Firearm_JamRate));
		}
		return H;
	}

	static uint32 ComputeEquipmentMirrorVisualSignature(const TArray<FRepEquipmentMirrorSlot>& Mirror)
	{
		// Same as ComputeEquipmentMirrorSignature, but excludes volatile runtime firearm state
		// so the owning client's equipped visuals don't get torn down/rebuilt on every shot.
		uint32 H = GetTypeHash(Mirror.Num());
		for (const FRepEquipmentMirrorSlot& R : Mirror)
		{
			H = HashCombine(H, GetTypeHash(R.Slot));
			H = HashCombine(H, GetTypeHash(R.DisplayName.ToString()));
			H = HashCombine(H, GetTypeHash(R.ItemDataClassPath.ToString()));
			H = HashCombine(H, GetTypeHash(R.PickupActorClassPath.ToString()));
			H = HashCombine(H, GetTypeHash(R.bHasAdditionalStorage));
			H = HashCombine(H, GetTypeHash(R.AdditionalGridSize));
			H = HashCombine(H, GetTypeHash(R.AdditionalGrids.Num()));
			for (const FIntPoint& P : R.AdditionalGrids)
			{
				H = HashCombine(H, GetTypeHash(P.X));
				H = HashCombine(H, GetTypeHash(P.Y));
			}
			H = HashCombine(H, GetTypeHash(R.AdditionalGridOffsets.Num()));
			for (const FIntPoint& P : R.AdditionalGridOffsets)
			{
				H = HashCombine(H, GetTypeHash(P.X));
				H = HashCombine(H, GetTypeHash(P.Y));
			}
			H = HashCombine(H, GetTypeHash(R.WeightKg));
			H = HashCombine(H, GetTypeHash(R.bRotatable));
			H = HashCombine(H, GetTypeHash(R.bIsModdable));
			H = HashCombine(H, GetTypeHash(R.EquippedMeshPath.ToString()));
			H = HashCombine(H, GetTypeHash(R.WorldMeshPath.ToString()));
			H = HashCombine(H, GetTypeHash(R.IconPath.ToString()));
			H = HashCombine(H, GetTypeHash(R.AttachSocketName));
			H = HashCombine(H, GetTypeHash(R.AttachInHandSocketName));
			H = HashCombine(H, GetTypeHash(R.RelativeTransform.GetTranslation()));
			{
				const FRotator Rr = R.RelativeTransform.Rotator();
				H = HashCombine(H, GetTypeHash(Rr.Pitch));
				H = HashCombine(H, GetTypeHash(Rr.Yaw));
				H = HashCombine(H, GetTypeHash(Rr.Roll));
			}
			H = HashCombine(H, GetTypeHash(R.SizeInCellsX));
			H = HashCombine(H, GetTypeHash(R.SizeInCellsY));
			H = HashCombine(H, GetTypeHash(R.WeaponInventoryBaseCellsX));
			H = HashCombine(H, GetTypeHash(R.WeaponInventoryBaseCellsY));
			H = HashCombine(H, GetTypeHash(R.ModSideGridsMirror.Num()));
			H = HashCombine(H, GetTypeHash(R.InstalledModsMirror.Num()));
			for (const FRepMirrorInstalledMod& M : R.InstalledModsMirror)
			{
				H = HashCombine(H, GetTypeHash(M.SideIndex));
				H = HashCombine(H, GetTypeHash(M.CellX));
				H = HashCombine(H, GetTypeHash(M.CellY));
				H = HashCombine(H, GetTypeHash(M.FootprintX));
				H = HashCombine(H, GetTypeHash(M.FootprintY));
				H = HashCombine(H, GetTypeHash(M.ModItemClassPath.ToString()));
				H = HashCombine(H, GetTypeHash(M.ModWorldMeshPath.ToString()));
				H = HashCombine(H, GetTypeHash(M.AttachmentGridOrigin));
				H = HashCombine(H, GetTypeHash(M.bHasAdditionalStorage));
				H = HashCombine(H, GetTypeHash(M.AdditionalGridSize));
				H = HashCombine(H, GetTypeHash(M.AdditionalGrids.Num()));
				for (const FIntPoint& P : M.AdditionalGrids)
				{
					H = HashCombine(H, GetTypeHash(P.X));
					H = HashCombine(H, GetTypeHash(P.Y));
				}
				H = HashCombine(H, GetTypeHash(M.AdditionalGridOffsets.Num()));
				for (const FIntPoint& P : M.AdditionalGridOffsets)
				{
					H = HashCombine(H, GetTypeHash(P.X));
					H = HashCombine(H, GetTypeHash(P.Y));
				}
			}
			H = HashCombine(H, GetTypeHash(R.InstalledWeaponModsMirror.Num()));
			for (const FRepMirrorInstalledWeaponMod& Wm : R.InstalledWeaponModsMirror)
			{
				H = HashCombine(H, GetTypeHash(Wm.SocketName));
				H = HashCombine(H, GetTypeHash(Wm.ModItemClassPath.ToString()));
				H = HashCombine(H, GetTypeHash(Wm.ModWorldMeshPath.ToString()));
				H = HashCombine(H, GetTypeHash(Wm.AddMaxRange));
				H = HashCombine(H, GetTypeHash(Wm.AddSightingRange));
				H = HashCombine(H, GetTypeHash(Wm.AddEffectiveRange));
				H = HashCombine(H, GetTypeHash(Wm.AddHeat));
				H = HashCombine(H, GetTypeHash(Wm.AddJamChance));
				H = HashCombine(H, GetTypeHash(Wm.AddWearoutFactor));
				H = HashCombine(H, GetTypeHash(Wm.AddWearoutChance));
				H = HashCombine(H, GetTypeHash(Wm.Muzzle_AddAccuracyMoa));
				H = HashCombine(H, GetTypeHash(Wm.Muzzle_AddErgonomics));
				H = HashCombine(H, GetTypeHash(Wm.Muzzle_AddRecoilVertical));
				H = HashCombine(H, GetTypeHash(Wm.Muzzle_AddRecoilHorizontal));
				H = HashCombine(H, GetTypeHash(Wm.Muzzle_AddRapidity));
				H = HashCombine(H, GetTypeHash(Wm.Muzzle_AddMuzzleVelocity));
				H = HashCombine(H, GetTypeHash(Wm.Muzzle_Suppression));
				H = HashCombine(H, GetTypeHash(Wm.Mag_AddErgonomics));
			}
			H = HashCombine(H, GetTypeHash(R.AdditionalStorageItemsMirror.Num()));
			for (const FRepAdditionalStorageItemRow& A : R.AdditionalStorageItemsMirror)
			{
				H = HashCombine(H, GetTypeHash(A.Item));
				H = HashCombine(H, GetTypeHash(A.GridIdx));
				H = HashCombine(H, GetTypeHash(A.CellX));
				H = HashCombine(H, GetTypeHash(A.CellY));
				H = HashCombine(H, GetTypeHash(A.bRot));
			}

			// Firearm base stats affect "Details" but aren't volatile in the same way as chamber count.
			H = HashCombine(H, GetTypeHash(R.Firearm_VerticalRecoil));
			H = HashCombine(H, GetTypeHash(R.Firearm_HorizontalRecoil));
			H = HashCombine(H, GetTypeHash(R.Firearm_AccuracyMoa));
			H = HashCombine(H, GetTypeHash(R.Firearm_MuzzleVelocityMps));
			H = HashCombine(H, GetTypeHash(R.Firearm_Ergonomics));
			H = HashCombine(H, GetTypeHash(R.Firearm_Rapidity));
			H = HashCombine(H, GetTypeHash(R.Firearm_SightingRangeM));
			H = HashCombine(H, GetTypeHash(R.Firearm_EffectiveRangeM));
			H = HashCombine(H, GetTypeHash(R.Firearm_MaxRangeM));
			H = HashCombine(H, GetTypeHash(R.Firearm_HeatFactor));
			H = HashCombine(H, GetTypeHash(R.Firearm_WearoutFactor));
			H = HashCombine(H, GetTypeHash(R.Firearm_WearoutChance));
			H = HashCombine(H, GetTypeHash(R.Firearm_JamRate));
		}
		return H;
	}
}

UAmmoBaseItemData* UInventoryComponent::FindAmmoStackWithRoomForClass(
	const UClass* AmmoDataClass,
	const TSubclassOf<AActor> PreferredPickupActorClass,
	EFirearmCaliber PreferredCaliber,
	int32 PreferredMaxStack)
{
	if (!AmmoDataClass)
	{
		return nullptr;
	}
	PreferredMaxStack = FMath::Max(1, PreferredMaxStack);
	auto IsSameAmmoType = [&](const UAmmoBaseItemData* Ammo) -> bool
	{
		if (!Ammo)
		{
			return false;
		}
		if (PreferredCaliber != EFirearmCaliber::None && Ammo->Caliber != PreferredCaliber)
		{
			return false;
		}

		// If we have a preferred pickup actor class, try to match by it,
		// but allow fallback to ItemData class match when either side lacks a stamped pickup class.
		if (PreferredPickupActorClass)
		{
			if (Ammo->AuthoritativePickupActorClass == PreferredPickupActorClass)
			{
				return true;
			}
			// Fallback: same ItemData class (covers stacks created via code paths without pickup stamping).
			return (Ammo->GetClass() == AmmoDataClass);
		}

		return (Ammo->GetClass() == AmmoDataClass);
	};
	auto Consider = [&](const TArray<TObjectPtr<UInventoryItemData>>& Arr) -> UAmmoBaseItemData*
	{
		for (UInventoryItemData* It : Arr)
		{
			UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(It);
			if (!Ammo)
			{
				continue;
			}
			if (!IsSameAmmoType(Ammo))
			{
				continue;
			}
			const int32 MaxStack = FMath::Max(1, FMath::Max(Ammo->MaxStack, PreferredMaxStack));
			// If this stack was created via a path that didn't carry MaxStack (often ends up as 1),
			// repair it server-side so the client sees the same stackability.
			if (GetOwner() && GetOwner()->HasAuthority() && Ammo->MaxStack < PreferredMaxStack)
			{
				Ammo->MaxStack = PreferredMaxStack;
			}
			if (Ammo->CurrentStack < MaxStack)
			{
				return Ammo;
			}
		}
		return nullptr;
	};

	if (UAmmoBaseItemData* A = Consider(BackpackItems)) return A;
	if (UAmmoBaseItemData* A = Consider(BeltStorageItems)) return A;
	if (UAmmoBaseItemData* A = Consider(Pocket1Items)) return A;
	if (UAmmoBaseItemData* A = Consider(Pocket2Items)) return A;
	if (UAmmoBaseItemData* A = Consider(Pocket3Items)) return A;
	if (UAmmoBaseItemData* A = Consider(Pocket4Items)) return A;

	for (const TPair<TObjectPtr<UInventoryItemData>, int32>& Pair : ItemPositions)
	{
		UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(Pair.Key.Get());
		if (!Ammo)
		{
			continue;
		}
		if (!IsSameAmmoType(Ammo))
		{
			continue;
		}
		const int32 MaxStack = FMath::Max(1, FMath::Max(Ammo->MaxStack, PreferredMaxStack));
		if (GetOwner() && GetOwner()->HasAuthority() && Ammo->MaxStack < PreferredMaxStack)
		{
			Ammo->MaxStack = PreferredMaxStack;
		}
		if (Ammo->CurrentStack < MaxStack)
		{
			return Ammo;
		}
	}

	// Equipped storages
	const TArray<EEquipmentSlotType> Slots = { Vest, Backpack, Belt, Armor, Helmet };
	for (const EEquipmentSlotType S : Slots)
	{
		if (UEquippableItemData* Eq = GetEquippedItem(S))
		{
			const TArray<UInventoryItemData*> Items = GetEquipmentStorageItems(Eq);
			for (UInventoryItemData* It : Items)
			{
				UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(It);
				if (!Ammo)
				{
					continue;
				}
				if (!IsSameAmmoType(Ammo))
				{
					continue;
				}
				const int32 MaxStack = FMath::Max(1, FMath::Max(Ammo->MaxStack, PreferredMaxStack));
				if (GetOwner() && GetOwner()->HasAuthority() && Ammo->MaxStack < PreferredMaxStack)
				{
					Ammo->MaxStack = PreferredMaxStack;
				}
				if (Ammo->CurrentStack < MaxStack)
				{
					return Ammo;
				}
			}
		}
	}
	if (UEquippableItemData* ArmorItem = GetEquippedItem(Armor))
	{
		for (const FInstalledArmorMod& InstalledMod : ArmorItem->InstalledMods)
		{
			if (UEquipModBaseItemData* ModStorage = Cast<UEquipModBaseItemData>(InstalledMod.ModItemData))
			{
				if (UAmmoBaseItemData* A = Consider(ModStorage->PersistentStorage))
				{
					return A;
				}
			}
		}
	}
	return nullptr;
}

namespace
{
	static UAmmoBaseItemData* FindAmmoStackWithRoundsForCaliber(
		UInventoryComponent* Inv,
		const EFirearmCaliber Caliber)
	{
		if (!Inv || Caliber == EFirearmCaliber::None)
		{
			return nullptr;
		}
		auto Consider = [&](const TArray<TObjectPtr<UInventoryItemData>>& Arr) -> UAmmoBaseItemData*
		{
			for (UInventoryItemData* It : Arr)
			{
				UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(It);
				if (Ammo && Ammo->Caliber == Caliber && Ammo->CurrentStack > 0)
				{
					return Ammo;
				}
			}
			return nullptr;
		};

		if (UAmmoBaseItemData* A = Consider(Inv->BackpackItems)) { return A; }
		if (UAmmoBaseItemData* A = Consider(Inv->BeltStorageItems)) { return A; }
		if (UAmmoBaseItemData* A = Consider(Inv->Pocket1Items)) { return A; }
		if (UAmmoBaseItemData* A = Consider(Inv->Pocket2Items)) { return A; }
		if (UAmmoBaseItemData* A = Consider(Inv->Pocket3Items)) { return A; }
		if (UAmmoBaseItemData* A = Consider(Inv->Pocket4Items)) { return A; }

		for (const TPair<TObjectPtr<UInventoryItemData>, int32>& Pair : Inv->ItemPositions)
		{
			UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(Pair.Key.Get());
			if (Ammo && Ammo->Caliber == Caliber && Ammo->CurrentStack > 0)
			{
				return Ammo;
			}
		}

		const TArray<EEquipmentSlotType> Slots = { Vest, Backpack, Belt, Armor, Helmet };
		for (const EEquipmentSlotType S : Slots)
		{
			if (UEquippableItemData* Eq = Inv->GetEquippedItem(S))
			{
				for (UInventoryItemData* It : Inv->GetEquipmentStorageItems(Eq))
				{
					UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(It);
					if (Ammo && Ammo->Caliber == Caliber && Ammo->CurrentStack > 0)
					{
						return Ammo;
					}
				}
			}
		}
		if (UEquippableItemData* ArmorItem = Inv->GetEquippedItem(Armor))
		{
			for (const FInstalledArmorMod& InstalledMod : ArmorItem->InstalledMods)
			{
				if (UEquipModBaseItemData* ModStorage = Cast<UEquipModBaseItemData>(InstalledMod.ModItemData))
				{
					if (UAmmoBaseItemData* A = Consider(ModStorage->PersistentStorage))
					{
						return A;
					}
				}
			}
		}
		return nullptr;
	}
}

bool UInventoryComponent::AuthorityBotTopOffMagazine(UWpnModMagBaseItemData* Mag)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Mag)
	{
		return false;
	}
	if (Mag->AmmoCapacity <= 0)
	{
		return false;
	}
	if (Mag->Caliber == EFirearmCaliber::None && Mag->LoadedAmmoItemDataClassPath.IsValid())
	{
		if (UClass* AmmoCls = Cast<UClass>(Mag->LoadedAmmoItemDataClassPath.TryLoad()))
		{
			if (const UAmmoBaseItemData* AmmoCDO = Cast<UAmmoBaseItemData>(AmmoCls->GetDefaultObject()))
			{
				Mag->Caliber = AmmoCDO->Caliber;
			}
		}
	}
	if (Mag->Caliber == EFirearmCaliber::None)
	{
		return false;
	}
	if (Mag->CurrentCapacity >= Mag->AmmoCapacity)
	{
		return false;
	}

	MagazineCycle_Stop(Mag);

	bool bLoadedAny = false;
	while (Mag->CurrentCapacity < Mag->AmmoCapacity)
	{
		UAmmoBaseItemData* Source = nullptr;
		if (Mag->LoadedAmmoItemDataClassPath.IsValid())
		{
			if (UClass* AmmoCls = Cast<UClass>(Mag->LoadedAmmoItemDataClassPath.TryLoad()))
			{
				Source = FindAmmoStackWithRoomForClass(
					AmmoCls,
					Mag->LoadedAmmoAuthoritativePickupActorClass,
					Mag->Caliber,
					Mag->LoadedAmmoMaxStack);
			}
		}
		if (!Source)
		{
			Source = FindAmmoStackWithRoundsForCaliber(this, Mag->Caliber);
		}
		if (!Source)
		{
			break;
		}
		if (!MagazineCycle_TickLoad(Mag, Source))
		{
			break;
		}
		bLoadedAny = true;
	}

	if (bLoadedAny)
	{
		PushInventoryReplicationNow();
	}
	return bLoadedAny;
}

void UInventoryComponent::MagazineCycle_Stop(UWpnModMagBaseItemData* Mag)
{
	if (!Mag)
	{
		return;
	}
	Mag->bCycleActive = false;
	Mag->bCycleLoading = false;
	if (FMagazineCycleSession* Sess = MagazineSessions.Find(Mag))
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(Sess->Timer);
		}
		MagazineSessions.Remove(Mag);
	}
}

bool UInventoryComponent::MagazineCycle_TickLoad(UWpnModMagBaseItemData* Mag, UAmmoBaseItemData* Source)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Mag || !Source)
	{
		return false;
	}
	if (Source->CurrentStack <= 0)
	{
		return false;
	}
	if (Mag->AmmoCapacity <= 0 || Mag->CurrentCapacity >= Mag->AmmoCapacity)
	{
		return false;
	}
	if (Mag->Caliber == EFirearmCaliber::None || Source->Caliber != Mag->Caliber)
	{
		return false;
	}

	// Establish loaded ammo type + carry instance overrides for later unload.
	// Must be kept in sync even if the mag already had some previous value.
	Mag->LoadedAmmoItemDataClassPath = FSoftClassPath(Source->GetClass());
	Mag->LoadedAmmoMaxStack = FMath::Max(1, Source->MaxStack);
	Mag->LoadedAmmoIcon = Source->Icon;
	Mag->LoadedAmmoWorldMesh = Source->WorldMesh;
	Mag->LoadedAmmoAuthoritativePickupActorClass = Source->AuthoritativePickupActorClass;
	// Keep runtime ammo modifiers too (ammo "type" can be represented by instance overrides).
	Mag->LoadedAmmo_AddRecoil = Source->AddRecoil;
	Mag->LoadedAmmo_AddAccuracy = Source->AddAccuracy;
	Mag->LoadedAmmo_AddRapidity = Source->AddRapidity;
	Mag->LoadedAmmo_MuzzleVelocity = Source->MuzzleVelocity;
	Mag->LoadedAmmo_AddHeat = Source->AddHeat;
	Mag->LoadedAmmo_WearoutFactor = Source->WearoutFactor;
	Mag->LoadedAmmo_WearoutChance = Source->WearoutChance;
	Mag->LoadedAmmo_JamChance = Source->JamChance;
	Mag->LoadedAmmo_RicochetChance = Source->RicochetChance;
	Mag->LoadedAmmo_RicochetMinAngleDeg = Source->RicochetMinAngleDeg;
	Mag->LoadedAmmo_RicochetMaxAngleDeg = Source->RicochetMaxAngleDeg;
	Mag->LoadedAmmo_RicochetEnergyLoss = Source->RicochetEnergyLoss;
	Mag->LoadedAmmo_DamageHuman = Source->DamageHuman;
	Mag->LoadedAmmo_WeightKg = Source->WeightKg;
	Mag->LoadedAmmo_BulletDiameterMm = Source->BulletDiameterMm;
	Mag->LoadedAmmo_BulletLengthMm = Source->BulletLengthMm;
	Mag->LoadedAmmo_MagnusCoef = Source->MagnusCoef;
	Mag->LoadedAmmo_BallisticModel = Source->BallisticModel;
	Mag->LoadedAmmo_BallisticCoefficient = Source->BallisticCoefficient;
	Mag->LoadedAmmo_PenetrationMmRHA = Source->PenetrationMmRHA;
	Mag->LoadedAmmo_PenetrationEnergyLossPerCm = Source->PenetrationEnergyLossPerCm;

	// Move one round.
	Source->CurrentStack = FMath::Max(0, Source->CurrentStack - 1);
	Mag->CurrentCapacity = FMath::Clamp(Mag->CurrentCapacity + 1, 0, FMath::Max(0, Mag->AmmoCapacity));

	// Consume empty stack.
	if (Source->CurrentStack <= 0)
	{
		AContainerBase* PrevContainer = nullptr;
		const bool bRemovedFromExternal = InventoryStorageNet::RemoveFromContainerStorage(GetWorld(), Source, PrevContainer);
		if (!bRemovedFromExternal)
		{
			RemoveFromAnyStorage(Source);
			UnregisterInventoryItemFromReplication(Source);
		}
		Source->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_DoNotDirty);
		if (PrevContainer)
		{
			PrevContainer->ForceNetUpdate();
		}
	}

	PushInventoryReplicationNow();
	RefreshOpenedEquipModStorageUIForAllLocalControllers(GetWorld());

	// Continue until full or source empty.
	return (Mag->CurrentCapacity < Mag->AmmoCapacity) && (Source->CurrentStack > 0);
}

bool UInventoryComponent::MagazineCycle_TickUnload(UWpnModMagBaseItemData* Mag)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Mag)
	{
		return false;
	}
	if (Mag->CurrentCapacity <= 0)
	{
		Mag->CurrentCapacity = 0;
		Mag->LoadedAmmoItemDataClassPath = FSoftClassPath();
		Mag->LoadedAmmoMaxStack = 1;
		Mag->LoadedAmmoIcon = nullptr;
		Mag->LoadedAmmoWorldMesh = nullptr;
		Mag->LoadedAmmoAuthoritativePickupActorClass = nullptr;
		return false;
	}
	UClass* AmmoClass = Mag->LoadedAmmoItemDataClassPath.IsValid() ? Cast<UClass>(Mag->LoadedAmmoItemDataClassPath.TryLoad()) : nullptr;
	if (!AmmoClass || !AmmoClass->IsChildOf(UAmmoBaseItemData::StaticClass()))
	{
		// Can't materialize ammo; stop.
		return false;
	}

	// Try to find a non-full stack.
	UAmmoBaseItemData* Target = FindAmmoStackWithRoomForClass(
		AmmoClass,
		Mag->LoadedAmmoAuthoritativePickupActorClass,
		Mag->Caliber,
		Mag->LoadedAmmoMaxStack);
	if (Target)
	{
		const int32 MaxStack = FMath::Max(1, FMath::Max(Target->MaxStack, Mag->LoadedAmmoMaxStack));
		Target->CurrentStack = FMath::Clamp(Target->CurrentStack + 1, 0, MaxStack);
	}
	else
	{
		// Create a new stack and try to pick it up (will place into storages or drop to world if no space).
		AActor* OwnerActor = GetOwner();
		UInventoryItemData* NewItem = NewObject<UInventoryItemData>(OwnerActor, AmmoClass);
		UAmmoBaseItemData* NewAmmo = Cast<UAmmoBaseItemData>(NewItem);
		if (!NewAmmo)
		{
			return false;
		}
		// Init from CDO (defaults), just set 1 round.
		NewAmmo->CurrentStack = 1;
		NewAmmo->Caliber = Mag->Caliber;
		// Apply the exact same instance overrides we observed while loading into this magazine.
		// This guarantees that unload-created stacks match the stacks created by world pickup logic.
		NewAmmo->Icon = Mag->LoadedAmmoIcon;
		NewAmmo->WorldMesh = Mag->LoadedAmmoWorldMesh;
		NewAmmo->AuthoritativePickupActorClass = Mag->LoadedAmmoAuthoritativePickupActorClass;
		// Preserve runtime ammo modifiers too.
		NewAmmo->AddRecoil = Mag->LoadedAmmo_AddRecoil;
		NewAmmo->AddAccuracy = Mag->LoadedAmmo_AddAccuracy;
		NewAmmo->AddRapidity = Mag->LoadedAmmo_AddRapidity;
		NewAmmo->MuzzleVelocity = Mag->LoadedAmmo_MuzzleVelocity;
		NewAmmo->AddHeat = Mag->LoadedAmmo_AddHeat;
		NewAmmo->WearoutFactor = Mag->LoadedAmmo_WearoutFactor;
		NewAmmo->WearoutChance = Mag->LoadedAmmo_WearoutChance;
		NewAmmo->JamChance = Mag->LoadedAmmo_JamChance;
		NewAmmo->RicochetChance = Mag->LoadedAmmo_RicochetChance;
		NewAmmo->RicochetMinAngleDeg = Mag->LoadedAmmo_RicochetMinAngleDeg;
		NewAmmo->RicochetMaxAngleDeg = Mag->LoadedAmmo_RicochetMaxAngleDeg;
		NewAmmo->RicochetEnergyLoss = Mag->LoadedAmmo_RicochetEnergyLoss;
		NewAmmo->DamageHuman = Mag->LoadedAmmo_DamageHuman;

		RegisterInventoryItemForReplication(NewAmmo);
		if (!TryPickupItem(NewAmmo))
		{
			// TryPickupItem already drops if needed; keep going.
		}
	}

	Mag->CurrentCapacity = FMath::Max(0, Mag->CurrentCapacity - 1);
	if (Mag->CurrentCapacity <= 0)
	{
		Mag->CurrentCapacity = 0;
		Mag->LoadedAmmoItemDataClassPath = FSoftClassPath();
		Mag->LoadedAmmo_AddRecoil = 0.f;
		Mag->LoadedAmmo_AddAccuracy = 0.f;
		Mag->LoadedAmmo_AddRapidity = 0.f;
		Mag->LoadedAmmo_MuzzleVelocity = 0;
		Mag->LoadedAmmo_AddHeat = 0.f;
		Mag->LoadedAmmo_WearoutFactor = 0.f;
		Mag->LoadedAmmo_WearoutChance = 0.f;
		Mag->LoadedAmmo_JamChance = 0.f;
		Mag->LoadedAmmo_RicochetChance = 0.f;
		Mag->LoadedAmmo_RicochetMinAngleDeg = 0.f;
		Mag->LoadedAmmo_RicochetMaxAngleDeg = 0.f;
		Mag->LoadedAmmo_RicochetEnergyLoss = 0.f;
		Mag->LoadedAmmo_DamageHuman = 0.f;
		Mag->LoadedAmmo_WeightKg = 0.f;
		Mag->LoadedAmmo_BulletDiameterMm = 0.f;
		Mag->LoadedAmmo_BulletLengthMm = 0.f;
		Mag->LoadedAmmo_MagnusCoef = 0.f;
		Mag->LoadedAmmo_BallisticModel = EBallisticModel::G7;
		Mag->LoadedAmmo_BallisticCoefficient = 0.f;
		Mag->LoadedAmmo_PenetrationMmRHA = 0.f;
		Mag->LoadedAmmo_PenetrationEnergyLossPerCm = 0.f;
		Mag->LoadedAmmoMaxStack = 1;
		Mag->LoadedAmmoIcon = nullptr;
		Mag->LoadedAmmoWorldMesh = nullptr;
		Mag->LoadedAmmoAuthoritativePickupActorClass = nullptr;
	}

	PushInventoryReplicationNow();
	RefreshOpenedEquipModStorageUIForAllLocalControllers(GetWorld());
	return (Mag->CurrentCapacity > 0);
}

bool UInventoryComponent::AuthorityStartLoadMagazine(
	UWpnModMagBaseItemData* MagazineMaybeNull,
	const FInventoryNetDropLocation& MagazineFallbackLoc,
	UAmmoBaseItemData* SourceAmmoMaybeNull,
	const FInventoryNetDropLocation& SourceAmmoFallbackLoc)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return false;
	}
	auto IsInExternalStorage = [&](UInventoryItemData* Ptr) -> bool
	{
		if (!Ptr) return false;
		if (NetIsOwnedItem(Ptr)) return true;
		if (UWorld* W = GetWorld())
		{
			for (TActorIterator<AContainerBase> It(W); It; ++It)
			{
				AContainerBase* C = *It;
				if (!C) continue;
				if (UEquipModBaseItemData* SD = C->GetStorageData())
				{
					if (SD->PersistentStorage.Contains(Ptr)) return true;
				}
			}
			for (TActorIterator<AEquipmentBase> ItEq(W); ItEq; ++ItEq)
			{
				AEquipmentBase* EqActor = *ItEq;
				if (!EqActor) continue;
				if (UEquippableItemData* EqData = Cast<UEquippableItemData>(EqActor->ItemInstance))
				{
					if (EqData->PersistentStorage.Contains(Ptr)) return true;
				}
			}
			if (CorpseLootNet::IsItemInAnyCorpseInventory(W, Ptr))
			{
				return true;
			}
		}
		return false;
	};

	UInventoryItemData* MagResolved =
		(MagazineMaybeNull && (NetIsOwnedItem(MagazineMaybeNull) || IsInExternalStorage(MagazineMaybeNull)))
			? Cast<UInventoryItemData>(MagazineMaybeNull)
			: ResolveItemFromNetDropLocation(MagazineFallbackLoc);
	UInventoryItemData* AmmoResolved =
		(SourceAmmoMaybeNull && (NetIsOwnedItem(SourceAmmoMaybeNull) || IsInExternalStorage(SourceAmmoMaybeNull)))
			? Cast<UInventoryItemData>(SourceAmmoMaybeNull)
			: ResolveItemFromNetDropLocation(SourceAmmoFallbackLoc);

	UWpnModMagBaseItemData* Mag = Cast<UWpnModMagBaseItemData>(MagResolved);
	UAmmoBaseItemData* Source = Cast<UAmmoBaseItemData>(AmmoResolved);
	if (!Mag)
	{
		return false;
	}
	if (Mag->Caliber == EFirearmCaliber::None && Mag->LoadedAmmoItemDataClassPath.IsValid())
	{
		if (UClass* AmmoCls = Cast<UClass>(Mag->LoadedAmmoItemDataClassPath.TryLoad()))
		{
			if (const UAmmoBaseItemData* AmmoCDO = Cast<UAmmoBaseItemData>(AmmoCls->GetDefaultObject()))
			{
				Mag->Caliber = AmmoCDO->Caliber;
			}
		}
	}
	// Auto-resolve ammo stack when caller passes Source=null (bots, magazine top-up RPCs).
	if (!Source)
	{
		if (Mag->LoadedAmmoItemDataClassPath.IsValid())
		{
			if (UClass* AmmoCls = Cast<UClass>(Mag->LoadedAmmoItemDataClassPath.TryLoad()))
			{
				Source = FindAmmoStackWithRoomForClass(
					AmmoCls,
					Mag->LoadedAmmoAuthoritativePickupActorClass,
					Mag->Caliber,
					Mag->LoadedAmmoMaxStack);
			}
		}
		if (!Source)
		{
			Source = FindAmmoStackWithRoundsForCaliber(this, Mag->Caliber);
		}
	}
	if (!Source)
	{
		return false;
	}
	if (Mag->Caliber == EFirearmCaliber::None || Source->Caliber != Mag->Caliber)
	{
		return false;
	}
	if (Mag->AmmoCapacity <= 0 || Mag->CurrentCapacity >= Mag->AmmoCapacity)
	{
		return false;
	}
	const float Speed = FMath::Max(0.001f, Mag->LoadSpeed);
	const float Interval = 1.0f / Speed;

	MagazineCycle_Stop(Mag);
	Mag->bCycleActive = true;
	Mag->bCycleLoading = true;
	FMagazineCycleSession Sess;
	Sess.Magazine = Mag;
	Sess.SourceAmmo = Source;
	Sess.bLoading = true;
	Sess.bUnloading = false;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			Sess.Timer,
			FTimerDelegate::CreateWeakLambda(this, [this, Mag, Source]()
			{
				const bool bContinue = MagazineCycle_TickLoad(Mag, Source);
				if (!bContinue)
				{
					MagazineCycle_Stop(Mag);
				}
			}),
			Interval,
			true);
	}

	MagazineSessions.Add(Mag, Sess);
	return true;
}

bool UInventoryComponent::AuthorityStartUnloadMagazine(
	UWpnModMagBaseItemData* MagazineMaybeNull,
	const FInventoryNetDropLocation& MagazineFallbackLoc)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return false;
	}
	auto IsInExternalStorage = [&](UInventoryItemData* Ptr) -> bool
	{
		if (!Ptr) return false;
		if (NetIsOwnedItem(Ptr)) return true;
		if (UWorld* W = GetWorld())
		{
			for (TActorIterator<AContainerBase> It(W); It; ++It)
			{
				AContainerBase* C = *It;
				if (!C) continue;
				if (UEquipModBaseItemData* SD = C->GetStorageData())
				{
					if (SD->PersistentStorage.Contains(Ptr)) return true;
				}
			}
			for (TActorIterator<AEquipmentBase> ItEq(W); ItEq; ++ItEq)
			{
				AEquipmentBase* EqActor = *ItEq;
				if (!EqActor) continue;
				if (UEquippableItemData* EqData = Cast<UEquippableItemData>(EqActor->ItemInstance))
				{
					if (EqData->PersistentStorage.Contains(Ptr)) return true;
				}
			}
			if (CorpseLootNet::IsItemInAnyCorpseInventory(W, Ptr))
			{
				return true;
			}
		}
		return false;
	};

	UInventoryItemData* MagResolved =
		(MagazineMaybeNull && (NetIsOwnedItem(MagazineMaybeNull) || IsInExternalStorage(MagazineMaybeNull)))
			? Cast<UInventoryItemData>(MagazineMaybeNull)
			: ResolveItemFromNetDropLocation(MagazineFallbackLoc);

	UWpnModMagBaseItemData* Mag = Cast<UWpnModMagBaseItemData>(MagResolved);
	if (!Mag)
	{
		return false;
	}
	if (Mag->CurrentCapacity <= 0)
	{
		return false;
	}

	const float Speed = FMath::Max(0.001f, Mag->LoadSpeed) * 2.0f;
	const float Interval = 1.0f / Speed;

	MagazineCycle_Stop(Mag);
	Mag->bCycleActive = true;
	Mag->bCycleLoading = false;
	FMagazineCycleSession Sess;
	Sess.Magazine = Mag;
	Sess.bLoading = false;
	Sess.bUnloading = true;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			Sess.Timer,
			FTimerDelegate::CreateWeakLambda(this, [this, Mag]()
			{
				const bool bContinue = MagazineCycle_TickUnload(Mag);
				if (!bContinue)
				{
					MagazineCycle_Stop(Mag);
				}
			}),
			Interval,
			true);
	}
	MagazineSessions.Add(Mag, Sess);
	return true;
}

bool UInventoryComponent::AuthorityLoadAmmoIntoFirearmChambers(
	UFirearmBaseItemData* FirearmMaybeNull,
	const FInventoryNetDropLocation& FirearmFallbackLoc,
	UAmmoBaseItemData* SourceAmmoMaybeNull,
	const FInventoryNetDropLocation& SourceAmmoFallbackLoc)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return false;
	}

	// Allow external storages too (containers / dropped equipment)
	auto IsInExternalStorage = [&](UInventoryItemData* Ptr) -> bool
	{
		if (!Ptr) return false;
		if (NetIsOwnedItem(Ptr)) return true;
		if (UWorld* W = GetWorld())
		{
			for (TActorIterator<AContainerBase> It(W); It; ++It)
			{
				AContainerBase* C = *It;
				if (!C) continue;
				if (UEquipModBaseItemData* SD = C->GetStorageData())
				{
					if (SD->PersistentStorage.Contains(Ptr)) return true;
				}
			}
			for (TActorIterator<AEquipmentBase> ItEq(W); ItEq; ++ItEq)
			{
				AEquipmentBase* EqActor = *ItEq;
				if (!EqActor) continue;
				if (UEquippableItemData* EqData = Cast<UEquippableItemData>(EqActor->ItemInstance))
				{
					if (EqData->PersistentStorage.Contains(Ptr)) return true;
				}
			}
			if (CorpseLootNet::IsItemInAnyCorpseInventory(W, Ptr))
			{
				return true;
			}
		}
		return false;
	};

	UInventoryItemData* FirearmResolved =
		(FirearmMaybeNull && (NetIsOwnedItem(FirearmMaybeNull) || IsInExternalStorage(FirearmMaybeNull)))
			? Cast<UInventoryItemData>(FirearmMaybeNull)
			: ResolveItemFromNetDropLocation(FirearmFallbackLoc);
	UInventoryItemData* AmmoResolved =
		(SourceAmmoMaybeNull && (NetIsOwnedItem(SourceAmmoMaybeNull) || IsInExternalStorage(SourceAmmoMaybeNull)))
			? Cast<UInventoryItemData>(SourceAmmoMaybeNull)
			: ResolveItemFromNetDropLocation(SourceAmmoFallbackLoc);

	UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(FirearmResolved);
	UAmmoBaseItemData* Source = Cast<UAmmoBaseItemData>(AmmoResolved);
	if (!Firearm || !Source || Source->CurrentStack <= 0)
	{
		return false;
	}
	if (Firearm->Caliber == EFirearmCaliber::None || Source->Caliber != Firearm->Caliber)
	{
		return false;
	}

	const int32 Chambers = FMath::Max(0, Firearm->Chambers);
	const int32 ChamberCap = FMath::Max(1, Firearm->ChamberCapacity);
	const int32 TotalCap = Chambers * ChamberCap;
	if (TotalCap <= 0)
	{
		return false;
	}

	Firearm->CurrentChamberCapacity = FMath::Clamp(Firearm->CurrentChamberCapacity, 0, TotalCap);
	const int32 Free = FMath::Max(0, TotalCap - Firearm->CurrentChamberCapacity);
	if (Free <= 0)
	{
		return false;
	}

	const int32 ToLoad = FMath::Clamp(Source->CurrentStack, 0, Free);
	if (ToLoad <= 0)
	{
		return false;
	}

	// Establish loaded ammo type for later unload (client context menu uses it).
	Firearm->LoadedAmmoItemDataClassPath = FSoftClassPath(Source->GetClass());
	// Copy runtime ammo modifiers (ammo types are often configured via instance overrides, not CDO).
	Firearm->LoadedAmmo_AddRecoil = Source->AddRecoil;
	Firearm->LoadedAmmo_AddAccuracy = Source->AddAccuracy;
	Firearm->LoadedAmmo_AddRapidity = Source->AddRapidity;
	Firearm->LoadedAmmo_MuzzleVelocity = Source->MuzzleVelocity;
	Firearm->LoadedAmmo_AddHeat = Source->AddHeat;
	Firearm->LoadedAmmo_WearoutFactor = Source->WearoutFactor;
	Firearm->LoadedAmmo_WearoutChance = Source->WearoutChance;
	Firearm->LoadedAmmo_JamChance = Source->JamChance;
	Firearm->LoadedAmmo_RicochetChance = Source->RicochetChance;
	Firearm->LoadedAmmo_RicochetMinAngleDeg = Source->RicochetMinAngleDeg;
	Firearm->LoadedAmmo_RicochetMaxAngleDeg = Source->RicochetMaxAngleDeg;
	Firearm->LoadedAmmo_RicochetEnergyLoss = Source->RicochetEnergyLoss;
	Firearm->LoadedAmmo_DamageHuman = Source->DamageHuman;
	Firearm->LoadedAmmo_WeightKg = Source->WeightKg;
	Firearm->LoadedAmmo_BulletDiameterMm = Source->BulletDiameterMm;
	Firearm->LoadedAmmo_BulletLengthMm = Source->BulletLengthMm;
	Firearm->LoadedAmmo_MagnusCoef = Source->MagnusCoef;
	Firearm->LoadedAmmo_BallisticModel = Source->BallisticModel;
	Firearm->LoadedAmmo_BallisticCoefficient = Source->BallisticCoefficient;
	Firearm->LoadedAmmo_PenetrationMmRHA = Source->PenetrationMmRHA;
	Firearm->LoadedAmmo_PenetrationEnergyLossPerCm = Source->PenetrationEnergyLossPerCm;

	Firearm->CurrentChamberCapacity += ToLoad;
	Source->CurrentStack -= ToLoad;

	// Consume empty stack.
	if (Source->CurrentStack <= 0)
	{
		AContainerBase* PrevContainer = nullptr;
		const bool bRemovedFromExternal = InventoryStorageNet::RemoveFromContainerStorage(GetWorld(), Source, PrevContainer);
		if (!bRemovedFromExternal)
		{
			RemoveFromAnyStorage(Source);
			UnregisterInventoryItemFromReplication(Source);
		}
		Source->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_DoNotDirty);
		if (PrevContainer)
		{
			PrevContainer->ForceNetUpdate();
		}
	}

	PushInventoryReplicationNow();
	RefreshOpenedEquipModStorageUIForAllLocalControllers(GetWorld());
	return true;
}

bool UInventoryComponent::AuthorityUnloadFirearmChambers(
	UFirearmBaseItemData* FirearmMaybeNull,
	const FInventoryNetDropLocation& FirearmFallbackLoc)
{
	FString Dummy;
	return AuthorityUnloadFirearmChambers_Debug(FirearmMaybeNull, FirearmFallbackLoc, Dummy);
}

bool UInventoryComponent::AuthorityUnloadFirearmChambers_Debug(
	UFirearmBaseItemData* FirearmMaybeNull,
	const FInventoryNetDropLocation& FirearmFallbackLoc,
	FString& OutReason)
{
	OutReason = TEXT("unknown");
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		OutReason = TEXT("no authority owner");
		return false;
	}

	auto IsInExternalStorage = [&](UInventoryItemData* Ptr) -> bool
	{
		if (!Ptr) return false;
		if (NetIsOwnedItem(Ptr)) return true;
		if (UWorld* W = GetWorld())
		{
			for (TActorIterator<AContainerBase> It(W); It; ++It)
			{
				AContainerBase* C = *It;
				if (!C) continue;
				if (UEquipModBaseItemData* SD = C->GetStorageData())
				{
					if (SD->PersistentStorage.Contains(Ptr)) return true;
				}
			}
			for (TActorIterator<AEquipmentBase> ItEq(W); ItEq; ++ItEq)
			{
				AEquipmentBase* EqActor = *ItEq;
				if (!EqActor) continue;
				if (UEquippableItemData* EqData = Cast<UEquippableItemData>(EqActor->ItemInstance))
				{
					if (EqData->PersistentStorage.Contains(Ptr)) return true;
				}
			}
			if (CorpseLootNet::IsItemInAnyCorpseInventory(W, Ptr))
			{
				return true;
			}
		}
		return false;
	};

	UInventoryItemData* FirearmResolved =
		(FirearmMaybeNull && (NetIsOwnedItem(FirearmMaybeNull) || IsInExternalStorage(FirearmMaybeNull)))
			? Cast<UInventoryItemData>(FirearmMaybeNull)
			: ResolveItemFromNetDropLocation(FirearmFallbackLoc);
	UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(FirearmResolved);
	if (!Firearm)
	{
		OutReason = TEXT("resolve firearm failed");
		return false;
	}

	const int32 Chambers = FMath::Max(0, Firearm->Chambers);
	const int32 ChamberCap = FMath::Max(1, Firearm->ChamberCapacity);
	const int32 TotalCap = Chambers * ChamberCap;
	if (TotalCap <= 0)
	{
		OutReason = FString::Printf(TEXT("invalid totalcap chambers=%d chambercap=%d"), Chambers, ChamberCap);
		return false;
	}

	Firearm->CurrentChamberCapacity = FMath::Clamp(Firearm->CurrentChamberCapacity, 0, TotalCap);
	int32 Remaining = Firearm->CurrentChamberCapacity;
	if (Remaining <= 0)
	{
		OutReason = TEXT("empty chambers");
		return false;
	}

	UClass* AmmoClass = Firearm->LoadedAmmoItemDataClassPath.IsValid() ? Cast<UClass>(Firearm->LoadedAmmoItemDataClassPath.TryLoad()) : nullptr;
	if (!AmmoClass || !AmmoClass->IsChildOf(UAmmoBaseItemData::StaticClass()))
	{
		OutReason = FString::Printf(TEXT("loaded ammo class invalid: '%s'"),
			*Firearm->LoadedAmmoItemDataClassPath.ToString());
		return false;
	}

	// Unload into existing stacks with room; otherwise create new stacks.
	while (Remaining > 0)
	{
		if (UAmmoBaseItemData* Target = FindAmmoStackWithRoomForClass(AmmoClass))
		{
			const int32 MaxStack = FMath::Max(1, Target->MaxStack);
			const int32 FreeInStack = FMath::Max(0, MaxStack - Target->CurrentStack);
			const int32 Add = FMath::Min(Remaining, FreeInStack);
			if (Add > 0)
			{
				Target->CurrentStack += Add;
				Remaining -= Add;
				continue;
			}
		}

		// Create a new stack and try to place it.
		AActor* OwnerActor = GetOwner();
		UInventoryItemData* NewItem = NewObject<UInventoryItemData>(OwnerActor, AmmoClass);
		UAmmoBaseItemData* NewAmmo = Cast<UAmmoBaseItemData>(NewItem);
		if (!NewAmmo)
		{
			break;
		}
		const int32 MaxStack = FMath::Max(1, NewAmmo->MaxStack);
		const int32 Amount = FMath::Min(Remaining, MaxStack);
		NewAmmo->CurrentStack = Amount;
		RegisterInventoryItemForReplication(NewAmmo);
		TryPickupItem(NewAmmo); // if no space: drops to world in your existing logic
		Remaining -= Amount;
	}

	const int32 Unloaded = Firearm->CurrentChamberCapacity - Remaining;
	Firearm->CurrentChamberCapacity = FMath::Max(0, Remaining);
	if (Firearm->CurrentChamberCapacity <= 0)
	{
		Firearm->LoadedAmmoItemDataClassPath = FSoftClassPath();
		Firearm->LoadedAmmo_AddRecoil = 0.f;
		Firearm->LoadedAmmo_AddAccuracy = 0.f;
		Firearm->LoadedAmmo_AddRapidity = 0.f;
		Firearm->LoadedAmmo_MuzzleVelocity = 0.f;
		Firearm->LoadedAmmo_AddHeat = 0.f;
		Firearm->LoadedAmmo_WearoutFactor = 0.f;
		Firearm->LoadedAmmo_WearoutChance = 0.f;
		Firearm->LoadedAmmo_JamChance = 0.f;
		Firearm->LoadedAmmo_RicochetChance = 0.f;
		Firearm->LoadedAmmo_RicochetMinAngleDeg = 0.f;
		Firearm->LoadedAmmo_RicochetMaxAngleDeg = 0.f;
		Firearm->LoadedAmmo_RicochetEnergyLoss = 0.f;
		Firearm->LoadedAmmo_DamageHuman = 0.f;
		Firearm->LoadedAmmo_WeightKg = 0.f;
		Firearm->LoadedAmmo_BulletDiameterMm = 0.f;
		Firearm->LoadedAmmo_BulletLengthMm = 0.f;
		Firearm->LoadedAmmo_MagnusCoef = 0.f;
		Firearm->LoadedAmmo_BallisticModel = EBallisticModel::G7;
		Firearm->LoadedAmmo_BallisticCoefficient = 0.f;
		Firearm->LoadedAmmo_PenetrationMmRHA = 0.f;
		Firearm->LoadedAmmo_PenetrationEnergyLossPerCm = 0.f;
	}

	if (Unloaded <= 0)
	{
		OutReason = TEXT("no rounds unloaded (no space?)");
		return false;
	}

	PushInventoryReplicationNow();
	RefreshOpenedEquipModStorageUIForAllLocalControllers(GetWorld());
	OutReason = FString::Printf(TEXT("unloaded=%d remaining=%d ammo=%s"), Unloaded, Remaining, *AmmoClass->GetName());
	return true;
}

// Вспомогательный хелпер для доступа к массиву кармана по индексу (1..4)
static TArray<TObjectPtr<UInventoryItemData>>* GetPocketArrayByIndex(UInventoryComponent* Comp, int32 PocketIndex);

static void RefreshOwningClientInventoryUI(UInventoryComponent* Inv)
{
	if (!Inv)
	{
		return;
	}
	APawn* Pawn = Cast<APawn>(Inv->GetOwner());
	if (!Pawn || !Pawn->IsLocallyControlled())
	{
		return;
	}
	if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(Pawn->GetController()))
	{
		PC->RequestInventoryUIRefreshAfterReplication();
	}
}

static void RefreshOpenedEquipModStorageUIForAllLocalControllers(UWorld* World)
{
	if (!World || World->IsNetMode(NM_DedicatedServer))
	{
		return;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC && PC->IsLocalController())
		{
			if (ABTZPlayerController* BTZ = Cast<ABTZPlayerController>(PC))
			{
				BTZ->RefreshOpenedEquipModStorageUI();
			}
		}
	}
}

namespace
{
	static FIntPoint VestMiniGridSizeByIndexLocal(const UEquippableItemData* VestData, int32 GridIdx)
	{
		if (VestData && VestData->AdditionalGrids.Num() > 0 && VestData->AdditionalGrids.IsValidIndex(GridIdx))
		{
			const FIntPoint P = VestData->AdditionalGrids[GridIdx];
			return FIntPoint(FMath::Max(1, P.X), FMath::Max(1, P.Y));
		}
		if (GridIdx == 2 || GridIdx == 3)
		{
			return FIntPoint(1, 2);
		}
		return FIntPoint(1, 1);
	}

	static bool GetVestPlacementLocal(const UEquippableItemData* VestData, const UInventoryItemData* Item, int32& OutGridIdx, FIntPoint& OutLocalCell)
	{
		if (!VestData || !Item)
		{
			return false;
		}

		const int32* GridPtr = VestData->PersistentGridByItem.Find(Item);
		if (!GridPtr)
		{
			GridPtr = VestData->StoredGridByItem.Find(Item);
		}

		const FIntPoint* CellPtr = VestData->PersistentCellByItem.Find(Item);
		if (!CellPtr)
		{
			CellPtr = VestData->StoredCellByItem.Find(Item);
		}

		if (!CellPtr && !GridPtr)
		{
			return false;
		}

		if (GridPtr)
		{
			OutGridIdx = *GridPtr;
			OutLocalCell = CellPtr ? *CellPtr : FIntPoint(0, 0);
			return true;
		}

		OutGridIdx = CellPtr->X;
		OutLocalCell = FIntPoint(0, CellPtr->Y);
		return true;
	}

	static bool GetVestRotationLocal(const UEquippableItemData* VestData, const UInventoryItemData* Item, bool& bOutRotated)
	{
		bOutRotated = false;
		if (!VestData || !Item)
		{
			return false;
		}
		if (const bool* R = VestData->PersistentRotByItem.Find(Item))
		{
			bOutRotated = *R;
			return true;
		}
		if (const bool* R2 = VestData->StoredRotByItem.Find(Item))
		{
			bOutRotated = *R2;
			return true;
		}
		return false;
	}

	static bool IsAreaFreeInVestMiniGridLocal(const UEquippableItemData* VestData, int32 GridIdx, int32 StartCellX, int32 StartCellY,
		int32 SizeX, int32 SizeY, const UInventoryItemData* IgnoredItem)
	{
		if (!VestData)
		{
			return false;
		}
		const int32 MaxGrids = (VestData->AdditionalGrids.Num() > 0) ? VestData->AdditionalGrids.Num() : 6;
		if (GridIdx < 0 || GridIdx >= MaxGrids)
		{
			return false;
		}

		const FIntPoint GridSize = VestMiniGridSizeByIndexLocal(VestData, GridIdx);
		if (StartCellX < 0 || StartCellY < 0)
		{
			return false;
		}
		if (StartCellX + SizeX > GridSize.X || StartCellY + SizeY > GridSize.Y)
		{
			return false;
		}

		for (const TPair<TObjectPtr<UInventoryItemData>, FIntPoint>& Pair : VestData->StoredCellByItem)
		{
			UInventoryItemData* Other = Pair.Key;
			if (!Other || Other == IgnoredItem)
			{
				continue;
			}

			int32 OtherGridIdx = INDEX_NONE;
			FIntPoint OtherCell(0, 0);
			if (!GetVestPlacementLocal(VestData, Other, OtherGridIdx, OtherCell))
			{
				continue;
			}
			if (OtherGridIdx != GridIdx)
			{
				continue;
			}

			bool bOtherRot = false;
			GetVestRotationLocal(VestData, Other, bOtherRot);
			const int32 OtherSizeX = bOtherRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
			const int32 OtherSizeY = bOtherRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);

			const bool bOverlapX = !(StartCellX + SizeX <= OtherCell.X || OtherCell.X + OtherSizeX <= StartCellX);
			const bool bOverlapY = !(StartCellY + SizeY <= OtherCell.Y || OtherCell.Y + OtherSizeY <= StartCellY);
			if (bOverlapX && bOverlapY)
			{
				return false;
			}
		}
		return true;
	}

	static FIntPoint BackpackMiniGridSizeByIndexLocal(const UEquippableItemData* BackpackData, int32 GridIdx)
	{
		if (BackpackData && BackpackData->AdditionalGrids.Num() > 0 && BackpackData->AdditionalGrids.IsValidIndex(GridIdx))
		{
			const FIntPoint P = BackpackData->AdditionalGrids[GridIdx];
			return FIntPoint(FMath::Max(1, P.X), FMath::Max(1, P.Y));
		}
		if (BackpackData)
		{
			return FIntPoint(FMath::Max(1, BackpackData->AdditionalGridSize.X), FMath::Max(1, BackpackData->AdditionalGridSize.Y));
		}
		return FIntPoint(1, 1);
	}

	static bool GetBackpackPlacementLocal(const UEquippableItemData* BackpackData, const UInventoryItemData* Item, int32& OutGridIdx, FIntPoint& OutLocalCell)
	{
		if (!BackpackData || !Item)
		{
			return false;
		}
		const int32* GridPtr = BackpackData->PersistentGridByItem.Find(Item);
		if (!GridPtr)
		{
			GridPtr = BackpackData->StoredGridByItem.Find(Item);
		}
		const FIntPoint* CellPtr = BackpackData->PersistentCellByItem.Find(Item);
		if (!CellPtr)
		{
			CellPtr = BackpackData->StoredCellByItem.Find(Item);
		}
		if (!CellPtr && !GridPtr)
		{
			return false;
		}
		OutGridIdx = GridPtr ? *GridPtr : 0;
		OutLocalCell = CellPtr ? *CellPtr : FIntPoint(0, 0);
		return true;
	}

	static bool GetBackpackRotationLocal(const UEquippableItemData* BackpackData, const UInventoryItemData* Item, bool& bOutRotated)
	{
		bOutRotated = false;
		if (!BackpackData || !Item)
		{
			return false;
		}
		if (const bool* R = BackpackData->PersistentRotByItem.Find(Item))
		{
			bOutRotated = *R;
			return true;
		}
		if (const bool* R2 = BackpackData->StoredRotByItem.Find(Item))
		{
			bOutRotated = *R2;
			return true;
		}
		return false;
	}

	static bool IsAreaFreeInBackpackMiniGridLocal(const UEquippableItemData* BackpackData, int32 GridIdx, int32 StartCellX, int32 StartCellY,
		int32 SizeX, int32 SizeY, const UInventoryItemData* IgnoredItem)
	{
		if (!BackpackData)
		{
			return false;
		}
		const int32 MaxGrids = (BackpackData->AdditionalGrids.Num() > 0) ? BackpackData->AdditionalGrids.Num() : 1;
		if (GridIdx < 0 || GridIdx >= MaxGrids)
		{
			return false;
		}
		const FIntPoint GridSize = BackpackMiniGridSizeByIndexLocal(BackpackData, GridIdx);
		if (StartCellX < 0 || StartCellY < 0)
		{
			return false;
		}
		if (StartCellX + SizeX > GridSize.X || StartCellY + SizeY > GridSize.Y)
		{
			return false;
		}
		bool bOccupied = false;
		TSet<const UInventoryItemData*> CheckedOccupants;
		auto CheckOccupant = [&](UInventoryItemData* Other)
		{
			if (!Other || Other == IgnoredItem || CheckedOccupants.Contains(Other))
			{
				return;
			}
			CheckedOccupants.Add(Other);

			int32 OtherGridIdx = 0;
			FIntPoint OtherCell(0, 0);
			if (!GetBackpackPlacementLocal(BackpackData, Other, OtherGridIdx, OtherCell))
			{
				if (!BackpackData->PersistentStorage.Contains(Other))
				{
					return;
				}
				OtherGridIdx = 0;
				OtherCell = FIntPoint(0, 0);
			}
			if (OtherGridIdx != GridIdx)
			{
				return;
			}
			bool bOtherRot = false;
			GetBackpackRotationLocal(BackpackData, Other, bOtherRot);
			const int32 OtherSizeX = bOtherRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
			const int32 OtherSizeY = bOtherRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);
			const bool bOverlapX = !(StartCellX + SizeX <= OtherCell.X || OtherCell.X + OtherSizeX <= StartCellX);
			const bool bOverlapY = !(StartCellY + SizeY <= OtherCell.Y || OtherCell.Y + OtherSizeY <= StartCellY);
			if (bOverlapX && bOverlapY)
			{
				bOccupied = true;
			}
		};
		for (UInventoryItemData* Stored : BackpackData->PersistentStorage)
		{
			CheckOccupant(Stored);
		}
		for (const TPair<TObjectPtr<UInventoryItemData>, FIntPoint>& Pair : BackpackData->StoredCellByItem)
		{
			CheckOccupant(Pair.Key);
		}
		return !bOccupied;
	}

	static TArray<FIntPoint> GetEquipStorageGridSizesLocal(const UEquippableItemData* Equip)
	{
		TArray<FIntPoint> Grids;
		if (!Equip)
		{
			return Grids;
		}
		if (Equip->AdditionalGrids.Num() > 0)
		{
			return Equip->AdditionalGrids;
		}
		Grids.Add(FIntPoint(FMath::Max(1, Equip->AdditionalGridSize.X), FMath::Max(1, Equip->AdditionalGridSize.Y)));
		return Grids;
	}

	static void ApplyEquipStoragePlacementLocal(UEquippableItemData* Equip, UInventoryItemData* Item, int32 GridIdx, int32 CellX, int32 CellY, bool bRot)
	{
		if (!Equip || !Item)
		{
			return;
		}
		Equip->StoredGridByItem.Add(Item, GridIdx);
		Equip->PersistentGridByItem.Add(Item, GridIdx);
		Equip->StoredCellByItem.Add(Item, FIntPoint(CellX, CellY));
		Equip->PersistentCellByItem.Add(Item, FIntPoint(CellX, CellY));
		Equip->StoredRotByItem.Add(Item, bRot);
		Equip->PersistentRotByItem.Add(Item, bRot);
	}

	static bool TryFindPlacementInEquipStorageLocal(const UEquippableItemData* Equip, const UInventoryItemData* It,
		int32& OutGridIdx, int32& OutX, int32& OutY, bool& bOutRot)
	{
		if (!Equip || !It || !Equip->bHasAdditionalStorage)
		{
			return false;
		}
		const TArray<FIntPoint> Grids = GetEquipStorageGridSizesLocal(Equip);
		for (int32 g = 0; g < Grids.Num(); ++g)
		{
			const int32 GX = FMath::Max(1, Grids[g].X);
			const int32 GY = FMath::Max(1, Grids[g].Y);
			for (int32 y = 0; y < GY; ++y)
			{
				for (int32 x = 0; x < GX; ++x)
				{
					int32 SX = FMath::Max(1, It->SizeInCellsX);
					int32 SY = FMath::Max(1, It->SizeInCellsY);
					if (IsAreaFreeInBackpackMiniGridLocal(Equip, g, x, y, SX, SY, It))
					{
						OutGridIdx = g;
						OutX = x;
						OutY = y;
						bOutRot = false;
						return true;
					}
					if (It->bRotatable)
					{
						SX = FMath::Max(1, It->SizeInCellsY);
						SY = FMath::Max(1, It->SizeInCellsX);
						if (IsAreaFreeInBackpackMiniGridLocal(Equip, g, x, y, SX, SY, It))
						{
							OutGridIdx = g;
							OutX = x;
							OutY = y;
							bOutRot = true;
							return true;
						}
					}
				}
			}
		}
		return false;
	}

	static bool EnsureEquipStorageItemPlacementLocal(UEquippableItemData* Equip, UInventoryItemData* Item)
	{
		if (!Equip || !Item)
		{
			return false;
		}
		int32 ExistingGrid = 0;
		FIntPoint ExistingCell(0, 0);
		if (GetBackpackPlacementLocal(Equip, Item, ExistingGrid, ExistingCell))
		{
			return true;
		}
		int32 GridIdx = 0;
		int32 CellX = 0;
		int32 CellY = 0;
		bool bRot = false;
		if (!TryFindPlacementInEquipStorageLocal(Equip, Item, GridIdx, CellX, CellY, bRot))
		{
			return false;
		}
		ApplyEquipStoragePlacementLocal(Equip, Item, GridIdx, CellX, CellY, bRot);
		return true;
	}

	static bool ContainsItemInEquipModTree(const UEquipModBaseItemData* Mod, const UInventoryItemData* Item, TSet<const UObject*>& Visited)
	{
		if (!Mod || !Item)
		{
			return false;
		}
		if (Visited.Contains(Mod))
		{
			return false;
		}
		Visited.Add(Mod);
		if (!Mod->bHasAdditionalStorage)
		{
			return false;
		}
		for (UInventoryItemData* Inner : Mod->PersistentStorage)
		{
			if (Inner == Item)
			{
				return true;
			}
			if (UEquipModBaseItemData* InnerMod = Cast<UEquipModBaseItemData>(Inner))
			{
				if (ContainsItemInEquipModTree(InnerMod, Item, Visited))
				{
					return true;
				}
			}
		}
		return false;
	}

	static int32 FindItemIndexInStorageOwner(const UInventoryItemData* Owner, const UInventoryItemData* Item)
	{
		if (!Owner || !Item)
		{
			return INDEX_NONE;
		}
		if (const UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(Owner))
		{
			const int32 PersistentIdx = Mod->PersistentStorage.IndexOfByKey(const_cast<UInventoryItemData*>(Item));
			if (PersistentIdx != INDEX_NONE)
			{
				return PersistentIdx;
			}
			for (int32 RowIdx = 0; RowIdx < Mod->RepPersistentStorageRows.Num(); ++RowIdx)
			{
				if (Mod->RepPersistentStorageRows[RowIdx].Item == Item)
				{
					return RowIdx;
				}
			}
			return INDEX_NONE;
		}
		if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(Owner))
		{
			const int32 PersistentIdx = Eq->PersistentStorage.IndexOfByKey(const_cast<UInventoryItemData*>(Item));
			if (PersistentIdx != INDEX_NONE)
			{
				return PersistentIdx;
			}
			for (int32 RowIdx = 0; RowIdx < Eq->RepPersistentStorageRows.Num(); ++RowIdx)
			{
				if (Eq->RepPersistentStorageRows[RowIdx].Item == Item)
				{
					return RowIdx;
				}
			}
		}
		return INDEX_NONE;
	}

	static UInventoryItemData* ResolveStorageOwnerItemAtIndex(const UInventoryItemData* Owner, int32 Index)
	{
		if (!Owner || Index < 0)
		{
			return nullptr;
		}
		if (const UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(Owner))
		{
			if (Mod->PersistentStorage.IsValidIndex(Index) && Mod->PersistentStorage[Index])
			{
				return Mod->PersistentStorage[Index];
			}
			return Mod->RepPersistentStorageRows.IsValidIndex(Index) ? Mod->RepPersistentStorageRows[Index].Item : nullptr;
		}
		if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(Owner))
		{
			if (Eq->PersistentStorage.IsValidIndex(Index) && Eq->PersistentStorage[Index])
			{
				return Eq->PersistentStorage[Index];
			}
			return Eq->RepPersistentStorageRows.IsValidIndex(Index) ? Eq->RepPersistentStorageRows[Index].Item : nullptr;
		}
		return nullptr;
	}
}

UInventoryComponent::UInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 1.f / InventoryMirrorFlushHz;
	SetIsReplicatedByDefault(true);
}

void UInventoryComponent::BeginPlay()
{
	Super::BeginPlay();
	SetComponentTickEnabled(GetOwner() && GetOwner()->HasAuthority());
}

void UInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UInventoryComponent, BackpackItems, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UInventoryComponent, BeltStorageItems, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UInventoryComponent, Pocket1Items, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UInventoryComponent, Pocket2Items, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UInventoryComponent, Pocket3Items, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UInventoryComponent, Pocket4Items, COND_OwnerOnly);
	DOREPLIFETIME(UInventoryComponent, RepEquipmentSlots);
	DOREPLIFETIME(UInventoryComponent, RepEquipmentMirror);
	DOREPLIFETIME_CONDITION(UInventoryComponent, RepItemPositions, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UInventoryComponent, RepPocketRows, COND_OwnerOnly);
	DOREPLIFETIME(UInventoryComponent, RepCorpseLootItemPositions);
	DOREPLIFETIME(UInventoryComponent, RepCorpseLootPocketRows);
	DOREPLIFETIME(UInventoryComponent, RepCorpseLootBackpackItems);
	DOREPLIFETIME(UInventoryComponent, RepCorpseLootBeltItems);
}

void UInventoryComponent::RegisterInventoryItemForReplication(UInventoryItemData* Item)
{
	if (!Item)
	{
		return;
	}
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}
	if (RegisteredInvItemsForReplication.Contains(Item))
	{
		return;
	}
	// Пока предмет числился субобъектом пикапа, снимаем регистрацию — иначе дубли и «залипание» на уничтожаемом акторе.
	if (APickupBase* PrevPickup = Cast<APickupBase>(Item->GetOuter()))
	{
		if (PrevPickup->HasAuthority())
		{
			PrevPickup->RemoveReplicatedSubObject(Item);
		}
	}
	// Субобъекты реплицируются с владельцем-актором; outer = компонент инвентаря часто не даёт стабильной репликации указателей на клиенте.
	if (Item->GetOuter() != Owner)
	{
		const FName UniqueName = MakeUniqueObjectName(Owner, Item->GetClass(), TEXT("InvItem"));
		Item->Rename(*UniqueName.ToString(), Owner, REN_DoNotDirty | REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
	}
	Owner->AddReplicatedSubObject(Item);
	RegisteredInvItemsForReplication.Add(Item);
	Owner->ForceNetUpdate();
}

void UInventoryComponent::UnregisterInventoryItemFromReplication(UInventoryItemData* Item)
{
	if (!Item)
	{
		return;
	}
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}
	if (!RegisteredInvItemsForReplication.Contains(Item))
	{
		return;
	}
	Owner->RemoveReplicatedSubObject(Item);
	RegisteredInvItemsForReplication.Remove(Item);
}

void UInventoryComponent::DetachInventoryItemForWorldActor(UInventoryItemData* Item, AActor* WorldActor)
{
	if (!Item)
	{
		return;
	}
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	UnregisterInventoryItemFromReplication(Item);
	if (WorldActor)
	{
		const FName UniqueName = MakeUniqueObjectName(WorldActor, Item->GetClass(), TEXT("ItemInstance"));
		Item->Rename(*UniqueName.ToString(), WorldActor, REN_DoNotDirty | REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
		// Иначе свойства ItemInstance (меши и т.д.) не доходят до клиентов — визуал пикапа остаётся дефолтным CDO.
		if (WorldActor->HasAuthority())
		{
			WorldActor->AddReplicatedSubObject(Item);
			if (APickupBase* Pickup = Cast<APickupBase>(WorldActor))
			{
				Pickup->NoteServerRegisteredItemInstance(Item);
			}
			WorldActor->ForceNetUpdate();
		}
	}
}

void UInventoryComponent::PushInventoryReplicationNow()
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	AuthorityRecomputeFinalStatsForEquippedFirearms();
	FlushInventoryReplication();
	GetOwner()->ForceNetUpdate();
}

void UInventoryComponent::AuthorityRecomputeFinalStatsForEquippedFirearms()
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	auto LoadAmmoCDO = [](const FSoftClassPath& AmmoPath) -> const UAmmoBaseItemData*
	{
		if (!AmmoPath.IsValid())
		{
			return nullptr;
		}
		UObject* Resolved = AmmoPath.ResolveObject();
		if (!Resolved)
		{
			Resolved = AmmoPath.TryLoad();
		}
		UClass* AmmoCls = Cast<UClass>(Resolved);
		if (!AmmoCls || !AmmoCls->IsChildOf(UAmmoBaseItemData::StaticClass()))
		{
			return nullptr;
		}
		return Cast<UAmmoBaseItemData>(AmmoCls->GetDefaultObject());
	};

	for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : EquipmentSlots)
	{
		UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(Pair.Value);
		if (!Firearm)
		{
			continue;
		}

		// Ammo modifiers: prefer runtime replicated modifiers from the firearm (instance overrides),
		// fallback to ammo class CDO if those are unset.
		const UAmmoBaseItemData* AmmoCDO = LoadAmmoCDO(Firearm->LoadedAmmoItemDataClassPath);

		float Ammo_AddRecoil = Firearm->LoadedAmmo_AddRecoil;
		float Ammo_AddAccuracy = Firearm->LoadedAmmo_AddAccuracy;
		float Ammo_AddRapidity = Firearm->LoadedAmmo_AddRapidity;
		float Ammo_MuzzleVelocity = Firearm->LoadedAmmo_MuzzleVelocity;
		float Ammo_AddHeat = Firearm->LoadedAmmo_AddHeat;
		float Ammo_WearoutFactor = Firearm->LoadedAmmo_WearoutFactor;
		float Ammo_WearoutChance = Firearm->LoadedAmmo_WearoutChance;
		float Ammo_JamChance = Firearm->LoadedAmmo_JamChance;
		const bool bNoRepAmmoMods =
			FMath::IsNearlyZero(Ammo_AddRecoil) &&
			FMath::IsNearlyZero(Ammo_AddAccuracy) &&
			FMath::IsNearlyZero(Ammo_AddRapidity) &&
			FMath::IsNearlyZero(Ammo_MuzzleVelocity) &&
			FMath::IsNearlyZero(Ammo_AddHeat) &&
			FMath::IsNearlyZero(Ammo_WearoutFactor) &&
			FMath::IsNearlyZero(Ammo_WearoutChance) &&
			FMath::IsNearlyZero(Ammo_JamChance);
		if (bNoRepAmmoMods && AmmoCDO)
		{
			Ammo_AddRecoil = AmmoCDO->AddRecoil;
			Ammo_AddAccuracy = AmmoCDO->AddAccuracy;
			Ammo_AddRapidity = AmmoCDO->AddRapidity;
			Ammo_MuzzleVelocity = AmmoCDO->MuzzleVelocity;
			Ammo_AddHeat = AmmoCDO->AddHeat;
			Ammo_WearoutFactor = AmmoCDO->WearoutFactor;
			Ammo_WearoutChance = AmmoCDO->WearoutChance;
			Ammo_JamChance = AmmoCDO->JamChance;
		}

		// Modifiers from installed weapon mods.
		float Mod_AddRecoilVertical = 0.f;
		float Mod_AddRecoilHorizontal = 0.f;
		float Mod_AddAccuracyMoa = 0.f;
		float Mod_AddErgonomics = 0.f;
		float Mod_AddRapidity = 0.f;
		int32 Mod_AddMuzzleVelocity = 0;
		int32 Mod_AddMaxRange = 0;
		int32 Mod_AddSightingRange = 0;
		int32 Mod_AddEffectiveRange = 0;
		float Mod_AddHeat = 0.f;
		float Mod_AddJamChance = 0.f;
		float Mod_AddWearoutFactor = 0.f;
		float Mod_AddWearoutChance = 0.f;

		for (const FInstalledWeaponMod& Iw : Firearm->InstalledWeaponMods)
		{
			UWpnModBaseItemData* Base = Cast<UWpnModBaseItemData>(Iw.ModItemData);
			if (!Base)
			{
				continue;
			}
			Mod_AddMaxRange += Base->AddMaxRange;
			Mod_AddSightingRange += Base->AddSightingRange;
			Mod_AddEffectiveRange += Base->AddEffectiveRange;
			Mod_AddHeat += Base->AddHeat;
			Mod_AddJamChance += Base->AddJamChance;
			Mod_AddWearoutFactor += Base->AddWearoutFactor;
			Mod_AddWearoutChance += Base->AddWearoutChance;

			if (UWpnModMuzzleDeviceBaseItemData* Muzzle = Cast<UWpnModMuzzleDeviceBaseItemData>(Base))
			{
				Mod_AddRecoilVertical += Muzzle->AddRecoilVertical;
				Mod_AddRecoilHorizontal += Muzzle->AddRecoilHorizontal;
				Mod_AddAccuracyMoa += Muzzle->AddAccuracyMoa;
				Mod_AddErgonomics += Muzzle->AddErgonomics;
				Mod_AddRapidity += Muzzle->AddRapidity;
				Mod_AddMuzzleVelocity += Muzzle->AddMuzzleVelocity;
			}
			if (UWpnModMagBaseItemData* Mag = Cast<UWpnModMagBaseItemData>(Base))
			{
				Mod_AddErgonomics += Mag->AddErgonomics;
				// Magazine has AddJamRate, but user's formula uses AddJamChance from mod.
				// Keep AddJamRate for future (separate).
			}
		}

		FFirearmFinalStats Out;
		Out.VerticalRecoil = Firearm->VerticalRecoil + Ammo_AddRecoil + Mod_AddRecoilVertical;
		Out.HorizontalRecoil = Firearm->HorizontalRecoil + Ammo_AddRecoil + Mod_AddRecoilHorizontal;
		Out.AccuracyMoa = Firearm->AccuracyMoa + Ammo_AddAccuracy + Mod_AddAccuracyMoa;

		// Velocity: weapon scaled by (ammoVel/weaponVel) essentially becomes ammoVel; apply muzzle device additive after.
		const int32 BaseVel = FMath::Max(0, Firearm->MuzzleVelocityMps);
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
		Vel = FMath::Max(0, Vel + Mod_AddMuzzleVelocity);
		Out.MuzzleVelocityMps = Vel;

		Out.Ergonomics = Firearm->Ergonomics + Mod_AddErgonomics;
		Out.Rapidity = Firearm->Rapidity + Ammo_AddRapidity + Mod_AddRapidity;
		Out.SightingRangeM = FMath::Max(0, Firearm->SightingRangeM + Mod_AddSightingRange);
		Out.EffectiveRangeM = FMath::Max(0, Firearm->EffectiveRangeM + Mod_AddEffectiveRange);
		Out.MaxRangeM = FMath::Max(0, Firearm->MaxRangeM + Mod_AddMaxRange);

		Out.HeatFactor = FMath::Max(0.f, Firearm->HeatFactor + Ammo_AddHeat + Mod_AddHeat);
		Out.WearoutFactor = FMath::Max(0.f, Firearm->WearoutFactor + Ammo_WearoutFactor + Mod_AddWearoutFactor);
		Out.WearoutChance = FMath::Clamp(Firearm->WearoutChance + Ammo_WearoutChance + Mod_AddWearoutChance, 0.f, 1.f);

		Out.JamChance = FMath::Clamp(Firearm->JamRate + Ammo_JamChance + Mod_AddJamChance, 0.f, 1.f);

		Firearm->FinalStats = Out;
	}
}

bool UInventoryComponent::TryBuildNetDropLocationFromItem(UInventoryItemData* Item, FInventoryNetDropLocation& Out) const
{
	if (!Item)
	{
		return false;
	}
	Out = FInventoryNetDropLocation();
	if (UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
	{
		if (Eq->bIsEquipped)
		{
			Out.Source = EInventoryNetDropSource::EquippedSlot;
			Out.EquippedSlot = Eq->EquipmentSlot;
			return true;
		}
	}
	for (int32 i = 0; i < BackpackItems.Num(); ++i)
	{
		if (BackpackItems[i] == Item)
		{
			Out.Source = EInventoryNetDropSource::Backpack;
			Out.BackpackIndex = i;
			return true;
		}
	}
	for (int32 i = 0; i < BeltStorageItems.Num(); ++i)
	{
		if (BeltStorageItems[i] == Item)
		{
			Out.Source = EInventoryNetDropSource::Belt;
			Out.BeltIndex = i;
			return true;
		}
	}
	auto CheckPocket = [&](const TArray<TObjectPtr<UInventoryItemData>>& Arr, int32 PocketIdx) -> bool
	{
		for (int32 i = 0; i < Arr.Num(); ++i)
		{
			if (Arr[i] == Item)
			{
				Out.Source = EInventoryNetDropSource::Pocket;
				Out.PocketIndex = PocketIdx;
				Out.PocketArrayIndex = i;
				return true;
			}
		}
		return false;
	};
	if (CheckPocket(Pocket1Items, 1)) return true;
	if (CheckPocket(Pocket2Items, 2)) return true;
	if (CheckPocket(Pocket3Items, 3)) return true;
	if (CheckPocket(Pocket4Items, 4)) return true;

	for (const TPair<TObjectPtr<UEquippableItemData>, TArray<TObjectPtr<UInventoryItemData>>>& Pair : EquipmentStorage)
	{
		UEquippableItemData* Parent = Pair.Key;
		if (!Parent)
		{
			continue;
		}
		const int32 Idx = Pair.Value.IndexOfByKey(Item);
		if (Idx == INDEX_NONE)
		{
			continue;
		}
		for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& ES : EquipmentSlots)
		{
			if (ES.Value == Parent)
			{
				Out.Source = EInventoryNetDropSource::EquipStorage;
				Out.ParentEquippedSlot = ES.Key.GetValue();
				Out.StorageItemIndexInParent = Idx;
				return true;
			}
		}
	}
	for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& ES : EquipmentSlots)
	{
		UEquippableItemData* Parent = ES.Value;
		if (!Parent)
		{
			continue;
		}
		const int32 StorageIdx = FindItemIndexInStorageOwner(Parent, Item);
		if (StorageIdx != INDEX_NONE)
		{
			Out.Source = EInventoryNetDropSource::EquipStorage;
			Out.ParentEquippedSlot = ES.Key.GetValue();
			Out.StorageItemIndexInParent = StorageIdx;
			return true;
		}
		for (int32 InstalledModIndex = 0; InstalledModIndex < Parent->InstalledMods.Num(); ++InstalledModIndex)
		{
			const UInventoryItemData* ModOwner = Parent->InstalledMods[InstalledModIndex].ModItemData;
			if (ModOwner == Item)
			{
				Out.Source = EInventoryNetDropSource::InstalledModOwner;
				Out.ParentEquippedSlot = ES.Key.GetValue();
				Out.ParentInstalledModIndex = InstalledModIndex;
				return true;
			}
			const int32 InstalledStorageIdx = FindItemIndexInStorageOwner(ModOwner, Item);
			if (InstalledStorageIdx == INDEX_NONE)
			{
				continue;
			}
			Out.Source = EInventoryNetDropSource::InstalledModStorage;
			Out.ParentEquippedSlot = ES.Key.GetValue();
			Out.ParentInstalledModIndex = InstalledModIndex;
			Out.StorageItemIndexInParent = InstalledStorageIdx;
			return true;
		}
	}
	return false;
}

UInventoryItemData* UInventoryComponent::ResolveItemFromNetDropLocation(const FInventoryNetDropLocation& Loc) const
{
	switch (Loc.Source)
	{
	case EInventoryNetDropSource::EquippedSlot:
		if (UEquippableItemData* Eq = GetEquippedItem(Loc.EquippedSlot))
		{
			return Eq;
		}
		return nullptr;
	case EInventoryNetDropSource::Backpack:
		return BackpackItems.IsValidIndex(Loc.BackpackIndex) ? BackpackItems[Loc.BackpackIndex] : nullptr;
	case EInventoryNetDropSource::Belt:
		return BeltStorageItems.IsValidIndex(Loc.BeltIndex) ? BeltStorageItems[Loc.BeltIndex] : nullptr;
	case EInventoryNetDropSource::Pocket:
		if (TArray<TObjectPtr<UInventoryItemData>>* Arr = GetPocketArrayByIndex(const_cast<UInventoryComponent*>(this), Loc.PocketIndex))
		{
			return Arr->IsValidIndex(Loc.PocketArrayIndex) ? (*Arr)[Loc.PocketArrayIndex] : nullptr;
		}
		return nullptr;
	case EInventoryNetDropSource::EquipStorage:
		if (UEquippableItemData* Parent = GetEquippedItem(Loc.ParentEquippedSlot))
		{
			if (const TArray<TObjectPtr<UInventoryItemData>>* St = EquipmentStorage.Find(Parent))
			{
				return St->IsValidIndex(Loc.StorageItemIndexInParent) ? (*St)[Loc.StorageItemIndexInParent] : nullptr;
			}
			return ResolveStorageOwnerItemAtIndex(Parent, Loc.StorageItemIndexInParent);
		}
		return nullptr;
	case EInventoryNetDropSource::InstalledModStorage:
		if (UEquippableItemData* Parent = GetEquippedItem(Loc.ParentEquippedSlot))
		{
			if (Parent->InstalledMods.IsValidIndex(Loc.ParentInstalledModIndex))
			{
				return ResolveStorageOwnerItemAtIndex(
					Parent->InstalledMods[Loc.ParentInstalledModIndex].ModItemData,
					Loc.StorageItemIndexInParent);
			}
		}
		return nullptr;
	case EInventoryNetDropSource::InstalledModOwner:
		if (UEquippableItemData* Parent = GetEquippedItem(Loc.ParentEquippedSlot))
		{
			return Parent->InstalledMods.IsValidIndex(Loc.ParentInstalledModIndex)
				? Parent->InstalledMods[Loc.ParentInstalledModIndex].ModItemData
				: nullptr;
		}
		return nullptr;
	default:
		return nullptr;
	}
}

bool UInventoryComponent::AuthorityDropItemToWorld(UInventoryItemData* Item)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Item || !NetIsOwnedItem(Item))
	{
		return false;
	}
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	if (!Char)
	{
		return false;
	}

	if (UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
	{
		if (Eq->bIsEquipped)
		{
			const bool bOk = UnequipItemToInventory(Eq->EquipmentSlot, true);
			if (bOk)
			{
				PushInventoryReplicationNow();
			}
			return bOk;
		}
	}

	if (!RemoveFromAnyStorage(Item))
	{
		// Item can be in a transient state (e.g. just unequipped but not yet placed into any storage).
		// In that case we still allow dropping it to world.
	}

	FVector ViewLoc;
	FRotator ViewRot;
	Char->GetActorEyesViewPoint(ViewLoc, ViewRot);
	// ВАЖНО: при выбросе предметов с модами (большие bounds/дочерние компоненты) collision-adjust на SpawnActor
	// может "выталкивать" актор далеко. Поэтому спавним без adjust и ставим точку заведомо вне капсулы игрока,
	// а физику/коллизию включаем уже после того как актор окажется в мире.
	const float CharRadius = Char->GetSimpleCollisionRadius();
	const FVector Forward = ViewRot.Vector().GetSafeNormal();
	FVector SpawnLoc = ViewLoc + Forward * (CharRadius + 140.f) + FVector(0.f, 0.f, 60.f);
	if (UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
	{
		if (Eq->EquipmentSlot == Armor)
		{
			if (USkeletalMeshComponent* M = Char->GetMesh())
			{
				const FName RootSocket(TEXT("root"));
				if (M->DoesSocketExist(RootSocket))
				{
					SpawnLoc = M->GetSocketLocation(RootSocket) + Char->GetActorForwardVector() * (CharRadius + 140.f);
				}
				else
				{
					SpawnLoc = Char->GetActorLocation() + Char->GetActorForwardVector() * (CharRadius + 140.f);
				}
			}
		}
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	FActorSpawnParameters S;
	S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	S.Owner = Char;
	S.Instigator = Char;
	const TSubclassOf<AActor> DropClass = UInventoryBlueprintLibrary::GetPickupClassForItem(Item);
	if (!DropClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Inventory] AuthorityDropItemToWorld: no DropClass for '%s'"),
			*GetNameSafe(Item));
		return false;
	}

	AActor* Spawned = World->SpawnActor<AActor>(DropClass, SpawnLoc, ViewRot, S);
	if (!Spawned)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Inventory] AuthorityDropItemToWorld: SpawnActor failed class='%s' item='%s'"),
			*GetNameSafe(DropClass.Get()),
			*GetNameSafe(Item));
		return false;
	}

	// Ставим на землю сразу, до включения каких-либо коллизий/обработок.
	SnapActorToGround(World, Spawned, SpawnLoc);
	StampItemPickupClassFromSpawnedActor(Item, Spawned);
	ApplyDroppedPickupVisuals(this, Spawned, Item);

	EnsureDroppedActorHasPhysics(Spawned);
	if (APickupBase* DroppedPickup = Cast<APickupBase>(Spawned))
	{
		DroppedPickup->ForceNetUpdate();
	}
	PushInventoryReplicationNow();
	return true;
}

void UInventoryComponent::FlushInventoryReplication()
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	RepEquipmentSlots.Reset();
	for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : EquipmentSlots)
	{
		if (!Pair.Value)
		{
			continue;
		}
		FFlatEquipmentSlot Row;
		Row.Slot = Pair.Key;
		Row.Item = Pair.Value;
		RepEquipmentSlots.Add(Row);
	}

	RepEquipmentMirror.Reset();
	for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : EquipmentSlots)
	{
		if (!Pair.Value)
		{
			continue;
		}
		FRepEquipmentMirrorSlot M;
		M.Slot = Pair.Key;
		M.DisplayName = Pair.Value->DisplayName;
		M.AttachSocketName = Pair.Value->AttachSocketName;
		if (const UWeaponBaseItemData* WIt = Cast<UWeaponBaseItemData>(Pair.Value))
		{
			M.AttachInHandSocketName = WIt->AttachInHandSocketName;
			M.WeaponInventoryBaseCellsX = FMath::Max(1, WIt->WeaponInventoryBaseCellsX);
			M.WeaponInventoryBaseCellsY = FMath::Max(1, WIt->WeaponInventoryBaseCellsY);
		}
		M.RelativeTransform = Pair.Value->RelativeTransform;
		M.SizeInCellsX = FMath::Max(1, Pair.Value->SizeInCellsX);
		M.SizeInCellsY = FMath::Max(1, Pair.Value->SizeInCellsY);
		if (Pair.Value->EquippedMesh)
		{
			M.EquippedMeshPath = FSoftObjectPath(Pair.Value->EquippedMesh);
		}
		else
		{
			// Critical: if runtime instance has no EquippedMesh set, fall back to class defaults.
			// Otherwise owning client stub rebuild can fail EquipItem() and the weapon disappears from hands.
			if (const UEquippableItemData* CDO = GetDefault<UEquippableItemData>(Pair.Value->GetClass()))
			{
				if (CDO->EquippedMesh)
				{
					M.EquippedMeshPath = FSoftObjectPath(CDO->EquippedMesh);
				}
			}
		}
		if (Pair.Value->Icon)
		{
			M.IconPath = FSoftObjectPath(Pair.Value->Icon);
		}
		M.ItemDataClassPath = FSoftClassPath(Pair.Value->GetClass());
		if (Pair.Value->PickupActorClass)
		{
			M.PickupActorClassPath = FSoftClassPath(Pair.Value->PickupActorClass);
		}

		// Firearm extra state (for client visual stubs / context menus).
		if (const UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(Pair.Value))
		{
			M.FirearmCurrentChamberCapacity = Firearm->CurrentChamberCapacity;
			M.FirearmLoadedAmmoItemDataClassPath = Firearm->LoadedAmmoItemDataClassPath;

			M.Firearm_VerticalRecoil = Firearm->VerticalRecoil;
			M.Firearm_HorizontalRecoil = Firearm->HorizontalRecoil;
			M.Firearm_AccuracyMoa = Firearm->AccuracyMoa;
			M.Firearm_MuzzleVelocityMps = Firearm->MuzzleVelocityMps;
			M.Firearm_Ergonomics = Firearm->Ergonomics;
			M.Firearm_Rapidity = Firearm->Rapidity;
			M.Firearm_SightingRangeM = Firearm->SightingRangeM;
			M.Firearm_EffectiveRangeM = Firearm->EffectiveRangeM;
			M.Firearm_MaxRangeM = Firearm->MaxRangeM;
			M.Firearm_HeatFactor = Firearm->HeatFactor;
			M.Firearm_WearoutFactor = Firearm->WearoutFactor;
			M.Firearm_WearoutChance = Firearm->WearoutChance;
			M.Firearm_JamRate = Firearm->JamRate;
		}
		M.bHasAdditionalStorage = Pair.Value->bHasAdditionalStorage;
		M.AdditionalGridSize = Pair.Value->AdditionalGridSize;
		M.AdditionalGrids = Pair.Value->AdditionalGrids;
		M.AdditionalGridOffsets = Pair.Value->AdditionalGridOffsets;
		M.WeightKg = Pair.Value->WeightKg;
		M.bRotatable = Pair.Value->bRotatable;
		if (Pair.Value->WorldMesh)
		{
			M.WorldMeshPath = FSoftObjectPath(Pair.Value->WorldMesh);
		}
		M.bIsModdable = Pair.Value->bIsModdable;
		M.ModSideGridsMirror = Pair.Value->ModSideGrids;
		for (const FInstalledArmorMod& Im : Pair.Value->InstalledMods)
		{
			FRepMirrorInstalledMod R;
			R.SideIndex = Im.SideIndex;
			R.CellX = Im.CellX;
			R.CellY = Im.CellY;
			if (Im.ModItemData)
			{
				const FIntPoint Fp = UEquippableItemData::GetModFootprint(Im.ModItemData);
				R.FootprintX = Fp.X;
				R.FootprintY = Fp.Y;
				if (Im.ModItemData->WorldMesh)
				{
					R.ModWorldMeshPath = FSoftObjectPath(Im.ModItemData->WorldMesh);
				}
				R.ModItemClassPath = FSoftClassPath(Im.ModItemData->GetClass());
				if (const UEquipModBaseItemData* ModEq = Cast<UEquipModBaseItemData>(Im.ModItemData))
				{
					R.AttachmentGridOrigin = ModEq->AttachmentGridOrigin;
					R.bHasAdditionalStorage = ModEq->bHasAdditionalStorage;
					R.AdditionalGridSize = ModEq->AdditionalGridSize;
					R.AdditionalGrids = ModEq->AdditionalGrids;
					R.AdditionalGridOffsets = ModEq->AdditionalGridOffsets;
				}
			}
			M.InstalledModsMirror.Add(R);
		}

		M.InstalledWeaponModsMirror.Reset();
		if (const UWeaponBaseItemData* WWeapon = Cast<UWeaponBaseItemData>(Pair.Value))
		{
			for (const FInstalledWeaponMod& Iw : WWeapon->InstalledWeaponMods)
			{
				FRepMirrorInstalledWeaponMod Rw;
				Rw.SocketName = Iw.SocketName;
				if (Iw.ModItemData)
				{
					if (Iw.ModItemData->WorldMesh)
					{
						Rw.ModWorldMeshPath = FSoftObjectPath(Iw.ModItemData->WorldMesh);
					}
					Rw.ModItemClassPath = FSoftClassPath(Iw.ModItemData->GetClass());
					if (const UWpnModBaseItemData* WM = Cast<UWpnModBaseItemData>(Iw.ModItemData))
					{
						Rw.ModSocketVisualOffset = WM->ModSocketVisualOffset;
						Rw.AdditionalGridsLeft = WM->AdditionalGridsLeft;
						Rw.AdditionalGridsRight = WM->AdditionalGridsRight;
						Rw.AdditionalGridsTop = WM->AdditionalGridsTop;
						Rw.AdditionalGridsBottom = WM->AdditionalGridsBottom;
						Rw.AvailableSocketNames = WM->AvailableSocketNames;

						Rw.AddMaxRange = WM->AddMaxRange;
						Rw.AddSightingRange = WM->AddSightingRange;
						Rw.AddEffectiveRange = WM->AddEffectiveRange;
						Rw.AddHeat = WM->AddHeat;
						Rw.AddJamChance = WM->AddJamChance;
						Rw.AddWearoutFactor = WM->AddWearoutFactor;
						Rw.AddWearoutChance = WM->AddWearoutChance;

						if (const UWpnModMuzzleDeviceBaseItemData* Mz = Cast<UWpnModMuzzleDeviceBaseItemData>(WM))
						{
							Rw.Muzzle_AddAccuracyMoa = Mz->AddAccuracyMoa;
							Rw.Muzzle_AddErgonomics = Mz->AddErgonomics;
							Rw.Muzzle_AddRecoilVertical = Mz->AddRecoilVertical;
							Rw.Muzzle_AddRecoilHorizontal = Mz->AddRecoilHorizontal;
							Rw.Muzzle_AddRapidity = Mz->AddRapidity;
							Rw.Muzzle_AddMuzzleVelocity = Mz->AddMuzzleVelocity;
							Rw.Muzzle_Suppression = Mz->Suppression;
						}
						if (const UWpnModMagBaseItemData* Mg = Cast<UWpnModMagBaseItemData>(WM))
						{
							Rw.Mag_AddErgonomics = Mg->AddErgonomics;
						}
					}
				}
				M.InstalledWeaponModsMirror.Add(Rw);
			}
		}

		// Внутреннее хранилище экипировки (рюкзак/жилет) + placement-карты
		M.AdditionalStorageItemsMirror.Reset();
		if (Pair.Value->bHasAdditionalStorage)
		{
			if (const TArray<TObjectPtr<UInventoryItemData>>* StorageItems = EquipmentStorage.Find(Pair.Value))
			{
				for (const TObjectPtr<UInventoryItemData>& It : *StorageItems)
				{
					if (!It) continue;

					const int32 GridIdx =
						(Pair.Value->PersistentGridByItem.Find(It) ? *Pair.Value->PersistentGridByItem.Find(It) :
							(Pair.Value->StoredGridByItem.Find(It) ? *Pair.Value->StoredGridByItem.Find(It) : 0));

					const FIntPoint Cell =
						(Pair.Value->PersistentCellByItem.Find(It) ? *Pair.Value->PersistentCellByItem.Find(It) :
							(Pair.Value->StoredCellByItem.Find(It) ? *Pair.Value->StoredCellByItem.Find(It) : FIntPoint(0, 0)));

					const bool bRot =
						(Pair.Value->PersistentRotByItem.Contains(It) ? Pair.Value->PersistentRotByItem[It] :
							(Pair.Value->StoredRotByItem.Contains(It) ? Pair.Value->StoredRotByItem[It] : false));

					FRepAdditionalStorageItemRow RowItem;
					RowItem.Item = It;
					RowItem.GridIdx = GridIdx;
					RowItem.CellX = Cell.X;
					RowItem.CellY = Cell.Y;
					RowItem.bRot = bRot;
					M.AdditionalStorageItemsMirror.Add(RowItem);
				}
			}
		}

		RepEquipmentMirror.Add(M);
	}

	RepItemPositions.Reset();
	for (const TPair<TObjectPtr<UInventoryItemData>, int32>& Pair : ItemPositions)
	{
		if (!Pair.Key)
		{
			continue;
		}
		FFlatItemPosRow R;
		R.Item = Pair.Key;
		R.Position = Pair.Value;
		RepItemPositions.Add(R);
	}

	RepPocketRows.Reset();
	for (const TPair<TObjectPtr<UInventoryItemData>, int32>& Pair : PocketIndexByItem)
	{
		if (!Pair.Key)
		{
			continue;
		}
		FFlatPocketRow Pr;
		Pr.Item = Pair.Key;
		Pr.PocketIndex = Pair.Value;
		if (const FIntPoint* Cell = PocketCellByItem.Find(Pair.Key))
		{
			Pr.CellX = Cell->X;
			Pr.CellY = Cell->Y;
		}
		if (const bool* Rot = PocketRotByItem.Find(Pair.Key))
		{
			Pr.bRot = *Rot;
		}
		RepPocketRows.Add(Pr);
	}

	const ABTZBaseCharacter* CorpseChar = Cast<ABTZBaseCharacter>(GetOwner());
	if (CorpseChar && CorpseChar->IsDead())
	{
		RepCorpseLootItemPositions = RepItemPositions;
		RepCorpseLootPocketRows = RepPocketRows;
		RepCorpseLootBackpackItems = BackpackItems;
		RepCorpseLootBeltItems = BeltStorageItems;
	}
}

void UInventoryComponent::OnRep_RepCorpseLootPublicMaps()
{
	ApplyCorpseLootViewerState();
}

void UInventoryComponent::ApplyCorpseLootViewerState()
{
	const ABTZBaseCharacter* CorpseChar = Cast<ABTZBaseCharacter>(GetOwner());
	if (!CorpseChar || !CorpseChar->IsDead() || GetOwner()->HasAuthority())
	{
		return;
	}

	ItemPositions.Empty();
	for (const FFlatItemPosRow& R : RepCorpseLootItemPositions)
	{
		if (R.Item)
		{
			ItemPositions.Add(R.Item, R.Position);
		}
	}
	BackpackItems = RepCorpseLootBackpackItems;
	BeltStorageItems = RepCorpseLootBeltItems;
	Pocket1Items.Empty();
	Pocket2Items.Empty();
	Pocket3Items.Empty();
	Pocket4Items.Empty();
	PocketIndexByItem.Empty();
	PocketCellByItem.Empty();
	PocketRotByItem.Empty();
	for (const FFlatPocketRow& Pr : RepCorpseLootPocketRows)
	{
		if (!Pr.Item)
		{
			continue;
		}
		PocketIndexByItem.Add(Pr.Item, Pr.PocketIndex);
		PocketCellByItem.Add(Pr.Item, FIntPoint(Pr.CellX, Pr.CellY));
		PocketRotByItem.Add(Pr.Item, Pr.bRot);
		if (TArray<TObjectPtr<UInventoryItemData>>* Target = GetPocketArrayByIndex(this, Pr.PocketIndex))
		{
			Target->AddUnique(Pr.Item);
		}
	}
	ApplyClientEquipmentFromMirror();
}

void UInventoryComponent::ClearClientVisualEquipmentStubs()
{
	for (auto It = EquipmentSlots.CreateIterator(); It; ++It)
	{
		if (It.Value() && It.Value()->bIsClientVisualStub)
		{
			It.RemoveCurrent();
		}
	}
}

void UInventoryComponent::ApplyClientEquipmentFromMirror()
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor || OwnerActor->HasAuthority())
	{
		return;
	}
	ACharacter* Owner = Cast<ACharacter>(OwnerActor);
	if (!Owner)
	{
		return;
	}

	// Preserve currently applied equipped meshes by slot, so a stub rebuild can't make a weapon disappear
	// just because a soft path didn't resolve on this frame.
	TMap<TEnumAsByte<EEquipmentSlotType>, TObjectPtr<UObject>> PrevEquippedMeshBySlot;
	for (const auto& Pair : EquipmentSlots)
	{
		if (Pair.Key.GetValue() == EEquipmentSlotType::None) continue;
		if (Pair.Value && Pair.Value->EquippedMesh)
		{
			PrevEquippedMeshBySlot.Add(Pair.Key, Pair.Value->EquippedMesh);
		}
	}

	const uint32 Sig = ComputeEquipmentMirrorSignature(RepEquipmentMirror);
	const uint32 VisualSig = ComputeEquipmentMirrorVisualSignature(RepEquipmentMirror);
	if (Sig == ClientLastEquipmentMirrorSignature && EquipmentSlots.Num() > 0)
	{
		return;
	}

	// If only volatile firearm state changed, keep existing stubs & visuals, just update fields.
	if (EquipmentSlots.Num() > 0 && VisualSig == ClientLastEquipmentMirrorVisualSignature)
	{
		for (const FRepEquipmentMirrorSlot& Row : RepEquipmentMirror)
		{
			if (Row.Slot == EEquipmentSlotType::None)
			{
				continue;
			}
			UEquippableItemData* const* ExistingPtr = EquipmentSlots.Find(Row.Slot);
			UEquippableItemData* Existing = ExistingPtr ? *ExistingPtr : nullptr;
			if (!Existing || !Existing->bIsClientVisualStub)
			{
				// Unexpected state; fall back to full rebuild.
				goto FullRebuild;
			}
			if (UFirearmBaseItemData* FirearmStub = Cast<UFirearmBaseItemData>(Existing))
			{
				FirearmStub->CurrentChamberCapacity = Row.FirearmCurrentChamberCapacity;
				FirearmStub->LoadedAmmoItemDataClassPath = Row.FirearmLoadedAmmoItemDataClassPath;
			}
		}

		ClientLastEquipmentMirrorSignature = Sig;
		// Visual signature unchanged.
		// Don't call SyncFromInventoryEquipmentSlots: prevents tearing down the weapon mesh in hands.
		RefreshOwningClientInventoryUI(this);
		return;
	}

FullRebuild:
	ClientLastEquipmentMirrorSignature = Sig;
	ClientLastEquipmentMirrorVisualSignature = VisualSig;

	ClearClientVisualEquipmentStubs();

	if (RepEquipmentMirror.Num() == 0)
	{
		if (UEquipmentComponent* Eq = Owner->FindComponentByClass<UEquipmentComponent>())
		{
			Eq->SyncFromInventoryEquipmentSlots(this);
		}
		RefreshOwningClientInventoryUI(this);
		return;
	}

	for (const FRepEquipmentMirrorSlot& Row : RepEquipmentMirror)
	{
		if (Row.Slot == EEquipmentSlotType::None)
		{
			continue;
		}
		UClass* ItemClass = ResolveSoftClassPathToClass(Row.ItemDataClassPath, UEquippableItemData::StaticClass());
		if (!ItemClass)
		{
			ItemClass = UEquippableItemData::StaticClass();
		}
		UEquippableItemData* Stub = NewObject<UEquippableItemData>(OwnerActor, ItemClass);
		Stub->bIsClientVisualStub = true;
		Stub->bIsEquipped = true;
		Stub->EquipmentSlot = Row.Slot;
		Stub->DisplayName = Row.DisplayName;
		Stub->AttachSocketName = Row.AttachSocketName;
		if (UWeaponBaseItemData* WStub = Cast<UWeaponBaseItemData>(Stub))
		{
			WStub->AttachInHandSocketName = Row.AttachInHandSocketName;
			WStub->WeaponInventoryBaseCellsX = FMath::Max(1, Row.WeaponInventoryBaseCellsX);
			WStub->WeaponInventoryBaseCellsY = FMath::Max(1, Row.WeaponInventoryBaseCellsY);
		}
		Stub->RelativeTransform = Row.RelativeTransform;
		Stub->SizeInCellsX = Row.SizeInCellsX;
		Stub->SizeInCellsY = Row.SizeInCellsY;
		UObject* MeshObj = Row.EquippedMeshPath.ResolveObject();
		if (!MeshObj && Row.EquippedMeshPath.IsValid())
		{
			MeshObj = Row.EquippedMeshPath.TryLoad();
		}
		if (!MeshObj)
		{
			if (const TObjectPtr<UObject>* PrevMesh = PrevEquippedMeshBySlot.Find(Row.Slot))
			{
				MeshObj = PrevMesh->Get();
			}
		}
		Stub->EquippedMesh = MeshObj;
		if (Row.IconPath.IsValid())
		{
			if (UTexture2D* Tex = Cast<UTexture2D>(Row.IconPath.ResolveObject()))
			{
				Stub->Icon = Tex;
			}
			else
			{
				Stub->Icon = Cast<UTexture2D>(Row.IconPath.TryLoad());
			}
		}
		if (Row.PickupActorClassPath.IsValid())
		{
			if (UClass* PickupCls = ResolveSoftClassPathToClass(Row.PickupActorClassPath, AActor::StaticClass()))
			{
				Stub->PickupActorClass = PickupCls;
			}
		}
		Stub->bHasAdditionalStorage = Row.bHasAdditionalStorage;
		Stub->AdditionalGridSize = Row.AdditionalGridSize;
		Stub->AdditionalGrids = Row.AdditionalGrids;
		Stub->AdditionalGridOffsets = Row.AdditionalGridOffsets;
		Stub->WeightKg = Row.WeightKg;
		Stub->bRotatable = Row.bRotatable;
		if (Row.WorldMeshPath.IsValid())
		{
			if (UObject* WM = Row.WorldMeshPath.ResolveObject())
			{
				Stub->WorldMesh = WM;
			}
			else
			{
				Stub->WorldMesh = Row.WorldMeshPath.TryLoad();
			}
		}
		Stub->bIsModdable = Row.bIsModdable;
		Stub->ModSideGrids = Row.ModSideGridsMirror;
		Stub->InstalledMods.Empty();
		for (const FRepMirrorInstalledMod& M : Row.InstalledModsMirror)
		{
			FInstalledArmorMod Inst;
			Inst.SideIndex = M.SideIndex;
			Inst.CellX = M.CellX;
			Inst.CellY = M.CellY;
			UClass* ModCls = ResolveSoftClassPathToClass(M.ModItemClassPath, UInventoryItemData::StaticClass());
			if (!ModCls)
			{
				ModCls = UEquipModBaseItemData::StaticClass();
			}
			UInventoryItemData* ModData = NewObject<UInventoryItemData>(OwnerActor, ModCls);
			if (UEquipModBaseItemData* ModEq = Cast<UEquipModBaseItemData>(ModData))
			{
				ModEq->ModSlotSize = FIntPoint(FMath::Max(1, M.FootprintX), FMath::Max(1, M.FootprintY));
				ModEq->AttachmentGridOrigin = M.AttachmentGridOrigin;
				ModEq->bHasAdditionalStorage = M.bHasAdditionalStorage;
				ModEq->AdditionalGridSize = M.AdditionalGridSize;
				ModEq->AdditionalGrids = M.AdditionalGrids;
				ModEq->AdditionalGridOffsets = M.AdditionalGridOffsets;
				if (ModEq->AdditionalGrids.Num() == 0 && ModEq->bHasAdditionalStorage)
				{
					ModEq->AdditionalGrids.Add(FIntPoint(FMath::Max(1, ModEq->AdditionalGridSize.X), FMath::Max(1, ModEq->AdditionalGridSize.Y)));
					ModEq->AdditionalGridOffsets.Add(FIntPoint(0, 0));
				}
			}
			if (M.ModWorldMeshPath.IsValid())
			{
				if (UObject* WM = M.ModWorldMeshPath.ResolveObject())
				{
					ModData->WorldMesh = WM;
				}
				else
				{
					ModData->WorldMesh = M.ModWorldMeshPath.TryLoad();
				}
			}
			Inst.ModItemData = ModData;
			Stub->InstalledMods.Add(Inst);
		}

		if (UWeaponBaseItemData* WW = Cast<UWeaponBaseItemData>(Stub))
		{
			WW->InstalledWeaponMods.Empty();
			for (const FRepMirrorInstalledWeaponMod& Rw : Row.InstalledWeaponModsMirror)
			{
				FInstalledWeaponMod Iw;
				Iw.SocketName = Rw.SocketName;
				UClass* WModCls = ResolveSoftClassPathToClass(Rw.ModItemClassPath, UInventoryItemData::StaticClass());
				if (!WModCls)
				{
					WModCls = UWpnModBaseItemData::StaticClass();
				}
				UInventoryItemData* ModData = NewObject<UInventoryItemData>(OwnerActor, WModCls);
				if (UWpnModBaseItemData* WM = Cast<UWpnModBaseItemData>(ModData))
				{
					WM->ModSocketVisualOffset = Rw.ModSocketVisualOffset;
					WM->AdditionalGridsLeft = Rw.AdditionalGridsLeft;
					WM->AdditionalGridsRight = Rw.AdditionalGridsRight;
					WM->AdditionalGridsTop = Rw.AdditionalGridsTop;
					WM->AdditionalGridsBottom = Rw.AdditionalGridsBottom;
					WM->AvailableSocketNames = Rw.AvailableSocketNames;

					WM->AddMaxRange = Rw.AddMaxRange;
					WM->AddSightingRange = Rw.AddSightingRange;
					WM->AddEffectiveRange = Rw.AddEffectiveRange;
					WM->AddHeat = Rw.AddHeat;
					WM->AddJamChance = Rw.AddJamChance;
					WM->AddWearoutFactor = Rw.AddWearoutFactor;
					WM->AddWearoutChance = Rw.AddWearoutChance;

					if (UWpnModMuzzleDeviceBaseItemData* Mz = Cast<UWpnModMuzzleDeviceBaseItemData>(WM))
					{
						Mz->AddAccuracyMoa = Rw.Muzzle_AddAccuracyMoa;
						Mz->AddErgonomics = Rw.Muzzle_AddErgonomics;
						Mz->AddRecoilVertical = Rw.Muzzle_AddRecoilVertical;
						Mz->AddRecoilHorizontal = Rw.Muzzle_AddRecoilHorizontal;
						Mz->AddRapidity = Rw.Muzzle_AddRapidity;
						Mz->AddMuzzleVelocity = Rw.Muzzle_AddMuzzleVelocity;
						Mz->Suppression = Rw.Muzzle_Suppression;
					}
					if (UWpnModMagBaseItemData* Mg = Cast<UWpnModMagBaseItemData>(WM))
					{
						Mg->AddErgonomics = Rw.Mag_AddErgonomics;
					}
				}
				if (Rw.ModWorldMeshPath.IsValid())
				{
					if (UObject* WMesh = Rw.ModWorldMeshPath.ResolveObject())
					{
						ModData->WorldMesh = WMesh;
					}
					else
					{
						ModData->WorldMesh = Rw.ModWorldMeshPath.TryLoad();
					}
				}
				Iw.ModItemData = ModData;
				WW->InstalledWeaponMods.Add(Iw);
			}
			WW->RecomputeInventoryCellsWithWeaponMods();
		}

		// Firearm extra state (needed for client context menu enable/disable).
		if (UFirearmBaseItemData* FirearmStub = Cast<UFirearmBaseItemData>(Stub))
		{
			FirearmStub->CurrentChamberCapacity = Row.FirearmCurrentChamberCapacity;
			FirearmStub->LoadedAmmoItemDataClassPath = FSoftClassPath(Row.FirearmLoadedAmmoItemDataClassPath);

			FirearmStub->VerticalRecoil = Row.Firearm_VerticalRecoil;
			FirearmStub->HorizontalRecoil = Row.Firearm_HorizontalRecoil;
			FirearmStub->AccuracyMoa = Row.Firearm_AccuracyMoa;
			FirearmStub->MuzzleVelocityMps = Row.Firearm_MuzzleVelocityMps;
			FirearmStub->Ergonomics = Row.Firearm_Ergonomics;
			FirearmStub->Rapidity = Row.Firearm_Rapidity;
			FirearmStub->SightingRangeM = Row.Firearm_SightingRangeM;
			FirearmStub->EffectiveRangeM = Row.Firearm_EffectiveRangeM;
			FirearmStub->MaxRangeM = Row.Firearm_MaxRangeM;
			FirearmStub->HeatFactor = Row.Firearm_HeatFactor;
			FirearmStub->WearoutFactor = Row.Firearm_WearoutFactor;
			FirearmStub->WearoutChance = Row.Firearm_WearoutChance;
			FirearmStub->JamRate = Row.Firearm_JamRate;
		}

		// Восстановим внутреннее хранилище экипировки на клиенте.
		// UI рисует грид из EquipmentStorage (TMap в InventoryComponent) + placement-карты внутри Stub.
		// Без этого после "выкинул экипировку -> подобрал обратно" клиент не видит предметы в гриде.
		{
			TArray<TObjectPtr<UInventoryItemData>> MirroredItems;
			MirroredItems.Reserve(Row.AdditionalStorageItemsMirror.Num());

			for (const FRepAdditionalStorageItemRow& A : Row.AdditionalStorageItemsMirror)
			{
				if (!A.Item) continue;
				MirroredItems.AddUnique(A.Item);

				Stub->PersistentGridByItem.Add(A.Item, A.GridIdx);
				Stub->StoredGridByItem.Add(A.Item, A.GridIdx);
				Stub->PersistentCellByItem.Add(A.Item, FIntPoint(A.CellX, A.CellY));
				Stub->StoredCellByItem.Add(A.Item, FIntPoint(A.CellX, A.CellY));
				Stub->PersistentRotByItem.Add(A.Item, A.bRot);
				Stub->StoredRotByItem.Add(A.Item, A.bRot);
				Stub->PersistentStorage.AddUnique(A.Item);
			}

			TArray<TObjectPtr<UInventoryItemData>>& StorageItems = EquipmentStorage.FindOrAdd(Stub);
			StorageItems = MirroredItems;
		}

		EquipmentSlots.Add(Row.Slot, Stub);
	}

	if (UEquipmentComponent* Eq = Owner->FindComponentByClass<UEquipmentComponent>())
	{
		Eq->SyncFromInventoryEquipmentSlots(this);
	}
	RefreshOwningClientInventoryUI(this);
}

void UInventoryComponent::OnRep_RepEquipmentMirror()
{
	ApplyClientEquipmentFromMirror();
}

void UInventoryComponent::ApplyRepEquipmentSlotsToLocalState()
{
	// Зеркало без UObject — основной путь для отображения на owning client.
	if (GetOwner() && !GetOwner()->HasAuthority() && RepEquipmentMirror.Num() > 0)
	{
		ApplyClientEquipmentFromMirror();
		return;
	}

	// Если пришла непустая таблица слотов, но UObject-ссылки ещё не резолвнулись — не вызывать Sync
	// (иначе Want==nullptr снимает все меши и опустошает UI до прихода субобъектов).
	if (RepEquipmentSlots.Num() > 0 && GetOwner() && !GetOwner()->HasAuthority())
	{
		bool bAnyResolved = false;
		for (const FFlatEquipmentSlot& E : RepEquipmentSlots)
		{
			if (E.Item)
			{
				bAnyResolved = true;
				break;
			}
		}
		if (!bAnyResolved)
		{
			RefreshOwningClientInventoryUI(this);
			return;
		}
	}

	// Частичный резолв UObject: в массиве может быть строка (Slot задан, Item ещё nullptr).
	// Если просто не добавить слот — EquipmentSlots теряет кобуру/оружие, SyncFromInventoryEquipmentSlots
	// вызывает UnequipItem и уничтожает меш (типично «мигнуло и пропало» на owning client).
	const TMap<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*> PreviousEquipmentSlots = EquipmentSlots;

	EquipmentSlots.Empty();
	for (const FFlatEquipmentSlot& E : RepEquipmentSlots)
	{
		if (E.Item)
		{
			EquipmentSlots.Add(E.Slot, E.Item);
		}
		else if (GetOwner() && !GetOwner()->HasAuthority())
		{
			if (UEquippableItemData* const* PrevPtr = PreviousEquipmentSlots.Find(E.Slot))
			{
				if (UEquippableItemData* Prev = *PrevPtr)
				{
					EquipmentSlots.Add(E.Slot, Prev);
				}
			}
		}
	}
	if (ACharacter* Owner = Cast<ACharacter>(GetOwner()))
	{
		if (UEquipmentComponent* Eq = Owner->FindComponentByClass<UEquipmentComponent>())
		{
			Eq->SyncFromInventoryEquipmentSlots(this);
		}
	}
	RefreshOwningClientInventoryUI(this);
}

void UInventoryComponent::OnRep_RepEquipmentSlots()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RepEquipmentSlotsRetryHandle);
	}

	ApplyRepEquipmentSlotsToLocalState();

	// У владеющего клиента ссылки на предметы в RepEquipmentSlots иногда приходят на кадр позже —
	// первый OnRep даёт E.Item == nullptr, SyncFromInventoryEquipmentSlots снимает меши и очищает UI.
	if (APawn* Pawn = Cast<APawn>(GetOwner()); Pawn && Pawn->IsLocallyControlled())
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				ApplyRepEquipmentSlotsToLocalState();
			}));

			World->GetTimerManager().SetTimer(
				RepEquipmentSlotsRetryHandle,
				FTimerDelegate::CreateWeakLambda(this, [this]()
				{
					ApplyRepEquipmentSlotsToLocalState();
				}),
				0.2f,
				false);
		}
	}
}

void UInventoryComponent::OnRep_RepInventoryMaps()
{
	ItemPositions.Empty();
	for (const FFlatItemPosRow& R : RepItemPositions)
	{
		if (R.Item)
		{
			ItemPositions.Add(R.Item, R.Position);
		}
	}
	PocketIndexByItem.Empty();
	PocketCellByItem.Empty();
	PocketRotByItem.Empty();
	for (const FFlatPocketRow& Pr : RepPocketRows)
	{
		if (!Pr.Item)
		{
			continue;
		}
		PocketIndexByItem.Add(Pr.Item, Pr.PocketIndex);
		PocketCellByItem.Add(Pr.Item, FIntPoint(Pr.CellX, Pr.CellY));
		PocketRotByItem.Add(Pr.Item, Pr.bRot);
	}
	RefreshOwningClientInventoryUI(this);
}

bool UInventoryComponent::NetIsOwnedItem(UInventoryItemData* Item) const
{
	if (!Item)
	{
		return false;
	}
	if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
	{
		if (Eq->bIsClientVisualStub)
		{
			return false;
		}
	}
	// Items created server-side as subobjects of the owning actor (e.g. ammo split stacks)
	// are not yet present in any storage arrays at the moment of placement, but are still owned.
	if (GetOwner() && Item->GetOuter() == GetOwner())
	{
		return true;
	}
	if (BackpackItems.Contains(Item))
	{
		return true;
	}
	if (BeltStorageItems.Contains(Item))
	{
		return true;
	}
	if (Pocket1Items.Contains(Item) || Pocket2Items.Contains(Item) || Pocket3Items.Contains(Item) || Pocket4Items.Contains(Item))
	{
		return true;
	}
	for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : EquipmentSlots)
	{
		if (UEquippableItemData* Eq = Pair.Value)
		{
			TSet<const UObject*> Visited;
			if (Eq == Item)
			{
				return true;
			}
			for (const FInstalledArmorMod& M : Eq->InstalledMods)
			{
				if (M.ModItemData == Item)
				{
					return true;
				}
				if (const UEquipModBaseItemData* InstalledMod = Cast<UEquipModBaseItemData>(M.ModItemData))
				{
					if (ContainsItemInEquipModTree(InstalledMod, Item, Visited))
					{
						return true;
					}
				}
			}
			for (UInventoryItemData* Inner : Eq->PersistentStorage)
			{
				if (Inner == Item)
				{
					return true;
				}
				if (UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(Inner))
				{
					if (ContainsItemInEquipModTree(Mod, Item, Visited))
					{
						return true;
					}
				}
			}
		}
	}
	for (const TPair<TObjectPtr<UEquippableItemData>, TArray<TObjectPtr<UInventoryItemData>>>& Pair : EquipmentStorage)
	{
		if (Pair.Value.Contains(Item))
		{
			return true;
		}
	}
	// Magazines and other mods installed on equipped weapons are owned but not in grid arrays.
	for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : EquipmentSlots)
	{
		if (UWeaponBaseItemData* Weapon = Cast<UWeaponBaseItemData>(Pair.Value))
		{
			if (Weapon == Item)
			{
				return true;
			}
			for (const FInstalledWeaponMod& Wm : Weapon->InstalledWeaponMods)
			{
				if (Wm.ModItemData == Item)
				{
					return true;
				}
			}
		}
	}
	return false;
}

bool UInventoryComponent::TryEquipFromDragToSlot(UEquippableItemData* Item)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Item)
	{
		return false;
	}
	if (!NetIsOwnedItem(Item))
	{
		const bool bStub = Cast<UEquippableItemData>(Item) ? Cast<UEquippableItemData>(Item)->bIsClientVisualStub : false;
		UE_LOG(LogTemp, Warning, TEXT("DnD EquipToSlot rejected: Item=%s bIsClientVisualStub=%d"), Item ? *Item->GetName() : TEXT("null"), (int32)bStub);
		return false;
	}
	const EEquipmentSlotType Slot = Item->EquipmentSlot;
	if (GetEquippedItem(Slot))
	{
		if (Slot == Vest || Slot == Helmet || Slot == Armor)
		{
			if (!UnequipItemToInventory(Slot, false))
			{
				return false;
			}
		}
		else
		{
			return false;
		}
	}
	RemoveFromAnyStorage(Item);
	RegisterInventoryItemForReplication(Item);
	BackpackItems.AddUnique(Item);
	return EquipItemFromInventory(Item);
}

bool UInventoryComponent::TryApplyVestGridPlacement(UInventoryItemData* Item, int32 VestLocalIdx, int32 LocalCellX, int32 LocalCellY, bool bRotated)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Item)
	{
		return false;
	}

	UE_LOG(LogTemp, Warning, TEXT("DnD VestGrid request: Item=%s Outer=%s VestIdx=%d Cell=%d,%d Rot=%d Owned=%d"),
		Item ? *Item->GetName() : TEXT("null"),
		(Item && Item->GetOuter()) ? *Item->GetOuter()->GetName() : TEXT("null"),
		VestLocalIdx,
		LocalCellX,
		LocalCellY,
		(int32)bRotated,
		(int32)NetIsOwnedItem(Item));

	const bool bCorpseLootInv = [this]() -> bool
	{
		if (const ABTZBaseCharacter* CorpseOwner = Cast<ABTZBaseCharacter>(GetOwner()))
		{
			return CorpseOwner->IsDead();
		}
		return false;
	}();

	if (!NetIsOwnedItem(Item))
	{
		// World pickup'ы рюкзаков/жилетов могут держать внутренние предметы не в owned-моделях игрока.
		// Поэтому разрешаем перемещение, если предмет принадлежит внешнему APickupBase/AEquipmentBase.
		bool bWorldPickupItem = false;
		for (UObject* W = Item; W; W = W->GetOuter())
		{
			if (Cast<APickupBase>(W) || Cast<AEquipmentBase>(W) || Cast<AContainerBase>(W))
			{
				bWorldPickupItem = true;
				break;
			}
			if (ABTZBaseCharacter* CorpseOuter = Cast<ABTZBaseCharacter>(W))
			{
				if (CorpseOuter->IsDead())
				{
					bWorldPickupItem = true;
					break;
				}
			}
		}
		if (!bWorldPickupItem && !bCorpseLootInv)
		{
			const UEquippableItemData* Eq = Cast<UEquippableItemData>(Item);
			UE_LOG(LogTemp, Warning, TEXT("DnD Vest rejected: Item=%s stub=%d VestIdx=%d Cell=%d,%d rot=%d"),
				Item ? *Item->GetName() : TEXT("null"),
				Eq ? (int32)Eq->bIsClientVisualStub : 0,
				VestLocalIdx, LocalCellX, LocalCellY, (int32)bRotated);
			return false;
		}
	}
	if (bCorpseLootInv)
	{
		if (UWorld* W = GetWorld())
		{
			CorpseLootNet::RemoveItemFromEverywhere(W, Item);
		}
	}
	UEquippableItemData* EquippedVest = GetEquippedItem(Vest);
	if (!EquippedVest || !EquippedVest->bHasAdditionalStorage)
	{
		return false;
	}
	const int32 SX = bRotated ? FMath::Max(1, Item->SizeInCellsY) : FMath::Max(1, Item->SizeInCellsX);
	const int32 SY = bRotated ? FMath::Max(1, Item->SizeInCellsX) : FMath::Max(1, Item->SizeInCellsY);
	if (!IsAreaFreeInVestMiniGridLocal(EquippedVest, VestLocalIdx, LocalCellX, LocalCellY, SX, SY, Item))
	{
		return false;
	}
	if (!MoveItemToVest(Item))
	{
		return false;
	}
	EquippedVest->StoredGridByItem.Add(Item, VestLocalIdx);
	EquippedVest->PersistentGridByItem.Add(Item, VestLocalIdx);
	EquippedVest->StoredCellByItem.Add(Item, FIntPoint(LocalCellX, LocalCellY));
	EquippedVest->PersistentCellByItem.Add(Item, FIntPoint(LocalCellX, LocalCellY));
	EquippedVest->StoredRotByItem.Add(Item, bRotated);
	EquippedVest->PersistentRotByItem.Add(Item, bRotated);
	return true;
}

bool UInventoryComponent::TryApplyBackpackGridPlacement(UInventoryItemData* Item, int32 BackpackGridIdx, int32 LocalCellX, int32 LocalCellY, bool bRotated)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Item)
	{
		return false;
	}

	UE_LOG(LogTemp, Warning, TEXT("DnD BackpackGrid request: Item=%s Outer=%s BackpackGridIdx=%d Cell=%d,%d Rot=%d Owned=%d"),
		Item ? *Item->GetName() : TEXT("null"),
		(Item && Item->GetOuter()) ? *Item->GetOuter()->GetName() : TEXT("null"),
		BackpackGridIdx,
		LocalCellX,
		LocalCellY,
		(int32)bRotated,
		(int32)NetIsOwnedItem(Item));

	const bool bCorpseLootInvBackpack = [this]() -> bool
	{
		if (const ABTZBaseCharacter* CorpseOwner = Cast<ABTZBaseCharacter>(GetOwner()))
		{
			return CorpseOwner->IsDead();
		}
		return false;
	}();

	if (!NetIsOwnedItem(Item))
	{
		// World pickup'ы рюкзаков/жилетов могут держать внутренние предметы не в owned-моделях игрока.
		// Поэтому разрешаем перемещение, если предмет принадлежит внешнему APickupBase/AEquipmentBase.
		bool bWorldPickupItem = false;
		for (UObject* W = Item; W; W = W->GetOuter())
		{
			if (Cast<APickupBase>(W) || Cast<AEquipmentBase>(W) || Cast<AContainerBase>(W))
			{
				bWorldPickupItem = true;
				break;
			}
			if (ABTZBaseCharacter* CorpseOuter = Cast<ABTZBaseCharacter>(W))
			{
				if (CorpseOuter->IsDead())
				{
					bWorldPickupItem = true;
					break;
				}
			}
		}
		if (!bWorldPickupItem && !bCorpseLootInvBackpack)
		{
			const UEquippableItemData* Eq = Cast<UEquippableItemData>(Item);
			UE_LOG(LogTemp, Warning, TEXT("DnD Backpack rejected: Item=%s stub=%d GridIdx=%d Cell=%d,%d rot=%d"),
				Item ? *Item->GetName() : TEXT("null"),
				Eq ? (int32)Eq->bIsClientVisualStub : 0,
				BackpackGridIdx, LocalCellX, LocalCellY, (int32)bRotated);
			return false;
		}
	}
	if (bCorpseLootInvBackpack)
	{
		if (UWorld* W = GetWorld())
		{
			CorpseLootNet::RemoveItemFromEverywhere(W, Item);
		}
	}
	UEquippableItemData* EquippedBackpack = GetEquippedItem(Backpack);
	if (!EquippedBackpack || !EquippedBackpack->bHasAdditionalStorage)
	{
		return false;
	}
	if (Item == EquippedBackpack)
	{
		return false;
	}
	const int32 SX = bRotated ? FMath::Max(1, Item->SizeInCellsY) : FMath::Max(1, Item->SizeInCellsX);
	const int32 SY = bRotated ? FMath::Max(1, Item->SizeInCellsX) : FMath::Max(1, Item->SizeInCellsY);
	if (!IsAreaFreeInBackpackMiniGridLocal(EquippedBackpack, BackpackGridIdx, LocalCellX, LocalCellY, SX, SY, Item))
	{
		return false;
	}
	RemoveFromAnyStorage(Item);
	if (!AddToEquipmentStorage(EquippedBackpack, Item))
	{
		return false;
	}
	EquippedBackpack->StoredGridByItem.Add(Item, BackpackGridIdx);
	EquippedBackpack->PersistentGridByItem.Add(Item, BackpackGridIdx);
	EquippedBackpack->StoredCellByItem.Add(Item, FIntPoint(LocalCellX, LocalCellY));
	EquippedBackpack->PersistentCellByItem.Add(Item, FIntPoint(LocalCellX, LocalCellY));
	EquippedBackpack->StoredRotByItem.Add(Item, bRotated);
	EquippedBackpack->PersistentRotByItem.Add(Item, bRotated);
	PushInventoryReplicationNow();
	return true;
}

namespace InventoryStorageNet
{
	static void UpsertRepRow(UEquipModBaseItemData* Owner, UInventoryItemData* Item, int32 GridIdx, FIntPoint Cell, bool bRot)
	{
		if (!Owner || !Item) return;
		for (FRepPersistentStorageRow& Row : Owner->RepPersistentStorageRows)
		{
			if (Row.Item == Item)
			{
				Row.GridIdx = GridIdx;
				Row.CellX = Cell.X;
				Row.CellY = Cell.Y;
				Row.bRot = bRot;
				return;
			}
		}
		FRepPersistentStorageRow NewRow;
		NewRow.Item = Item;
		NewRow.GridIdx = GridIdx;
		NewRow.CellX = Cell.X;
		NewRow.CellY = Cell.Y;
		NewRow.bRot = bRot;
		Owner->RepPersistentStorageRows.Add(NewRow);
	}

	static void UpsertRepRow(UEquippableItemData* Owner, UInventoryItemData* Item, int32 GridIdx, FIntPoint Cell, bool bRot)
	{
		if (!Owner || !Item) return;
		for (FRepPersistentStorageRow& Row : Owner->RepPersistentStorageRows)
		{
			if (Row.Item == Item)
			{
				Row.GridIdx = GridIdx;
				Row.CellX = Cell.X;
				Row.CellY = Cell.Y;
				Row.bRot = bRot;
				return;
			}
		}
		FRepPersistentStorageRow NewRow;
		NewRow.Item = Item;
		NewRow.GridIdx = GridIdx;
		NewRow.CellX = Cell.X;
		NewRow.CellY = Cell.Y;
		NewRow.bRot = bRot;
		Owner->RepPersistentStorageRows.Add(NewRow);
	}

	static FIntPoint MiniGridSize(const UInventoryItemData* Owner, int32 GridIdx)
	{
		if (const UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(Owner))
		{
			if (Mod->AdditionalGrids.Num() > 0 && Mod->AdditionalGrids.IsValidIndex(GridIdx))
			{
				const FIntPoint P = Mod->AdditionalGrids[GridIdx];
				return FIntPoint(FMath::Max(1, P.X), FMath::Max(1, P.Y));
			}
			return FIntPoint(FMath::Max(1, Mod->AdditionalGridSize.X), FMath::Max(1, Mod->AdditionalGridSize.Y));
		}
		if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(Owner))
		{
			if (Eq->AdditionalGrids.Num() > 0 && Eq->AdditionalGrids.IsValidIndex(GridIdx))
			{
				const FIntPoint P = Eq->AdditionalGrids[GridIdx];
				return FIntPoint(FMath::Max(1, P.X), FMath::Max(1, P.Y));
			}
			return FIntPoint(FMath::Max(1, Eq->AdditionalGridSize.X), FMath::Max(1, Eq->AdditionalGridSize.Y));
		}
		return FIntPoint(1, 1);
	}

	static int32 MaxMiniGrids(const UInventoryItemData* Owner)
	{
		if (const UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(Owner))
		{
			return (Mod->AdditionalGrids.Num() > 0) ? Mod->AdditionalGrids.Num() : 1;
		}
		if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(Owner))
		{
			return (Eq->AdditionalGrids.Num() > 0) ? Eq->AdditionalGrids.Num() : 1;
		}
		return 1;
	}

	static bool GetRot(const UInventoryItemData* Owner, const UInventoryItemData* Item, bool& bOut)
	{
		bOut = false;
		if (const UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(Owner))
		{
			if (const bool* R = Mod->PersistentRotByItem.Find(Item)) { bOut = *R; return true; }
			if (const bool* R2 = Mod->StoredRotByItem.Find(Item)) { bOut = *R2; return true; }
			return false;
		}
		if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(Owner))
		{
			if (const bool* R = Eq->PersistentRotByItem.Find(Item)) { bOut = *R; return true; }
			if (const bool* R2 = Eq->StoredRotByItem.Find(Item)) { bOut = *R2; return true; }
			return false;
		}
		return false;
	}

	static bool GetGridCell(const UInventoryItemData* Owner, const UInventoryItemData* Item, int32& OutGrid, FIntPoint& OutCell)
	{
		OutGrid = 0;
		OutCell = FIntPoint(0, 0);
		if (const UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(Owner))
		{
			const int32* G = Mod->PersistentGridByItem.Find(Item);
			if (!G) G = Mod->StoredGridByItem.Find(Item);
			const FIntPoint* C = Mod->PersistentCellByItem.Find(Item);
			if (!C) C = Mod->StoredCellByItem.Find(Item);
			if (G) OutGrid = *G;
			if (C) OutCell = *C;
			return C != nullptr || G != nullptr;
		}
		if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(Owner))
		{
			const int32* G = Eq->PersistentGridByItem.Find(Item);
			if (!G) G = Eq->StoredGridByItem.Find(Item);
			const FIntPoint* C = Eq->PersistentCellByItem.Find(Item);
			if (!C) C = Eq->StoredCellByItem.Find(Item);
			if (G) OutGrid = *G;
			if (C) OutCell = *C;
			return C != nullptr || G != nullptr;
		}
		return false;
	}

	static bool IsAreaFree(const UInventoryItemData* StorageOwner, int32 GridIdx, int32 StartX, int32 StartY, int32 SizeX, int32 SizeY, const UInventoryItemData* Ignored)
	{
		if (!StorageOwner) return false;
		const int32 MaxG = MaxMiniGrids(StorageOwner);
		if (GridIdx < 0 || GridIdx >= MaxG) return false;
		const FIntPoint GS = MiniGridSize(StorageOwner, GridIdx);
		if (StartX < 0 || StartY < 0) return false;
		if (StartX + SizeX > GS.X || StartY + SizeY > GS.Y) return false;

		const TArray<TObjectPtr<UInventoryItemData>>* PS = nullptr;
		if (const UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(StorageOwner))
		{
			PS = &Mod->PersistentStorage;
		}
		else if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(StorageOwner))
		{
			PS = &Eq->PersistentStorage;
		}
		if (!PS) return false;

		for (UInventoryItemData* Other : *PS)
		{
			if (!Other || Other == Ignored) continue;
			int32 OG = 0;
			FIntPoint OC(0, 0);
			if (!GetGridCell(StorageOwner, Other, OG, OC)) continue;
			if (OG != GridIdx) continue;
			bool bORot = false;
			GetRot(StorageOwner, Other, bORot);
			const int32 OSX = bORot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
			const int32 OSY = bORot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);
			const bool bOverlapX = !(StartX + SizeX <= OC.X || OC.X + OSX <= StartX);
			const bool bOverlapY = !(StartY + SizeY <= OC.Y || OC.Y + OSY <= StartY);
			if (bOverlapX && bOverlapY) return false;
		}
		return true;
	}

	static void SetPlacement(UInventoryItemData* Owner, UInventoryItemData* Item, int32 GridIdx, FIntPoint Cell, bool bRot)
	{
		if (UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(Owner))
		{
			Mod->StoredGridByItem.Add(Item, GridIdx);
			Mod->PersistentGridByItem.Add(Item, GridIdx);
			Mod->StoredCellByItem.Add(Item, Cell);
			Mod->PersistentCellByItem.Add(Item, Cell);
			Mod->StoredRotByItem.Add(Item, bRot);
			Mod->PersistentRotByItem.Add(Item, bRot);
			UpsertRepRow(Mod, Item, GridIdx, Cell, bRot);
			return;
		}
		if (UEquippableItemData* Eq = Cast<UEquippableItemData>(Owner))
		{
			Eq->StoredGridByItem.Add(Item, GridIdx);
			Eq->PersistentGridByItem.Add(Item, GridIdx);
			Eq->StoredCellByItem.Add(Item, Cell);
			Eq->PersistentCellByItem.Add(Item, Cell);
			Eq->StoredRotByItem.Add(Item, bRot);
			Eq->PersistentRotByItem.Add(Item, bRot);
			UpsertRepRow(Eq, Item, GridIdx, Cell, bRot);
		}
	}

	static bool RemoveFromContainerStorage(UWorld* World, UInventoryItemData* Item, AContainerBase*& OutContainer)
	{
		OutContainer = nullptr;
		if (!World || !Item) return false;
		for (TActorIterator<AContainerBase> It(World); It; ++It)
		{
			AContainerBase* C = *It;
			if (!C) continue;
			UEquipModBaseItemData* SD = C->GetStorageData();
			if (!SD || !SD->PersistentStorage.Contains(Item)) continue;
			SD->PersistentStorage.Remove(Item);
			SD->RepPersistentStorageRows.RemoveAll([&](const FRepPersistentStorageRow& Row) { return Row.Item == Item; });
			SD->StoredCellByItem.Remove(Item);
			SD->PersistentCellByItem.Remove(Item);
			SD->StoredRotByItem.Remove(Item);
			SD->PersistentRotByItem.Remove(Item);
			SD->StoredGridByItem.Remove(Item);
			SD->PersistentGridByItem.Remove(Item);
			C->RemoveReplicatedSubObject(Item);
			OutContainer = C;
			return true;
		}

		// World pickup'ы рюкзаков/жилетов — это AEquipmentBase (не AContainerBase),
		// поэтому также снимаем предметы из PersistentStorage у AEquipmentBase.
		for (TActorIterator<AEquipmentBase> It(World); It; ++It)
		{
			AEquipmentBase* EqActor = *It;
			if (!EqActor) continue;

			UInventoryItemData* Inst = EqActor->ItemInstance;
			UEquippableItemData* EqData = Cast<UEquippableItemData>(Inst);
			if (!EqData || !EqData->PersistentStorage.Contains(Item)) continue;

			EqData->PersistentStorage.Remove(Item);
			EqData->RepPersistentStorageRows.RemoveAll([&](const FRepPersistentStorageRow& Row) { return Row.Item == Item; });
			EqData->StoredCellByItem.Remove(Item);
			EqData->PersistentCellByItem.Remove(Item);
			EqData->StoredRotByItem.Remove(Item);
			EqData->PersistentRotByItem.Remove(Item);
			EqData->StoredGridByItem.Remove(Item);
			EqData->PersistentGridByItem.Remove(Item);

			EqActor->RemoveReplicatedSubObject(Item);
			return true;
		}

		return false;
	}

	static void RegisterItemOnActor(AActor* Actor, UInventoryItemData* Item)
	{
		if (!Actor || !Item || !Actor->HasAuthority()) return;
		const FName UniqueName = MakeUniqueObjectName(Actor, Item->GetClass(), TEXT("InvItem"));
		Item->Rename(*UniqueName.ToString(), Actor, REN_DoNotDirty | REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
		Actor->AddReplicatedSubObject(Item);
		Actor->ForceNetUpdate();
	}
}

namespace
{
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

	static void AddUniqueItem(TArray<UInventoryItemData*>& List, UInventoryItemData* Item)
	{
		if (Item && !List.Contains(Item))
		{
			List.Add(Item);
		}
	}
}

bool UInventoryComponent::AuthorityPrepareCorpseLootReplication()
{
	ABTZBaseCharacter* Corpse = Cast<ABTZBaseCharacter>(GetOwner());
	if (!Corpse || !GetOwner()->HasAuthority())
	{
		return false;
	}

	TArray<UInventoryItemData*> AllItems;
	for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : EquipmentSlots)
	{
		if (UEquippableItemData* Eq = Pair.Value)
		{
			AddUniqueItem(AllItems, Eq);
			CollectNestedStorageItems(Eq, AllItems);
			if (const TArray<TObjectPtr<UInventoryItemData>>* StorageItems = EquipmentStorage.Find(Eq))
			{
				for (UInventoryItemData* It : *StorageItems)
				{
					AddUniqueItem(AllItems, It);
				}
			}
		}
	}
	for (UInventoryItemData* It : BackpackItems) { AddUniqueItem(AllItems, It); }
	for (UInventoryItemData* It : BeltStorageItems) { AddUniqueItem(AllItems, It); }
	for (UInventoryItemData* It : Pocket1Items) { AddUniqueItem(AllItems, It); }
	for (UInventoryItemData* It : Pocket2Items) { AddUniqueItem(AllItems, It); }
	for (UInventoryItemData* It : Pocket3Items) { AddUniqueItem(AllItems, It); }
	for (UInventoryItemData* It : Pocket4Items) { AddUniqueItem(AllItems, It); }

	for (UInventoryItemData* Item : AllItems)
	{
		PickupReplicationUtils::ComputeServerItemInstanceId(Item);
		RegisterInventoryItemForReplication(Item);
	}

	FlushInventoryReplication();
	PushInventoryReplicationNow();
	Corpse->ForceNetUpdate();
	return true;
}

bool UInventoryComponent::ContainsItem(UInventoryItemData* Item) const
{
	return NetIsOwnedItem(Item);
}

namespace InventoryLootDnD
{
	static bool IsWorldPickupOuterChain(UInventoryItemData* Item)
	{
		if (!Item)
		{
			return false;
		}
		for (UObject* W = Item; W; W = W->GetOuter())
		{
			if (Cast<APickupBase>(W) || Cast<AEquipmentBase>(W) || Cast<AContainerBase>(W))
			{
				return true;
			}
			if (ABTZBaseCharacter* CorpseOuter = Cast<ABTZBaseCharacter>(W))
			{
				if (CorpseOuter->IsDead())
				{
					return true;
				}
			}
		}
		return false;
	}
}

UInventoryComponent* UInventoryComponent::FindCorpseInventoryOwningItem(UWorld* World, UInventoryItemData* Item)
{
	if (!World || !Item)
	{
		return nullptr;
	}
	for (TActorIterator<ABTZBaseCharacter> It(World); It; ++It)
	{
		ABTZBaseCharacter* Corpse = *It;
		if (!IsValid(Corpse) || !Corpse->IsDead())
		{
			continue;
		}
		if (UInventoryComponent* CInv = Corpse->FindComponentByClass<UInventoryComponent>())
		{
			if (CInv->ContainsItem(Item))
			{
				return CInv;
			}
		}
	}
	return nullptr;
}

bool UInventoryComponent::AuthorityPrepareLootDnDTransfer(
	UInventoryItemData* Item,
	UInventoryComponent* DestInv,
	APlayerCharacter* Looter,
	UInventoryComponent*& OutSourceInv)
{
	OutSourceInv = nullptr;
	if (!Item || !DestInv)
	{
		return false;
	}
	if (DestInv->NetIsOwnedItem(Item))
	{
		OutSourceInv = DestInv;
		return true;
	}
	UInventoryComponent* PlayerInv = Looter ? Looter->InventoryComponent : nullptr;
	if (PlayerInv && PlayerInv != DestInv && PlayerInv->NetIsOwnedItem(Item))
	{
		OutSourceInv = PlayerInv;
	}
	else if (PlayerInv && DestInv == PlayerInv)
	{
		OutSourceInv = FindCorpseInventoryOwningItem(DestInv->GetWorld(), Item);
	}
	if (!OutSourceInv)
	{
		return InventoryLootDnD::IsWorldPickupOuterChain(Item);
	}
	if (OutSourceInv != DestInv)
	{
		if (UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
		{
			if (Eq->bIsEquipped && OutSourceInv->GetEquippedItem(Eq->EquipmentSlot) == Eq)
			{
				OutSourceInv->UnequipItemToInventory(Eq->EquipmentSlot, false);
			}
		}
		OutSourceInv->RemoveFromAnyStorage(Item);
		OutSourceInv->UnregisterInventoryItemFromReplication(Item);
		OutSourceInv->PushInventoryReplicationNow();
		if (const ABTZBaseCharacter* Corpse = Cast<ABTZBaseCharacter>(OutSourceInv->GetOwner()))
		{
			if (Corpse->IsDead())
			{
				OutSourceInv->AuthorityPrepareCorpseLootReplication();
			}
		}
		DestInv->RegisterInventoryItemForReplication(Item);
	}
	return true;
}

bool UInventoryComponent::AuthorityInstallArmorMod(
	const FInventoryNetDropLocation& ArmorLoc,
	const FInventoryNetDropLocation& ModLoc,
	int32 SideIndex,
	int32 CellX,
	int32 CellY)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return false;
	}
	UEquippableItemData* ArmorItem = Cast<UEquippableItemData>(ResolveItemFromNetDropLocation(ArmorLoc));
	UInventoryItemData* Mod = ResolveItemFromNetDropLocation(ModLoc);
	if (!ArmorItem || !Mod || !ArmorItem->bIsModdable)
	{
		return false;
	}
	if (!NetIsOwnedItem(Mod) || !NetIsOwnedItem(ArmorItem))
	{
		return false;
	}
	const FIntPoint Foot = UEquippableItemData::GetModFootprint(Mod);
	if (!ArmorItem->CanInstallModAt(SideIndex, CellX, CellY, Foot))
	{
		return false;
	}
	RemoveFromAnyStorage(Mod);
	if (!ArmorItem->InstallMod(Mod, SideIndex, CellX, CellY))
	{
		return false;
	}
	PushInventoryReplicationNow();
	if (UEquippableItemData* EqEquipped = GetEquippedItem(ArmorItem->EquipmentSlot))
	{
		if (EqEquipped == ArmorItem)
		{
			if (ACharacter* Ch = Cast<ACharacter>(GetOwner()))
			{
				if (UEquipmentComponent* Eq = Ch->FindComponentByClass<UEquipmentComponent>())
				{
					Eq->RefreshEquippedItemMods(ArmorItem->EquipmentSlot);
				}
			}
		}
	}
	return true;
}

bool UInventoryComponent::AuthorityUninstallArmorMod(const FInventoryNetDropLocation& ArmorLoc, int32 InstalledModIndex)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return false;
	}
	UEquippableItemData* Armor = Cast<UEquippableItemData>(ResolveItemFromNetDropLocation(ArmorLoc));
	if (!Armor || !NetIsOwnedItem(Armor))
	{
		return false;
	}
	return UninstallArmorMod(Armor, InstalledModIndex);
}

bool UInventoryComponent::AuthorityInstallWeaponMod(
	const FInventoryNetDropLocation& WeaponLoc,
	const FInventoryNetDropLocation& ModLoc,
	FName SocketName)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return false;
	}
	UWeaponBaseItemData* WeaponItem = Cast<UWeaponBaseItemData>(ResolveItemFromNetDropLocation(WeaponLoc));
	UInventoryItemData* Mod = ResolveItemFromNetDropLocation(ModLoc);
	if (!WeaponItem || !Mod || !WeaponItem->bIsModdable)
	{
		return false;
	}
	UWpnModBaseItemData* WM = Cast<UWpnModBaseItemData>(Mod);
	if (!WM || !NetIsOwnedItem(Mod) || !NetIsOwnedItem(WeaponItem))
	{
		return false;
	}
	if (!WeaponItem->CanInstallWeaponMod(SocketName, WM))
	{
		return false;
	}
	RemoveFromAnyStorage(Mod);
	if (!WeaponItem->InstallWeaponMod(Mod, SocketName))
	{
		return false;
	}
	PushInventoryReplicationNow();
	if (UWeaponBaseItemData* EqEquipped = Cast<UWeaponBaseItemData>(GetEquippedItem(WeaponItem->EquipmentSlot)))
	{
		if (EqEquipped == WeaponItem)
		{
			if (ACharacter* Ch = Cast<ACharacter>(GetOwner()))
			{
				if (UEquipmentComponent* Eq = Ch->FindComponentByClass<UEquipmentComponent>())
				{
					Eq->RefreshEquippedItemMods(WeaponItem->EquipmentSlot);
				}
			}
		}
	}
	return true;
}

bool UInventoryComponent::AuthorityUninstallWeaponMod(const FInventoryNetDropLocation& WeaponLoc, int32 InstalledWeaponModIndex)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return false;
	}
	UWeaponBaseItemData* W = Cast<UWeaponBaseItemData>(ResolveItemFromNetDropLocation(WeaponLoc));
	if (!W || !NetIsOwnedItem(W))
	{
		return false;
	}
	return UninstallWeaponMod(W, InstalledWeaponModIndex);
}

bool UInventoryComponent::AuthorityExtractFirearmMagazine(
	UFirearmBaseItemData* FirearmMaybeNull,
	const FInventoryNetDropLocation& FirearmFallbackLoc)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return false;
	}

	auto IsInExternalStorage = [&](UInventoryItemData* Ptr) -> bool
	{
		if (!Ptr) return false;
		if (NetIsOwnedItem(Ptr)) return true;
		if (UWorld* W = GetWorld())
		{
			for (TActorIterator<AContainerBase> It(W); It; ++It)
			{
				AContainerBase* C = *It;
				if (!C) continue;
				if (UEquipModBaseItemData* SD = C->GetStorageData())
				{
					if (SD->PersistentStorage.Contains(Ptr)) return true;
				}
			}
			for (TActorIterator<AEquipmentBase> ItEq(W); ItEq; ++ItEq)
			{
				AEquipmentBase* EqActor = *ItEq;
				if (!EqActor) continue;
				if (UEquippableItemData* EqData = Cast<UEquippableItemData>(EqActor->ItemInstance))
				{
					if (EqData->PersistentStorage.Contains(Ptr)) return true;
				}
			}
			if (CorpseLootNet::IsItemInAnyCorpseInventory(W, Ptr))
			{
				return true;
			}
		}
		return false;
	};

	UInventoryItemData* FirearmResolved =
		(FirearmMaybeNull && (NetIsOwnedItem(FirearmMaybeNull) || IsInExternalStorage(FirearmMaybeNull)))
			? Cast<UInventoryItemData>(FirearmMaybeNull)
			: ResolveItemFromNetDropLocation(FirearmFallbackLoc);
	UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(FirearmResolved);
	if (!Firearm || !IsInExternalStorage(Firearm) || !Firearm->bIsModdable)
	{
		return false;
	}

	// Find installed magazine mod index.
	int32 MagIdx = INDEX_NONE;
	for (int32 i = 0; i < Firearm->InstalledWeaponMods.Num(); ++i)
	{
		const FInstalledWeaponMod& Iw = Firearm->InstalledWeaponMods[i];
		if (Iw.ModItemData && Iw.ModItemData->IsA(UWpnModMagBaseItemData::StaticClass()))
		{
			MagIdx = i;
			break;
		}
	}
	if (MagIdx == INDEX_NONE)
	{
		return false; // no magazine installed
	}

	UInventoryItemData* Removed = Firearm->UninstallWeaponMod(MagIdx);
	if (!Removed)
	{
		return false;
	}

	RegisterInventoryItemForReplication(Removed);

	// Place into inventory by priority:
	// 1) Vest (and its additional grids) 2) Belt 3) Pockets 4) Backpack (and its additional grids)
	auto NotifyLootSourceChanged = [this, Firearm]()
	{
		if (UInventoryComponent* CorpseInv = FindCorpseInventoryOwningItem(GetWorld(), Firearm))
		{
			CorpseInv->AuthorityPrepareCorpseLootReplication();
		}
		RefreshOpenedEquipModStorageUIForAllLocalControllers(GetWorld());
	};
	auto FinishPickupSuccess = [this, &NotifyLootSourceChanged]()
	{
		PushInventoryReplicationNow();
		NotifyLootSourceChanged();
	};

	auto GetGridSizesForEquipStorage = [](const UEquippableItemData* Equip) -> TArray<FIntPoint>
	{
		if (!Equip) return {};
		if (Equip->AdditionalGrids.Num() > 0) return Equip->AdditionalGrids;
		return { FIntPoint(FMath::Max(1, Equip->AdditionalGridSize.X), FMath::Max(1, Equip->AdditionalGridSize.Y)) };
	};
	auto GetItemGridIdxForEquipStorage = [](const UEquippableItemData* Equip, const UInventoryItemData* It) -> int32
	{
		if (!Equip || !It) return 0;
		if (const int32* G = Equip->PersistentGridByItem.Find(It)) return *G;
		if (const int32* G2 = Equip->StoredGridByItem.Find(It)) return *G2;
		return 0;
	};
	auto IsRectFreeInEquipStorageGrid = [&](const UEquippableItemData* Equip, int32 InGridIdx, int32 StartX, int32 StartY, int32 SX, int32 SY, const UInventoryItemData* Ignored) -> bool
	{
		if (!Equip) return false;
		const TArray<FIntPoint> Grids = GetGridSizesForEquipStorage(Equip);
		if (!Grids.IsValidIndex(InGridIdx)) return false;
		const FIntPoint GS(FMath::Max(1, Grids[InGridIdx].X), FMath::Max(1, Grids[InGridIdx].Y));
		if (StartX < 0 || StartY < 0) return false;
		if (StartX + SX > GS.X || StartY + SY > GS.Y) return false;
		for (const TPair<TObjectPtr<UInventoryItemData>, FIntPoint>& Pair : Equip->StoredCellByItem)
		{
			UInventoryItemData* Other = Pair.Key;
			if (!Other || Other == Ignored) continue;
			if (GetItemGridIdxForEquipStorage(Equip, Other) != InGridIdx) continue;
			const FIntPoint OtherCell = Pair.Value;
			const bool bOtherRot = Equip->PersistentRotByItem.Contains(Other) ? Equip->PersistentRotByItem[Other] : (Equip->StoredRotByItem.Contains(Other) ? Equip->StoredRotByItem[Other] : false);
			const int32 OtherSX = bOtherRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
			const int32 OtherSY = bOtherRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);
			const bool overlapX = !(StartX + SX <= OtherCell.X || OtherCell.X + OtherSX <= StartX);
			const bool overlapY = !(StartY + SY <= OtherCell.Y || OtherCell.Y + OtherSY <= StartY);
			if (overlapX && overlapY) return false;
		}
		return true;
	};
	auto FindPlacementInEquipStorageGrids = [&](UEquippableItemData* Equip, const UInventoryItemData* It, int32& OutGridIdx, int32& OutX, int32& OutY, bool& bOutRot) -> bool
	{
		if (!Equip || !It || !Equip->bHasAdditionalStorage) return false;
		const TArray<FIntPoint> Grids = GetGridSizesForEquipStorage(Equip);
		for (int32 g = 0; g < Grids.Num(); ++g)
		{
			const int32 GX = FMath::Max(1, Grids[g].X);
			const int32 GY = FMath::Max(1, Grids[g].Y);
			for (int32 y = 0; y < GY; ++y)
			{
				for (int32 x = 0; x < GX; ++x)
				{
					int32 SX = FMath::Max(1, It->SizeInCellsX);
					int32 SY = FMath::Max(1, It->SizeInCellsY);
					if (IsRectFreeInEquipStorageGrid(Equip, g, x, y, SX, SY, It))
					{
						OutGridIdx = g; OutX = x; OutY = y; bOutRot = false; return true;
					}
					if (It->bRotatable)
					{
						SX = FMath::Max(1, It->SizeInCellsY);
						SY = FMath::Max(1, It->SizeInCellsX);
						if (IsRectFreeInEquipStorageGrid(Equip, g, x, y, SX, SY, It))
						{
							OutGridIdx = g; OutX = x; OutY = y; bOutRot = true; return true;
						}
					}
				}
			}
		}
		return false;
	};

	Removed->SizeInCellsX = FMath::Max(1, Removed->SizeInCellsX);
	Removed->SizeInCellsY = FMath::Max(1, Removed->SizeInCellsY);

	// 1) Vest
	if (UEquippableItemData* EquippedVest = GetEquippedItem(Vest))
	{
		int32 GridIdx = 0, CellX = 0, CellY = 0;
		bool bRot = false;
		if (FindPlacementInEquipStorageGrids(EquippedVest, Removed, GridIdx, CellX, CellY, bRot))
		{
			RemoveFromAnyStorage(Removed);
			if (AddToEquipmentStorage(EquippedVest, Removed))
			{
				EquippedVest->StoredGridByItem.Add(Removed, GridIdx);
				EquippedVest->PersistentGridByItem.Add(Removed, GridIdx);
				EquippedVest->StoredCellByItem.Add(Removed, FIntPoint(CellX, CellY));
				EquippedVest->PersistentCellByItem.Add(Removed, FIntPoint(CellX, CellY));
				EquippedVest->StoredRotByItem.Add(Removed, bRot);
				EquippedVest->PersistentRotByItem.Add(Removed, bRot);
				FinishPickupSuccess();
				return true;
			}
		}
	}

	// 2) Belt
	if (UEquippableItemData* EquippedBelt = GetEquippedItem(Belt))
	{
		int32 GridIdx = 0, CellX = 0, CellY = 0;
		bool bRot = false;
		if (FindPlacementInEquipStorageGrids(EquippedBelt, Removed, GridIdx, CellX, CellY, bRot))
		{
			RemoveFromAnyStorage(Removed);
			if (AddToEquipmentStorage(EquippedBelt, Removed))
			{
				EquippedBelt->StoredGridByItem.Add(Removed, GridIdx);
				EquippedBelt->PersistentGridByItem.Add(Removed, GridIdx);
				EquippedBelt->StoredCellByItem.Add(Removed, FIntPoint(CellX, CellY));
				EquippedBelt->PersistentCellByItem.Add(Removed, FIntPoint(CellX, CellY));
				EquippedBelt->StoredRotByItem.Add(Removed, bRot);
				EquippedBelt->PersistentRotByItem.Add(Removed, bRot);
				FinishPickupSuccess();
				return true;
			}
		}
	}

	// 3) Pockets
	for (int32 PocketIdx = 1; PocketIdx <= 4; ++PocketIdx)
	{
		int32 CellX = 0, CellY = 0;
		bool bRot = false;
		if (FindPlacementInPocket(PocketIdx, Removed, CellX, CellY, bRot))
		{
			RemoveFromAnyStorage(Removed);
			if (TArray<TObjectPtr<UInventoryItemData>>* Target = GetPocketArrayByIndex(this, PocketIdx))
			{
				Target->Add(Removed);
				PocketIndexByItem.Add(Removed, PocketIdx);
				PocketCellByItem.Add(Removed, FIntPoint(CellX, CellY));
				PocketRotByItem.Add(Removed, bRot);
				FinishPickupSuccess();
				return true;
			}
		}
	}

	// 4) Backpack
	if (UEquippableItemData* EquippedBackpack = GetEquippedItem(Backpack))
	{
		int32 GridIdx = 0, CellX = 0, CellY = 0;
		bool bRot = false;
		if (FindPlacementInEquipStorageGrids(EquippedBackpack, Removed, GridIdx, CellX, CellY, bRot))
		{
			RemoveFromAnyStorage(Removed);
			if (AddToEquipmentStorage(EquippedBackpack, Removed))
			{
				EquippedBackpack->StoredGridByItem.Add(Removed, GridIdx);
				EquippedBackpack->PersistentGridByItem.Add(Removed, GridIdx);
				EquippedBackpack->StoredCellByItem.Add(Removed, FIntPoint(CellX, CellY));
				EquippedBackpack->PersistentCellByItem.Add(Removed, FIntPoint(CellX, CellY));
				EquippedBackpack->StoredRotByItem.Add(Removed, bRot);
				EquippedBackpack->PersistentRotByItem.Add(Removed, bRot);
				FinishPickupSuccess();
				return true;
			}
		}
	}

	// No space -> drop to world.
	NotifyLootSourceChanged();
	AuthorityDropItemToWorld(Removed);
	PushInventoryReplicationNow();
	return true;
}

bool UInventoryComponent::AuthorityPlaceItem_ReloadPriority(UInventoryItemData* Item)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Item)
	{
		return false;
	}

	RegisterInventoryItemForReplication(Item);

	auto FinishPickupSuccess = [this]()
	{
		PushInventoryReplicationNow();
	};

	// Reuse placement helpers (multi-grid storages).
	auto GetGridSizesForEquipStorage = [](const UEquippableItemData* Equip) -> TArray<FIntPoint>
	{
		if (!Equip) return {};
		if (Equip->AdditionalGrids.Num() > 0) return Equip->AdditionalGrids;
		return { FIntPoint(FMath::Max(1, Equip->AdditionalGridSize.X), FMath::Max(1, Equip->AdditionalGridSize.Y)) };
	};
	auto GetItemGridIdxForEquipStorage = [](const UEquippableItemData* Equip, const UInventoryItemData* It) -> int32
	{
		if (!Equip || !It) return 0;
		if (const int32* G = Equip->PersistentGridByItem.Find(It)) return *G;
		if (const int32* G2 = Equip->StoredGridByItem.Find(It)) return *G2;
		return 0;
	};
	auto IsRectFreeInEquipStorageGrid = [&](const UEquippableItemData* Equip, int32 InGridIdx, int32 StartX, int32 StartY, int32 SX, int32 SY, const UInventoryItemData* Ignored) -> bool
	{
		if (!Equip) return false;
		const TArray<FIntPoint> Grids = GetGridSizesForEquipStorage(Equip);
		if (!Grids.IsValidIndex(InGridIdx)) return false;
		const FIntPoint GS(FMath::Max(1, Grids[InGridIdx].X), FMath::Max(1, Grids[InGridIdx].Y));
		if (StartX < 0 || StartY < 0) return false;
		if (StartX + SX > GS.X || StartY + SY > GS.Y) return false;
		for (const TPair<TObjectPtr<UInventoryItemData>, FIntPoint>& Pair : Equip->StoredCellByItem)
		{
			UInventoryItemData* Other = Pair.Key;
			if (!Other || Other == Ignored) continue;
			if (GetItemGridIdxForEquipStorage(Equip, Other) != InGridIdx) continue;
			const FIntPoint OtherCell = Pair.Value;
			const bool bOtherRot = Equip->PersistentRotByItem.Contains(Other) ? Equip->PersistentRotByItem[Other] : (Equip->StoredRotByItem.Contains(Other) ? Equip->StoredRotByItem[Other] : false);
			const int32 OtherSX = bOtherRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
			const int32 OtherSY = bOtherRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);
			const bool overlapX = !(StartX + SX <= OtherCell.X || OtherCell.X + OtherSX <= StartX);
			const bool overlapY = !(StartY + SY <= OtherCell.Y || OtherCell.Y + OtherSY <= StartY);
			if (overlapX && overlapY) return false;
		}
		return true;
	};
	auto FindPlacementInEquipStorageGrids = [&](UEquippableItemData* Equip, const UInventoryItemData* It, int32& OutGridIdx, int32& OutX, int32& OutY, bool& bOutRot) -> bool
	{
		if (!Equip || !It || !Equip->bHasAdditionalStorage) return false;
		const TArray<FIntPoint> Grids = GetGridSizesForEquipStorage(Equip);
		for (int32 g = 0; g < Grids.Num(); ++g)
		{
			const int32 GX = FMath::Max(1, Grids[g].X);
			const int32 GY = FMath::Max(1, Grids[g].Y);
			for (int32 y = 0; y < GY; ++y)
			{
				for (int32 x = 0; x < GX; ++x)
				{
					int32 SX = FMath::Max(1, It->SizeInCellsX);
					int32 SY = FMath::Max(1, It->SizeInCellsY);
					if (IsRectFreeInEquipStorageGrid(Equip, g, x, y, SX, SY, It))
					{
						OutGridIdx = g; OutX = x; OutY = y; bOutRot = false; return true;
					}
					if (It->bRotatable)
					{
						SX = FMath::Max(1, It->SizeInCellsY);
						SY = FMath::Max(1, It->SizeInCellsX);
						if (IsRectFreeInEquipStorageGrid(Equip, g, x, y, SX, SY, It))
						{
							OutGridIdx = g; OutX = x; OutY = y; bOutRot = true; return true;
						}
					}
				}
			}
		}
		return false;
	};

	Item->SizeInCellsX = FMath::Max(1, Item->SizeInCellsX);
	Item->SizeInCellsY = FMath::Max(1, Item->SizeInCellsY);

	// 1) Belt (equipped belt additional storage)
	if (UEquippableItemData* EquippedBelt = GetEquippedItem(Belt))
	{
		int32 GridIdx = 0, CellX = 0, CellY = 0;
		bool bRot = false;
		if (FindPlacementInEquipStorageGrids(EquippedBelt, Item, GridIdx, CellX, CellY, bRot))
		{
			RemoveFromAnyStorage(Item);
			if (AddToEquipmentStorage(EquippedBelt, Item))
			{
				EquippedBelt->StoredGridByItem.Add(Item, GridIdx);
				EquippedBelt->PersistentGridByItem.Add(Item, GridIdx);
				EquippedBelt->StoredCellByItem.Add(Item, FIntPoint(CellX, CellY));
				EquippedBelt->PersistentCellByItem.Add(Item, FIntPoint(CellX, CellY));
				EquippedBelt->StoredRotByItem.Add(Item, bRot);
				EquippedBelt->PersistentRotByItem.Add(Item, bRot);
				FinishPickupSuccess();
				return true;
			}
		}
	}

	// 2) Vest, then Armor
	auto TryPlaceIntoEquip = [&](EEquipmentSlotType Slot) -> bool
	{
		if (UEquippableItemData* Eq = GetEquippedItem(Slot))
		{
			int32 GridIdx = 0, CellX = 0, CellY = 0;
			bool bRot = false;
			if (FindPlacementInEquipStorageGrids(Eq, Item, GridIdx, CellX, CellY, bRot))
			{
				RemoveFromAnyStorage(Item);
				if (AddToEquipmentStorage(Eq, Item))
				{
					Eq->StoredGridByItem.Add(Item, GridIdx);
					Eq->PersistentGridByItem.Add(Item, GridIdx);
					Eq->StoredCellByItem.Add(Item, FIntPoint(CellX, CellY));
					Eq->PersistentCellByItem.Add(Item, FIntPoint(CellX, CellY));
					Eq->StoredRotByItem.Add(Item, bRot);
					Eq->PersistentRotByItem.Add(Item, bRot);
					FinishPickupSuccess();
					return true;
				}
			}
		}
		return false;
	};
	if (TryPlaceIntoEquip(Vest) || TryPlaceIntoEquip(Armor))
	{
		return true;
	}

	// 3) Armor mod storages (pouches attached to armor) before pockets.
	if (UEquippableItemData* EquippedArmor = GetEquippedItem(Armor))
	{
		for (const FInstalledArmorMod& InstalledMod : EquippedArmor->InstalledMods)
		{
			UEquipModBaseItemData* ModStorage = Cast<UEquipModBaseItemData>(InstalledMod.ModItemData);
			if (!ModStorage || !ModStorage->bHasAdditionalStorage)
			{
				continue;
			}

			const int32 MaxGrids = InventoryStorageNet::MaxMiniGrids(ModStorage);
			for (int32 GridIdx = 0; GridIdx < MaxGrids; ++GridIdx)
			{
				const FIntPoint GridSize = InventoryStorageNet::MiniGridSize(ModStorage, GridIdx);
				for (int32 CellY = 0; CellY < GridSize.Y; ++CellY)
				{
					for (int32 CellX = 0; CellX < GridSize.X; ++CellX)
					{
						for (const bool bRot : { false, true })
						{
							if (bRot && !Item->bRotatable)
							{
								continue;
							}
							const int32 SX = bRot ? Item->SizeInCellsY : Item->SizeInCellsX;
							const int32 SY = bRot ? Item->SizeInCellsX : Item->SizeInCellsY;
							if (!InventoryStorageNet::IsAreaFree(ModStorage, GridIdx, CellX, CellY, SX, SY, Item))
							{
								continue;
							}

							RemoveFromAnyStorage(Item);
							RegisterInventoryItemForReplication(Item);
							ModStorage->PersistentStorage.AddUnique(Item);
							InventoryStorageNet::SetPlacement(ModStorage, Item, GridIdx, FIntPoint(CellX, CellY), bRot);
							FinishPickupSuccess();
							return true;
						}
					}
				}
			}
		}
	}

	// 4) Pockets
	for (int32 PocketIdx = 1; PocketIdx <= 4; ++PocketIdx)
	{
		int32 CellX = 0, CellY = 0;
		bool bRot = false;
		if (FindPlacementInPocket(PocketIdx, Item, CellX, CellY, bRot))
		{
			RemoveFromAnyStorage(Item);
			if (TArray<TObjectPtr<UInventoryItemData>>* Target = GetPocketArrayByIndex(this, PocketIdx))
			{
				Target->Add(Item);
				PocketIndexByItem.Add(Item, PocketIdx);
				PocketCellByItem.Add(Item, FIntPoint(CellX, CellY));
				PocketRotByItem.Add(Item, bRot);
				FinishPickupSuccess();
				return true;
			}
		}
	}
	return false;
}

bool UInventoryComponent::UninstallWeaponMod(UWeaponBaseItemData* WeaponItemData, int32 InstalledWeaponModIndex)
{
	if (!WeaponItemData || InstalledWeaponModIndex < 0 || InstalledWeaponModIndex >= WeaponItemData->InstalledWeaponMods.Num())
	{
		return false;
	}
	EEquipmentSlotType EquippedSlot = EEquipmentSlotType::None;
	for (const auto& It : EquipmentSlots)
	{
		if (It.Value == WeaponItemData)
		{
			EquippedSlot = It.Key.GetValue();
			break;
		}
	}
	const bool bIsEquipped = (EquippedSlot != EEquipmentSlotType::None);
	const bool bInBackpack = BackpackItems.Contains(WeaponItemData);
	if (!bIsEquipped && !bInBackpack)
	{
		return false;
	}
	UInventoryItemData* RemovedMod = WeaponItemData->UninstallWeaponMod(InstalledWeaponModIndex);
	if (!RemovedMod)
	{
		return false;
	}
	if (TryPickupItem(RemovedMod))
	{
		if (bIsEquipped)
		{
			if (ACharacter* OwnerChar = Cast<ACharacter>(GetOwner()))
			{
				if (UEquipmentComponent* EquipComp = OwnerChar->FindComponentByClass<UEquipmentComponent>())
				{
					EquipComp->RefreshEquippedItemMods(EquippedSlot);
				}
			}
		}
		PushInventoryReplicationNow();
		return true;
	}
	ACharacter* OwnerChar = Cast<ACharacter>(GetOwner());
	if (!OwnerChar)
	{
		return true;
	}
	UWorld* World = OwnerChar->GetWorld();
	if (!World)
	{
		return true;
	}
	FVector ViewLoc;
	FRotator ViewRot;
	OwnerChar->GetActorEyesViewPoint(ViewLoc, ViewRot);
	const FVector SpawnLoc = OwnerChar->GetActorLocation() + OwnerChar->GetActorForwardVector() * 80.f;
	FActorSpawnParameters S;
	S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	if (TSubclassOf<AActor> DropClass = GetPickupClassForItem_Internal(RemovedMod))
	{
		if (AActor* SpawnedActor = World->SpawnActor<AActor>(DropClass, SpawnLoc, ViewRot, S))
		{
			if (APickupBase* Spawned = Cast<APickupBase>(SpawnedActor))
			{
				DetachInventoryItemForWorldActor(RemovedMod, Spawned);
				Spawned->ItemInstance = RemovedMod;
				Spawned->ApplyItemInstanceVisuals();
			}
			else if (AEquipmentBase* AsEquip = Cast<AEquipmentBase>(SpawnedActor))
			{
				DetachInventoryItemForWorldActor(RemovedMod, AsEquip);
				AsEquip->ItemInstance = RemovedMod;
				AsEquip->ApplyItemInstanceVisuals();
			}
		}
	}
	PushInventoryReplicationNow();
	return true;
}

bool UInventoryComponent::AuthorityApplyEquipModStoragePlacement(
	AActor* StorageContextActor,
	const FInventoryNetDropLocation& StorageOwnerFallbackLoc,
	int32 MiniGridIdx,
	int32 CellX,
	int32 CellY,
	bool bRotated,
	UInventoryItemData* ItemMaybeNull,
	const FInventoryNetDropLocation& ItemFallbackLoc)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return false;
	}

	UE_LOG(LogTemp, Warning, TEXT("DnD EquipModStorage request: StorageActor=%s MiniGrid=%d Cell=%d,%d Item=%s Outer=%s"),
		StorageContextActor ? *StorageContextActor->GetName() : TEXT("null"),
		MiniGridIdx,
		CellX,
		CellY,
		ItemMaybeNull ? *ItemMaybeNull->GetName() : TEXT("null"),
		ItemMaybeNull && ItemMaybeNull->GetOuter() ? *ItemMaybeNull->GetOuter()->GetName() : TEXT("null"));

	UInventoryItemData* StorageOwnerData = nullptr;
	if (AContainerBase* ContainerActor = Cast<AContainerBase>(StorageContextActor))
	{
		StorageOwnerData = ContainerActor->GetStorageData();
	}
	else if (APickupBase* PickupActor = Cast<APickupBase>(StorageContextActor))
	{
		StorageOwnerData = PickupActor->ItemInstance;
	}
	else if (AEquipmentBase* EquipActor = Cast<AEquipmentBase>(StorageContextActor))
	{
		StorageOwnerData = EquipActor->ItemInstance;
	}
	else if (AEquipModBase* ModActor = Cast<AEquipModBase>(StorageContextActor))
	{
		StorageOwnerData = ModActor->ItemInstance;
	}
	if (!StorageOwnerData)
	{
		StorageOwnerData = ResolveItemFromNetDropLocation(StorageOwnerFallbackLoc);
	}
	UEquipModBaseItemData* ModStorage = Cast<UEquipModBaseItemData>(StorageOwnerData);
	UEquippableItemData* EqStorage = Cast<UEquippableItemData>(StorageOwnerData);
	if (!ModStorage && !EqStorage)
	{
		UE_LOG(LogTemp, Warning, TEXT("DnD EquipModStorage reject: StorageOwnerData invalid (Mod=%d Eq=%d)"),
			(bool)(ModStorage != nullptr), (bool)(EqStorage != nullptr));
		return false;
	}
	UInventoryItemData* StorageOwner = ModStorage ? static_cast<UInventoryItemData*>(ModStorage) : static_cast<UInventoryItemData*>(EqStorage);
	if (!StorageOwner)
	{
		return false;
	}

	auto OwnerContainsItem = [&](UInventoryItemData* Owner, UInventoryItemData* Candidate) -> bool
	{
		if (!Owner || !Candidate) return false;
		if (UEquipModBaseItemData* M = Cast<UEquipModBaseItemData>(Owner))
		{
			if (M->PersistentStorage.Contains(Candidate)) return true;
			for (const FRepPersistentStorageRow& Row : M->RepPersistentStorageRows)
			{
				if (Row.Item == Candidate) return true;
			}
			return false;
		}
		if (UEquippableItemData* E = Cast<UEquippableItemData>(Owner))
		{
			if (E->PersistentStorage.Contains(Candidate)) return true;
			for (const FRepPersistentStorageRow& Row : E->RepPersistentStorageRows)
			{
				if (Row.Item == Candidate) return true;
			}
			return false;
		}
		return false;
	};

	UInventoryItemData* Item = ItemMaybeNull;
	if (!Item)
	{
		Item = ResolveItemFromNetDropLocation(ItemFallbackLoc);
	}
	else if (!NetIsOwnedItem(Item))
	{
		// Внешнее хранилище: предмет может быть не owned и при этом корректно лежать в StorageOwner.
		// 1) Разрешаем, если предмет уже числится у этого владельца.
		if (!OwnerContainsItem(StorageOwner, Item))
		{
			// 2) Иначе пытаемся понять, принадлежит ли предмет контекст-актору world pickup (outer-цепочка может включать актор).
			bool bFromContext = false;
			if (StorageContextActor)
			{
				for (UObject* W = Item; W; W = W->GetOuter())
				{
					if (W == StorageContextActor)
					{
						bFromContext = true;
						break;
					}
				}
			}
			// 3) Если не из контекста — пробуем fallback loc (например, когда drag-виджет стубовый).
			if (!bFromContext)
			{
				Item = ResolveItemFromNetDropLocation(ItemFallbackLoc);
			}
		}
	}
	if (!Item)
	{
		return false;
	}
	const bool bHasStorage = ModStorage ? ModStorage->bHasAdditionalStorage : (EqStorage && EqStorage->bHasAdditionalStorage);
	if (!bHasStorage)
	{
		UE_LOG(LogTemp, Warning, TEXT("DnD EquipModStorage reject: target has no additional storage"));
		return false;
	}

	// Defensive clamping: UI can temporarily be out of sync with runtime grid sizes.
	{
		const int32 MaxGrids = InventoryStorageNet::MaxMiniGrids(StorageOwner);
		if (MaxGrids <= 0)
		{
			UE_LOG(LogTemp, Warning, TEXT("DnD EquipModStorage reject: MaxMiniGrids<=0"));
			return false;
		}
		MiniGridIdx = FMath::Clamp(MiniGridIdx, 0, MaxGrids - 1);
		const FIntPoint GridSize = InventoryStorageNet::MiniGridSize(StorageOwner, MiniGridIdx);
		CellX = FMath::Clamp(CellX, 0, FMath::Max(0, GridSize.X - 1));
		CellY = FMath::Clamp(CellY, 0, FMath::Max(0, GridSize.Y - 1));
	}

	const int32 SX = bRotated ? FMath::Max(1, Item->SizeInCellsY) : FMath::Max(1, Item->SizeInCellsX);
	const int32 SY = bRotated ? FMath::Max(1, Item->SizeInCellsX) : FMath::Max(1, Item->SizeInCellsY);
	if (!InventoryStorageNet::IsAreaFree(StorageOwner, MiniGridIdx, CellX, CellY, SX, SY, Item))
	{
		UE_LOG(LogTemp, Warning, TEXT("DnD EquipModStorage reject: area not free or placement invalid"));
		return false;
	}

	const bool bAlreadyInTarget = [&]() -> bool
	{
		if (UEquipModBaseItemData* M = Cast<UEquipModBaseItemData>(StorageOwner))
		{
			return M->PersistentStorage.Contains(Item);
		}
		if (UEquippableItemData* E = Cast<UEquippableItemData>(StorageOwner))
		{
			return E->PersistentStorage.Contains(Item);
		}
		return false;
	}();

	if (bAlreadyInTarget)
	{
		InventoryStorageNet::SetPlacement(StorageOwner, Item, MiniGridIdx, FIntPoint(CellX, CellY), bRotated);
		PushInventoryReplicationNow();
		return true;
	}

	AContainerBase* DummyPrev = nullptr;
	if (!InventoryStorageNet::RemoveFromContainerStorage(GetWorld(), Item, DummyPrev))
	{
		if (!NetIsOwnedItem(Item))
		{
			return false;
		}
		RemoveFromAnyStorage(Item);
	}

	ACharacter* Ch = Cast<ACharacter>(GetOwner());
	if (StorageContextActor)
	{
		// Переносим subobject на actor-хранилище (AContainerBase или AEquipmentBase/APickupBase).
		if (Ch)
		{
			UnregisterInventoryItemFromReplication(Item);
		}
		InventoryStorageNet::RegisterItemOnActor(StorageContextActor, Item);
	}
	else if (Ch)
	{
		RegisterInventoryItemForReplication(Item);
	}

	if (UEquipModBaseItemData* M = Cast<UEquipModBaseItemData>(StorageOwner))
	{
		M->PersistentStorage.AddUnique(Item);
	}
	else if (UEquippableItemData* E = Cast<UEquippableItemData>(StorageOwner))
	{
		E->PersistentStorage.AddUnique(Item);
	}

	InventoryStorageNet::SetPlacement(StorageOwner, Item, MiniGridIdx, FIntPoint(CellX, CellY), bRotated);

	if (AContainerBase* C = Cast<AContainerBase>(StorageContextActor))
	{
		C->ForceNetUpdate();
	}
	if (ABTZBaseCharacter* Corpse = Cast<ABTZBaseCharacter>(StorageContextActor))
	{
		if (UInventoryComponent* DeadInv = Corpse->FindComponentByClass<UInventoryComponent>())
		{
			DeadInv->PushInventoryReplicationNow();
		}
		Corpse->ForceNetUpdate();
	}
	PushInventoryReplicationNow();

	// Listen-server / local UI: OnRep doesn't fire on authority, so refresh opened storage UI explicitly.
	if (UWorld* W = GetWorld())
	{
		RefreshOpenedEquipModStorageUIForAllLocalControllers(W);
	}

	return true;
}

bool UInventoryComponent::AuthorityMergeAmmoStacks(
	UInventoryItemData* TargetMaybeNull,
	const FInventoryNetDropLocation& TargetFallbackLoc,
	UInventoryItemData* SourceMaybeNull,
	const FInventoryNetDropLocation& SourceFallbackLoc)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return false;
	}

	// Resolve items without trusting client pointers.
	// Allow items from external storages (containers / dropped equipment) too.
	auto IsInExternalStorage = [&](UInventoryItemData* Ptr) -> bool
	{
		if (!Ptr) return false;
		if (NetIsOwnedItem(Ptr)) return true;
		if (UWorld* W = GetWorld())
		{
			for (TActorIterator<AContainerBase> It(W); It; ++It)
			{
				AContainerBase* C = *It;
				if (!C) continue;
				if (UEquipModBaseItemData* SD = C->GetStorageData())
				{
					if (SD->PersistentStorage.Contains(Ptr)) return true;
				}
			}
			for (TActorIterator<AEquipmentBase> ItEq(W); ItEq; ++ItEq)
			{
				AEquipmentBase* EqActor = *ItEq;
				if (!EqActor) continue;
				if (UEquippableItemData* EqData = Cast<UEquippableItemData>(EqActor->ItemInstance))
				{
					if (EqData->PersistentStorage.Contains(Ptr)) return true;
				}
			}
			if (CorpseLootNet::IsItemInAnyCorpseInventory(W, Ptr))
			{
				return true;
			}
		}
		return false;
	};

	UInventoryItemData* TargetResolved =
		(TargetMaybeNull && (NetIsOwnedItem(TargetMaybeNull) || IsInExternalStorage(TargetMaybeNull)))
			? TargetMaybeNull
			: ResolveItemFromNetDropLocation(TargetFallbackLoc);
	UInventoryItemData* SourceResolved =
		(SourceMaybeNull && (NetIsOwnedItem(SourceMaybeNull) || IsInExternalStorage(SourceMaybeNull)))
			? SourceMaybeNull
			: ResolveItemFromNetDropLocation(SourceFallbackLoc);
	if (!TargetResolved || !SourceResolved || TargetResolved == SourceResolved)
	{
		return false;
	}

	if (!BTZInventoryStackSplit::CanMergeStackItems(TargetResolved, SourceResolved))
	{
		return false;
	}

	int32 TargetStack = 0;
	int32 TargetMaxStack = 1;
	int32 SourceStack = 0;
	int32 SourceMaxStack = 1;
	BTZInventoryStackSplit::GetStackCounts(TargetResolved, TargetStack, TargetMaxStack);
	BTZInventoryStackSplit::GetStackCounts(SourceResolved, SourceStack, SourceMaxStack);

	UE_LOG(LogTemp, Warning, TEXT("AuthorityMergeAmmoStacks: Target=%s src=%s TargetPick=%s SourcePick=%s TargetStack=%d/%d SourceStack=%d/%d"),
		*TargetResolved->GetName(),
		*SourceResolved->GetName(),
		TargetResolved->AuthoritativePickupActorClass ? *TargetResolved->AuthoritativePickupActorClass->GetName() : TEXT("null"),
		SourceResolved->AuthoritativePickupActorClass ? *SourceResolved->AuthoritativePickupActorClass->GetName() : TEXT("null"),
		TargetStack,
		TargetMaxStack,
		SourceStack,
		SourceMaxStack);

	const int32 MaxStack = FMath::Max(1, TargetMaxStack);
	const int32 Sum = FMath::Max(0, TargetStack) + FMath::Max(0, SourceStack);
	const int32 NewTarget = FMath::Clamp(Sum, 0, MaxStack);
	const int32 Remainder = FMath::Max(0, Sum - MaxStack);

	BTZInventoryStackSplit::SetStackCount(TargetResolved, NewTarget);

	// If there is no remainder, consume the source stack (remove from inventory).
	// If remainder exists, keep the source stack in its original place and just set it to remainder.
	// (NetDropLocation does not carry cell coordinates, so we intentionally avoid relocating the remainder.)
	if (Remainder <= 0)
	{
		AContainerBase* PrevContainer = nullptr;
		const bool bRemovedFromExternal = InventoryStorageNet::RemoveFromContainerStorage(GetWorld(), SourceResolved, PrevContainer);
		if (!bRemovedFromExternal)
		{
			RemoveFromAnyStorage(SourceResolved);
			UnregisterInventoryItemFromReplication(SourceResolved);
		}
		SourceResolved->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_DoNotDirty);
		if (PrevContainer)
		{
			PrevContainer->ForceNetUpdate();
		}
	}
	else
	{
		BTZInventoryStackSplit::SetStackCount(SourceResolved, Remainder);
	}

	PushInventoryReplicationNow();
	// Listen-server / local UI: OnRep doesn't fire on authority, so refresh opened storage UI explicitly.
	RefreshOpenedEquipModStorageUIForAllLocalControllers(GetWorld());
	return true;
}

bool UInventoryComponent::AuthorityRemoveOwnedItemPermanently(UInventoryItemData* Item)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Item)
	{
		return false;
	}

	if (!NetIsOwnedItem(Item))
	{
		return false;
	}

	RemoveFromAnyStorage(Item);
	UnregisterInventoryItemFromReplication(Item);
	Item->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_DoNotDirty);
	return true;
}

bool UInventoryComponent::AuthorityPrepareStackSplit(
	UInventoryItemData* SourceMaybeNull,
	const FInventoryNetDropLocation& SourceFallbackLoc,
	int32 SplitAmount,
	UInventoryItemData*& OutSource,
	UInventoryItemData*& OutNewItem,
	int32& OutValidatedAmount)
{
	OutSource = nullptr;
	OutNewItem = nullptr;
	OutValidatedAmount = 0;

	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return false;
	}

	OutSource = (SourceMaybeNull && NetIsOwnedItem(SourceMaybeNull))
		? SourceMaybeNull
		: ResolveItemFromNetDropLocation(SourceFallbackLoc);
	if (!BTZInventoryStackSplit::CanSplitStackItem(OutSource))
	{
		return false;
	}

	int32 SourceStack = 0;
	int32 MaxStack = 1;
	BTZInventoryStackSplit::GetStackCounts(OutSource, SourceStack, MaxStack);

	OutValidatedAmount = FMath::Clamp(SplitAmount, 1, SourceStack - 1);
	if (OutValidatedAmount <= 0)
	{
		return false;
	}

	OutNewItem = BTZInventoryStackSplit::DuplicateStackItem(GetOwner(), OutSource, OutValidatedAmount);
	if (!OutNewItem)
	{
		return false;
	}

	BTZInventoryStackSplit::SetStackCount(OutSource, SourceStack - OutValidatedAmount);
	RegisterInventoryItemForReplication(OutNewItem);
	return true;
}

bool UInventoryComponent::AuthorityPrepareStackSplitFromResolved(
	UInventoryItemData* SourceResolved,
	int32 SplitAmount,
	UInventoryItemData*& OutNewItem,
	int32& OutValidatedAmount)
{
	OutNewItem = nullptr;
	OutValidatedAmount = 0;

	if (!GetOwner() || !GetOwner()->HasAuthority() || !SourceResolved)
	{
		return false;
	}

	if (!BTZInventoryStackSplit::CanSplitStackItem(SourceResolved))
	{
		return false;
	}

	int32 SourceStack = 0;
	int32 MaxStack = 1;
	BTZInventoryStackSplit::GetStackCounts(SourceResolved, SourceStack, MaxStack);

	OutValidatedAmount = FMath::Clamp(SplitAmount, 1, SourceStack - 1);
	if (OutValidatedAmount <= 0)
	{
		return false;
	}

	OutNewItem = BTZInventoryStackSplit::DuplicateStackItem(GetOwner(), SourceResolved, OutValidatedAmount);
	if (!OutNewItem)
	{
		return false;
	}

	BTZInventoryStackSplit::SetStackCount(SourceResolved, SourceStack - OutValidatedAmount);
	RegisterInventoryItemForReplication(OutNewItem);
	return true;
}

bool UInventoryComponent::AuthoritySplitStackAutoPlace(
	UInventoryItemData* SourceMaybeNull,
	const FInventoryNetDropLocation& SourceFallbackLoc,
	int32 SplitAmount)
{
	UInventoryItemData* Source = nullptr;
	UInventoryItemData* NewItem = nullptr;
	int32 Amount = 0;
	if (!AuthorityPrepareStackSplit(SourceMaybeNull, SourceFallbackLoc, SplitAmount, Source, NewItem, Amount))
	{
		return false;
	}

	int32 SourceStackAfter = 0;
	int32 MaxStack = 1;
	BTZInventoryStackSplit::GetStackCounts(Source, SourceStackAfter, MaxStack);
	const int32 SourceStackBefore = SourceStackAfter + Amount;

	if (!TryPickupItem(NewItem))
	{
		BTZInventoryStackSplit::SetStackCount(Source, SourceStackBefore);
		UnregisterInventoryItemFromReplication(NewItem);
		NewItem->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_DoNotDirty);
		return false;
	}

	PushInventoryReplicationNow();
	return true;
}

bool UInventoryComponent::AuthoritySplitAmmoStackToBackpackCell(
	UInventoryItemData* SourceMaybeNull,
	const FInventoryNetDropLocation& SourceFallbackLoc,
	int32 BackpackGridIdx,
	int32 CellX,
	int32 CellY,
	bool bRotated,
	int32 SplitAmount)
{
	UInventoryItemData* SourceResolved = nullptr;
	UInventoryItemData* NewItem = nullptr;
	int32 Amount = 0;
	if (!AuthorityPrepareStackSplit(SourceMaybeNull, SourceFallbackLoc, SplitAmount, SourceResolved, NewItem, Amount))
	{
		return false;
	}

	int32 SourceStackAfter = 0;
	int32 MaxStack = 1;
	BTZInventoryStackSplit::GetStackCounts(SourceResolved, SourceStackAfter, MaxStack);
	const int32 SourceStackBefore = SourceStackAfter + Amount;

	// Place new stack into backpack grid cell (fallback: find any free cell if requested is invalid/occupied).
	if (!TryApplyBackpackGridPlacement(NewItem, BackpackGridIdx, CellX, CellY, bRotated))
	{
		UEquippableItemData* EquippedBackpack = GetEquippedItem(Backpack);
		FIntPoint GridSize(0, 0);
		if (EquippedBackpack)
		{
			if (EquippedBackpack->AdditionalGrids.Num() > 0 && EquippedBackpack->AdditionalGrids.IsValidIndex(BackpackGridIdx))
			{
				const FIntPoint P = EquippedBackpack->AdditionalGrids[BackpackGridIdx];
				GridSize = FIntPoint(FMath::Max(1, P.X), FMath::Max(1, P.Y));
			}
			else
			{
				GridSize = FIntPoint(FMath::Max(1, EquippedBackpack->AdditionalGridSize.X), FMath::Max(1, EquippedBackpack->AdditionalGridSize.Y));
			}
		}
		bool bPlaced = false;
		for (int32 Y = 0; !bPlaced && Y < GridSize.Y; ++Y)
		{
			for (int32 X = 0; !bPlaced && X < GridSize.X; ++X)
			{
				if (TryApplyBackpackGridPlacement(NewItem, BackpackGridIdx, X, Y, bRotated))
				{
					bPlaced = true;
				}
			}
		}
		if (!bPlaced)
		{
			// Failed to place: revert source and unregister created item.
			BTZInventoryStackSplit::SetStackCount(SourceResolved, SourceStackBefore);
			UnregisterInventoryItemFromReplication(NewItem);
			NewItem->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_DoNotDirty);
			return false;
		}
	}

	PushInventoryReplicationNow();
	// Listen-server / local UI: OnRep doesn't fire on authority, so refresh opened storage UI explicitly.
	RefreshOpenedEquipModStorageUIForAllLocalControllers(GetWorld());
	return true;
}

bool UInventoryComponent::AuthoritySplitAmmoStackToPocketCell(
	UInventoryItemData* SourceMaybeNull,
	const FInventoryNetDropLocation& SourceFallbackLoc,
	int32 PocketIndex,
	int32 CellX,
	int32 CellY,
	bool bRotated,
	int32 SplitAmount)
{
	UInventoryItemData* SourceResolved = nullptr;
	UInventoryItemData* NewItem = nullptr;
	int32 Amount = 0;
	if (!AuthorityPrepareStackSplit(SourceMaybeNull, SourceFallbackLoc, SplitAmount, SourceResolved, NewItem, Amount))
	{
		return false;
	}

	int32 SourceStackAfter = 0;
	int32 MaxStack = 1;
	BTZInventoryStackSplit::GetStackCounts(SourceResolved, SourceStackAfter, MaxStack);
	const int32 SourceStackBefore = SourceStackAfter + Amount;

	if (!MoveItemToPocketAt(PocketIndex, CellX, CellY, bRotated, NewItem))
	{
		BTZInventoryStackSplit::SetStackCount(SourceResolved, SourceStackBefore);
		UnregisterInventoryItemFromReplication(NewItem);
		NewItem->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_DoNotDirty);
		return false;
	}

	PushInventoryReplicationNow();
	return true;
}

bool UInventoryComponent::AuthoritySplitAmmoStackToVestCell(
	UInventoryItemData* SourceMaybeNull,
	const FInventoryNetDropLocation& SourceFallbackLoc,
	int32 VestLocalIdx,
	int32 CellX,
	int32 CellY,
	bool bRotated,
	int32 SplitAmount)
{
	UInventoryItemData* SourceResolved = nullptr;
	UInventoryItemData* NewItem = nullptr;
	int32 Amount = 0;
	if (!AuthorityPrepareStackSplit(SourceMaybeNull, SourceFallbackLoc, SplitAmount, SourceResolved, NewItem, Amount))
	{
		return false;
	}

	int32 SourceStackAfter = 0;
	int32 MaxStack = 1;
	BTZInventoryStackSplit::GetStackCounts(SourceResolved, SourceStackAfter, MaxStack);
	const int32 SourceStackBefore = SourceStackAfter + Amount;

	if (!TryApplyVestGridPlacement(NewItem, VestLocalIdx, CellX, CellY, bRotated))
	{
		BTZInventoryStackSplit::SetStackCount(SourceResolved, SourceStackBefore);
		UnregisterInventoryItemFromReplication(NewItem);
		NewItem->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_DoNotDirty);
		return false;
	}

	PushInventoryReplicationNow();
	return true;
}

bool UInventoryComponent::AuthoritySplitAmmoStackToEquipModStorageCell(
	AActor* StorageContextActor,
	const FInventoryNetDropLocation& StorageOwnerFallbackLoc,
	int32 MiniGridIdx,
	int32 CellX,
	int32 CellY,
	bool bRotated,
	UInventoryItemData* SourceMaybeNull,
	const FInventoryNetDropLocation& SourceFallbackLoc,
	int32 SplitAmount)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return false;
	}

	auto IsInExternalStorage = [&](UInventoryItemData* Ptr) -> bool
	{
		if (!Ptr) return false;
		if (NetIsOwnedItem(Ptr)) return true;
		if (UWorld* W = GetWorld())
		{
			for (TActorIterator<AContainerBase> It(W); It; ++It)
			{
				AContainerBase* C = *It;
				if (!C) continue;
				if (UEquipModBaseItemData* SD = C->GetStorageData())
				{
					if (SD->PersistentStorage.Contains(Ptr)) return true;
				}
			}
			for (TActorIterator<AEquipmentBase> ItEq(W); ItEq; ++ItEq)
			{
				AEquipmentBase* EqActor = *ItEq;
				if (!EqActor) continue;
				if (UEquippableItemData* EqData = Cast<UEquippableItemData>(EqActor->ItemInstance))
				{
					if (EqData->PersistentStorage.Contains(Ptr)) return true;
				}
			}
			if (CorpseLootNet::IsItemInAnyCorpseInventory(W, Ptr))
			{
				return true;
			}
		}
		return false;
	};

	UInventoryItemData* SourceResolved =
		(SourceMaybeNull && (NetIsOwnedItem(SourceMaybeNull) || IsInExternalStorage(SourceMaybeNull)))
			? SourceMaybeNull
			: ResolveItemFromNetDropLocation(SourceFallbackLoc);

	UInventoryItemData* NewItem = nullptr;
	int32 Amount = 0;
	if (!AuthorityPrepareStackSplitFromResolved(SourceResolved, SplitAmount, NewItem, Amount))
	{
		return false;
	}

	int32 SourceStackAfter = 0;
	int32 MaxStack = 1;
	BTZInventoryStackSplit::GetStackCounts(SourceResolved, SourceStackAfter, MaxStack);
	const int32 SourceStackBefore = SourceStackAfter + Amount;

	bool bPlaced = AuthorityApplyEquipModStoragePlacement(
		StorageContextActor,
		StorageOwnerFallbackLoc,
		MiniGridIdx,
		CellX,
		CellY,
		bRotated,
		NewItem,
		FInventoryNetDropLocation());

	// Fallback: try other cells/grids if UI indices are out of sync.
	if (!bPlaced)
	{
		// Try to resolve storage owner for bounds iteration.
		UInventoryItemData* StorageOwnerData = nullptr;
		if (AContainerBase* ContainerActor = Cast<AContainerBase>(StorageContextActor)) { StorageOwnerData = ContainerActor->GetStorageData(); }
		else if (APickupBase* PickupActor = Cast<APickupBase>(StorageContextActor)) { StorageOwnerData = PickupActor->ItemInstance; }
		else if (AEquipmentBase* EquipActor = Cast<AEquipmentBase>(StorageContextActor)) { StorageOwnerData = EquipActor->ItemInstance; }
		else if (AEquipModBase* ModActor = Cast<AEquipModBase>(StorageContextActor)) { StorageOwnerData = ModActor->ItemInstance; }
		if (!StorageOwnerData)
		{
			StorageOwnerData = ResolveItemFromNetDropLocation(StorageOwnerFallbackLoc);
		}
		UInventoryItemData* StorageOwner = StorageOwnerData;
		const int32 MaxGrids = StorageOwner ? InventoryStorageNet::MaxMiniGrids(StorageOwner) : 0;
		for (int32 G = 0; !bPlaced && G < MaxGrids; ++G)
		{
			const FIntPoint Sz = InventoryStorageNet::MiniGridSize(StorageOwner, G);
			for (int32 Y = 0; !bPlaced && Y < Sz.Y; ++Y)
			{
				for (int32 X = 0; !bPlaced && X < Sz.X; ++X)
				{
					if (AuthorityApplyEquipModStoragePlacement(
						StorageContextActor,
						StorageOwnerFallbackLoc,
						G,
						X,
						Y,
						bRotated,
						NewItem,
						FInventoryNetDropLocation()))
					{
						bPlaced = true;
						break;
					}
				}
			}
		}
	}

	if (!bPlaced)
	{
		BTZInventoryStackSplit::SetStackCount(SourceResolved, SourceStackBefore);
		UnregisterInventoryItemFromReplication(NewItem);
		NewItem->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_DoNotDirty);
		return false;
	}

	PushInventoryReplicationNow();
	return true;
}

bool UInventoryComponent::AuthoritySplitAmmoStackToEquipModStorageCell_ByIndex(
	AActor* StorageContextActor,
	const FInventoryNetDropLocation& StorageOwnerFallbackLoc,
	int32 SourceIndexInStorageOwner,
	int32 MiniGridIdx,
	int32 CellX,
	int32 CellY,
	bool bRotated,
	int32 SplitAmount)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return false;
	}

	// Resolve storage owner (container/equipment/mod storage data) without needing source UObject pointer from client.
	UInventoryItemData* StorageOwnerData = nullptr;
	if (AContainerBase* ContainerActor = Cast<AContainerBase>(StorageContextActor)) { StorageOwnerData = ContainerActor->GetStorageData(); }
	else if (APickupBase* PickupActor = Cast<APickupBase>(StorageContextActor)) { StorageOwnerData = PickupActor->ItemInstance; }
	else if (AEquipmentBase* EquipActor = Cast<AEquipmentBase>(StorageContextActor)) { StorageOwnerData = EquipActor->ItemInstance; }
	else if (AEquipModBase* ModActor = Cast<AEquipModBase>(StorageContextActor)) { StorageOwnerData = ModActor->ItemInstance; }
	if (!StorageOwnerData)
	{
		StorageOwnerData = ResolveItemFromNetDropLocation(StorageOwnerFallbackLoc);
	}

	// IMPORTANT: client UI for external storages may be built from RepPersistentStorageRows before PersistentStorage is valid,
	// so SourceIndexInStorageOwner can refer to either PersistentStorage or RepPersistentStorageRows ordering.
	UInventoryItemData* SourceResolved = ResolveStorageOwnerItemAtIndex(StorageOwnerData, SourceIndexInStorageOwner);

	UInventoryItemData* NewItem = nullptr;
	int32 Amount = 0;
	if (!AuthorityPrepareStackSplitFromResolved(SourceResolved, SplitAmount, NewItem, Amount))
	{
		return false;
	}

	int32 SourceStackAfter = 0;
	int32 MaxStack = 1;
	BTZInventoryStackSplit::GetStackCounts(SourceResolved, SourceStackAfter, MaxStack);
	const int32 SourceStackBefore = SourceStackAfter + Amount;

	bool bPlaced = AuthorityApplyEquipModStoragePlacement(
		StorageContextActor,
		StorageOwnerFallbackLoc,
		MiniGridIdx,
		CellX,
		CellY,
		bRotated,
		NewItem,
		FInventoryNetDropLocation());

	// Fallback: if drop cell is occupied (often by the source stack itself) or indices are out of sync,
	// try to find the first available free cell in any mini-grid (try both rotations).
	if (!bPlaced)
	{
		UInventoryItemData* StorageOwner = StorageOwnerData;
		const int32 MaxGrids = StorageOwner ? InventoryStorageNet::MaxMiniGrids(StorageOwner) : 0;
		for (int32 TryRot = 0; !bPlaced && TryRot < 2; ++TryRot)
		{
			const bool bTryRotated = (TryRot == 0) ? bRotated : !bRotated;
			for (int32 G = 0; !bPlaced && G < MaxGrids; ++G)
			{
				const FIntPoint Sz = InventoryStorageNet::MiniGridSize(StorageOwner, G);
				for (int32 Y = 0; !bPlaced && Y < Sz.Y; ++Y)
				{
					for (int32 X = 0; !bPlaced && X < Sz.X; ++X)
					{
						if (AuthorityApplyEquipModStoragePlacement(
							StorageContextActor,
							StorageOwnerFallbackLoc,
							G,
							X,
							Y,
							bTryRotated,
							NewItem,
							FInventoryNetDropLocation()))
						{
							bPlaced = true;
							break;
						}
					}
				}
			}
		}
	}

	if (!bPlaced)
	{
		BTZInventoryStackSplit::SetStackCount(SourceResolved, SourceStackBefore);
		UnregisterInventoryItemFromReplication(NewItem);
		NewItem->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_DoNotDirty);
		return false;
	}

	if (AContainerBase* C = Cast<AContainerBase>(StorageContextActor))
	{
		C->ForceNetUpdate();
	}
	PushInventoryReplicationNow();
	// Listen-server / local UI: OnRep doesn't fire on authority, so refresh opened storage UI explicitly.
	RefreshOpenedEquipModStorageUIForAllLocalControllers(GetWorld());
	return true;
}

void UInventoryComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		FlushInventoryReplication();
	}
}

bool UInventoryComponent::AddToBackpack(UInventoryItemData* Item)
{
	if (!Item) return false;

	RegisterInventoryItemForReplication(Item);

	// Спец-случай: разгрузочный жилет, когда на бронежилете уже стоят моды.
	// В этом случае, если TryPickupItem вернул false (нет рюкзака или места в нём),
	// мы НЕ должны "тихо" класть жилет в BackpackItems (иначе пикап исчезает).
	if (UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
	{
		if (Eq->EquipmentSlot == Vest)
		{
			if (UEquippableItemData* EquippedArmor = GetEquippedItem(Armor))
			{
				if (EquippedArmor->InstalledMods.Num() > 0)
				{
					// Если есть рюкзак и место, TryPickupItem уже положит жилет в его хранилище.
					// Сюда попадаем только когда TryPickupItem не смог — значит, подбирать нельзя.
					return false;
				}
			}
		}
	}

	BackpackItems.Add(Item);
	return true;
}

UInventoryItemData* UInventoryComponent::RemoveLastFromBackpack()
{
	if (BackpackItems.Num() == 0) return nullptr;
	UInventoryItemData* Item = BackpackItems.Last();
	BackpackItems.RemoveAt(BackpackItems.Num() - 1);
	return Item;
}

bool UInventoryComponent::RemoveSpecificFromBackpack(UInventoryItemData* Item)
{
    if (!Item) return false;
    const int32 Index = BackpackItems.Find(Item);
    if (Index == INDEX_NONE) return false;
    
    // Очищаем сохраненную позицию при удалении
    ItemPositions.Remove(Item);
    
    BackpackItems.RemoveAt(Index);
    return true;
}

bool UInventoryComponent::EquipItemFromInventory(UEquippableItemData* Item)
{
	if (!Item) 
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("❌ EquipItemFromInventory: Item is null"));
		return false;
	}

	// Пистолет — только кобура (до проверки занятости слота и логов).
	if (UPistolBaseItemData* Pistol = Cast<UPistolBaseItemData>(Item))
	{
		if ((EEquipmentSlotType)Pistol->EquipmentSlot != Holster)
		{
			Pistol->EquipmentSlot = Holster;
			AWeaponBase::ApplyWeaponSlotToEquippableData(Pistol, Holster);
		}
	}

	// Дополнительная диагностика предмета
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Cyan, 
			FString::Printf(TEXT("🔍 Equipping item: %s, Slot: %d, EquippedMesh: %s"), 
				*Item->DisplayName.ToString(), 
				(int32)Item->EquipmentSlot,
				Item->EquippedMesh ? TEXT("SET") : TEXT("NULL")));
	}

	// Проверяем, есть ли предмет в инвентаре
	if (!BackpackItems.Contains(Item))
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow, 
				FString::Printf(TEXT("⚠️ Предмет '%s' не найден в инвентаре (размер инвентаря: %d)"), 
					*Item->DisplayName.ToString(), BackpackItems.Num()));
		}
		return false;
	}

	// Если пытаемся экипировать разгрузку (Vest), а на броне уже стоят моды — запрещаем.
	if (Item->EquipmentSlot == Vest)
	{
		if (UEquippableItemData* EquippedArmor = GetEquippedItem(Armor))
		{
			if (EquippedArmor->InstalledMods.Num() > 0)
			{
				if (GEngine)
				{
					GEngine->AddOnScreenDebugMessage(
						-1, 3.0f, FColor::Red,
						TEXT("❌ Нельзя экипировать разгрузку, пока на бронежилете установлены моды"));
				}
				return false;
			}
		}
	}

	// Аналогично: если уже надет разгрузочный жилет, нельзя надеть бронежилет с установленными модами.
	if (Item->EquipmentSlot == Armor && Item->InstalledMods.Num() > 0)
	{
		if (UEquippableItemData* EquippedVest = GetEquippedItem(Vest))
		{
			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(
					-1, 3.0f, FColor::Red,
					TEXT("❌ Нельзя экипировать бронежилет с модами, пока надета разгрузка"));
			}
			return false;
		}
	}

	// Получаем компонент экипировки
	ACharacter* Owner = Cast<ACharacter>(GetOwner());
	if (!Owner) 
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("❌ EquipItemFromInventory: Owner is not ACharacter"));
		return false;
	}

	UEquipmentComponent* EquipComp = Owner->FindComponentByClass<UEquipmentComponent>();
	if (!EquipComp)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("❌ EquipItemFromInventory: EquipmentComponent not found!"));
		return false;
	}

	// Проверяем, не занят ли уже слот
	if (EquipmentSlots.Contains(Item->EquipmentSlot))
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow, 
				FString::Printf(TEXT("⚠️ Slot %d is already occupied by another item"), (int32)Item->EquipmentSlot));
		}
		return false;
	}

    // Если это рюкзак или жилет и в ItemData уже есть PersistenStorage (например, после повторного подбора), 
    // и в оперативном EquipmentStorage пусто — восстановим его перед экипировкой
    if (Item->EquipmentSlot == Backpack || Item->EquipmentSlot == Vest || Item->EquipmentSlot == Belt)
    {
        TArray<TObjectPtr<UInventoryItemData>>& StorageItems = EquipmentStorage.FindOrAdd(Item);
        if (StorageItems.Num() == 0 && Item->PersistentStorage.Num() > 0)
        {
            StorageItems = Item->PersistentStorage;
            // Восстановим и сохранённые позиции ячеек
            if (Item->PersistentCellByItem.Num() > 0)
            {
                for (auto& Kvp : Item->PersistentCellByItem)
                {
                    Item->StoredCellByItem.Add(Kvp.Key, Kvp.Value);
                }
            }
            // Восстановим и индекс мини‑грида (для жилетов с несколькими гридами)
            if (Item->PersistentGridByItem.Num() > 0)
            {
                for (auto& Kvp : Item->PersistentGridByItem)
                {
                    Item->StoredGridByItem.Add(Kvp.Key, Kvp.Value);
                }
            }
            // Восстановим повороты
            for (auto& RotKvp : Item->PersistentRotByItem)
            {
                Item->StoredRotByItem.Add(RotKvp.Key, RotKvp.Value);
            }
        }
    }

    // Экипируем предмет
	if (EquipComp->EquipItem(Item))
	{
		// Сохраняем позицию предмета перед удалением
		int32 ItemIndex = BackpackItems.Find(Item);
		if (ItemIndex != INDEX_NONE)
		{
			ItemPositions.Add(Item, ItemIndex);
			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Cyan, 
					FString::Printf(TEXT("🔍 Saved position %d for item '%s'"), ItemIndex, *Item->DisplayName.ToString()));
			}
		}
		else
		{
			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, 
					FString::Printf(TEXT("❌ Failed to find item '%s' in backpack for position saving"), *Item->DisplayName.ToString()));
			}
		}
		
		// Удаляем из инвентаря и добавляем в слот
		RemoveSpecificFromBackpack(Item);
		EquipmentSlots.Add(Item->EquipmentSlot, Item);
		
		// Проверяем, что предмет действительно экипирован
		UEquippableItemData* EquippedItem = EquipComp->GetEquippedItem(Item->EquipmentSlot);
		if (EquippedItem == Item)
		{
			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green, 
					FString::Printf(TEXT("✅ Successfully equipped: %s to slot %d (Total slots: %d)"), 
						*Item->DisplayName.ToString(), (int32)Item->EquipmentSlot, EquipmentSlots.Num()));
			}
			PushInventoryReplicationNow();
			return true;
		}
		else
		{
			// Если экипировка не удалась, возвращаем предмет в инвентарь
			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, 
					TEXT("❌ EquipmentComponent failed to equip item, reverting changes"));
			}
			EquipmentSlots.Remove(Item->EquipmentSlot);
			AddToBackpack(Item);
			return false;
		}
	}
	else
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, 
				FString::Printf(TEXT("❌ Failed to equip: %s"), *Item->DisplayName.ToString()));
		}
	}

	return false;
}

bool UInventoryComponent::UnequipItemToInventory(EEquipmentSlotType SlotType, bool bDropToWorld)
{
	if (AActor* OwnerAct = GetOwner())
	{
		if (!OwnerAct->HasAuthority())
		{
			if (APawn* P = Cast<APawn>(OwnerAct))
			{
				if (ABTZPlayerController* PC = Cast<ABTZPlayerController>(P->GetController()))
				{
					PC->Server_UnequipSlotToWorld(SlotType, bDropToWorld);
					return true;
				}
			}
			return false;
		}
	}

	// Проверяем, занят ли слот
	UEquippableItemData** ItemPtr = EquipmentSlots.Find(SlotType);
	if (!ItemPtr || !(*ItemPtr))
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow, 
				TEXT("⚠️ Слот пуст"));
		}
		return false;
	}

	UEquippableItemData* Item = *ItemPtr;

	// Получаем компонент экипировки
	ACharacter* Owner = Cast<ACharacter>(GetOwner());
	if (!Owner) return false;

	UEquipmentComponent* EquipComp = Owner->FindComponentByClass<UEquipmentComponent>();
	if (!EquipComp)
	{
		UE_LOG(LogTemp, Error, TEXT("InventoryComponent: EquipmentComponent not found!"));
		return false;
	}

    // BackpackBase: при снятии из слота через контекстное меню (bDropToWorld=false) предмет должен вываливаться в мир.
    // Иначе он "исчезает", т.к. положить рюкзак в инвентарь/хранилища обычно некуда по текущим правилам.
	// ВАЖНО: для трупа это правило ломает лут (перенос в инвентарь игрока): создаётся дубликат в мире.
	const bool bOwnerIsDeadCorpse = (Cast<ABTZBaseCharacter>(GetOwner()) && Cast<ABTZBaseCharacter>(GetOwner())->IsDead());
    if (SlotType == Backpack && !bDropToWorld && !bOwnerIsDeadCorpse)
    {
        bDropToWorld = true;
    }

    // Перед снятием: если это рюкзак или жилет, и мы выбрасываем в мир — переносим содержимое в PersistentStorage
    if ((SlotType == Backpack || SlotType == Vest || SlotType == Belt) && bDropToWorld)
    {
        if (UEquippableItemData* EquipItem = Item)
        {
            // Прокопируем текущее EquipmentStorage в PersistentStorage
            if (TArray<TObjectPtr<UInventoryItemData>>* StorageItems = EquipmentStorage.Find(EquipItem))
            {
                EquipItem->PersistentStorage = *StorageItems;

                // Полная пересборка Persistent* placement-данных:
                EquipItem->PersistentCellByItem.Empty();
                EquipItem->PersistentRotByItem.Empty();
                EquipItem->PersistentGridByItem.Empty();
                EquipItem->RepPersistentStorageRows.Empty();

                // Копируем позиции ячеек/гридов из runtime-структуры в персистентную карту,
                // и параллельно заполняем реплицируемую плоскую структуру RepPersistentStorageRows.
                for (const TObjectPtr<UInventoryItemData>& It : *StorageItems)
                {
                    if (!It)
                    {
                        continue;
                    }

                    const FIntPoint Cell =
                        (EquipItem->StoredCellByItem.Contains(It) ? EquipItem->StoredCellByItem[It] : FIntPoint(0, 0));

                    const bool bRot =
                        (EquipItem->StoredRotByItem.Contains(It) ? EquipItem->StoredRotByItem[It] : false);

                    const int32 GridIdx =
                        (EquipItem->StoredGridByItem.Contains(It) ? EquipItem->StoredGridByItem[It] :
                            (EquipItem->PersistentGridByItem.Contains(It) ? EquipItem->PersistentGridByItem[It] : 0));

                    EquipItem->PersistentCellByItem.Add(It, Cell);
                    EquipItem->PersistentRotByItem.Add(It, bRot);
                    EquipItem->PersistentGridByItem.Add(It, GridIdx);

                    FRepPersistentStorageRow Row;
                    Row.Item = It;
                    Row.GridIdx = GridIdx;
                    Row.CellX = Cell.X;
                    Row.CellY = Cell.Y;
                    Row.bRot = bRot;
                    EquipItem->RepPersistentStorageRows.Add(Row);
                }
            }
        }
    }

    // Если снимаем жилет и рюкзак не экипирован, то всегда выбрасываем в мир
    if (SlotType == Vest && !bDropToWorld)
    {
        if (GetEquippedItem(Backpack) == nullptr)
        {
            bDropToWorld = true;
        }
    }

    // Если снимаем жилет "в инвентарь" (контекстное меню): пытаемся поместить в хранилище надетого рюкзака.
    // Если рюкзака нет / места нет / есть наложение — выбрасываем в мир.
    bool bVestPlaceInBackpack = false;
    int32 VestGridIdx = 0;
    int32 VestCellX = 0;
    int32 VestCellY = 0;
    bool bVestRot = false;
    if (SlotType == Vest && !bDropToWorld)
    {
        if (UEquippableItemData* EquippedBackpack = GetEquippedItem(Backpack))
        {
            if (EquippedBackpack->bHasAdditionalStorage)
            {
                auto GetGridSizes = [](const UEquippableItemData* Equip) -> TArray<FIntPoint>
                {
                    if (!Equip) return {};
                    if (Equip->AdditionalGrids.Num() > 0) return Equip->AdditionalGrids;
                    return { FIntPoint(FMath::Max(1, Equip->AdditionalGridSize.X), FMath::Max(1, Equip->AdditionalGridSize.Y)) };
                };
                auto GetItemGridIdx = [](const UEquippableItemData* Equip, const UInventoryItemData* It) -> int32
                {
                    if (!Equip || !It) return 0;
                    if (const int32* G = Equip->PersistentGridByItem.Find(It)) return *G;
                    if (const int32* G2 = Equip->StoredGridByItem.Find(It)) return *G2;
                    return 0;
                };
                auto IsRectFree = [&](const UEquippableItemData* Equip, int32 InGridIdx, int32 StartX, int32 StartY, int32 SX, int32 SY, const UInventoryItemData* Ignored) -> bool
                {
                    if (!Equip) return false;
                    const TArray<FIntPoint> Grids = GetGridSizes(Equip);
                    if (!Grids.IsValidIndex(InGridIdx)) return false;
                    const FIntPoint GS(FMath::Max(1, Grids[InGridIdx].X), FMath::Max(1, Grids[InGridIdx].Y));
                    if (StartX < 0 || StartY < 0) return false;
                    if (StartX + SX > GS.X || StartY + SY > GS.Y) return false;
                    for (const TPair<TObjectPtr<UInventoryItemData>, FIntPoint>& Pair : Equip->StoredCellByItem)
                    {
                        UInventoryItemData* Other = Pair.Key;
                        if (!Other || Other == Ignored) continue;
                        if (GetItemGridIdx(Equip, Other) != InGridIdx) continue;
                        const FIntPoint OtherCell = Pair.Value;
                        const bool bOtherRot = Equip->PersistentRotByItem.Contains(Other) ? Equip->PersistentRotByItem[Other] : (Equip->StoredRotByItem.Contains(Other) ? Equip->StoredRotByItem[Other] : false);
                        const int32 OtherSX = bOtherRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
                        const int32 OtherSY = bOtherRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);
                        const bool overlapX = !(StartX + SX <= OtherCell.X || OtherCell.X + OtherSX <= StartX);
                        const bool overlapY = !(StartY + SY <= OtherCell.Y || OtherCell.Y + OtherSY <= StartY);
                        if (overlapX && overlapY) return false;
                    }
                    return true;
                };
                auto FindPlacement = [&](UEquippableItemData* Equip, const UInventoryItemData* It, int32& OutGridIdx, int32& OutX, int32& OutY, bool& bOutRot) -> bool
                {
                    if (!Equip || !It) return false;
                    const TArray<FIntPoint> Grids = GetGridSizes(Equip);
                    for (int32 g = 0; g < Grids.Num(); ++g)
                    {
                        const int32 GX = FMath::Max(1, Grids[g].X);
                        const int32 GY = FMath::Max(1, Grids[g].Y);
                        for (int32 y = 0; y < GY; ++y)
                        {
                            for (int32 x = 0; x < GX; ++x)
                            {
                                int32 SX = FMath::Max(1, It->SizeInCellsX);
                                int32 SY = FMath::Max(1, It->SizeInCellsY);
                                if (IsRectFree(Equip, g, x, y, SX, SY, It))
                                {
                                    OutGridIdx = g; OutX = x; OutY = y; bOutRot = false; return true;
                                }
                                if (It->bRotatable)
                                {
                                    SX = FMath::Max(1, It->SizeInCellsY);
                                    SY = FMath::Max(1, It->SizeInCellsX);
                                    if (IsRectFree(Equip, g, x, y, SX, SY, It))
                                    {
                                        OutGridIdx = g; OutX = x; OutY = y; bOutRot = true; return true;
                                    }
                                }
                            }
                        }
                    }
                    return false;
                };

                if (FindPlacement(EquippedBackpack, Item, VestGridIdx, VestCellX, VestCellY, bVestRot))
                {
                    bVestPlaceInBackpack = true;
                }
                else
                {
                    bDropToWorld = true;
                }
            }
            else
            {
                bDropToWorld = true;
            }
        }
        else
        {
            bDropToWorld = true;
        }
    }

    // Если снимаем бронежилет и рюкзак не экипирован — выбрасываем в мир.
    // ВАЖНО: UI не отображает BackpackItems (SyncBackpack заглушка), поэтому "в инвентарь" для Armor = в хранилище надетого рюкзака.
    // Если рюкзака нет или в нём нет места — дроп в мир.
    bool bArmorPlaceInBackpack = false;
    int32 ArmorGridIdx = 0;
    int32 ArmorCellX = 0;
    int32 ArmorCellY = 0;
    bool bArmorRot = false;
    if (SlotType == Armor && !bDropToWorld)
    {
        if (UEquippableItemData* EquippedBackpack = GetEquippedItem(Backpack))
        {
            auto GetGridSizes = [](const UEquippableItemData* Equip) -> TArray<FIntPoint>
            {
                if (!Equip) return {};
                if (Equip->AdditionalGrids.Num() > 0) return Equip->AdditionalGrids;
                return { FIntPoint(FMath::Max(1, Equip->AdditionalGridSize.X), FMath::Max(1, Equip->AdditionalGridSize.Y)) };
            };
            auto GetItemGridIdx = [](const UEquippableItemData* Equip, const UInventoryItemData* It) -> int32
            {
                if (!Equip || !It) return 0;
                if (const int32* G = Equip->PersistentGridByItem.Find(It)) return *G;
                if (const int32* G2 = Equip->StoredGridByItem.Find(It)) return *G2;
                return 0;
            };
            auto IsRectFree = [&](const UEquippableItemData* Equip, int32 InGridIdx, int32 StartX, int32 StartY, int32 SX, int32 SY, const UInventoryItemData* Ignored) -> bool
            {
                if (!Equip) return false;
                const TArray<FIntPoint> Grids = GetGridSizes(Equip);
                if (!Grids.IsValidIndex(InGridIdx)) return false;
                const FIntPoint GS(FMath::Max(1, Grids[InGridIdx].X), FMath::Max(1, Grids[InGridIdx].Y));
                if (StartX < 0 || StartY < 0) return false;
                if (StartX + SX > GS.X || StartY + SY > GS.Y) return false;
                for (const TPair<TObjectPtr<UInventoryItemData>, FIntPoint>& Pair : Equip->StoredCellByItem)
                {
                    UInventoryItemData* Other = Pair.Key;
                    if (!Other || Other == Ignored) continue;
                    if (GetItemGridIdx(Equip, Other) != InGridIdx) continue;
                    const FIntPoint OtherCell = Pair.Value;
                    const bool bOtherRot = Equip->PersistentRotByItem.Contains(Other) ? Equip->PersistentRotByItem[Other] : (Equip->StoredRotByItem.Contains(Other) ? Equip->StoredRotByItem[Other] : false);
                    const int32 OtherSX = bOtherRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
                    const int32 OtherSY = bOtherRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);
                    const bool overlapX = !(StartX + SX <= OtherCell.X || OtherCell.X + OtherSX <= StartX);
                    const bool overlapY = !(StartY + SY <= OtherCell.Y || OtherCell.Y + OtherSY <= StartY);
                    if (overlapX && overlapY) return false;
                }
                return true;
            };
            auto FindPlacement = [&](UEquippableItemData* Equip, const UInventoryItemData* It, int32& OutGridIdx, int32& OutX, int32& OutY, bool& bOutRot) -> bool
            {
                if (!Equip || !It) return false;
                const TArray<FIntPoint> Grids = GetGridSizes(Equip);
                for (int32 g = 0; g < Grids.Num(); ++g)
                {
                    const int32 GX = FMath::Max(1, Grids[g].X);
                    const int32 GY = FMath::Max(1, Grids[g].Y);
                    for (int32 y = 0; y < GY; ++y)
                    {
                        for (int32 x = 0; x < GX; ++x)
                        {
                            int32 SX = FMath::Max(1, It->SizeInCellsX);
                            int32 SY = FMath::Max(1, It->SizeInCellsY);
                            if (IsRectFree(Equip, g, x, y, SX, SY, It))
                            {
                                OutGridIdx = g; OutX = x; OutY = y; bOutRot = false; return true;
                            }
                            SX = FMath::Max(1, It->SizeInCellsY);
                            SY = FMath::Max(1, It->SizeInCellsX);
                            if (IsRectFree(Equip, g, x, y, SX, SY, It))
                            {
                                OutGridIdx = g; OutX = x; OutY = y; bOutRot = true; return true;
                            }
                        }
                    }
                }
                return false;
            };

            if (EquippedBackpack->bHasAdditionalStorage && FindPlacement(EquippedBackpack, Item, ArmorGridIdx, ArmorCellX, ArmorCellY, bArmorRot))
            {
                bArmorPlaceInBackpack = true;
            }
            else
            {
                bDropToWorld = true;
            }
        }
        else
        {
            bDropToWorld = true;
        }
    }

    // Если снимаем шлем: пытаемся положить в хранилища по приоритету:
    // 1) рюкзак (если надет и есть место)
    // 2) разгрузочный жилет (если надет и есть место)
    // 3) карманы 1x1
    // иначе — выбрасываем в мир.
    enum class EHelmetUnequipTarget : uint8 { None, Backpack, Vest, Pocket };
    EHelmetUnequipTarget HelmetTarget = EHelmetUnequipTarget::None;
    int32 HelmetBackpackGridIdx = 0;
    int32 HelmetCellX = 0;
    int32 HelmetCellY = 0;
    bool bHelmetRot = false;
    int32 HelmetVestGridIdx = INDEX_NONE;
    FIntPoint HelmetVestLocalCell(0, 0);
    int32 HelmetPocketIndex = 0;

    if (SlotType == Helmet && !bDropToWorld)
    {
        // === 1) Backpack storage ===
        if (UEquippableItemData* EquippedBackpack = GetEquippedItem(Backpack))
        {
            if (EquippedBackpack->bHasAdditionalStorage)
            {
                auto GetGridSizes = [](const UEquippableItemData* Equip) -> TArray<FIntPoint>
                {
                    if (!Equip) return {};
                    if (Equip->AdditionalGrids.Num() > 0) return Equip->AdditionalGrids;
                    return { FIntPoint(FMath::Max(1, Equip->AdditionalGridSize.X), FMath::Max(1, Equip->AdditionalGridSize.Y)) };
                };
                auto GetItemGridIdx = [](const UEquippableItemData* Equip, const UInventoryItemData* It) -> int32
                {
                    if (!Equip || !It) return 0;
                    if (const int32* G = Equip->PersistentGridByItem.Find(It)) return *G;
                    if (const int32* G2 = Equip->StoredGridByItem.Find(It)) return *G2;
                    return 0;
                };
                auto IsRectFree = [&](const UEquippableItemData* Equip, int32 InGridIdx, int32 StartX, int32 StartY, int32 SX, int32 SY, const UInventoryItemData* Ignored) -> bool
                {
                    if (!Equip) return false;
                    const TArray<FIntPoint> Grids = GetGridSizes(Equip);
                    if (!Grids.IsValidIndex(InGridIdx)) return false;
                    const FIntPoint GS(FMath::Max(1, Grids[InGridIdx].X), FMath::Max(1, Grids[InGridIdx].Y));
                    if (StartX < 0 || StartY < 0) return false;
                    if (StartX + SX > GS.X || StartY + SY > GS.Y) return false;
                    for (const TPair<TObjectPtr<UInventoryItemData>, FIntPoint>& Pair : Equip->StoredCellByItem)
                    {
                        UInventoryItemData* Other = Pair.Key;
                        if (!Other || Other == Ignored) continue;
                        if (GetItemGridIdx(Equip, Other) != InGridIdx) continue;
                        const FIntPoint OtherCell = Pair.Value;
                        const bool bOtherRot = Equip->PersistentRotByItem.Contains(Other) ? Equip->PersistentRotByItem[Other] : (Equip->StoredRotByItem.Contains(Other) ? Equip->StoredRotByItem[Other] : false);
                        const int32 OtherSX = bOtherRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
                        const int32 OtherSY = bOtherRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);
                        const bool overlapX = !(StartX + SX <= OtherCell.X || OtherCell.X + OtherSX <= StartX);
                        const bool overlapY = !(StartY + SY <= OtherCell.Y || OtherCell.Y + OtherSY <= StartY);
                        if (overlapX && overlapY) return false;
                    }
                    return true;
                };
                auto FindPlacement = [&](UEquippableItemData* Equip, const UInventoryItemData* It, int32& OutGridIdx, int32& OutX, int32& OutY, bool& bOutRot) -> bool
                {
                    if (!Equip || !It) return false;
                    const TArray<FIntPoint> Grids = GetGridSizes(Equip);
                    for (int32 g = 0; g < Grids.Num(); ++g)
                    {
                        const int32 GX = FMath::Max(1, Grids[g].X);
                        const int32 GY = FMath::Max(1, Grids[g].Y);
                        for (int32 y = 0; y < GY; ++y)
                        {
                            for (int32 x = 0; x < GX; ++x)
                            {
                                int32 SX = FMath::Max(1, It->SizeInCellsX);
                                int32 SY = FMath::Max(1, It->SizeInCellsY);
                                if (IsRectFree(Equip, g, x, y, SX, SY, It))
                                {
                                    OutGridIdx = g; OutX = x; OutY = y; bOutRot = false; return true;
                                }
                                SX = FMath::Max(1, It->SizeInCellsY);
                                SY = FMath::Max(1, It->SizeInCellsX);
                                if (IsRectFree(Equip, g, x, y, SX, SY, It))
                                {
                                    OutGridIdx = g; OutX = x; OutY = y; bOutRot = true; return true;
                                }
                            }
                        }
                    }
                    return false;
                };

                if (FindPlacement(EquippedBackpack, Item, HelmetBackpackGridIdx, HelmetCellX, HelmetCellY, bHelmetRot))
                {
                    HelmetTarget = EHelmetUnequipTarget::Backpack;
                }
            }
        }

        // === 2) Vest storage (6 mini-grids) ===
        if (HelmetTarget == EHelmetUnequipTarget::None)
        {
            if (UEquippableItemData* EquippedVest = GetEquippedItem(Vest))
            {
                if (EquippedVest->bHasAdditionalStorage)
                {
                    auto GetVestPlacement = [&](const UEquippableItemData* VestData, const UInventoryItemData* It, int32& OutGridIdx, FIntPoint& OutLocalCell) -> bool
                    {
                        if (!VestData || !It) return false;
                        const int32* GridPtr = VestData->PersistentGridByItem.Find(It);
                        if (!GridPtr) GridPtr = VestData->StoredGridByItem.Find(It);
                        const FIntPoint* CellPtr = VestData->PersistentCellByItem.Find(It);
                        if (!CellPtr) CellPtr = VestData->StoredCellByItem.Find(It);
                        if (!CellPtr && !GridPtr) return false;
                        if (GridPtr)
                        {
                            OutGridIdx = *GridPtr;
                            OutLocalCell = CellPtr ? *CellPtr : FIntPoint(0,0);
                            return true;
                        }
                        // миграция старого формата: StoredCellByItem = global (X=grid, Y=row)
                        OutGridIdx = CellPtr->X;
                        OutLocalCell = FIntPoint(0, CellPtr->Y);
                        return true;
                    };
                    auto GetVestRotation = [&](const UEquippableItemData* VestData, const UInventoryItemData* It, bool& bOutRot) -> bool
                    {
                        bOutRot = false;
                        if (!VestData || !It) return false;
                        if (const bool* R = VestData->PersistentRotByItem.Find(It)) { bOutRot = *R; return true; }
                        if (const bool* R2 = VestData->StoredRotByItem.Find(It)) { bOutRot = *R2; return true; }
                        return false;
                    };
                    auto VestMiniGridSizeByIndex = [](int32 GridIdx) -> FIntPoint
                    {
                        if (GridIdx == 2 || GridIdx == 3) return FIntPoint(1, 2);
                        return FIntPoint(1, 1);
                    };
                    auto IsAreaFreeInVestMiniGrid = [&](const UEquippableItemData* VestData, int32 GridIdx, int32 StartX, int32 StartY, int32 SX, int32 SY, const UInventoryItemData* Ignored) -> bool
                    {
                        if (!VestData) return false;
                        if (GridIdx < 0 || GridIdx > 5) return false;
                        const FIntPoint GS = VestMiniGridSizeByIndex(GridIdx);
                        if (StartX < 0 || StartY < 0) return false;
                        if (StartX + SX > GS.X || StartY + SY > GS.Y) return false;

                        for (const TPair<TObjectPtr<UInventoryItemData>, FIntPoint>& Pair : VestData->StoredCellByItem)
                        {
                            UInventoryItemData* Other = Pair.Key;
                            if (!Other || Other == Ignored) continue;
                            int32 OtherGrid = INDEX_NONE;
                            FIntPoint OtherCell(0,0);
                            if (!GetVestPlacement(VestData, Other, OtherGrid, OtherCell)) continue;
                            if (OtherGrid != GridIdx) continue;
                            bool bOtherRot = false;
                            GetVestRotation(VestData, Other, bOtherRot);
                            const int32 OtherSX = bOtherRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
                            const int32 OtherSY = bOtherRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);
                            const bool overlapX = !(StartX + SX <= OtherCell.X || OtherCell.X + OtherSX <= StartX);
                            const bool overlapY = !(StartY + SY <= OtherCell.Y || OtherCell.Y + OtherSY <= StartY);
                            if (overlapX && overlapY) return false;
                        }
                        return true;
                    };

                    // Перебираем мини-гриды 0..5, кладём только предметы с шириной 1 (после возможного поворота)
                    const int32 BaseW = FMath::Max(1, Item->SizeInCellsX);
                    const int32 BaseH = FMath::Max(1, Item->SizeInCellsY);
                    for (int32 grid = 0; grid < 6; ++grid)
                    {
                        const FIntPoint GS = VestMiniGridSizeByIndex(grid);
                        struct { int32 W; int32 H; bool bRot; } Candidates[2] = {
                            { BaseW, BaseH, false },
                            { BaseH, BaseW, true }
                        };
                        for (const auto& C : Candidates)
                        {
                            if (C.W != 1) continue;
                            if (C.H > GS.Y) continue;
                            const int32 startYMax = GS.Y - C.H;
                            for (int32 y = 0; y <= startYMax; ++y)
                            {
                                if (IsAreaFreeInVestMiniGrid(EquippedVest, grid, 0, y, C.W, C.H, Item))
                                {
                                    HelmetTarget = EHelmetUnequipTarget::Vest;
                                    HelmetVestGridIdx = grid;
                                    HelmetVestLocalCell = FIntPoint(0, y);
                                    bHelmetRot = C.bRot;
                                    break;
                                }
                            }
                            if (HelmetTarget == EHelmetUnequipTarget::Vest) break;
                        }
                        if (HelmetTarget == EHelmetUnequipTarget::Vest) break;
                    }
                }
            }
        }

        // === 3) Pockets ===
        if (HelmetTarget == EHelmetUnequipTarget::None)
        {
            // Карманы только 1x1
            if (Item->SizeInCellsX == 1 && Item->SizeInCellsY == 1)
            {
                if (Pocket1Items.Num() < 1) { HelmetTarget = EHelmetUnequipTarget::Pocket; HelmetPocketIndex = 1; }
                else if (Pocket2Items.Num() < 1) { HelmetTarget = EHelmetUnequipTarget::Pocket; HelmetPocketIndex = 2; }
                else if (Pocket3Items.Num() < 1) { HelmetTarget = EHelmetUnequipTarget::Pocket; HelmetPocketIndex = 3; }
                else if (Pocket4Items.Num() < 1) { HelmetTarget = EHelmetUnequipTarget::Pocket; HelmetPocketIndex = 4; }
            }
        }

        // Если никуда не помещается — выбрасываем в мир
        if (HelmetTarget == EHelmetUnequipTarget::None)
        {
            bDropToWorld = true;
        }
    }

    // Снимаем предмет
    if (EquipComp->UnequipItem(SlotType, bDropToWorld))
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Cyan, 
				FString::Printf(TEXT("🔍 UnequipItemToInventory: Item '%s' unequipped, bDropToWorld: %s"), 
					*Item->DisplayName.ToString(), bDropToWorld ? TEXT("true") : TEXT("false")));
		}
		
		// Удаляем из слота
		EquipmentSlots.Remove(SlotType);
		
        // Если выбросили рюкзак/жилет — очищаем оперативное хранилище, но оставляем PersistentStorage внутри ItemData
        if ((SlotType == Backpack || SlotType == Vest || SlotType == Belt) && bDropToWorld)
        {
            EquipmentStorage.Remove(Item);
        }

        // Если не выбрасываем в мир
        if (!bDropToWorld)
        {
            // Особый случай: снимаем жилет — кладём в хранилище надетого рюкзака по рассчитанной позиции.
            if (SlotType == Vest)
            {
                if (UEquippableItemData* EquippedBackpack = GetEquippedItem(Backpack))
                {
                    if (EquippedBackpack->bHasAdditionalStorage && bVestPlaceInBackpack)
                    {
                        RemoveFromAnyStorage(Item);
                        if (AddToEquipmentStorage(EquippedBackpack, Item))
                        {
                            EquippedBackpack->StoredGridByItem.Add(Item, VestGridIdx);
                            EquippedBackpack->PersistentGridByItem.Add(Item, VestGridIdx);
                            EquippedBackpack->StoredCellByItem.Add(Item, FIntPoint(VestCellX, VestCellY));
                            EquippedBackpack->PersistentCellByItem.Add(Item, FIntPoint(VestCellX, VestCellY));
                            EquippedBackpack->StoredRotByItem.Add(Item, bVestRot);
                            EquippedBackpack->PersistentRotByItem.Add(Item, bVestRot);
                            return true;
                        }
                    }
                }
                // Если по какой-то причине не удалось добавить — выбрасываем в мир вместо "пропажи"
                if (ACharacter* OwnerChar = Cast<ACharacter>(GetOwner()))
                {
                    if (UWorld* World = OwnerChar->GetWorld())
                    {
                        const FVector SpawnLoc = OwnerChar->GetActorLocation() + OwnerChar->GetActorForwardVector() * 80.f;
                        FVector ViewLoc; FRotator ViewRot; OwnerChar->GetActorEyesViewPoint(ViewLoc, ViewRot);
                        FActorSpawnParameters S; S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
                        if (TSubclassOf<AActor> DropClass = GetPickupClassForItem_Internal(Item))
                        {
                            if (AActor* SpawnedActor = World->SpawnActor<AActor>(DropClass, SpawnLoc, ViewRot, S))
                            {
                                if (APickupBase* Spawned = Cast<APickupBase>(SpawnedActor))
                                {
                                    DetachInventoryItemForWorldActor(Item, Spawned);
                                    Spawned->ItemClass = Item->GetClass();
                                    Spawned->ItemInstance = Item;
                                    Spawned->ApplyItemInstanceVisuals();
                                    Spawned->SyncItemInstanceReplication();
                                    Spawned->ForceNetUpdate();
                                }
                                else if (AEquipmentBase* AsEquip = Cast<AEquipmentBase>(SpawnedActor))
                                {
                                    DetachInventoryItemForWorldActor(Item, AsEquip);
                                    UEquipmentComponent::SetupDroppedEquipmentVisual(AsEquip, Item);
                                }
                            }
                        }
                    }
                }
                return true;
            }

            // Особый случай: снимаем бронежилет — кладём в хранилище надетого рюкзака, иначе он "исчезнет" (BackpackItems не отображаются в UI)
            if (SlotType == Armor)
            {
                if (UEquippableItemData* EquippedBackpack = GetEquippedItem(Backpack))
                {
                    if (EquippedBackpack->bHasAdditionalStorage && bArmorPlaceInBackpack)
                    {
                        RemoveFromAnyStorage(Item);
                        if (AddToEquipmentStorage(EquippedBackpack, Item))
                        {
                            EquippedBackpack->StoredGridByItem.Add(Item, ArmorGridIdx);
                            EquippedBackpack->PersistentGridByItem.Add(Item, ArmorGridIdx);
                            EquippedBackpack->StoredCellByItem.Add(Item, FIntPoint(ArmorCellX, ArmorCellY));
                            EquippedBackpack->PersistentCellByItem.Add(Item, FIntPoint(ArmorCellX, ArmorCellY));
                            EquippedBackpack->StoredRotByItem.Add(Item, bArmorRot);
                            EquippedBackpack->PersistentRotByItem.Add(Item, bArmorRot);
                            return true;
                        }
                    }
                }
                // Если по какой-то причине не удалось добавить — выбрасываем в мир вместо "пропажи"
                if (ACharacter* OwnerChar = Cast<ACharacter>(GetOwner()))
                {
                    if (UWorld* World = OwnerChar->GetWorld())
                    {
                        FVector ViewLoc; FRotator ViewRot; OwnerChar->GetActorEyesViewPoint(ViewLoc, ViewRot);
                        FVector SpawnLoc = ViewLoc + ViewRot.Vector() * 80.f + FVector(0.f, 0.f, 100.f);
                        // Для бронежилета — спавним от позиции груди (spine_03), чтобы не проваливался под землю
                        if (USkeletalMeshComponent* M = OwnerChar->GetMesh())
                        {
                            const FName ChestSocket(TEXT("spine_03"));
                            const FName RootSocket(TEXT("root"));
                            if (M->DoesSocketExist(ChestSocket))
                            {
                                SpawnLoc = M->GetSocketLocation(ChestSocket) + OwnerChar->GetActorForwardVector() * 80.f;
                            }
                            else if (M->DoesSocketExist(RootSocket))
                            {
                                SpawnLoc = M->GetSocketLocation(RootSocket) + OwnerChar->GetActorForwardVector() * 80.f;
                            }
                            else
                            {
                                SpawnLoc = OwnerChar->GetActorLocation() + OwnerChar->GetActorForwardVector() * 80.f;
                            }
                        }
                        FActorSpawnParameters S; S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
                        if (TSubclassOf<AActor> DropClass = GetPickupClassForItem_Internal(Item))
                        {
                            if (AActor* SpawnedActor = World->SpawnActor<AActor>(DropClass, SpawnLoc, ViewRot, S))
                            {
                                if (AEquipmentBase* AsEquip = Cast<AEquipmentBase>(SpawnedActor))
                                {
                                    DetachInventoryItemForWorldActor(Item, AsEquip);
                                    UEquipmentComponent::SetupDroppedEquipmentVisual(AsEquip, Item);
                                }
                                else if (APickupBase* Spawned = Cast<APickupBase>(SpawnedActor))
                                {
                                    DetachInventoryItemForWorldActor(Item, Spawned);
                                    Spawned->ItemClass = Item->GetClass();
                                    Spawned->ItemInstance = Item;
                                    Spawned->ApplyItemInstanceVisuals();
                                    Spawned->SyncItemInstanceReplication();
                                    Spawned->ForceNetUpdate();
                                }
                            }
                        }
                    }
                }
                return true;
            }

            // Особый случай: снимаем шлем — кладём в рюкзак/жилет/карманы по приоритету, иначе (если бDropToWorld=true) уже выбросили.
            if (SlotType == Helmet)
            {
                // 1) В рюкзак
                if (HelmetTarget == EHelmetUnequipTarget::Backpack)
                {
                    if (UEquippableItemData* EquippedBackpack = GetEquippedItem(Backpack))
                    {
                        RemoveFromAnyStorage(Item);
                        if (AddToEquipmentStorage(EquippedBackpack, Item))
                        {
                            EquippedBackpack->StoredGridByItem.Add(Item, HelmetBackpackGridIdx);
                            EquippedBackpack->PersistentGridByItem.Add(Item, HelmetBackpackGridIdx);
                            EquippedBackpack->StoredCellByItem.Add(Item, FIntPoint(HelmetCellX, HelmetCellY));
                            EquippedBackpack->PersistentCellByItem.Add(Item, FIntPoint(HelmetCellX, HelmetCellY));
                            EquippedBackpack->StoredRotByItem.Add(Item, bHelmetRot);
                            EquippedBackpack->PersistentRotByItem.Add(Item, bHelmetRot);
                            return true;
                        }
                    }
                }
                // 2) В жилет (мини-грид)
                if (HelmetTarget == EHelmetUnequipTarget::Vest)
                {
                    if (UEquippableItemData* EquippedVest = GetEquippedItem(Vest))
                    {
                        RemoveFromAnyStorage(Item);
                        if (AddToEquipmentStorage(EquippedVest, Item))
                        {
                            EquippedVest->StoredGridByItem.Add(Item, HelmetVestGridIdx);
                            EquippedVest->PersistentGridByItem.Add(Item, HelmetVestGridIdx);
                            EquippedVest->StoredCellByItem.Add(Item, HelmetVestLocalCell);
                            EquippedVest->PersistentCellByItem.Add(Item, HelmetVestLocalCell);
                            EquippedVest->StoredRotByItem.Add(Item, bHelmetRot);
                            EquippedVest->PersistentRotByItem.Add(Item, bHelmetRot);
                            return true;
                        }
                    }
                }
                // 3) В карман
        if (HelmetTarget == EHelmetUnequipTarget::Pocket && HelmetPocketIndex >= 1 && HelmetPocketIndex <= 4)
        {
            // Удаляем из всех мест и пытаемся положить в выбранный карман с учётом многоклеточной сетки
            RemoveFromAnyStorage(Item);
            int32 CellX = 0, CellY = 0;
            bool bRot = false;
            if (FindPlacementInPocket(HelmetPocketIndex, Item, CellX, CellY, bRot))
            {
                if (TArray<TObjectPtr<UInventoryItemData>>* Target = GetPocketArrayByIndex(this, HelmetPocketIndex))
                {
                    RegisterInventoryItemForReplication(Item);
                    Target->Add(Item);
                    PocketIndexByItem.Add(Item, HelmetPocketIndex);
                    PocketCellByItem.Add(Item, FIntPoint(CellX, CellY));
                    PocketRotByItem.Add(Item, bRot);
                    return true;
                }
            }
        }
                // Если мы дошли сюда — что-то пошло не так (потеряли место после расчёта). Тогда выбрасываем в мир как фолбэк.
                if (ACharacter* OwnerChar = Cast<ACharacter>(GetOwner()))
                {
                    if (UWorld* World = OwnerChar->GetWorld())
                    {
                        FVector ViewLoc; FRotator ViewRot; OwnerChar->GetActorEyesViewPoint(ViewLoc, ViewRot);
                        const FVector SpawnLoc = OwnerChar->GetActorLocation() + OwnerChar->GetActorForwardVector() * 80.f;
                        FActorSpawnParameters S; S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
                        if (TSubclassOf<AActor> DropClass = GetPickupClassForItem_Internal(Item))
                        {
                            if (AActor* SpawnedActor = World->SpawnActor<AActor>(DropClass, SpawnLoc, ViewRot, S))
                            {
                                if (APickupBase* Spawned = Cast<APickupBase>(SpawnedActor))
                                {
                                    DetachInventoryItemForWorldActor(Item, Spawned);
                                    Spawned->ItemClass = Item->GetClass();
                                    Spawned->ItemInstance = Item;
                                    Spawned->ApplyItemInstanceVisuals();
                                    Spawned->SyncItemInstanceReplication();
                                    Spawned->ForceNetUpdate();
                                }
                                else if (AEquipmentBase* AsEquip = Cast<AEquipmentBase>(SpawnedActor))
                                {
                                    DetachInventoryItemForWorldActor(Item, AsEquip);
                                    UEquipmentComponent::SetupDroppedEquipmentVisual(AsEquip, Item);
                                }
                            }
                        }
                    }
                }
                return true;
            }
            // Иначе — возвращаем в список инвентаря (общий бэкпак‑лист)
            // Оружие: строгий приоритет размещения при "снять":
            // 1) рюкзак
            // 2) разгрузка
            // 3) дополнительные гриды от модов экипировки
            // 4) выброс в мир
            if (SlotType == PrimaryWeapon || SlotType == WeaponBack || SlotType == Holster || SlotType == Melee)
            {
                auto TryPlaceIntoStorageOwner = [&](UInventoryItemData* StorageOwner, UInventoryItemData* It) -> bool
                {
                    if (!StorageOwner || !It) return false;
                    if (UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(StorageOwner))
                    {
                        if (!Mod->bHasAdditionalStorage) return false;
                    }
                    else if (UEquippableItemData* Eq = Cast<UEquippableItemData>(StorageOwner))
                    {
                        if (!Eq->bHasAdditionalStorage) return false;
                    }
                    else
                    {
                        return false;
                    }

                    const int32 MaxG = InventoryStorageNet::MaxMiniGrids(StorageOwner);
                    for (int32 G = 0; G < MaxG; ++G)
                    {
                        const FIntPoint GS = InventoryStorageNet::MiniGridSize(StorageOwner, G);
                        for (int32 Y = 0; Y < GS.Y; ++Y)
                        {
                            for (int32 X = 0; X < GS.X; ++X)
                            {
                                int32 SX = FMath::Max(1, It->SizeInCellsX);
                                int32 SY = FMath::Max(1, It->SizeInCellsY);
                                if (InventoryStorageNet::IsAreaFree(StorageOwner, G, X, Y, SX, SY, It))
                                {
                                    RemoveFromAnyStorage(It);
                                    RegisterInventoryItemForReplication(It);
                                    if (UEquippableItemData* Eq = Cast<UEquippableItemData>(StorageOwner))
                                    {
                                        AddToEquipmentStorage(Eq, It);
                                        Eq->PersistentStorage.AddUnique(It);
                                    }
                                    else if (UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(StorageOwner))
                                    {
                                        Mod->PersistentStorage.AddUnique(It);
                                    }
                                    InventoryStorageNet::SetPlacement(StorageOwner, It, G, FIntPoint(X, Y), false);
                                    return true;
                                }
                                if (It->bRotatable)
                                {
                                    SX = FMath::Max(1, It->SizeInCellsY);
                                    SY = FMath::Max(1, It->SizeInCellsX);
                                    if (InventoryStorageNet::IsAreaFree(StorageOwner, G, X, Y, SX, SY, It))
                                    {
                                        RemoveFromAnyStorage(It);
                                        RegisterInventoryItemForReplication(It);
                                        if (UEquippableItemData* Eq = Cast<UEquippableItemData>(StorageOwner))
                                        {
                                            AddToEquipmentStorage(Eq, It);
                                            Eq->PersistentStorage.AddUnique(It);
                                        }
                                        else if (UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(StorageOwner))
                                        {
                                            Mod->PersistentStorage.AddUnique(It);
                                        }
                                        InventoryStorageNet::SetPlacement(StorageOwner, It, G, FIntPoint(X, Y), true);
                                        return true;
                                    }
                                }
                            }
                        }
                    }
                    return false;
                };

                bool bPlaced = false;
                if (UEquippableItemData* EquippedBackpack = GetEquippedItem(Backpack))
                {
                    bPlaced = TryPlaceIntoStorageOwner(EquippedBackpack, Item);
                }
                if (!bPlaced)
                {
                    if (UEquippableItemData* EquippedVest = GetEquippedItem(Vest))
                    {
                        bPlaced = TryPlaceIntoStorageOwner(EquippedVest, Item);
                    }
                }
                if (!bPlaced)
                {
                    // Доп. гриды от модов экипировки (моды на надетых предметах).
                    for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : EquipmentSlots)
                    {
                        UEquippableItemData* Eq = Pair.Value;
                        if (!Eq) continue;
                        for (const FInstalledArmorMod& Im : Eq->InstalledMods)
                        {
                            UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(Im.ModItemData);
                            if (!Mod || !Mod->bHasAdditionalStorage) continue;
                            if (TryPlaceIntoStorageOwner(Mod, Item))
                            {
                                bPlaced = true;
                                break;
                            }
                        }
                        if (bPlaced) break;
                    }
                }
                if (!bPlaced)
                {
                    AuthorityDropItemToWorld(Item);
                }
                PushInventoryReplicationNow();
                return true;
            }

            // Не оружие: общий фолбэк (попробовать положить в доступные хранилища, иначе в мир).
            RemoveFromAnyStorage(Item);
            RegisterInventoryItemForReplication(Item);
            if (!TryPickupItem(Item))
            {
                AuthorityDropItemToWorld(Item);
            }
            PushInventoryReplicationNow();
        }
        else
        {
            // Спавним Pickup для тех слотов, где визуальный компонент не делает этого сам (например, жилет)
            if (SlotType == Vest)
            {
                ACharacter* OwnerChar = Cast<ACharacter>(GetOwner());
                if (OwnerChar)
                {
                    if (UWorld* World = OwnerChar->GetWorld())
                    {
                        FVector ViewLoc; FRotator ViewRot; OwnerChar->GetActorEyesViewPoint(ViewLoc, ViewRot);
                        const FVector SpawnLoc = ViewLoc + ViewRot.Vector() * 80.f + FVector(0.f, 0.f, 100.f);
                        if (GEngine)
                        {
                            GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Yellow,
                                FString::Printf(TEXT("🧪 Drop Vest: Preparing spawn at (%.0f, %.0f, %.0f)"), SpawnLoc.X, SpawnLoc.Y, SpawnLoc.Z));
                        }
                        FActorSpawnParameters S; S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
                        TSubclassOf<AActor> DropClass = GetPickupClassForItem_Internal(Item);
                        if (GEngine)
                        {
                            GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Cyan,
                                FString::Printf(TEXT("🧪 Drop Vest: Class to spawn = %s"), *GetNameSafe(DropClass))); 
                        }
                        if (DropClass)
                        {
                            if (AActor* SpawnedActor = World->SpawnActor<AActor>(DropClass, SpawnLoc, ViewRot, S))
                            {
                                if (GEngine)
                                {
                                    GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Green,
                                        FString::Printf(TEXT("✅ Drop Vest: Spawned %s at (%.0f, %.0f, %.0f)"), *SpawnedActor->GetName(), SpawnLoc.X, SpawnLoc.Y, SpawnLoc.Z));
                                }
                                if (APickupBase* Spawned = Cast<APickupBase>(SpawnedActor))
                                {
                                    DetachInventoryItemForWorldActor(Item, Spawned);
                                    Spawned->ItemClass = Item->GetClass();
                                    Spawned->ItemInstance = Item;
                                    Spawned->ApplyItemInstanceVisuals();
                                    Spawned->SyncItemInstanceReplication();
                                    Spawned->ForceNetUpdate();
                                    if (GEngine)
                                    {
                                        GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Green, TEXT("✅ Drop Vest: ItemInstance applied to spawned actor"));
                                    }
                                }
                                // Диагностика видимости/коллизии
                                const bool bHidden = SpawnedActor->IsHidden();
                                bool bAnyVisible = !bHidden;
                                if (AEquipmentBase* Eq = Cast<AEquipmentBase>(SpawnedActor))
                                {
                                    const bool bSkVisible = (Eq->SkeletalMesh && Eq->SkeletalMesh->IsVisible());
                                    const bool bStVisible = (Eq->Mesh && Eq->Mesh->IsVisible());
                                    bAnyVisible = bAnyVisible || bSkVisible || bStVisible;
                                    // Гарантируем видимость (ВАЖНО: не включаем одновременно и StaticMesh, и SkeletalMesh,
                                    // иначе у предметов с SkeletalMesh будет дополнительно рисоваться куб Mesh).
                                    SpawnedActor->SetActorHiddenInGame(false);
                                    const bool bHasSk = (Eq->SkeletalMesh && Eq->SkeletalMesh->GetSkeletalMeshAsset() != nullptr);
                                    const bool bHasSt = (Eq->Mesh && Eq->Mesh->GetStaticMesh() != nullptr);
                                    if (bHasSk)
                                    {
                                        Eq->SkeletalMesh->SetVisibility(true, true);
                                        Eq->SkeletalMesh->SetHiddenInGame(false, true);
                                        if (Eq->Mesh)
                                        {
                                            Eq->Mesh->SetVisibility(false, true);
                                            Eq->Mesh->SetHiddenInGame(true, true);
                                        }
                                    }
                                    else if (bHasSt)
                                    {
                                        Eq->Mesh->SetVisibility(true, true);
                                        Eq->Mesh->SetHiddenInGame(false, true);
                                        if (Eq->SkeletalMesh)
                                        {
                                            Eq->SkeletalMesh->SetVisibility(false, true);
                                            Eq->SkeletalMesh->SetHiddenInGame(true, true);
                                        }
                                    }
                                    // Выводим фактическую позицию меша
                                    const FVector SkLoc = Eq->SkeletalMesh ? Eq->SkeletalMesh->GetComponentLocation() : FVector::ZeroVector;
                                    const FVector StLoc = Eq->Mesh ? Eq->Mesh->GetComponentLocation() : FVector::ZeroVector;
                                    if (GEngine)
                                    {
                                        GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Cyan,
                                            FString::Printf(TEXT("🧪 Drop Vest: Visible? ActorHidden=%s, SkeletalVisible=%s, StaticVisible=%s"),
                                                bHidden?TEXT("true"):TEXT("false"), bSkVisible?TEXT("true"):TEXT("false"), bStVisible?TEXT("true"):TEXT("false")));
                                        GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Magenta,
                                            FString::Printf(TEXT("🧪 Drop Vest: SkeletalLoc=(%.0f,%.0f,%.0f) StaticLoc=(%.0f,%.0f,%.0f)"),
                                                SkLoc.X, SkLoc.Y, SkLoc.Z, StLoc.X, StLoc.Y, StLoc.Z));
                                    }
                                }
                                else if (APickupBase* PB = Cast<APickupBase>(SpawnedActor))
                                {
                                    const bool bStVisible = (PB->Mesh && PB->Mesh->IsVisible());
                                    bAnyVisible = bAnyVisible || bStVisible;
                                    if (GEngine)
                                    {
                                        GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Cyan,
                                            FString::Printf(TEXT("🧪 Drop Vest: Visible? ActorHidden=%s, StaticVisible=%s"),
                                                bHidden?TEXT("true"):TEXT("false"), bStVisible?TEXT("true"):TEXT("false")));
                                    }
                                }
                                // Маркеры на месте спавна
                                DrawDebugSphere(World, SpawnLoc, 25.f, 16, FColor::Magenta, false, 8.0f);
                                DrawDebugPoint(World, SpawnLoc, 25.f, FColor::Red, false, 8.0f);
                                DrawDebugLine(World, SpawnLoc + FVector(0,0,150.f), SpawnLoc - FVector(0,0,150.f), FColor::Yellow, false, 8.0f, 0, 3.0f);
                                DrawDebugString(World, SpawnLoc + FVector(0,0,180.f), TEXT("VEST SPAWN"), nullptr, FColor::White, 8.0f, true);
                            }
                            else if (GEngine)
                            {
                                GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Red, TEXT("❌ Drop Vest: SpawnActor returned nullptr"));
                            }
                        }
                    }
                }
            }
        }
		
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green, 
				FString::Printf(TEXT("✅ UnequipItemToInventory: Item '%s' successfully unequipped"), 
					*Item->DisplayName.ToString()));
		}
		
		return true;
	}

	return false;
}

UEquippableItemData* UInventoryComponent::GetEquippedItem(EEquipmentSlotType SlotType) const
{
	const UEquippableItemData* const* ItemPtr = EquipmentSlots.Find(SlotType);
	if (ItemPtr)
	{
		return const_cast<UEquippableItemData*>(*ItemPtr);
	}
	return nullptr;
}

bool UInventoryComponent::RestoreItemToPosition(UInventoryItemData* Item)
{
	if (!Item) 
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("❌ RestoreItemToPosition: Item is null"));
		return false;
	}
	
	// Проверяем, что предмет не находится уже в инвентаре
	if (BackpackItems.Contains(Item))
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow, 
				FString::Printf(TEXT("⚠️ Item '%s' is already in backpack"), *Item->DisplayName.ToString()));
		}
		return true; // Предмет уже в инвентаре, считаем успехом
	}
	
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Cyan, 
			FString::Printf(TEXT("🔍 Restoring item '%s', current backpack size: %d"), 
				*Item->DisplayName.ToString(), BackpackItems.Num()));
	}
	
	// Ищем сохраненную позицию
	int32* SavedPosition = ItemPositions.Find(Item);
	if (SavedPosition)
	{
		RegisterInventoryItemForReplication(Item);
		// Вставляем предмет на сохраненную позицию
		int32 Position = *SavedPosition;
		// Ограничиваем позицию размером массива
		Position = FMath::Clamp(Position, 0, BackpackItems.Num());
		BackpackItems.Insert(Item, Position);
		
		// Удаляем из карты позиций
		ItemPositions.Remove(Item);
		
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green, 
				FString::Printf(TEXT("✅ Restored item '%s' to position %d (new backpack size: %d)"), 
					*Item->DisplayName.ToString(), Position, BackpackItems.Num()));
		}
		
		return true;
	}
	else
	{
		RegisterInventoryItemForReplication(Item);
		// Если позиция не найдена, добавляем в конец
		BackpackItems.Add(Item);
		
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow, 
				FString::Printf(TEXT("⚠️ No saved position for '%s', added to end (new backpack size: %d)"), 
					*Item->DisplayName.ToString(), BackpackItems.Num()));
		}
		
		return true;
	}
}

bool UInventoryComponent::AddToEquipmentStorage(UEquippableItemData* Equipment, UInventoryItemData* Item)
{
	if (!Equipment || !Item)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("❌ AddToEquipmentStorage: Equipment or Item is null"));
		return false;
	}

    // Запрещаем класть предмет самого оборудования внутрь его же хранилища (рюкзак в рюкзак)
    if (Equipment == Item)
    {
        if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("❌ Нельзя поместить рюкзак в самого себя"));
        return false;
    }
	
	// Проверяем, есть ли у экипировки дополнительное хранилище
	if (!Equipment->bHasAdditionalStorage)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("❌ Equipment has no additional storage"));
		return false;
	}
	
    // Получаем или создаем массив для этого экипированного предмета
    TArray<TObjectPtr<UInventoryItemData>>& StorageItems = EquipmentStorage.FindOrAdd(Equipment);
    // Синхронизируем с персистентным массивом в самом ItemData
    if (StorageItems.Num() == 0 && Equipment->PersistentStorage.Num() > 0)
    {
        StorageItems = Equipment->PersistentStorage;
    }
	
	// Проверяем, есть ли место (простая проверка по количеству ячеек)
	int32 TotalCells = 0;
    if (Equipment->AdditionalGrids.Num() > 0)
    {
        for (const FIntPoint& G : Equipment->AdditionalGrids)
        {
            TotalCells += FMath::Max(1, G.X) * FMath::Max(1, G.Y);
        }
    }
    else
    {
	    TotalCells = Equipment->AdditionalGridSize.X * Equipment->AdditionalGridSize.Y;
    }
	int32 UsedCells = 0;
	for (const auto& StoredItem : StorageItems)
	{
		if (StoredItem)
		{
			UsedCells += StoredItem->SizeInCellsX * StoredItem->SizeInCellsY;
		}
	}
	
	if (UsedCells + (Item->SizeInCellsX * Item->SizeInCellsY) > TotalCells)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, 
			FString::Printf(TEXT("❌ Not enough space in equipment storage. Used: %d, Need: %d, Total: %d"), 
				UsedCells, Item->SizeInCellsX * Item->SizeInCellsY, TotalCells));
		return false;
	}
	
    RegisterInventoryItemForReplication(Item);

    // Избегаем дублей: если предмет уже в оперативном списке хранилища — не добавляем повторно
    if (!StorageItems.Contains(Item))
    {
        StorageItems.Add(Item);
    }
    // Дублируем в персистентное хранилище, чтобы переживать выброс и повторное поднятие
    if (!Equipment->PersistentStorage.Contains(Item))
    {
        Equipment->PersistentStorage.Add(Item);
    }

	if (AActor* OwnerAct = GetOwner())
	{
		if (OwnerAct->HasAuthority())
		{
			EnsureEquipStorageItemPlacementLocal(Equipment, Item);
		}
	}
	
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green, 
		FString::Printf(TEXT("✅ Added '%s' to equipment storage. Items count: %d"), 
			*Item->DisplayName.ToString(), StorageItems.Num()));
	
	return true;
}

bool UInventoryComponent::RemoveFromEquipmentStorage(UEquippableItemData* Equipment, UInventoryItemData* Item)
{
	if (!Equipment || !Item)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("❌ RemoveFromEquipmentStorage: Equipment or Item is null"));
		return false;
	}
	
    TArray<TObjectPtr<UInventoryItemData>>* StorageItems = EquipmentStorage.Find(Equipment);
	if (!StorageItems)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("❌ No storage found for this equipment"));
		return false;
	}
	
	int32 RemovedCount = StorageItems->RemoveAll([Item](const TObjectPtr<UInventoryItemData>& StoredItem)
	{
		return StoredItem == Item;
	});
	
    if (RemovedCount > 0)
	{
        // Не удаляем из PersistentStorage: оно хранит состояние для выброса/подбора
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green, 
			FString::Printf(TEXT("✅ Removed '%s' from equipment storage. Remaining items: %d"), 
				*Item->DisplayName.ToString(), StorageItems->Num()));
		return true;
	}
	else
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("❌ Item not found in equipment storage"));
		return false;
	}
}

bool UInventoryComponent::RemoveCompletelyFromEquipmentStorage(UEquippableItemData* Equipment, UInventoryItemData* Item)
{
    if (!Equipment || !Item) return false;
    bool bRemoved = false;
    TArray<TObjectPtr<UInventoryItemData>>* StorageItems = EquipmentStorage.Find(Equipment);
    if (StorageItems)
    {
        const int32 Before = StorageItems->Num();
        StorageItems->Remove(Item);
        bRemoved |= (Before != StorageItems->Num());
    }
    // Также удаляем из персистентного списка и карт позиций
    Equipment->PersistentStorage.Remove(Item);
    Equipment->StoredCellByItem.Remove(Item);
    Equipment->PersistentCellByItem.Remove(Item);
    Equipment->StoredRotByItem.Remove(Item);
    Equipment->PersistentRotByItem.Remove(Item);
    return bRemoved;
}

bool UInventoryComponent::RemoveFromAnyStorage(UInventoryItemData* Item)
{
    if (!Item) return false;

	// Interrupt magazine cycle if moving/cutting out magazine or its source ammo.
	if (MagazineSessions.Num() > 0)
	{
		TArray<TWeakObjectPtr<UWpnModMagBaseItemData>> ToStop;
		for (const auto& Pair : MagazineSessions)
		{
			const FMagazineCycleSession& Sess = Pair.Value;
			if (Sess.Magazine.Get() == Item || Sess.SourceAmmo.Get() == Item)
			{
				ToStop.Add(Sess.Magazine);
			}
		}
		for (const TWeakObjectPtr<UWpnModMagBaseItemData>& M : ToStop)
		{
			if (M.IsValid())
			{
				MagazineCycle_Stop(M.Get());
			}
		}
	}

    bool bRemoved = false;

	// When a living character moves an item, it may still be registered on a corpse inventory.
	// Pull it off corpses first; corpse RemoveFromAnyStorage must not re-enter this search.
	if (UWorld* World = GetWorld())
	{
		const ABTZBaseCharacter* OwnerChar = Cast<ABTZBaseCharacter>(GetOwner());
		if (!OwnerChar || !OwnerChar->IsDead())
		{
			if (CorpseLootNet::RemoveItemFromEverywhere(World, Item))
			{
				bRemoved = true;
			}
		}
	}
    
    // Проверяем, не является ли предмет экипированным
    if (UEquippableItemData* EquippedItem = Cast<UEquippableItemData>(Item))
    {
        if (EquippedItem->bIsEquipped)
        {
            // Снимаем экипированный предмет без выбрасывания в мир
            if (GEngine)
            {
                GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Orange, 
                    FString::Printf(TEXT("🔧 Removing equipped item from slot: %d"), (int32)EquippedItem->EquipmentSlot));
            }
            
            // Снимаем с экипировки и убираем визуал с персонажа
            if (UEquippableItemData** ItemPtr = EquipmentSlots.Find(EquippedItem->EquipmentSlot))
            {
                if (*ItemPtr == EquippedItem)
                {
                    // Проверяем состояние EquippedMesh перед снятием
                    if (GEngine)
                    {
                        GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow, 
                            FString::Printf(TEXT("🔍 Before unequip: EquippedMesh=%s"), 
                                EquippedItem->EquippedMesh ? *EquippedItem->EquippedMesh->GetName() : TEXT("null")));
                    }
                    
                    EquipmentSlots.Remove(EquippedItem->EquipmentSlot);
                    EquippedItem->bIsEquipped = false;
                    
                    // Убираем визуал с персонажа
                    if (UEquipmentComponent* EquipComp = GetOwner()->FindComponentByClass<UEquipmentComponent>())
                    {
                        EquipComp->UnequipItem(EquippedItem->EquipmentSlot);
                    }
                    
                    // Проверяем состояние EquippedMesh после снятия
                    if (GEngine)
                    {
                        GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow, 
                            FString::Printf(TEXT("🔍 After unequip: EquippedMesh=%s"), 
                                EquippedItem->EquippedMesh ? *EquippedItem->EquippedMesh->GetName() : TEXT("null")));
                        GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green, 
                            FString::Printf(TEXT("✅ Item unequipped from slot: %d"), (int32)EquippedItem->EquipmentSlot));
                    }
                }
            }
            return true;
        }
    }
    
    // Рюкзак
    bRemoved |= RemoveSpecificFromBackpack(Item);
    // Хранилища экипировки
    if (UEquippableItemData* EquippedBackpack = GetEquippedItem(Backpack))
    {
        bRemoved |= RemoveCompletelyFromEquipmentStorage(EquippedBackpack, Item);
    }
    if (UEquippableItemData* EquippedVest = GetEquippedItem(Vest))
    {
        bRemoved |= RemoveCompletelyFromEquipmentStorage(EquippedVest, Item);
    }

    // World pickup'ы рюкзаков/жилетов и контейнеров (модули) — там внутренние предметы
    // лежат в их own PersistentStorage и реплицируются как subobjects actor'а.
    // Если не удалить их отсюда, дальнейшие MoveItemToPocketAt/MoveItemToVest создадут дубликаты.
    if (UWorld* W = GetWorld())
    {
		for (TActorIterator<AContainerBase> It(W); It; ++It)
		{
			AContainerBase* C = *It;
			if (!C) continue;
			if (UEquipModBaseItemData* SD = C->GetStorageData())
			{
				if (!SD->PersistentStorage.Contains(Item)) continue;
				SD->PersistentStorage.Remove(Item);
                // Важно: очищаем и плоский репликационный список,
                // иначе UI окна внешнего хранилища продолжит рисовать "старый" предмет.
                SD->RepPersistentStorageRows.RemoveAll([&](const FRepPersistentStorageRow& Row) { return Row.Item == Item; });
                SD->StoredCellByItem.Remove(Item);
                SD->PersistentCellByItem.Remove(Item);
                SD->StoredRotByItem.Remove(Item);
                SD->PersistentRotByItem.Remove(Item);
                SD->StoredGridByItem.Remove(Item);
                SD->PersistentGridByItem.Remove(Item);
                C->RemoveReplicatedSubObject(Item);
                bRemoved = true;
            }
        }

        for (TActorIterator<AEquipmentBase> It(W); It; ++It)
        {
            AEquipmentBase* EqActor = *It;
            if (!EqActor) continue;
            UInventoryItemData* Inst = EqActor->ItemInstance;
            UEquippableItemData* EqData = Cast<UEquippableItemData>(Inst);
            if (!EqData) continue;
            if (!EqData->PersistentStorage.Contains(Item)) continue;

            EqData->PersistentStorage.Remove(Item);
            // Важно: очищаем и плоский репликационный список,
            // иначе UI окна внешнего хранилища продолжит рисовать "старый" предмет.
            EqData->RepPersistentStorageRows.RemoveAll([&](const FRepPersistentStorageRow& Row) { return Row.Item == Item; });
            EqData->StoredCellByItem.Remove(Item);
            EqData->PersistentCellByItem.Remove(Item);
            EqData->StoredRotByItem.Remove(Item);
            EqData->PersistentRotByItem.Remove(Item);
            EqData->StoredGridByItem.Remove(Item);
            EqData->PersistentGridByItem.Remove(Item);
            EqActor->RemoveReplicatedSubObject(Item);
            bRemoved = true;
        }
    }

    // Карманы
    bRemoved |= Pocket1Items.Remove(Item) > 0;
    bRemoved |= Pocket2Items.Remove(Item) > 0;
    bRemoved |= Pocket3Items.Remove(Item) > 0;
    bRemoved |= Pocket4Items.Remove(Item) > 0;
    PocketIndexByItem.Remove(Item);
    PocketCellByItem.Remove(Item);
    PocketRotByItem.Remove(Item);

    // Хранилища предметов-модулей (EquipModBase) — рекурсивно, чтобы можно было вытаскивать/перемещать предметы
    // из открытого окна, а также корректно удалять их при "Выбросить".
    {
        TSet<const UInventoryItemData*> Visited;

        auto RemoveFromEquipMod = [&](UEquipModBaseItemData* Mod, auto& SelfRef) -> bool
        {
            if (!Mod) return false;
            if (Visited.Contains(Mod)) return false;
            Visited.Add(Mod);

            bool bLocalRemoved = false;
            if (Mod->bHasAdditionalStorage)
            {
                const int32 Before = Mod->PersistentStorage.Num();
                Mod->PersistentStorage.Remove(Item);
                bLocalRemoved |= (Before != Mod->PersistentStorage.Num());

                if (bLocalRemoved)
                {
                    Mod->StoredCellByItem.Remove(Item);
                    Mod->PersistentCellByItem.Remove(Item);
                    Mod->StoredRotByItem.Remove(Item);
                    Mod->PersistentRotByItem.Remove(Item);
                    Mod->StoredGridByItem.Remove(Item);
                    Mod->PersistentGridByItem.Remove(Item);
                }
            }

            // Рекурсивно: если внутри модуля лежат другие модули с хранилищами
            if (Mod->bHasAdditionalStorage)
            {
                for (UInventoryItemData* Inner : Mod->PersistentStorage)
                {
                    if (UEquipModBaseItemData* InnerMod = Cast<UEquipModBaseItemData>(Inner))
                    {
                        bLocalRemoved |= SelfRef(InnerMod, SelfRef);
                    }
                }
            }

            return bLocalRemoved;
        };

        auto ScanContainer = [&](UInventoryItemData* Candidate, auto& SelfScan) -> void
        {
            if (!Candidate) return;
            if (UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(Candidate))
            {
                bRemoved |= RemoveFromEquipMod(Mod, RemoveFromEquipMod);
            }
        };

        // Сканы по всем "верхнеуровневым" спискам, где могут лежать модули
        for (UInventoryItemData* It : BackpackItems) { ScanContainer(It, ScanContainer); }
        for (UInventoryItemData* It : BeltStorageItems) { ScanContainer(It, ScanContainer); }
        for (UInventoryItemData* It : Pocket1Items) { ScanContainer(It, ScanContainer); }
        for (UInventoryItemData* It : Pocket2Items) { ScanContainer(It, ScanContainer); }
        for (UInventoryItemData* It : Pocket3Items) { ScanContainer(It, ScanContainer); }
        for (UInventoryItemData* It : Pocket4Items) { ScanContainer(It, ScanContainer); }

        // Также сканируем содержимое экипируемых контейнеров (рюкзак/разгрузка) — там тоже могут лежать модули
        if (UEquippableItemData* EquippedBackpack2 = GetEquippedItem(Backpack))
        {
            for (UInventoryItemData* It : EquippedBackpack2->PersistentStorage) { ScanContainer(It, ScanContainer); }
        }
        if (UEquippableItemData* EquippedVest2 = GetEquippedItem(Vest))
        {
            for (UInventoryItemData* It : EquippedVest2->PersistentStorage) { ScanContainer(It, ScanContainer); }
        }
		for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : EquipmentSlots)
		{
			if (!Pair.Value) continue;
			for (const FInstalledArmorMod& Inst : Pair.Value->InstalledMods)
			{
				if (UEquipModBaseItemData* ModData = Cast<UEquipModBaseItemData>(Inst.ModItemData))
				{
					bRemoved |= RemoveFromEquipMod(ModData, RemoveFromEquipMod);
				}
			}
		}
    }
    // Пояс и карманы
    auto RemoveFromArray = [&](TArray<TObjectPtr<UInventoryItemData>>& Arr)
    {
        const int32 Before = Arr.Num();
        Arr.Remove(Item);
        return Arr.Num() != Before;
    };
    bRemoved |= RemoveFromArray(BeltStorageItems);
    bRemoved |= RemoveFromArray(Pocket1Items);
    bRemoved |= RemoveFromArray(Pocket2Items);
    bRemoved |= RemoveFromArray(Pocket3Items);
    bRemoved |= RemoveFromArray(Pocket4Items);

    return bRemoved;
}

TArray<UInventoryItemData*> UInventoryComponent::GetEquipmentStorageItems(UEquippableItemData* Equipment)
{
	TArray<UInventoryItemData*> Result;
	
	if (!Equipment)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("❌ GetEquipmentStorageItems: Equipment is null"));
		return Result;
	}
	
	TArray<TObjectPtr<UInventoryItemData>>* StorageItems = EquipmentStorage.Find(Equipment);
	if (StorageItems)
	{
		for (const auto& Item : *StorageItems)
		{
			if (Item)
			{
				Result.Add(Item);
			}
		}
	}
	
	return Result;
}

bool UInventoryComponent::SyncWithEquipmentComponent()
{
	// Получаем компонент экипировки
	ACharacter* Owner = Cast<ACharacter>(GetOwner());
	if (!Owner) 
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("❌ SyncWithEquipmentComponent: Owner is not ACharacter"));
		return false;
	}

	UEquipmentComponent* EquipComp = Owner->FindComponentByClass<UEquipmentComponent>();
	if (!EquipComp)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, TEXT("❌ SyncWithEquipmentComponent: EquipmentComponent not found!"));
		return false;
	}

	bool bSyncSuccessful = true;
	
	// Проверяем все слоты в EquipmentSlots
	for (auto& SlotPair : EquipmentSlots)
	{
		EEquipmentSlotType SlotType = SlotPair.Key;
		UEquippableItemData* Item = SlotPair.Value;
		
		// Проверяем, что предмет действительно экипирован в EquipmentComponent
		UEquippableItemData* EquippedItem = EquipComp->GetEquippedItem(SlotType);
		if (EquippedItem != Item)
		{
			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, 
					FString::Printf(TEXT("❌ Sync error: Slot %d mismatch! Inventory: %s, Equipment: %s"), 
						(int32)SlotType,
						Item ? *Item->DisplayName.ToString() : TEXT("NULL"),
						EquippedItem ? *EquippedItem->DisplayName.ToString() : TEXT("NULL")));
			}
			bSyncSuccessful = false;
		}
	}
	
	// Проверяем все экипированные предметы в EquipmentComponent
	for (int32 SlotIndex = 0; SlotIndex < 8; ++SlotIndex) // Все возможные слоты (добавлен Armor)
	{
		EEquipmentSlotType SlotType = (EEquipmentSlotType)SlotIndex;
		if (EquipComp->IsSlotOccupied(SlotType))
		{
			UEquippableItemData* EquippedItem = EquipComp->GetEquippedItem(SlotType);
			if (!EquipmentSlots.Contains(SlotType))
			{
				if (GEngine)
				{
					GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, 
						FString::Printf(TEXT("❌ Sync error: Slot %d equipped in EquipmentComponent but not in InventoryComponent!"), 
							(int32)SlotType));
				}
				bSyncSuccessful = false;
			}
		}
	}
	
	if (bSyncSuccessful)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green, 
				TEXT("✅ InventoryComponent and EquipmentComponent are synchronized"));
		}
	}
	else
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, 
				TEXT("❌ Synchronization errors detected between InventoryComponent and EquipmentComponent"));
		}
	}
	
	return bSyncSuccessful;
}

bool UInventoryComponent::HasSpaceInGridLike(const FIntPoint& GridSize, const TArray<TObjectPtr<UInventoryItemData>>& Items, int32 ItemSizeX, int32 ItemSizeY) const
{
    // Простейшая проверка «по площади»: суммы размеров без раскладки
    int32 UsedCells = 0;
    for (const auto& It : Items)
    {
        if (It)
        {
            UsedCells += FMath::Max(1, It->SizeInCellsX) * FMath::Max(1, It->SizeInCellsY);
        }
    }
    const int32 TotalCells = GridSize.X * GridSize.Y;
    const int32 NeedCells = FMath::Max(1, ItemSizeX) * FMath::Max(1, ItemSizeY);
    return (UsedCells + NeedCells) <= TotalCells;
}

bool UInventoryComponent::AddToGridLike(TArray<TObjectPtr<UInventoryItemData>>& Items, const FIntPoint& GridSize, UInventoryItemData* Item)
{
    if (!Item) return false;
    if (!HasSpaceInGridLike(GridSize, Items, Item->SizeInCellsX, Item->SizeInCellsY)) return false;
    Items.Add(Item);
    return true;
}

FIntPoint UInventoryComponent::GetPocketGridSize(int32 PocketIndex) const
{
    // Индексы 1..4
    ACharacter* OwnerChar = Cast<ACharacter>(GetOwner());
    if (OwnerChar)
    {
        if (const APlayerCharacter* PC = Cast<APlayerCharacter>(OwnerChar))
        {
            if (PC->PocketMiniGridSizes.IsValidIndex(PocketIndex - 1))
            {
                const FIntPoint C = PC->PocketMiniGridSizes[PocketIndex - 1];
                return FIntPoint(FMath::Max(1, C.X), FMath::Max(1, C.Y));
            }
        }
    }
    // По умолчанию 3x2
    return FIntPoint(3, 2);
}

static TArray<TObjectPtr<UInventoryItemData>>* GetPocketArrayByIndex(UInventoryComponent* Comp, int32 PocketIndex)
{
    if (!Comp) return nullptr;
    switch (PocketIndex)
    {
    case 1: return &Comp->Pocket1Items;
    case 2: return &Comp->Pocket2Items;
    case 3: return &Comp->Pocket3Items;
    case 4: return &Comp->Pocket4Items;
    default: return nullptr;
    }
}

bool UInventoryComponent::IsRectFreeInPocket(int32 PocketIndex, int32 StartX, int32 StartY, int32 SX, int32 SY, const UInventoryItemData* Ignored) const
{
    const FIntPoint GS = GetPocketGridSize(PocketIndex);
    if (StartX < 0 || StartY < 0) return false;
    if (StartX + SX > GS.X || StartY + SY > GS.Y) return false;

    const TArray<TObjectPtr<UInventoryItemData>>* PocketItems = GetPocketArrayByIndex(const_cast<UInventoryComponent*>(this), PocketIndex);
    if (!PocketItems) return false;

    for (UInventoryItemData* Other : *PocketItems)
    {
        if (!Other || Other == Ignored) continue;

        const int32* OtherPocketIdx = PocketIndexByItem.Find(Other);
        if (!OtherPocketIdx || *OtherPocketIdx != PocketIndex) continue;

        const FIntPoint* OtherCell = PocketCellByItem.Find(Other);
        if (!OtherCell) continue;

        const bool bOtherRot = PocketRotByItem.Contains(Other) ? PocketRotByItem[Other] : false;
        const int32 OtherSX = bOtherRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
        const int32 OtherSY = bOtherRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);

        const int32 Ax0 = StartX;
        const int32 Ay0 = StartY;
        const int32 Ax1 = StartX + SX;
        const int32 Ay1 = StartY + SY;

        const int32 Bx0 = OtherCell->X;
        const int32 By0 = OtherCell->Y;
        const int32 Bx1 = OtherCell->X + OtherSX;
        const int32 By1 = OtherCell->Y + OtherSY;

        const bool overlapX = !(Ax1 <= Bx0 || Bx1 <= Ax0);
        const bool overlapY = !(Ay1 <= By0 || By1 <= Ay0);
        if (overlapX && overlapY)
        {
            return false;
        }
    }
    return true;
}

bool UInventoryComponent::FindPlacementInPocket(int32 PocketIndex, const UInventoryItemData* Item, int32& OutX, int32& OutY, bool& bOutRot) const
{
    if (!Item) return false;
    const FIntPoint GS = GetPocketGridSize(PocketIndex);
    const int32 GX = FMath::Max(1, GS.X);
    const int32 GY = FMath::Max(1, GS.Y);

    for (int32 y = 0; y < GY; ++y)
    {
        for (int32 x = 0; x < GX; ++x)
        {
            int32 SX = FMath::Max(1, Item->SizeInCellsX);
            int32 SY = FMath::Max(1, Item->SizeInCellsY);
            if (IsRectFreeInPocket(PocketIndex, x, y, SX, SY, Item))
            {
                OutX = x;
                OutY = y;
                bOutRot = false;
                return true;
            }
            if (Item->bRotatable)
            {
                SX = FMath::Max(1, Item->SizeInCellsY);
                SY = FMath::Max(1, Item->SizeInCellsX);
                if (IsRectFreeInPocket(PocketIndex, x, y, SX, SY, Item))
                {
                    OutX = x;
                    OutY = y;
                    bOutRot = true;
                    return true;
                }
            }
        }
    }
    return false;
}

void UInventoryComponent::AuthorityRegisterPickupItem(UInventoryItemData* Item)
{
	RegisterInventoryItemForReplication(Item);
}

namespace
{
	static bool HasFreeWeaponEquipmentSlot(const UInventoryComponent* Inv)
	{
		if (!Inv)
		{
			return false;
		}
		static const EEquipmentSlotType WeaponSlots[] = {
			PrimaryWeapon, SecondaryWeapon, WeaponBack, Holster, Melee
		};
		for (const EEquipmentSlotType Slot : WeaponSlots)
		{
			if (!Inv->GetEquippedItem(Slot))
			{
				return true;
			}
		}
		return false;
	}

	static bool CanPlaceInEquipStorageGrids(const UEquippableItemData* Equip, const UInventoryItemData* It)
	{
		if (!Equip || !It || !Equip->bHasAdditionalStorage)
		{
			return false;
		}
		auto GetGridSizes = [](const UEquippableItemData* E) -> TArray<FIntPoint>
		{
			if (!E)
			{
				return {};
			}
			if (E->AdditionalGrids.Num() > 0)
			{
				return E->AdditionalGrids;
			}
			return { FIntPoint(FMath::Max(1, E->AdditionalGridSize.X), FMath::Max(1, E->AdditionalGridSize.Y)) };
		};
		auto GetItemGridIdx = [](const UEquippableItemData* E, const UInventoryItemData* Item) -> int32
		{
			if (!E || !Item)
			{
				return 0;
			}
			if (const int32* G = E->PersistentGridByItem.Find(Item))
			{
				return *G;
			}
			if (const int32* G2 = E->StoredGridByItem.Find(Item))
			{
				return *G2;
			}
			return 0;
		};
		auto IsRectFree = [&](const UEquippableItemData* E, int32 InGridIdx, int32 StartX, int32 StartY, int32 SX, int32 SY) -> bool
		{
			const TArray<FIntPoint> Grids = GetGridSizes(E);
			if (!Grids.IsValidIndex(InGridIdx))
			{
				return false;
			}
			const FIntPoint GS(FMath::Max(1, Grids[InGridIdx].X), FMath::Max(1, Grids[InGridIdx].Y));
			if (StartX < 0 || StartY < 0 || StartX + SX > GS.X || StartY + SY > GS.Y)
			{
				return false;
			}
			for (const TPair<TObjectPtr<UInventoryItemData>, FIntPoint>& Pair : E->StoredCellByItem)
			{
				const UInventoryItemData* Other = Pair.Key;
				if (!Other || Other == It)
				{
					continue;
				}
				if (GetItemGridIdx(E, Other) != InGridIdx)
				{
					continue;
				}
				const FIntPoint OtherCell = Pair.Value;
				const bool bOtherRot = E->PersistentRotByItem.Contains(Other)
					? E->PersistentRotByItem[Other]
					: (E->StoredRotByItem.Contains(Other) ? E->StoredRotByItem[Other] : false);
				const int32 OtherSX = bOtherRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
				const int32 OtherSY = bOtherRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);
				const bool overlapX = !(StartX + SX <= OtherCell.X || OtherCell.X + OtherSX <= StartX);
				const bool overlapY = !(StartY + SY <= OtherCell.Y || OtherCell.Y + OtherSY <= StartY);
				if (overlapX && overlapY)
				{
					return false;
				}
			}
			return true;
		};

		const TArray<FIntPoint> Grids = GetGridSizes(Equip);
		for (int32 g = 0; g < Grids.Num(); ++g)
		{
			const int32 GX = FMath::Max(1, Grids[g].X);
			const int32 GY = FMath::Max(1, Grids[g].Y);
			for (int32 y = 0; y < GY; ++y)
			{
				for (int32 x = 0; x < GX; ++x)
				{
					const int32 SX = FMath::Max(1, It->SizeInCellsX);
					const int32 SY = FMath::Max(1, It->SizeInCellsY);
					if (IsRectFree(Equip, g, x, y, SX, SY))
					{
						return true;
					}
					if (It->bRotatable)
					{
						if (IsRectFree(Equip, g, x, y, SY, SX))
						{
							return true;
						}
					}
				}
			}
		}
		return false;
	}
}

UEquippableItemData* UInventoryComponent::FindLooseUnequippedBySlot(const EEquipmentSlotType Slot) const
{
	auto Check = [Slot](const TArray<TObjectPtr<UInventoryItemData>>& Items) -> UEquippableItemData*
	{
		for (UInventoryItemData* It : Items)
		{
			if (UEquippableItemData* Eq = Cast<UEquippableItemData>(It))
			{
				if (!Eq->bIsEquipped && Eq->EquipmentSlot == Slot)
				{
					return Eq;
				}
			}
		}
		return nullptr;
	};
	if (UEquippableItemData* Found = Check(Pocket1Items)) { return Found; }
	if (UEquippableItemData* Found = Check(Pocket2Items)) { return Found; }
	if (UEquippableItemData* Found = Check(Pocket3Items)) { return Found; }
	if (UEquippableItemData* Found = Check(Pocket4Items)) { return Found; }
	if (UEquippableItemData* Found = Check(BeltStorageItems)) { return Found; }
	if (UEquippableItemData* Found = Check(BackpackItems)) { return Found; }
	for (const TPair<TObjectPtr<UEquippableItemData>, TArray<TObjectPtr<UInventoryItemData>>>& Pair : EquipmentStorage)
	{
		for (UInventoryItemData* It : Pair.Value)
		{
			if (UEquippableItemData* Eq = Cast<UEquippableItemData>(It))
			{
				if (!Eq->bIsEquipped && Eq->EquipmentSlot == Slot)
				{
					return Eq;
				}
			}
		}
	}
	return nullptr;
}

bool UInventoryComponent::CanPlaceInVestSectionStorage(const UEquippableItemData* Vest, const UInventoryItemData* Item) const
{
	if (!Vest || !Item || !Vest->bHasAdditionalStorage)
	{
		return false;
	}
	auto IsTallColumn = [](const int32 Col) { return Col == 2 || Col == 3; };
	const int32 ItemW = FMath::Max(1, Item->SizeInCellsX);
	const int32 ItemH = FMath::Max(1, Item->SizeInCellsY);
	if (ItemW == 2 && ItemH == 2)
	{
		return false;
	}
	auto IsRectFreeVest = [&](const int32 Col, const int32 StartY, const int32 SX, const int32 SY) -> bool
	{
		if (Col < 0 || Col >= 6 || StartY < 0)
		{
			return false;
		}
		const int32 ColHeight = IsTallColumn(Col) ? 2 : 1;
		if (StartY + SY > ColHeight)
		{
			return false;
		}
		for (const TPair<TObjectPtr<UInventoryItemData>, FIntPoint>& Pair : Vest->StoredCellByItem)
		{
			const UInventoryItemData* Other = Pair.Key;
			if (!Other || Other == Item)
			{
				continue;
			}
			const FIntPoint OtherCell = Pair.Value;
			const bool bOtherRot = Vest->PersistentRotByItem.Contains(Other)
				? Vest->PersistentRotByItem[Other]
				: (Vest->StoredRotByItem.Contains(Other) ? Vest->StoredRotByItem[Other] : false);
			const int32 OtherSX = bOtherRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
			const int32 OtherSY = bOtherRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);
			const bool overlapX = !(Col + SX <= OtherCell.X || OtherCell.X + OtherSX <= Col);
			const bool overlapY = !(StartY + SY <= OtherCell.Y || OtherCell.Y + OtherSY <= StartY);
			if (overlapX && overlapY)
			{
				return false;
			}
		}
		return true;
	};
	for (int32 col = 0; col < 6; ++col)
	{
		const int32 colHeight = IsTallColumn(col) ? 2 : 1;
		struct { int32 W; int32 H; } Candidates[2] = { { ItemW, ItemH }, { ItemH, ItemW } };
		for (const auto& C : Candidates)
		{
			if (C.W != 1 || C.H > colHeight)
			{
				continue;
			}
			for (int32 y = 0; y <= colHeight - C.H; ++y)
			{
				if (IsRectFreeVest(col, y, C.W, C.H))
				{
					return true;
				}
			}
		}
	}
	return false;
}

bool UInventoryComponent::CanPlaceInModStorageOwner(const UInventoryItemData* StorageOwner, const UInventoryItemData* Item) const
{
	if (!StorageOwner || !Item)
	{
		return false;
	}
	if (const UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(StorageOwner))
	{
		if (!Mod->bHasAdditionalStorage)
		{
			return false;
		}
	}
	else if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(StorageOwner))
	{
		if (!Eq->bHasAdditionalStorage)
		{
			return false;
		}
	}
	else
	{
		return false;
	}
	const int32 MaxG = InventoryStorageNet::MaxMiniGrids(StorageOwner);
	for (int32 G = 0; G < MaxG; ++G)
	{
		const FIntPoint GS = InventoryStorageNet::MiniGridSize(StorageOwner, G);
		for (int32 Y = 0; Y < GS.Y; ++Y)
		{
			for (int32 X = 0; X < GS.X; ++X)
			{
				const int32 SX = FMath::Max(1, Item->SizeInCellsX);
				const int32 SY = FMath::Max(1, Item->SizeInCellsY);
				if (InventoryStorageNet::IsAreaFree(StorageOwner, G, X, Y, SX, SY, Item))
				{
					return true;
				}
				if (Item->bRotatable && InventoryStorageNet::IsAreaFree(StorageOwner, G, X, Y, SY, SX, Item))
				{
					return true;
				}
			}
		}
	}
	return false;
}

bool UInventoryComponent::TryPlaceInModStorageOwner(UInventoryItemData* StorageOwner, UInventoryItemData* Item)
{
	if (!StorageOwner || !Item)
	{
		return false;
	}
	const bool bIsMod = Cast<UEquipModBaseItemData>(StorageOwner) != nullptr;
	const bool bIsEq = Cast<UEquippableItemData>(StorageOwner) != nullptr;
	if (!bIsMod && !bIsEq)
	{
		return false;
	}
	if (bIsMod && !Cast<UEquipModBaseItemData>(StorageOwner)->bHasAdditionalStorage)
	{
		return false;
	}
	if (bIsEq && !Cast<UEquippableItemData>(StorageOwner)->bHasAdditionalStorage)
	{
		return false;
	}

	const int32 MaxG = InventoryStorageNet::MaxMiniGrids(StorageOwner);
	for (int32 G = 0; G < MaxG; ++G)
	{
		const FIntPoint GS = InventoryStorageNet::MiniGridSize(StorageOwner, G);
		for (int32 Y = 0; Y < GS.Y; ++Y)
		{
			for (int32 X = 0; X < GS.X; ++X)
			{
				int32 SX = FMath::Max(1, Item->SizeInCellsX);
				int32 SY = FMath::Max(1, Item->SizeInCellsY);
				if (InventoryStorageNet::IsAreaFree(StorageOwner, G, X, Y, SX, SY, Item))
				{
					RemoveFromAnyStorage(Item);
					RegisterInventoryItemForReplication(Item);
					if (UEquippableItemData* Eq = Cast<UEquippableItemData>(StorageOwner))
					{
						AddToEquipmentStorage(Eq, Item);
					}
					if (UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(StorageOwner))
					{
						Mod->PersistentStorage.AddUnique(Item);
					}
					else if (UEquippableItemData* Eq = Cast<UEquippableItemData>(StorageOwner))
					{
						Eq->PersistentStorage.AddUnique(Item);
					}
					InventoryStorageNet::SetPlacement(StorageOwner, Item, G, FIntPoint(X, Y), false);
					return true;
				}
				if (Item->bRotatable)
				{
					SX = FMath::Max(1, Item->SizeInCellsY);
					SY = FMath::Max(1, Item->SizeInCellsX);
					if (InventoryStorageNet::IsAreaFree(StorageOwner, G, X, Y, SX, SY, Item))
					{
						RemoveFromAnyStorage(Item);
						RegisterInventoryItemForReplication(Item);
						if (UEquippableItemData* Eq = Cast<UEquippableItemData>(StorageOwner))
						{
							AddToEquipmentStorage(Eq, Item);
						}
						if (UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(StorageOwner))
						{
							Mod->PersistentStorage.AddUnique(Item);
						}
						else if (UEquippableItemData* Eq = Cast<UEquippableItemData>(StorageOwner))
						{
							Eq->PersistentStorage.AddUnique(Item);
						}
						InventoryStorageNet::SetPlacement(StorageOwner, Item, G, FIntPoint(X, Y), true);
						return true;
					}
				}
			}
		}
	}
	return false;
}

bool UInventoryComponent::CanPlaceInAnyEquippedModStorages(const UInventoryItemData* Item) const
{
	for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : EquipmentSlots)
	{
		const UEquippableItemData* Eq = Pair.Value;
		if (!Eq)
		{
			continue;
		}
		for (const FInstalledArmorMod& Im : Eq->InstalledMods)
		{
			if (Im.ModItemData && CanPlaceInModStorageOwner(Im.ModItemData, Item))
			{
				return true;
			}
		}
	}
	return false;
}

bool UInventoryComponent::TryPlaceInAnyEquippedModStorages(UInventoryItemData* Item)
{
	for (const TPair<TEnumAsByte<EEquipmentSlotType>, UEquippableItemData*>& Pair : EquipmentSlots)
	{
		UEquippableItemData* Eq = Pair.Value;
		if (!Eq)
		{
			continue;
		}
		for (const FInstalledArmorMod& Im : Eq->InstalledMods)
		{
			if (Im.ModItemData && TryPlaceInModStorageOwner(Im.ModItemData, Item))
			{
				return true;
			}
		}
	}
	return false;
}

bool UInventoryComponent::CanAcceptPickupItem(const UInventoryItemData* Item) const
{
	if (!Item)
	{
		return false;
	}

	// Проверяем, поместится ли предмет в рюкзак / пояс / разгрузку / гриды модов / карманы
	const bool bItemIsEquippable = Cast<UEquippableItemData>(Item) != nullptr;
	auto CanFitInGridStorage = [&]() -> bool
	{
		if (const UEquippableItemData* EquippedBackpack = GetEquippedItem(Backpack))
		{
			if (CanPlaceInEquipStorageGrids(EquippedBackpack, Item))
			{
				return true;
			}
		}
		if (const UEquippableItemData* EquippedBelt = GetEquippedItem(Belt))
		{
			if (CanPlaceInEquipStorageGrids(EquippedBelt, Item))
			{
				return true;
			}
		}
		if (const UEquippableItemData* EquippedVest = GetEquippedItem(Vest))
		{
			if (CanPlaceInVestSectionStorage(EquippedVest, Item))
			{
				return true;
			}
		}
		if (CanPlaceInAnyEquippedModStorages(Item))
		{
			return true;
		}
		// Рюкзак/пояс ещё не надеты, но лежат в инвентаре — после экипировки появятся гриды
		if (const UEquippableItemData* LooseBackpack = FindLooseUnequippedBySlot(Backpack))
		{
			if (CanPlaceInEquipStorageGrids(LooseBackpack, Item))
			{
				return true;
			}
		}
		if (const UEquippableItemData* LooseBelt = FindLooseUnequippedBySlot(Belt))
		{
			if (CanPlaceInEquipStorageGrids(LooseBelt, Item))
			{
				return true;
			}
		}
		// В `TryPickupItem` карманы заполняются только для НЕэкипируемых предметов.
		// Поэтому для экипируемых (в т.ч. оружия) карманная проверка здесь не нужна.
		if (!bItemIsEquippable)
		{
			for (int32 PocketIdx = 1; PocketIdx <= 4; ++PocketIdx)
			{
				int32 CellX = 0, CellY = 0;
				bool bRot = false;
				if (FindPlacementInPocket(PocketIdx, Item, CellX, CellY, bRot))
				{
					return true;
				}
			}
		}
		return false;
	};

	if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
	{
		EEquipmentSlotType TargetSlot = Eq->EquipmentSlot;
		if (Cast<UPistolBaseItemData>(Item))
		{
			TargetSlot = Holster;
		}

		// Оружие: свободный слот экипировки ИЛИ место в гридах
		if (Eq->IsA(UWeaponBaseItemData::StaticClass()))
		{
			if (HasFreeWeaponEquipmentSlot(this))
			{
				return true;
			}
			return CanFitInGridStorage();
		}

		// Разгрузка: слот Vest свободен ИЛИ место в гридах
		// НО если на броне установлены моды — экипировать нельзя, только в инвентарь
		if (TargetSlot == Vest)
		{
			const bool bVestSlotFree = !GetEquippedItem(Vest);
			const bool bArmorHasMods = [this]() -> bool
			{
				if (const UEquippableItemData* EquippedArmor = GetEquippedItem(Armor))
				{
					return EquippedArmor->InstalledMods.Num() > 0;
				}
				return false;
			}();
			if (bVestSlotFree && !bArmorHasMods)
			{
				return true;
			}
			return CanFitInGridStorage();
		}

		// Рюкзак / пояс: слот свободен ИЛИ место в гридах
		if (TargetSlot == Backpack || TargetSlot == Belt)
		{
			if (!GetEquippedItem(TargetSlot))
			{
				return true;
			}
			return CanFitInGridStorage();
		}

		// Остальная экипировка: слот свободен ИЛИ место в гридах
		if (!GetEquippedItem(TargetSlot))
		{
			return true;
		}
		return CanFitInGridStorage();
	}

	// Неэкипируемые предметы (патроны, моды и т.д.) — только в гриды / карманы
	return CanFitInGridStorage();
}

bool UInventoryComponent::TryPickupItem(UInventoryItemData* Item)
{
    if (!Item)
    {
        if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Red, TEXT("❌ TryPickupItem: Item is null"));
        return false;
    }

    RegisterInventoryItemForReplication(Item);

    /** После подбора нужно обновить RepItemPositions/RepPocketRows — иначе на клиенте TMap карманов пуст и UI скрывает предметы (см. UpdatePocketsGrid). */
    auto FinishPickupSuccess = [this]()
    {
        PushInventoryReplicationNow();
    };

    // Только гарантируем минимум 1x1, но НЕ меняем размер по внутреннему хранилищу.
    Item->SizeInCellsX = FMath::Max(1, Item->SizeInCellsX);
    Item->SizeInCellsY = FMath::Max(1, Item->SizeInCellsY);

    // 1) Если предмет экипируемый и слот свободен — экипируем
    if (UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
    {
        // Спец-правило для бронежилета:
        // - если слот Armor занят
        // - ИЛИ если это бронежилет с хотя бы одним модом и уже надета разгрузка
        //   кладём ТОЛЬКО в рюкзак (если он надет и есть место), иначе не подбираем
        const bool bArmorSlotOccupied = EquipmentSlots.Contains(Armor);
        const bool bArmorWithModsAndVestEquipped =
            (Eq->EquipmentSlot == Armor && Eq->InstalledMods.Num() > 0 && GetEquippedItem(Vest) != nullptr);

        if (Eq->EquipmentSlot == Armor && (bArmorSlotOccupied || bArmorWithModsAndVestEquipped))
        {
            if (UEquippableItemData* EquippedBackpack = GetEquippedItem(Backpack))
            {
                int32 CellX = 0, CellY = 0; bool bRot = false;
                // Воспользуемся той же раскладкой, что и для обычного помещения в рюкзак
                auto GetGridSize = [](const UEquippableItemData* Equip) -> FIntPoint
                {
                    if (!Equip) return FIntPoint(0,0);
                    const int32 GX = FMath::Max(1, Equip->AdditionalGridSize.X);
                    const int32 GY = FMath::Max(1, Equip->AdditionalGridSize.Y);
                    return FIntPoint(GX, GY);
                };
                auto IsRectFree = [&](const UEquippableItemData* Equip, int32 StartX, int32 StartY, int32 SX, int32 SY, const UInventoryItemData* Ignored) -> bool
                {
                    if (!Equip) return false;
                    const FIntPoint GS = GetGridSize(Equip);
                    if (StartX < 0 || StartY < 0) return false;
                    if (StartX + SX > GS.X || StartY + SY > GS.Y) return false;
                    for (const TPair<TObjectPtr<UInventoryItemData>, FIntPoint>& Pair : Equip->StoredCellByItem)
                    {
                        UInventoryItemData* Other = Pair.Key;
                        if (!Other || Other == Ignored) continue;
                        const FIntPoint OtherCell = Pair.Value;
                        const bool bOtherRot = Equip->PersistentRotByItem.Contains(Other) ? Equip->PersistentRotByItem[Other] : (Equip->StoredRotByItem.Contains(Other) ? Equip->StoredRotByItem[Other] : false);
                        const int32 OtherSX = bOtherRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
                        const int32 OtherSY = bOtherRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);
                        const bool overlapX = !(StartX + SX <= OtherCell.X || OtherCell.X + OtherSX <= StartX);
                        const bool overlapY = !(StartY + SY <= OtherCell.Y || OtherCell.Y + OtherSY <= StartY);
                        if (overlapX && overlapY) return false;
                    }
                    return true;
                };
                auto FindPlacement = [&](UEquippableItemData* Equip, const UInventoryItemData* It, int32& OutX, int32& OutY, bool& bOutRot) -> bool
                {
                    if (!Equip || !It || !Equip->bHasAdditionalStorage) return false;
                    const FIntPoint GS = GetGridSize(Equip);
                    for (int32 y = 0; y < GS.Y; ++y)
                    {
                        for (int32 x = 0; x < GS.X; ++x)
                        {
                            int32 SX = FMath::Max(1, It->SizeInCellsX);
                            int32 SY = FMath::Max(1, It->SizeInCellsY);
                            if (IsRectFree(Equip, x, y, SX, SY, It))
                            {
                                OutX = x; OutY = y; bOutRot = false; return true;
                            }
                            SX = FMath::Max(1, It->SizeInCellsY);
                            SY = FMath::Max(1, It->SizeInCellsX);
                            if (IsRectFree(Equip, x, y, SX, SY, It))
                            {
                                OutX = x; OutY = y; bOutRot = true; return true;
                            }
                        }
                    }
                    return false;
                };

                if (FindPlacement(EquippedBackpack, Item, CellX, CellY, bRot))
                {
                    RemoveFromAnyStorage(Item);
                    if (AddToEquipmentStorage(EquippedBackpack, Item))
                    {
                        EquippedBackpack->StoredCellByItem.Add(Item, FIntPoint(CellX, CellY));
                        EquippedBackpack->PersistentCellByItem.Add(Item, FIntPoint(CellX, CellY));
                        EquippedBackpack->StoredRotByItem.Add(Item, bRot);
                        EquippedBackpack->PersistentRotByItem.Add(Item, bRot);
                        FinishPickupSuccess();
                        return true;
                    }
                }
            }
            if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Yellow, TEXT("⚠️ Armor pickup failed: Armor slot occupied and no backpack space"));
            return false;
        }

        // Спец-правило для рюкзака (BackpackBase):
        // - если слот Backpack свободен: экипируем (ниже по общей логике)
        // - если слот Backpack занят: пытаемся положить рюкзак внутрь хранилища экипированного рюкзака
        //   (и НЕ кладём в карманы/жилет)
        if (Eq->EquipmentSlot == Backpack && EquipmentSlots.Contains(Backpack))
        {
            if (UEquippableItemData* EquippedBackpack = GetEquippedItem(Backpack))
            {
                int32 GridIdx = 0;
                int32 CellX = 0, CellY = 0; bool bRot = false;
                auto GetGridSizes = [](const UEquippableItemData* Equip) -> TArray<FIntPoint>
                {
                    if (!Equip) return {};
                    if (Equip->AdditionalGrids.Num() > 0) return Equip->AdditionalGrids;
                    return { FIntPoint(FMath::Max(1, Equip->AdditionalGridSize.X), FMath::Max(1, Equip->AdditionalGridSize.Y)) };
                };
                auto GetItemGridIdx = [](const UEquippableItemData* Equip, const UInventoryItemData* It) -> int32
                {
                    if (!Equip || !It) return 0;
                    if (const int32* G = Equip->PersistentGridByItem.Find(It)) return *G;
                    if (const int32* G2 = Equip->StoredGridByItem.Find(It)) return *G2;
                    return 0;
                };
                auto IsRectFree = [&](const UEquippableItemData* Equip, int32 InGridIdx, int32 StartX, int32 StartY, int32 SX, int32 SY, const UInventoryItemData* Ignored) -> bool
                {
                    if (!Equip) return false;
                    const TArray<FIntPoint> Grids = GetGridSizes(Equip);
                    if (!Grids.IsValidIndex(InGridIdx)) return false;
                    const FIntPoint GS(FMath::Max(1, Grids[InGridIdx].X), FMath::Max(1, Grids[InGridIdx].Y));
                    if (StartX < 0 || StartY < 0) return false;
                    if (StartX + SX > GS.X || StartY + SY > GS.Y) return false;
                    for (const TPair<TObjectPtr<UInventoryItemData>, FIntPoint>& Pair : Equip->StoredCellByItem)
                    {
                        UInventoryItemData* Other = Pair.Key;
                        if (!Other || Other == Ignored) continue;
                        if (GetItemGridIdx(Equip, Other) != InGridIdx) continue;
                        const FIntPoint OtherCell = Pair.Value;
                        const bool bOtherRot = Equip->PersistentRotByItem.Contains(Other) ? Equip->PersistentRotByItem[Other] : (Equip->StoredRotByItem.Contains(Other) ? Equip->StoredRotByItem[Other] : false);
                        const int32 OtherSX = bOtherRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
                        const int32 OtherSY = bOtherRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);
                        const bool overlapX = !(StartX + SX <= OtherCell.X || OtherCell.X + OtherSX <= StartX);
                        const bool overlapY = !(StartY + SY <= OtherCell.Y || OtherCell.Y + OtherSY <= StartY);
                        if (overlapX && overlapY) return false;
                    }
                    return true;
                };
                auto FindPlacement = [&](UEquippableItemData* Equip, const UInventoryItemData* It, int32& OutGridIdx, int32& OutX, int32& OutY, bool& bOutRot) -> bool
                {
                    if (!Equip || !It || !Equip->bHasAdditionalStorage) return false;
                    const TArray<FIntPoint> Grids = GetGridSizes(Equip);
                    for (int32 g = 0; g < Grids.Num(); ++g)
                    {
                        const int32 GX = FMath::Max(1, Grids[g].X);
                        const int32 GY = FMath::Max(1, Grids[g].Y);
                        for (int32 y = 0; y < GY; ++y)
                        {
                            for (int32 x = 0; x < GX; ++x)
                            {
                                int32 SX = FMath::Max(1, It->SizeInCellsX);
                                int32 SY = FMath::Max(1, It->SizeInCellsY);
                                if (IsRectFree(Equip, g, x, y, SX, SY, It))
                                {
                                    OutGridIdx = g; OutX = x; OutY = y; bOutRot = false; return true;
                                }
                                if (It->bRotatable)
                                {
                                    SX = FMath::Max(1, It->SizeInCellsY);
                                    SY = FMath::Max(1, It->SizeInCellsX);
                                    if (IsRectFree(Equip, g, x, y, SX, SY, It))
                                    {
                                        OutGridIdx = g; OutX = x; OutY = y; bOutRot = true; return true;
                                    }
                                }
                            }
                        }
                    }
                    return false;
                };

                if (FindPlacement(EquippedBackpack, Item, GridIdx, CellX, CellY, bRot))
                {
                    RemoveFromAnyStorage(Item);
                    if (AddToEquipmentStorage(EquippedBackpack, Item))
                    {
                        EquippedBackpack->StoredGridByItem.Add(Item, GridIdx);
                        EquippedBackpack->PersistentGridByItem.Add(Item, GridIdx);
                        EquippedBackpack->StoredCellByItem.Add(Item, FIntPoint(CellX, CellY));
                        EquippedBackpack->PersistentCellByItem.Add(Item, FIntPoint(CellX, CellY));
                        EquippedBackpack->StoredRotByItem.Add(Item, bRot);
                        EquippedBackpack->PersistentRotByItem.Add(Item, bRot);
                        FinishPickupSuccess();
                        return true;
                    }
                }
            }

            if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Yellow, TEXT("⚠️ Backpack pickup failed: Backpack slot occupied and no backpack storage space"));
            return false;
        }

        // Спец-правило для жилета (VestBase):
        // - если слот Vest занят ИЛИ на бронежилете уже стоят моды:
        //   кладём ТОЛЬКО в хранилище надетого рюкзака (если он надет и есть место), иначе не подбираем
        if (Eq->EquipmentSlot == Vest &&
            (EquipmentSlots.Contains(Vest) ||
             ([this]() -> bool
             {
                 if (UEquippableItemData* EquippedArmor = GetEquippedItem(Armor))
                 {
                     return EquippedArmor->InstalledMods.Num() > 0;
                 }
                 return false;
             })()))
        {
            if (UEquippableItemData* EquippedBackpack = GetEquippedItem(Backpack))
            {
                int32 GridIdx = 0;
                int32 CellX = 0, CellY = 0; bool bRot = false;
                auto GetGridSizes = [](const UEquippableItemData* Equip) -> TArray<FIntPoint>
                {
                    if (!Equip) return {};
                    if (Equip->AdditionalGrids.Num() > 0) return Equip->AdditionalGrids;
                    return { FIntPoint(FMath::Max(1, Equip->AdditionalGridSize.X), FMath::Max(1, Equip->AdditionalGridSize.Y)) };
                };
                auto GetItemGridIdx = [](const UEquippableItemData* Equip, const UInventoryItemData* It) -> int32
                {
                    if (!Equip || !It) return 0;
                    if (const int32* G = Equip->PersistentGridByItem.Find(It)) return *G;
                    if (const int32* G2 = Equip->StoredGridByItem.Find(It)) return *G2;
                    return 0;
                };
                auto IsRectFree = [&](const UEquippableItemData* Equip, int32 StartX, int32 StartY, int32 SX, int32 SY, const UInventoryItemData* Ignored) -> bool
                {
                    if (!Equip) return false;
                    const TArray<FIntPoint> Grids = GetGridSizes(Equip);
                    if (!Grids.IsValidIndex(GridIdx)) return false;
                    const FIntPoint GS(FMath::Max(1, Grids[GridIdx].X), FMath::Max(1, Grids[GridIdx].Y));
                    if (StartX < 0 || StartY < 0) return false;
                    if (StartX + SX > GS.X || StartY + SY > GS.Y) return false;
                    for (const TPair<TObjectPtr<UInventoryItemData>, FIntPoint>& Pair : Equip->StoredCellByItem)
                    {
                        UInventoryItemData* Other = Pair.Key;
                        if (!Other || Other == Ignored) continue;
                        if (GetItemGridIdx(Equip, Other) != GridIdx) continue;
                        const FIntPoint OtherCell = Pair.Value;
                        const bool bOtherRot = Equip->PersistentRotByItem.Contains(Other) ? Equip->PersistentRotByItem[Other] : (Equip->StoredRotByItem.Contains(Other) ? Equip->StoredRotByItem[Other] : false);
                        const int32 OtherSX = bOtherRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
                        const int32 OtherSY = bOtherRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);
                        const bool overlapX = !(StartX + SX <= OtherCell.X || OtherCell.X + OtherSX <= StartX);
                        const bool overlapY = !(StartY + SY <= OtherCell.Y || OtherCell.Y + OtherSY <= StartY);
                        if (overlapX && overlapY) return false;
                    }
                    return true;
                };
                auto FindPlacement = [&](UEquippableItemData* Equip, const UInventoryItemData* It, int32& OutX, int32& OutY, bool& bOutRot) -> bool
                {
                    if (!Equip || !It || !Equip->bHasAdditionalStorage) return false;
                    const TArray<FIntPoint> Grids = GetGridSizes(Equip);
                    for (int32 g = 0; g < Grids.Num(); ++g)
                    {
                        GridIdx = g;
                        const int32 GX = FMath::Max(1, Grids[g].X);
                        const int32 GY = FMath::Max(1, Grids[g].Y);
                        for (int32 y = 0; y < GY; ++y)
                        {
                            for (int32 x = 0; x < GX; ++x)
                            {
                                int32 SX = FMath::Max(1, It->SizeInCellsX);
                                int32 SY = FMath::Max(1, It->SizeInCellsY);
                                if (IsRectFree(Equip, x, y, SX, SY, It))
                                {
                                    OutX = x; OutY = y; bOutRot = false; return true;
                                }
                                if (It->bRotatable)
                                {
                                    SX = FMath::Max(1, It->SizeInCellsY);
                                    SY = FMath::Max(1, It->SizeInCellsX);
                                    if (IsRectFree(Equip, x, y, SX, SY, It))
                                    {
                                        OutX = x; OutY = y; bOutRot = true; return true;
                                    }
                                }
                            }
                        }
                    }
                    return false;
                };

                if (FindPlacement(EquippedBackpack, Item, CellX, CellY, bRot))
                {
                    RemoveFromAnyStorage(Item);
                    if (AddToEquipmentStorage(EquippedBackpack, Item))
                    {
                        EquippedBackpack->StoredGridByItem.Add(Item, GridIdx);
                        EquippedBackpack->PersistentGridByItem.Add(Item, GridIdx);
                        EquippedBackpack->StoredCellByItem.Add(Item, FIntPoint(CellX, CellY));
                        EquippedBackpack->PersistentCellByItem.Add(Item, FIntPoint(CellX, CellY));
                        EquippedBackpack->StoredRotByItem.Add(Item, bRot);
                        EquippedBackpack->PersistentRotByItem.Add(Item, bRot);
                        FinishPickupSuccess();
                        return true;
                    }
                }
            }

            if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Yellow, TEXT("⚠️ Vest pickup failed: Vest slot occupied and no backpack storage space"));
            return false;
        }

        // Оружие (WeaponBase): первый свободный слот — ремень → спина → кобура → холодное.
        if (Eq->IsA(UWeaponBaseItemData::StaticClass()))
        {
            static const EEquipmentSlotType WeaponSlotOrder[] = {
                PrimaryWeapon, SecondaryWeapon, WeaponBack, Holster, Melee
            };
            for (EEquipmentSlotType TrySlot : WeaponSlotOrder)
            {
                // EquipmentSlots может содержать ключи с nullptr; для проверки занятости используем GetEquippedItem.
                if (!GetEquippedItem(TrySlot))
                {
                    AWeaponBase::ApplyWeaponSlotToEquippableData(Eq, TrySlot);
                    break;
                }
            }
        }

        if (!GetEquippedItem(Eq->EquipmentSlot))
        {
            BackpackItems.Add(Item);
            const bool bEquipped = EquipItemFromInventory(Eq);
            if (!bEquipped)
            {
                RemoveSpecificFromBackpack(Item);
            }
            return bEquipped;
        }
    }

    // Вспомогательные лямбды для проверки размещения в гриде экипировки
    auto GetGridSize = [](const UEquippableItemData* Equip) -> FIntPoint
    {
        if (!Equip) return FIntPoint(0,0);
        const int32 GX = FMath::Max(1, Equip->AdditionalGridSize.X);
        const int32 GY = FMath::Max(1, Equip->AdditionalGridSize.Y);
        return FIntPoint(GX, GY);
    };

    auto IsRectFree = [&](const UEquippableItemData* Equip, int32 StartX, int32 StartY, int32 SX, int32 SY, const UInventoryItemData* Ignored) -> bool
    {
        if (!Equip) return false;
        const FIntPoint GS = GetGridSize(Equip);
        if (StartX < 0 || StartY < 0) return false;
        if (StartX + SX > GS.X || StartY + SY > GS.Y) return false;
        for (const TPair<TObjectPtr<UInventoryItemData>, FIntPoint>& Pair : Equip->StoredCellByItem)
        {
            UInventoryItemData* Other = Pair.Key;
            if (!Other || Other == Ignored) continue;
            const FIntPoint OtherCell = Pair.Value;
            const bool bOtherRot = Equip->PersistentRotByItem.Contains(Other) ? Equip->PersistentRotByItem[Other] : (Equip->StoredRotByItem.Contains(Other) ? Equip->StoredRotByItem[Other] : false);
            const int32 OtherSX = bOtherRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
            const int32 OtherSY = bOtherRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);
            const bool overlapX = !(StartX + SX <= OtherCell.X || OtherCell.X + OtherSX <= StartX);
            const bool overlapY = !(StartY + SY <= OtherCell.Y || OtherCell.Y + OtherSY <= StartY);
            if (overlapX && overlapY) return false;
        }
        return true;
    };

    auto FindPlacement = [&](UEquippableItemData* Equip, const UInventoryItemData* It, int32& OutX, int32& OutY, bool& bOutRot) -> bool
    {
        if (!Equip || !It || !Equip->bHasAdditionalStorage) return false;
        const FIntPoint GS = GetGridSize(Equip);
        // Перебираем клетки слева-вверх → справа-вниз
        for (int32 y = 0; y < GS.Y; ++y)
        {
            for (int32 x = 0; x < GS.X; ++x)
            {
                // Сначала без поворота
                int32 SX = FMath::Max(1, It->SizeInCellsX);
                int32 SY = FMath::Max(1, It->SizeInCellsY);
                if (IsRectFree(Equip, x, y, SX, SY, It))
                {
                    OutX = x; OutY = y; bOutRot = false; return true;
                }
                // Затем с поворотом
                SX = FMath::Max(1, It->SizeInCellsY);
                SY = FMath::Max(1, It->SizeInCellsX);
                if (IsRectFree(Equip, x, y, SX, SY, It))
                {
                    OutX = x; OutY = y; bOutRot = true; return true;
                }
            }
        }
        return false;
    };

    // 2) Пытаемся положить в карманы.
    // Важно: сюда попадают ТОЛЬКО неэкипируемые предметы. Размер (в т.ч. модов с большим хранилищем)
    // учитывается в FindPlacementInPocket: если габариты предмета больше, чем грид кармана, он просто не влезет.
    {
        const bool bIsEquippable = Cast<UEquippableItemData>(Item) != nullptr;
        if (!bIsEquippable)
        {
            for (int32 PocketIdx = 1; PocketIdx <= 4; ++PocketIdx)
            {
                int32 CellX = 0, CellY = 0;
                bool bRot = false;
                if (FindPlacementInPocket(PocketIdx, Item, CellX, CellY, bRot))
                {
                    RemoveFromAnyStorage(Item);
                    if (TArray<TObjectPtr<UInventoryItemData>>* Target = GetPocketArrayByIndex(this, PocketIdx))
                    {
                        Target->Add(Item);
                        PocketIndexByItem.Add(Item, PocketIdx);
                        PocketCellByItem.Add(Item, FIntPoint(CellX, CellY));
                        PocketRotByItem.Add(Item, bRot);
                        FinishPickupSuccess();
                        return true;
                    }
                }
            }
        }
    }

    // Вспомогательные лямбды: мультигрид для рюкзака и пояса (AdditionalGrids / AdditionalGridSize).
    auto GetGridSizesForEquipStorage = [](const UEquippableItemData* Equip) -> TArray<FIntPoint>
    {
        if (!Equip) return {};
        if (Equip->AdditionalGrids.Num() > 0) return Equip->AdditionalGrids;
        return { FIntPoint(FMath::Max(1, Equip->AdditionalGridSize.X), FMath::Max(1, Equip->AdditionalGridSize.Y)) };
    };
    auto GetItemGridIdxForEquipStorage = [](const UEquippableItemData* Equip, const UInventoryItemData* It) -> int32
    {
        if (!Equip || !It) return 0;
        if (const int32* G = Equip->PersistentGridByItem.Find(It)) return *G;
        if (const int32* G2 = Equip->StoredGridByItem.Find(It)) return *G2;
        return 0;
    };
    auto IsRectFreeInEquipStorageGrid = [&](const UEquippableItemData* Equip, int32 InGridIdx, int32 StartX, int32 StartY, int32 SX, int32 SY, const UInventoryItemData* Ignored) -> bool
    {
        if (!Equip) return false;
        const TArray<FIntPoint> Grids = GetGridSizesForEquipStorage(Equip);
        if (!Grids.IsValidIndex(InGridIdx)) return false;
        const FIntPoint GS(FMath::Max(1, Grids[InGridIdx].X), FMath::Max(1, Grids[InGridIdx].Y));
        if (StartX < 0 || StartY < 0) return false;
        if (StartX + SX > GS.X || StartY + SY > GS.Y) return false;
        for (const TPair<TObjectPtr<UInventoryItemData>, FIntPoint>& Pair : Equip->StoredCellByItem)
        {
            UInventoryItemData* Other = Pair.Key;
            if (!Other || Other == Ignored) continue;
            if (GetItemGridIdxForEquipStorage(Equip, Other) != InGridIdx) continue;
            const FIntPoint OtherCell = Pair.Value;
            const bool bOtherRot = Equip->PersistentRotByItem.Contains(Other) ? Equip->PersistentRotByItem[Other] : (Equip->StoredRotByItem.Contains(Other) ? Equip->StoredRotByItem[Other] : false);
            const int32 OtherSX = bOtherRot ? FMath::Max(1, Other->SizeInCellsY) : FMath::Max(1, Other->SizeInCellsX);
            const int32 OtherSY = bOtherRot ? FMath::Max(1, Other->SizeInCellsX) : FMath::Max(1, Other->SizeInCellsY);
            const bool overlapX = !(StartX + SX <= OtherCell.X || OtherCell.X + OtherSX <= StartX);
            const bool overlapY = !(StartY + SY <= OtherCell.Y || OtherCell.Y + OtherSY <= StartY);
            if (overlapX && overlapY) return false;
        }
        return true;
    };
    auto FindPlacementInEquipStorageGrids = [&](UEquippableItemData* Equip, const UInventoryItemData* It, int32& OutGridIdx, int32& OutX, int32& OutY, bool& bOutRot) -> bool
    {
        if (!Equip || !It || !Equip->bHasAdditionalStorage) return false;
        const TArray<FIntPoint> Grids = GetGridSizesForEquipStorage(Equip);
        for (int32 g = 0; g < Grids.Num(); ++g)
        {
            const int32 GX = FMath::Max(1, Grids[g].X);
            const int32 GY = FMath::Max(1, Grids[g].Y);
            for (int32 y = 0; y < GY; ++y)
            {
                for (int32 x = 0; x < GX; ++x)
                {
                    int32 SX = FMath::Max(1, It->SizeInCellsX);
                    int32 SY = FMath::Max(1, It->SizeInCellsY);
                    if (IsRectFreeInEquipStorageGrid(Equip, g, x, y, SX, SY, It))
                    {
                        OutGridIdx = g; OutX = x; OutY = y; bOutRot = false; return true;
                    }
                    if (It->bRotatable)
                    {
                        SX = FMath::Max(1, It->SizeInCellsY);
                        SY = FMath::Max(1, It->SizeInCellsX);
                        if (IsRectFreeInEquipStorageGrid(Equip, g, x, y, SX, SY, It))
                        {
                            OutGridIdx = g; OutX = x; OutY = y; bOutRot = true; return true;
                        }
                    }
                }
            }
        }
        return false;
    };

    // 3) Пытаемся положить в рюкзак с проверкой соседних свободных клеток и автоповоротом
    if (UEquippableItemData* EquippedBackpack = GetEquippedItem(Backpack))
    {
        int32 GridIdx = 0;
        int32 CellX = 0, CellY = 0;
        bool bRot = false;

        if (FindPlacementInEquipStorageGrids(EquippedBackpack, Item, GridIdx, CellX, CellY, bRot))
        {
            RemoveFromAnyStorage(Item);
            if (AddToEquipmentStorage(EquippedBackpack, Item))
            {
                EquippedBackpack->StoredGridByItem.Add(Item, GridIdx);
                EquippedBackpack->PersistentGridByItem.Add(Item, GridIdx);
                EquippedBackpack->StoredCellByItem.Add(Item, FIntPoint(CellX, CellY));
                EquippedBackpack->PersistentCellByItem.Add(Item, FIntPoint(CellX, CellY));
                EquippedBackpack->StoredRotByItem.Add(Item, bRot);
                EquippedBackpack->PersistentRotByItem.Add(Item, bRot);
                FinishPickupSuccess();
                return true;
            }
        }
    }

    // 3b) Слот Belt: хранилище надетого пояса (мультигрид как у рюкзака). Подсумки в смысле геймплея — модули на броне (EquipMod), не этот слот.
    if (UEquippableItemData* EquippedBelt = GetEquippedItem(Belt))
    {
        int32 GridIdx = 0;
        int32 CellX = 0, CellY = 0;
        bool bRot = false;
        if (FindPlacementInEquipStorageGrids(EquippedBelt, Item, GridIdx, CellX, CellY, bRot))
        {
            RemoveFromAnyStorage(Item);
            if (AddToEquipmentStorage(EquippedBelt, Item))
            {
                EquippedBelt->StoredGridByItem.Add(Item, GridIdx);
                EquippedBelt->PersistentGridByItem.Add(Item, GridIdx);
                EquippedBelt->StoredCellByItem.Add(Item, FIntPoint(CellX, CellY));
                EquippedBelt->PersistentCellByItem.Add(Item, FIntPoint(CellX, CellY));
                EquippedBelt->StoredRotByItem.Add(Item, bRot);
                EquippedBelt->PersistentRotByItem.Add(Item, bRot);
                FinishPickupSuccess();
                return true;
            }
        }
    }

    // 4) Пытаемся положить в жилет: ширина секции всегда 1, колонки 2 и 3 (0-based) имеют высоту 2, остальные высота 1
    if (UEquippableItemData* EquippedVest = GetEquippedItem(Vest))
    {
        auto IsTallColumn = [](int32 Col) { return Col == 2 || Col == 3; };
        const int32 ItemW = FMath::Max(1, Item->SizeInCellsX);
        const int32 ItemH = FMath::Max(1, Item->SizeInCellsY);
        // 2x2 никогда не влезет в секции жилета (ширина секции = 1)
        if (!(ItemW == 2 && ItemH == 2))
        {
            // Перебираем колонки 0..5
            for (int32 col = 0; col < 6; ++col)
            {
                const int32 colHeight = IsTallColumn(col) ? 2 : 1;
                // Кандидаты ориентаций: только ширина 1 допустима
                struct { int32 W; int32 H; bool bRot; } Candidates[2] = {
                    { ItemW, ItemH, false },
                    { ItemH, ItemW, true }
                };
                for (const auto& C : Candidates)
                {
                    if (C.W != 1) continue; // ширина секции строго 1
                    if (C.H > colHeight) continue; // не помещается по высоте в эту колонку
                    const int32 startYMax = colHeight - C.H;
                    for (int32 y = 0; y <= startYMax; ++y)
                    {
                        if (IsRectFree(EquippedVest, col, y, C.W, C.H, Item))
                        {
                            // Нашли место
                            RemoveFromAnyStorage(Item);
                            if (AddToEquipmentStorage(EquippedVest, Item))
                            {
                                EquippedVest->StoredCellByItem.Add(Item, FIntPoint(col, y));
                                EquippedVest->PersistentCellByItem.Add(Item, FIntPoint(col, y));
                                EquippedVest->StoredRotByItem.Add(Item, C.bRot);
                                EquippedVest->PersistentRotByItem.Add(Item, C.bRot);
                                FinishPickupSuccess();
                                return true;
                            }
                            else
                            {
                                // Если добавить в хранилище не удалось — прекращаем поиск
                                break;
                            }
                        }
                    }
                }
            }
        }
    }

	// 5) Гриды установленных модов на экипировке (подсумки и т.п.)
	if (TryPlaceInAnyEquippedModStorages(Item))
	{
		PushInventoryReplicationNow();
		return true;
	}

    return false;
}

bool UInventoryComponent::UninstallArmorMod(UEquippableItemData* ArmorItemData, int32 InstalledModIndex)
{
    if (!ArmorItemData || InstalledModIndex < 0 || InstalledModIndex >= ArmorItemData->InstalledMods.Num())
    {
        return false;
    }

    // Предмет может быть модифицируемым в разных слотах (Armor/Vest/Belt/...). 
    // Изначально эта функция проверяла только Armor, поэтому для Belt “ничего не происходило”.
    EEquipmentSlotType EquippedSlot = EEquipmentSlotType::None;
    for (const auto& It : EquipmentSlots)
    {
        if (It.Value == ArmorItemData)
        {
            EquippedSlot = It.Key.GetValue();
            break;
        }
    }

    const bool bIsEquipped = (EquippedSlot != EEquipmentSlotType::None);
    const bool bInBackpack = BackpackItems.Contains(ArmorItemData);
    if (!bIsEquipped && !bInBackpack)
        return false;

    UInventoryItemData* RemovedMod = ArmorItemData->UninstallMod(InstalledModIndex);
    if (!RemovedMod)
    {
        return false;
    }

    if (TryPickupItem(RemovedMod))
    {
        if (bIsEquipped)
        {
            if (ACharacter* OwnerChar = Cast<ACharacter>(GetOwner()))
            {
                if (UEquipmentComponent* EquipComp = OwnerChar->FindComponentByClass<UEquipmentComponent>())
                {
                    EquipComp->RefreshEquippedItemMods(EquippedSlot);
                }
            }
        }
        return true;
    }

    // Не хватило места — выбрасываем мод в мир
    ACharacter* OwnerChar = Cast<ACharacter>(GetOwner());
    if (!OwnerChar) return true; // мод уже снят с брони, считаем успехом
    UWorld* World = OwnerChar->GetWorld();
    if (!World) return true;

    const FVector SpawnLoc = OwnerChar->GetActorLocation() + OwnerChar->GetActorForwardVector() * 80.f;
    FVector ViewLoc;
    FRotator ViewRot;
    OwnerChar->GetActorEyesViewPoint(ViewLoc, ViewRot);
    FActorSpawnParameters S;
    S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

    if (TSubclassOf<AActor> DropClass = GetPickupClassForItem_Internal(RemovedMod))
    {
        if (AActor* SpawnedActor = World->SpawnActor<AActor>(DropClass, SpawnLoc, ViewRot, S))
        {
            if (APickupBase* Spawned = Cast<APickupBase>(SpawnedActor))
            {
                DetachInventoryItemForWorldActor(RemovedMod, Spawned);
                Spawned->ItemInstance = RemovedMod;
                Spawned->ApplyItemInstanceVisuals();
            }
            else if (AEquipmentBase* AsEquip = Cast<AEquipmentBase>(SpawnedActor))
            {
                DetachInventoryItemForWorldActor(RemovedMod, AsEquip);
                AsEquip->ItemInstance = RemovedMod;
                AsEquip->ApplyItemInstanceVisuals();
            }
        }
    }

    if (bIsEquipped)
    {
        if (UEquipmentComponent* EquipComp = OwnerChar->FindComponentByClass<UEquipmentComponent>())
        {
            EquipComp->RefreshEquippedItemMods(EquippedSlot);
        }
    }
    PushInventoryReplicationNow();
    return true;
}

bool UInventoryComponent::MoveItemToVest(UInventoryItemData* Item)
{
    if (!Item) return false;
    if (UEquippableItemData* EquippedVest = GetEquippedItem(Vest))
    {
        // Удаляем из ВСЕХ возможных мест хранения (включая карманы/пояс),
        // иначе предмет может дублироваться (например, остаться в кармане и одновременно оказаться в жилете).
        RemoveFromAnyStorage(Item);
        // Пытаемся положить в жилет
        if (EquippedVest->bHasAdditionalStorage)
        {
            return AddToEquipmentStorage(EquippedVest, Item);
        }
    }
    return false;
}

bool UInventoryComponent::MoveItemToPocket(int32 PocketIndex, UInventoryItemData* Item)
{
    if (!Item) return false;

    // В карман не кладём экипируемые предметы (броня, оружие и т.п.).
    const bool bIsEquippable = Cast<UEquippableItemData>(Item) != nullptr;
    if (bIsEquippable)
    {
        return false;
    }
    Item->SizeInCellsX = FMath::Max(1, Item->SizeInCellsX);
    Item->SizeInCellsY = FMath::Max(1, Item->SizeInCellsY);

    // ВАЖНО: если предмет был экипирован (лежит в слоте), сперва снимаем его,
    // иначе он останется в слоте и продублируется в кармане.
    // RemoveFromAnyStorage() умеет снимать экипированные предметы без выбрасывания в мир.
    RemoveFromAnyStorage(Item);

    if (PocketIndex < 1 || PocketIndex > 4)
    {
        return false;
    }

    // Ищем первое подходящее место в указанном кармане, как в жилете/рюкзаке.
    int32 CellX = 0, CellY = 0;
    bool bRot = false;
    if (!FindPlacementInPocket(PocketIndex, Item, CellX, CellY, bRot))
    {
        return false;
    }

    if (TArray<TObjectPtr<UInventoryItemData>>* Target = GetPocketArrayByIndex(this, PocketIndex))
    {
        RegisterInventoryItemForReplication(Item);
        Target->Add(Item);
        PocketIndexByItem.Add(Item, PocketIndex);
        PocketCellByItem.Add(Item, FIntPoint(CellX, CellY));
        PocketRotByItem.Add(Item, bRot);
        return true;
    }

    return false;
}

bool UInventoryComponent::MoveItemToPocketAt(int32 PocketIndex, int32 CellX, int32 CellY, bool bRotated, UInventoryItemData* Item)
{
    if (!Item) return false;

    // В карман не кладём экипируемые предметы.
    const bool bIsEquippable = Cast<UEquippableItemData>(Item) != nullptr;
    if (bIsEquippable)
    {
        return false;
    }
    Item->SizeInCellsX = FMath::Max(1, Item->SizeInCellsX);
    Item->SizeInCellsY = FMath::Max(1, Item->SizeInCellsY);

    if (PocketIndex < 1 || PocketIndex > 4)
    {
        return false;
    }

    // Размер предмета с учётом поворота
    const int32 SX = bRotated ? FMath::Max(1, Item->SizeInCellsY) : FMath::Max(1, Item->SizeInCellsX);
    const int32 SY = bRotated ? FMath::Max(1, Item->SizeInCellsX) : FMath::Max(1, Item->SizeInCellsY);
    // Проверяем, свободен ли прямоугольник в кармане (игнорируя сам предмет, если он уже там лежит)
    if (!IsRectFreeInPocket(PocketIndex, CellX, CellY, SX, SY, Item))
    {
        return false;
    }

    // Теперь можно безопасно удалить предмет из всех хранилищ и положить его в новый карман/ячейку
    if (const ABTZBaseCharacter* CorpseOwner = Cast<ABTZBaseCharacter>(GetOwner()))
    {
        if (CorpseOwner->IsDead())
        {
            if (UWorld* W = GetWorld())
            {
                CorpseLootNet::RemoveItemFromEverywhere(W, Item);
            }
        }
        else
        {
            RemoveFromAnyStorage(Item);
        }
    }
    else
    {
        RemoveFromAnyStorage(Item);
    }

    if (TArray<TObjectPtr<UInventoryItemData>>* Target = GetPocketArrayByIndex(this, PocketIndex))
    {
        RegisterInventoryItemForReplication(Item);
        Target->Add(Item);
        PocketIndexByItem.Add(Item, PocketIndex);
        PocketCellByItem.Add(Item, FIntPoint(CellX, CellY));
        PocketRotByItem.Add(Item, bRotated);
        PushInventoryReplicationNow();
        return true;
    }

    return false;
}

void UInventoryComponent::AuthorityClearInventoryForSaveRestore()
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	TArray<UInventoryItemData*> ItemsToDestroy;
	ItemsToDestroy.Reserve(RegisteredInvItemsForReplication.Num());
	for (UInventoryItemData* Item : RegisteredInvItemsForReplication)
	{
		if (Item)
		{
			ItemsToDestroy.Add(Item);
			UnregisterInventoryItemFromReplication(Item);
		}
	}

	EquipmentSlots.Empty();
	EquipmentStorage.Empty();
	BackpackItems.Empty();
	BeltStorageItems.Empty();
	Pocket1Items.Empty();
	Pocket2Items.Empty();
	Pocket3Items.Empty();
	Pocket4Items.Empty();
	ItemPositions.Empty();
	PocketIndexByItem.Empty();
	PocketCellByItem.Empty();
	PocketRotByItem.Empty();
	RepEquipmentSlots.Reset();
	RepEquipmentMirror.Reset();
	RepItemPositions.Reset();
	RepPocketRows.Reset();

	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (UEquipmentComponent* Eq = Character->FindComponentByClass<UEquipmentComponent>())
		{
			Eq->SyncFromInventoryEquipmentSlots(this);
		}
	}

	for (UInventoryItemData* Item : ItemsToDestroy)
	{
		Item->MarkAsGarbage();
	}

	PushInventoryReplicationNow();
}

bool UInventoryComponent::AuthorityApplyBotLoadout(const UBTZBotLoadoutProfile* Profile, const int32 RandomSeed)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Profile)
	{
		return false;
	}
	return UBTZBotLoadoutBuilder::ApplyProfile(this, Profile, RandomSeed);
}






