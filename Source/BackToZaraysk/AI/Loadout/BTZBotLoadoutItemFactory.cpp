#include "BTZBotLoadoutItemFactory.h"

#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"
#include "BackToZaraysk/GameData/Items/AmmoBase.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "BackToZaraysk/GameData/Items/FirearmBase.h"

namespace BTZLoadoutItemFactoryPrivate
{
	static const UAmmoBaseItemData* ResolveAmmoPropsForFill(
		const TSoftClassPtr<AAmmoBase>& AmmoPickupBlueprint,
		const TSoftClassPtr<UAmmoBaseItemData>& AmmoClass,
		TObjectPtr<UAmmoBaseItemData>& OutTempInstance)
	{
		OutTempInstance = nullptr;
		const TSubclassOf<UAmmoBaseItemData> Cls =
			FBTZBotLoadoutItemFactory::ResolveAmmoDataClass(AmmoPickupBlueprint, AmmoClass);
		if (!Cls)
		{
			return nullptr;
		}
		if (AAmmoBase* PickupCDO = FBTZBotLoadoutItemFactory::ResolveAmmoPickupCDO(AmmoPickupBlueprint))
		{
			OutTempInstance = NewObject<UAmmoBaseItemData>(GetTransientPackage(), Cls);
			PickupCDO->SyncActorDefaultsToItemInstance(OutTempInstance);
			UE_LOG(LogTemp, Warning,
				TEXT("BTZBotLoadout: ResolveAmmoPropsForFill from pickup=%s itemClass=%s -> muzzle=%.0f dmg=%.2f jam=%.3f wear=%.3f"),
				AmmoPickupBlueprint.IsNull() ? TEXT("null") : *AmmoPickupBlueprint.ToString(),
				*Cls->GetName(),
				OutTempInstance->MuzzleVelocity,
				OutTempInstance->DamageHuman,
				OutTempInstance->JamChance,
				OutTempInstance->WearoutChance);
			return OutTempInstance;
		}
		const UAmmoBaseItemData* CDO = Cls->GetDefaultObject<UAmmoBaseItemData>();
		UE_LOG(LogTemp, Warning,
			TEXT("BTZBotLoadout: ResolveAmmoPropsForFill from class=%s -> muzzle=%.0f dmg=%.2f jam=%.3f wear=%.3f"),
			*Cls->GetName(),
			CDO ? CDO->MuzzleVelocity : 0.f,
			CDO ? CDO->DamageHuman : 0.f,
			CDO ? CDO->JamChance : 0.f,
			CDO ? CDO->WearoutChance : 0.f);
		return CDO;
	}

