#include "PickupReplicationUtils.h"
#include "EquippableItemData.h"
#include "InventoryItemData.h"
#include "Containers/Set.h"
#include "GameFramework/Actor.h"

namespace PickupReplicationUtils
{
	void BuildRepEquipmentMirrorSlotFromEquippable(UEquippableItemData* PairValue, FRepEquipmentMirrorSlot& M)
	{
		if (!PairValue)
		{
			return;
		}
		M.Slot = PairValue->EquipmentSlot;
		M.DisplayName = PairValue->DisplayName;
		M.AttachSocketName = PairValue->AttachSocketName;
		if (const UWeaponBaseItemData* WIt = Cast<UWeaponBaseItemData>(PairValue))
		{
			M.AttachInHandSocketName = WIt->AttachInHandSocketName;
			M.WeaponInventoryBaseCellsX = FMath::Max(1, WIt->WeaponInventoryBaseCellsX);
			M.WeaponInventoryBaseCellsY = FMath::Max(1, WIt->WeaponInventoryBaseCellsY);
		}
		M.RelativeTransform = PairValue->RelativeTransform;
		M.SizeInCellsX = FMath::Max(1, PairValue->SizeInCellsX);
		M.SizeInCellsY = FMath::Max(1, PairValue->SizeInCellsY);
		if (PairValue->EquippedMesh)
		{
			M.EquippedMeshPath = FSoftObjectPath(PairValue->EquippedMesh);
		}
		if (PairValue->Icon)
		{
			M.IconPath = FSoftObjectPath(PairValue->Icon);
		}
		M.ItemDataClassPath = FSoftClassPath(PairValue->GetClass());
		if (PairValue->PickupActorClass)
		{
			M.PickupActorClassPath = FSoftClassPath(PairValue->PickupActorClass);
		}
		M.bHasAdditionalStorage = PairValue->bHasAdditionalStorage;
		M.AdditionalGridSize = PairValue->AdditionalGridSize;
		M.AdditionalGrids = PairValue->AdditionalGrids;
		M.AdditionalGridOffsets = PairValue->AdditionalGridOffsets;
		M.WeightKg = PairValue->WeightKg;
		M.bRotatable = PairValue->bRotatable;
		if (PairValue->WorldMesh)
		{
			M.WorldMeshPath = FSoftObjectPath(PairValue->WorldMesh);
		}
		M.bIsModdable = PairValue->bIsModdable;
		M.ModSideGridsMirror = PairValue->ModSideGrids;
		M.InstalledModsMirror.Reset();
		for (const FInstalledArmorMod& Im : PairValue->InstalledMods)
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
		if (const UWeaponBaseItemData* WWeapon = Cast<UWeaponBaseItemData>(PairValue))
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

		// Firearm extra state (for client visual stubs / context menus).
		if (const UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(PairValue))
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
	}

	static uint32 HashItemRecursive(UInventoryItemData* Item, int32 Depth, TSet<UInventoryItemData*>& Visited)
	{
		if (!Item || Depth > 32 || Visited.Contains(Item))
		{
			return 0;
		}
		Visited.Add(Item);
		uint32 H = PointerHash(Item);
		H = HashCombine(H, GetTypeHash(Item->GetClass()));
		H = HashCombine(H, GetTypeHash(Item->SizeInCellsX));
		H = HashCombine(H, GetTypeHash(Item->SizeInCellsY));

		if (UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
		{
			H = HashCombine(H, GetTypeHash(Eq->PersistentStorage.Num()));
			for (UInventoryItemData* Inner : Eq->PersistentStorage)
			{
				H = HashCombine(H, HashItemRecursive(Inner, Depth + 1, Visited));
			}
			H = HashCombine(H, GetTypeHash(Eq->InstalledMods.Num()));
			for (const FInstalledArmorMod& Im : Eq->InstalledMods)
			{
				H = HashCombine(H, GetTypeHash(Im.SideIndex));
				H = HashCombine(H, GetTypeHash(Im.CellX));
				H = HashCombine(H, GetTypeHash(Im.CellY));
				if (Im.ModItemData)
				{
					H = HashCombine(H, HashItemRecursive(Im.ModItemData, Depth + 1, Visited));
				}
			}
			if (const UWeaponBaseItemData* W = Cast<UWeaponBaseItemData>(Item))
			{
				H = HashCombine(H, GetTypeHash(W->InstalledWeaponMods.Num()));
				for (const FInstalledWeaponMod& Iw : W->InstalledWeaponMods)
				{
					H = HashCombine(H, GetTypeHash(Iw.SocketName));
					if (Iw.ModItemData)
					{
						H = HashCombine(H, HashItemRecursive(Iw.ModItemData, Depth + 1, Visited));
					}
				}
			}
		}
		else if (UEquipModBaseItemData* Mod = Cast<UEquipModBaseItemData>(Item))
		{
			H = HashCombine(H, GetTypeHash(Mod->PersistentStorage.Num()));
			for (UInventoryItemData* Inner : Mod->PersistentStorage)
			{
				H = HashCombine(H, HashItemRecursive(Inner, Depth + 1, Visited));
			}
			H = HashCombine(H, GetTypeHash(Mod->bHasAdditionalStorage));
			H = HashCombine(H, GetTypeHash(Mod->AdditionalGrids.Num()));
		}
		return H;
	}

	uint32 ComputeStorageContentVersion(UInventoryItemData* RootItem)
	{
		if (!RootItem)
		{
			return 0;
		}
		TSet<UInventoryItemData*> Visited;
		return HashItemRecursive(RootItem, 0, Visited);
	}

	uint32 ComputeServerItemInstanceId(UInventoryItemData* Item)
	{
		if (!Item)
		{
			return 0;
		}
		if (Item->ServerItemInstanceId != 0)
		{
			return Item->ServerItemInstanceId;
		}

		const uint32 GeneratedId = HashCombine(GetTypeHash(Item->GetUniqueID()), PointerHash(Item));
		const uint32 SafeGeneratedId = GeneratedId != 0 ? GeneratedId : 1;
		// IMPORTANT: items can be outered to InventoryComponent / other subobjects.
		// We still need a stable, server-generated id replicated to clients for loot search.
		const AActor* OuterActor = Item->GetTypedOuter<AActor>();
		if (!OuterActor)
		{
			if (const UActorComponent* OuterComp = Item->GetTypedOuter<UActorComponent>())
			{
				OuterActor = OuterComp->GetOwner();
			}
		}
		if (OuterActor && OuterActor->HasAuthority())
		{
			Item->ServerItemInstanceId = SafeGeneratedId;
		}
		return SafeGeneratedId;
	}
}
