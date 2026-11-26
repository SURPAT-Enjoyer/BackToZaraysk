#include "BackToZaraysk/Inventory/InventoryStackSplit.h"

#include "BackToZaraysk/Inventory/InventoryItemData.h"

namespace BTZInventoryStackSplit
{
	static void CopyCommonItemFields(UInventoryItemData* Dst, const UInventoryItemData* Src)
	{
		if (!Dst || !Src)
		{
			return;
		}

		Dst->DisplayName = Src->DisplayName;
		Dst->Icon = Src->Icon;
		Dst->WorldMesh = Src->WorldMesh;
		Dst->AuthoritativePickupActorClass = Src->AuthoritativePickupActorClass;
		Dst->WeightKg = Src->WeightKg;
		Dst->SizeInCellsX = Src->SizeInCellsX;
		Dst->SizeInCellsY = Src->SizeInCellsY;
		Dst->bRotatable = Src->bRotatable;
	}

	bool GetStackCounts(const UInventoryItemData* Item, int32& OutCurrent, int32& OutMax)
	{
		OutCurrent = 0;
		OutMax = 1;
		if (!Item)
		{
			return false;
		}
		if (const UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(Item))
		{
			OutCurrent = Ammo->CurrentStack;
			OutMax = Ammo->MaxStack;
			return true;
		}
		if (const UMoneyItemData* Money = Cast<UMoneyItemData>(Item))
		{
			OutCurrent = Money->CurrentStack;
			OutMax = Money->MaxStack;
			return true;
		}
		return false;
	}

	bool CanSplitStackItem(const UInventoryItemData* Item)
	{
		int32 Current = 0;
		int32 Max = 1;
		if (!GetStackCounts(Item, Current, Max))
		{
			return false;
		}
		return Max > 1 && Current > 1;
	}

	bool CanMergeStackItems(const UInventoryItemData* Target, const UInventoryItemData* Source)
	{
		if (!Target || !Source || Target == Source)
		{
			return false;
		}

		if (const UAmmoBaseItemData* TargetAmmo = Cast<UAmmoBaseItemData>(Target))
		{
			const UAmmoBaseItemData* SourceAmmo = Cast<UAmmoBaseItemData>(Source);
			if (!SourceAmmo)
			{
				return false;
			}
			if (TargetAmmo->AuthoritativePickupActorClass || SourceAmmo->AuthoritativePickupActorClass)
			{
				return TargetAmmo->AuthoritativePickupActorClass == SourceAmmo->AuthoritativePickupActorClass;
			}
			return TargetAmmo->GetClass() == SourceAmmo->GetClass();
		}

		if (const UMoneyItemData* TargetMoney = Cast<UMoneyItemData>(Target))
		{
			const UMoneyItemData* SourceMoney = Cast<UMoneyItemData>(Source);
			if (!SourceMoney)
			{
				return false;
			}
			if (TargetMoney->CurrencyId != SourceMoney->CurrencyId)
			{
				return false;
			}
			if (TargetMoney->AuthoritativePickupActorClass || SourceMoney->AuthoritativePickupActorClass)
			{
				return TargetMoney->AuthoritativePickupActorClass == SourceMoney->AuthoritativePickupActorClass;
			}
			return TargetMoney->GetClass() == SourceMoney->GetClass();
		}

		return false;
	}

	bool SetStackCount(UInventoryItemData* Item, int32 NewCount)
	{
		if (UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(Item))
		{
			Ammo->CurrentStack = NewCount;
			return true;
		}
		if (UMoneyItemData* Money = Cast<UMoneyItemData>(Item))
		{
			Money->CurrentStack = NewCount;
			return true;
		}
		return false;
	}

	UInventoryItemData* DuplicateStackItem(UObject* Outer, const UInventoryItemData* Source, int32 StackAmount)
	{
		if (!Outer || !Source || StackAmount <= 0)
		{
			return nullptr;
		}

		if (const UAmmoBaseItemData* SourceAmmo = Cast<UAmmoBaseItemData>(Source))
		{
			UAmmoBaseItemData* NewAmmo = NewObject<UAmmoBaseItemData>(Outer, SourceAmmo->GetClass());
			if (!NewAmmo)
			{
				return nullptr;
			}

			NewAmmo->Caliber = SourceAmmo->Caliber;
			NewAmmo->bTracer = SourceAmmo->bTracer;
			NewAmmo->BulletDiameterMm = SourceAmmo->BulletDiameterMm;
			NewAmmo->BulletLengthMm = SourceAmmo->BulletLengthMm;
			NewAmmo->MagnusCoef = SourceAmmo->MagnusCoef;
			NewAmmo->BallisticModel = SourceAmmo->BallisticModel;
			NewAmmo->BallisticCoefficient = SourceAmmo->BallisticCoefficient;
			NewAmmo->RicochetMinAngleDeg = SourceAmmo->RicochetMinAngleDeg;
			NewAmmo->RicochetMaxAngleDeg = SourceAmmo->RicochetMaxAngleDeg;
			NewAmmo->RicochetEnergyLoss = SourceAmmo->RicochetEnergyLoss;
			NewAmmo->PenetrationMmRHA = SourceAmmo->PenetrationMmRHA;
			NewAmmo->PenetrationEnergyLossPerCm = SourceAmmo->PenetrationEnergyLossPerCm;
			NewAmmo->MaxStack = SourceAmmo->MaxStack;
			NewAmmo->DamageHuman = SourceAmmo->DamageHuman;
			NewAmmo->DamageMonster = SourceAmmo->DamageMonster;
			NewAmmo->DamageArmor = SourceAmmo->DamageArmor;
			NewAmmo->Penetration = SourceAmmo->Penetration;
			NewAmmo->FragmentationChance = SourceAmmo->FragmentationChance;
			NewAmmo->FragmentationAmount = SourceAmmo->FragmentationAmount;
			NewAmmo->Pieces = SourceAmmo->Pieces;
			NewAmmo->BleedingChance = SourceAmmo->BleedingChance;
			NewAmmo->FractureChance = SourceAmmo->FractureChance;
			NewAmmo->ContusionChance = SourceAmmo->ContusionChance;
			NewAmmo->RicochetChance = SourceAmmo->RicochetChance;
			NewAmmo->JamChance = SourceAmmo->JamChance;
			NewAmmo->WearoutChance = SourceAmmo->WearoutChance;
			NewAmmo->WearoutFactor = SourceAmmo->WearoutFactor;
			NewAmmo->AddRecoil = SourceAmmo->AddRecoil;
			NewAmmo->AddAccuracy = SourceAmmo->AddAccuracy;
			NewAmmo->AddRapidity = SourceAmmo->AddRapidity;
			NewAmmo->MuzzleVelocity = SourceAmmo->MuzzleVelocity;
			NewAmmo->AddHeat = SourceAmmo->AddHeat;
			CopyCommonItemFields(NewAmmo, SourceAmmo);
			NewAmmo->CurrentStack = StackAmount;
			return NewAmmo;
		}

		if (const UMoneyItemData* SourceMoney = Cast<UMoneyItemData>(Source))
		{
			UMoneyItemData* NewMoney = NewObject<UMoneyItemData>(Outer, SourceMoney->GetClass());
			if (!NewMoney)
			{
				return nullptr;
			}

			NewMoney->CurrencyId = SourceMoney->CurrencyId;
			NewMoney->MaxStack = SourceMoney->MaxStack;
			CopyCommonItemFields(NewMoney, SourceMoney);
			NewMoney->CurrentStack = StackAmount;
			return NewMoney;
		}

		return nullptr;
	}
}