	static void ApplyLoadoutItemState(UInventoryItemData* Item, const FBTZLoadoutItemState& State, FRandomStream& Rng)
	{
		if (!Item)
		{
			return;
		}
		if (UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(Item))
		{
			Firearm->ConditionPercent = FMath::Clamp(State.ConditionPercent.Sample(Rng), 0, 100);
			Firearm->CurrentHeat = FMath::Clamp(static_cast<float>(State.CurrentHeat.Sample(Rng)), 0.f, 100.f);
		}
		if (UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(Item))
		{
			const int32 Stack = State.StackCount.Sample(Rng);
		if (Stack > Ammo->MaxStack)
		{
			Ammo->MaxStack = Stack;
		}
		Ammo->CurrentStack = FMath::Clamp(Stack, 0, FMath::Max(1, Ammo->MaxStack));
		}

		// Magazine: allow configuring loaded ammo type + round count.
		if (UWpnModMagBaseItemData* Mag = Cast<UWpnModMagBaseItemData>(Item))
		{
			if (!FBTZBotLoadoutItemFactory::HasAmmoSource(State.MagazineLoadedAmmoPickupBlueprint, State.MagazineLoadedAmmoClass))
			{
				return;
			}
			TObjectPtr<UAmmoBaseItemData> TempAmmo;
			const UAmmoBaseItemData* AmmoProps = ResolveAmmoPropsForFill(
				State.MagazineLoadedAmmoPickupBlueprint, State.MagazineLoadedAmmoClass, TempAmmo);
			if (!AmmoProps)
			{
				return;
			}
			if (Mag->Caliber != EFirearmCaliber::None && AmmoProps->Caliber != Mag->Caliber)
			{
				return;
			}
			if (Mag->Caliber == EFirearmCaliber::None && AmmoProps->Caliber != EFirearmCaliber::None)
			{
				Mag->Caliber = AmmoProps->Caliber;
			}
			const int32 Cap = FMath::Max(0, Mag->AmmoCapacity);
			int32 Rounds = State.MagazineLoadedRounds.Sample(Rng);
			if (State.MagazineLoadedRounds.Min == 0 && State.MagazineLoadedRounds.Max == 0)
			{
				Rounds = Cap;
			}

			// Mirror UBTZBotLoadoutBuilder::FillMagazineFromAmmoProps but for any mag spawned from loadout.
			Mag->LoadedAmmoItemDataClassPath = FSoftClassPath(AmmoProps->GetClass());
			Mag->LoadedAmmoMaxStack = FMath::Max(1, AmmoProps->MaxStack);
			Mag->LoadedAmmoIcon = AmmoProps->Icon;
			Mag->LoadedAmmoWorldMesh = AmmoProps->WorldMesh;
			Mag->LoadedAmmoAuthoritativePickupActorClass = AmmoProps->AuthoritativePickupActorClass;
			Mag->LoadedAmmo_AddRecoil = AmmoProps->AddRecoil;
			Mag->LoadedAmmo_AddAccuracy = AmmoProps->AddAccuracy;
			Mag->LoadedAmmo_AddRapidity = AmmoProps->AddRapidity;
			Mag->LoadedAmmo_MuzzleVelocity = AmmoProps->MuzzleVelocity;
			Mag->LoadedAmmo_AddHeat = AmmoProps->AddHeat;
			Mag->LoadedAmmo_WearoutFactor = AmmoProps->WearoutFactor;
			Mag->LoadedAmmo_WearoutChance = AmmoProps->WearoutChance;
			Mag->LoadedAmmo_JamChance = AmmoProps->JamChance;
			Mag->LoadedAmmo_RicochetChance = AmmoProps->RicochetChance;
			Mag->LoadedAmmo_RicochetMinAngleDeg = AmmoProps->RicochetMinAngleDeg;
			Mag->LoadedAmmo_RicochetMaxAngleDeg = AmmoProps->RicochetMaxAngleDeg;
			Mag->LoadedAmmo_RicochetEnergyLoss = AmmoProps->RicochetEnergyLoss;
			Mag->LoadedAmmo_DamageHuman = AmmoProps->DamageHuman;
			Mag->LoadedAmmo_WeightKg = AmmoProps->WeightKg;
			Mag->LoadedAmmo_BulletDiameterMm = AmmoProps->BulletDiameterMm;
			Mag->LoadedAmmo_BulletLengthMm = AmmoProps->BulletLengthMm;
			Mag->LoadedAmmo_MagnusCoef = AmmoProps->MagnusCoef;
			Mag->LoadedAmmo_BallisticModel = AmmoProps->BallisticModel;
			Mag->LoadedAmmo_BallisticCoefficient = AmmoProps->BallisticCoefficient;
			Mag->LoadedAmmo_PenetrationMmRHA = AmmoProps->PenetrationMmRHA;
			Mag->LoadedAmmo_PenetrationEnergyLossPerCm = AmmoProps->PenetrationEnergyLossPerCm;
			Mag->CurrentCapacity = FMath::Clamp(Rounds, 0, Cap);

			UE_LOG(LogTemp, Warning,
				TEXT("BTZBotLoadout: ApplyItemState->Mag ammoClass=%s cal=%d rounds=%d/%d muzzle=%d dmg=%.2f jam=%.3f wear=%.3f pickup=%s itemClass=%s"),
				*AmmoProps->GetClass()->GetName(),
				static_cast<int32>(AmmoProps->Caliber),
				Mag->CurrentCapacity,
				Cap,
				Mag->LoadedAmmo_MuzzleVelocity,
				Mag->LoadedAmmo_DamageHuman,
				Mag->LoadedAmmo_JamChance,
				Mag->LoadedAmmo_WearoutChance,
				State.MagazineLoadedAmmoPickupBlueprint.IsNull() ? TEXT("null") : *State.MagazineLoadedAmmoPickupBlueprint.ToString(),
				State.MagazineLoadedAmmoClass.IsNull() ? TEXT("null") : *State.MagazineLoadedAmmoClass.ToString());
		}
	}
}

bool FBTZBotLoadoutItemFactory::HasItemSource(
	const TSoftClassPtr<AActor>& PickupBlueprint,
	const TSoftClassPtr<UInventoryItemData>& ItemClass)
{
	return !PickupBlueprint.IsNull() || !ItemClass.IsNull();
}

TSubclassOf<UInventoryItemData> FBTZBotLoadoutItemFactory::ResolveItemDataClass(
	const TSoftClassPtr<AActor>& PickupBlueprint,
	const TSoftClassPtr<UInventoryItemData>& ItemClassFallback)
{
	if (!PickupBlueprint.IsNull())
	{
		if (UClass* ActorCls = PickupBlueprint.LoadSynchronous())
		{
			UObject* CDO = ActorCls->GetDefaultObject();
			if (const APickupBase* PickupCDO = Cast<APickupBase>(CDO))
			{
				if (PickupCDO->ItemClass)
				{
					return PickupCDO->ItemClass;
				}
				UE_LOG(LogTemp, Warning, TEXT("BTZLoadout: PickupBlueprint %s has no ItemClass"), *ActorCls->GetName());
			}
			else
			{
				UE_LOG(LogTemp, Warning,
					TEXT("BTZLoadout: PickupBlueprint %s is not APickupBase (CDO class: %s). Falling back to ItemClass."),
					*ActorCls->GetName(),
					CDO ? *CDO->GetClass()->GetName() : TEXT("null"));
			}
		}
	}
	if (!ItemClassFallback.IsNull())
	{
		return ItemClassFallback.LoadSynchronous();
	}
	return nullptr;
}

APickupBase* FBTZBotLoadoutItemFactory::ResolvePickupCDO(const TSoftClassPtr<AActor>& PickupBlueprint)
{
	if (PickupBlueprint.IsNull())
	{
		return nullptr;
	}
	UClass* ActorCls = PickupBlueprint.LoadSynchronous();
	if (!ActorCls)
	{
		return nullptr;
	}
	return Cast<APickupBase>(ActorCls->GetDefaultObject());
}

UInventoryItemData* FBTZBotLoadoutItemFactory::CreateItem(
	AActor* Owner,
	const TSoftClassPtr<AActor>& PickupBlueprint,
	const TSoftClassPtr<UInventoryItemData>& ItemClassFallback,
	const FBTZLoadoutItemState& State,
	FRandomStream& Rng,
	UInventoryComponent* Inv)
{
	if (!Owner)
	{
		return nullptr;
	}
	const TSubclassOf<UInventoryItemData> DataCls = ResolveItemDataClass(PickupBlueprint, ItemClassFallback);
	if (!DataCls)
	{
		return nullptr;
	}
	UInventoryItemData* Item = NewObject<UInventoryItemData>(Owner, DataCls);
	if (!Item)
	{
		return nullptr;
	}
	if (APickupBase* PickupCDO = ResolvePickupCDO(PickupBlueprint))
	{
		PickupCDO->SyncActorDefaultsToItemInstance(Item);
		Item->AuthoritativePickupActorClass = PickupCDO->GetClass();
	}
	BTZLoadoutItemFactoryPrivate::ApplyLoadoutItemState(Item, State, Rng);
	return Item;
}

bool FBTZBotLoadoutItemFactory::HasAmmoSource(
	const TSoftClassPtr<AAmmoBase>& AmmoPickupBlueprint,
	const TSoftClassPtr<UAmmoBaseItemData>& AmmoClass)
{
	return !AmmoPickupBlueprint.IsNull() || !AmmoClass.IsNull();
}

TSubclassOf<UAmmoBaseItemData> FBTZBotLoadoutItemFactory::ResolveAmmoDataClass(
	const TSoftClassPtr<AAmmoBase>& AmmoPickupBlueprint,
	const TSoftClassPtr<UAmmoBaseItemData>& AmmoClassFallback)
{
	if (!AmmoPickupBlueprint.IsNull())
	{
		if (UClass* Cls = AmmoPickupBlueprint.LoadSynchronous())
		{
			if (const AAmmoBase* CDO = Cast<AAmmoBase>(Cls->GetDefaultObject()))
			{
				if (CDO->ItemClass && CDO->ItemClass->IsChildOf(UAmmoBaseItemData::StaticClass()))
				{
					return TSubclassOf<UAmmoBaseItemData>(CDO->ItemClass);
				}
			}
		}
	}
	if (!AmmoClassFallback.IsNull())
	{
		UClass* Loaded = AmmoClassFallback.LoadSynchronous();
		if (Loaded && Loaded->IsChildOf(UAmmoBaseItemData::StaticClass()))
		{
			return Loaded;
		}
	}
	return nullptr;
}

AAmmoBase* FBTZBotLoadoutItemFactory::ResolveAmmoPickupCDO(const TSoftClassPtr<AAmmoBase>& AmmoPickupBlueprint)
{
	if (AmmoPickupBlueprint.IsNull())
	{
		return nullptr;
	}
	UClass* Cls = AmmoPickupBlueprint.LoadSynchronous();
	return Cls ? Cast<AAmmoBase>(Cls->GetDefaultObject()) : nullptr;
}
