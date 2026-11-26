#include "InventoryItemData.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"
#include "BackToZaraysk/GameData/Items/EquipmentBase.h"
#include "BackToZaraysk/Actors/ContainerBase.h"
#include "BackToZaraysk/GameData/Items/EquipModBase.h"
#include "BackToZaraysk/GameData/Items/WpnModBase.h"
#include "BackToZaraysk/GameData/Items/AmmoBase.h"
#include "BackToZaraysk/GameData/Items/MedicalBase.h"
#include "BackToZaraysk/GameData/Items/MoneyBase.h"
#include "BackToZaraysk/Characters/Controllers/BTZPlayerController.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Iris/ReplicationSystem/ReplicationFragmentUtil.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

UInventoryItemData::UInventoryItemData()
{
	// Значения по умолчанию уже установлены в заголовочном файле
}

void UInventoryItemData::RegisterReplicationFragments(UE::Net::FFragmentRegistrationContext& Context, UE::Net::EFragmentRegistrationFlags RegistrationFlags)
{
	Super::RegisterReplicationFragments(Context, RegistrationFlags);
	if (!Context.WasRegistered())
	{
		UE::Net::FReplicationFragmentUtil::CreateAndRegisterFragmentsForObject(this, Context, RegistrationFlags);
	}
}

bool UInventoryItemData::IsSupportedForNetworking() const
{
	// Рантайм-инстансы: после Register — outer = владелец-персонаж (AddReplicatedSubObject на акторе).
	// Ранее также использовался outer = UInventoryComponent.
	if (Cast<UInventoryComponent>(GetOuter()))
	{
		return true;
	}
	if (Cast<APawn>(GetOuter()))
	{
		return true;
	}
	// Предмет на выброшенном пикапе/экипировке/контейнере: иначе сабобъекты (ItemInstance и вложенные предметы)
	// не получают NetGUID/репликацию и клиент видит CDO/устаревшие placement-карты.
	if (Cast<APickupBase>(GetOuter()))
	{
		return true;
	}
	if (Cast<AEquipmentBase>(GetOuter()))
	{
		return true;
	}
	if (Cast<AContainerBase>(GetOuter()))
	{
		return true;
	}
	if (Cast<AEquipModBase>(GetOuter()))
	{
		return true;
	}
	if (Cast<AWpnModBase>(GetOuter()))
	{
		return true;
	}
	// Fallback: allow any actor outer (containers / custom world storages / future actors).
	if (Cast<AActor>(GetOuter()))
	{
		return true;
	}
	return false;
}

bool UInventoryItemData::IsNameStableForNetworking() const
{
	return false;
}

void UInventoryItemData::OnRep_WorldMesh()
{
	if (APickupBase* Pickup = Cast<APickupBase>(GetOuter()))
	{
		Pickup->ApplyItemInstanceVisuals();
	}
}

void UInventoryItemData::OnRep_ServerItemInstanceId()
{
	if (UWorld* W = GetWorld())
	{
		if (W->IsNetMode(NM_DedicatedServer))
		{
			return;
		}
		for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
		{
			if (ABTZPlayerController* BTZ = Cast<ABTZPlayerController>(It->Get()))
			{
				if (BTZ->IsLocalController())
				{
					BTZ->RefreshOpenedEquipModStorageUI();
				}
			}
		}
	}
}

UMoneyItemData::UMoneyItemData()
{
	DisplayName = FText::FromString(TEXT("Рубли"));
	SizeInCellsX = 1;
	SizeInCellsY = 1;
	WeightKg = 0.01f;
	bRotatable = false;
	AuthoritativePickupActorClass = AMoneyBase::StaticClass();
}

void UMoneyItemData::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UMoneyItemData, CurrencyId);
	DOREPLIFETIME(UMoneyItemData, MaxStack);
	DOREPLIFETIME(UMoneyItemData, CurrentStack);
}

UAmmoBaseItemData::UAmmoBaseItemData()
{
	DisplayName = FText::FromString(TEXT("Патроны"));
	AuthoritativePickupActorClass = AAmmoBase::StaticClass();
}

UMedicalItemData::UMedicalItemData()
{
	DisplayName = FText::FromString(TEXT("Медпредмет"));
	SizeInCellsX = 1;
	SizeInCellsY = 1;
	WeightKg = 0.05f;
	AuthoritativePickupActorClass = AMedicalBase::StaticClass();
}

void UMedicalItemData::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UMedicalItemData, MedicalType);
	DOREPLIFETIME(UMedicalItemData, RegenBoostMultiplier);
	DOREPLIFETIME(UMedicalItemData, RegenBoostDurationSeconds);
	DOREPLIFETIME(UMedicalItemData, DestroyedPartStartHealthRatio);
}

void UAmmoBaseItemData::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UAmmoBaseItemData, Caliber);
	DOREPLIFETIME(UAmmoBaseItemData, bTracer);
	DOREPLIFETIME(UAmmoBaseItemData, BulletDiameterMm);
	DOREPLIFETIME(UAmmoBaseItemData, BulletLengthMm);
	DOREPLIFETIME(UAmmoBaseItemData, MagnusCoef);
	DOREPLIFETIME(UAmmoBaseItemData, BallisticModel);
	DOREPLIFETIME(UAmmoBaseItemData, BallisticCoefficient);
	DOREPLIFETIME(UAmmoBaseItemData, RicochetMinAngleDeg);
	DOREPLIFETIME(UAmmoBaseItemData, RicochetMaxAngleDeg);
	DOREPLIFETIME(UAmmoBaseItemData, RicochetEnergyLoss);
	DOREPLIFETIME(UAmmoBaseItemData, PenetrationMmRHA);
	DOREPLIFETIME(UAmmoBaseItemData, PenetrationEnergyLossPerCm);
	DOREPLIFETIME(UAmmoBaseItemData, MaxStack);
	DOREPLIFETIME(UAmmoBaseItemData, CurrentStack);
	DOREPLIFETIME(UAmmoBaseItemData, DamageHuman);
	DOREPLIFETIME(UAmmoBaseItemData, DamageMonster);
	DOREPLIFETIME(UAmmoBaseItemData, DamageArmor);
	DOREPLIFETIME(UAmmoBaseItemData, Penetration);
	DOREPLIFETIME(UAmmoBaseItemData, FragmentationChance);
	DOREPLIFETIME(UAmmoBaseItemData, FragmentationAmount);
	DOREPLIFETIME(UAmmoBaseItemData, Pieces);
	DOREPLIFETIME(UAmmoBaseItemData, BleedingChance);
	DOREPLIFETIME(UAmmoBaseItemData, FractureChance);
	DOREPLIFETIME(UAmmoBaseItemData, ContusionChance);
	DOREPLIFETIME(UAmmoBaseItemData, RicochetChance);
	DOREPLIFETIME(UAmmoBaseItemData, JamChance);
	DOREPLIFETIME(UAmmoBaseItemData, WearoutChance);
	DOREPLIFETIME(UAmmoBaseItemData, WearoutFactor);
	DOREPLIFETIME(UAmmoBaseItemData, AddRecoil);
	DOREPLIFETIME(UAmmoBaseItemData, AddAccuracy);
	DOREPLIFETIME(UAmmoBaseItemData, AddRapidity);
	DOREPLIFETIME(UAmmoBaseItemData, MuzzleVelocity);
	DOREPLIFETIME(UAmmoBaseItemData, AddHeat);
}

void UInventoryItemData::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UInventoryItemData, ItemType);
	DOREPLIFETIME(UInventoryItemData, DisplayName);
	DOREPLIFETIME(UInventoryItemData, ItemDescription);
	DOREPLIFETIME(UInventoryItemData, Icon);
	DOREPLIFETIME(UInventoryItemData, WorldMesh);
	DOREPLIFETIME(UInventoryItemData, WeightKg);
	DOREPLIFETIME(UInventoryItemData, SizeInCellsX);
	DOREPLIFETIME(UInventoryItemData, SizeInCellsY);
	DOREPLIFETIME(UInventoryItemData, bRotatable);
	DOREPLIFETIME(UInventoryItemData, AuthoritativePickupActorClass);
	DOREPLIFETIME(UInventoryItemData, ServerItemInstanceId);
}

FShotAmmoProperties UAmmoBaseItemData::MakeShotAmmoProperties() const
{
	FShotAmmoProperties Out;
	Out.DamageHuman = DamageHuman;
	Out.DamageMonster = DamageMonster;
	Out.DamageArmor = DamageArmor;
	Out.Penetration = Penetration;
	Out.FragmentationChance = FragmentationChance;
	Out.FragmentationAmount = FragmentationAmount;
	Out.BleedingChance = BleedingChance;
	Out.FractureChance = FractureChance;
	Out.ContusionChance = ContusionChance;
	Out.RicochetChance = RicochetChance;
	Out.MuzzleVelocity = MuzzleVelocity;
	Out.bTracer = bTracer;
	Out.WeightKg = WeightKg;
	Out.BulletDiameterMm = BulletDiameterMm;
	Out.BulletLengthMm = BulletLengthMm;
	Out.MagnusCoef = MagnusCoef;
	Out.BallisticModel = BallisticModel;
	Out.BallisticCoefficient = BallisticCoefficient;
	Out.RicochetMinAngleDeg = RicochetMinAngleDeg;
	Out.RicochetMaxAngleDeg = RicochetMaxAngleDeg;
	Out.RicochetEnergyLoss = RicochetEnergyLoss;
	Out.PenetrationMmRHA = PenetrationMmRHA;
	Out.PenetrationEnergyLossPerCm = PenetrationEnergyLossPerCm;
	return Out;
}

void UEquipModBaseItemData::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UEquipModBaseItemData, bHasAdditionalStorage);
	DOREPLIFETIME(UEquipModBaseItemData, AdditionalGridSize);
	DOREPLIFETIME(UEquipModBaseItemData, AdditionalGrids);
	DOREPLIFETIME(UEquipModBaseItemData, AdditionalGridOffsets);
	DOREPLIFETIME(UEquipModBaseItemData, PersistentStorage);
	DOREPLIFETIME(UEquipModBaseItemData, RepPersistentStorageRows);
	DOREPLIFETIME(UEquipModBaseItemData, ModSlotSize);
	DOREPLIFETIME(UEquipModBaseItemData, AttachmentGridOrigin);
}

void UEquipModBaseItemData::OnRep_PersistentStorageRows()
{
	PersistentCellByItem.Empty();
	PersistentRotByItem.Empty();
	PersistentGridByItem.Empty();

	for (const FRepPersistentStorageRow& Row : RepPersistentStorageRows)
	{
		if (!Row.Item) continue;
		PersistentCellByItem.Add(Row.Item, FIntPoint(Row.CellX, Row.CellY));
		PersistentRotByItem.Add(Row.Item, Row.bRot);
		PersistentGridByItem.Add(Row.Item, Row.GridIdx);
	}

	// UI refresh: only on local player controller (avoid PIE server/non-local controller errors).
	if (UWorld* W = GetWorld())
	{
		if (W->IsNetMode(NM_DedicatedServer)) return;
		// Refresh for all local controllers (PIE server can have multiple local PCs; index 0 is not guaranteed).
		for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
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
}

UWpnModBaseItemData::UWpnModBaseItemData()
{
	DisplayName = FText::FromString(TEXT("Мод оружия"));
}

void UWpnModBaseItemData::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UWpnModBaseItemData, AvailableSocketNames);
	DOREPLIFETIME(UWpnModBaseItemData, AdditionalGridsLeft);
	DOREPLIFETIME(UWpnModBaseItemData, AdditionalGridsRight);
	DOREPLIFETIME(UWpnModBaseItemData, AdditionalGridsTop);
	DOREPLIFETIME(UWpnModBaseItemData, AdditionalGridsBottom);
	DOREPLIFETIME(UWpnModBaseItemData, ModSocketVisualOffset);
	DOREPLIFETIME(UWpnModBaseItemData, AddMaxRange);
	DOREPLIFETIME(UWpnModBaseItemData, AddSightingRange);
	DOREPLIFETIME(UWpnModBaseItemData, AddEffectiveRange);
	DOREPLIFETIME(UWpnModBaseItemData, AddHeat);
	DOREPLIFETIME(UWpnModBaseItemData, AddJamChance);
	DOREPLIFETIME(UWpnModBaseItemData, AddWearoutFactor);
	DOREPLIFETIME(UWpnModBaseItemData, AddWearoutChance);
}

UWpnModMuzzleDeviceBaseItemData::UWpnModMuzzleDeviceBaseItemData()
{
	DisplayName = FText::FromString(TEXT("Дульное устройство"));
	AuthoritativePickupActorClass = AWpnModMuzzleDeviceBase::StaticClass();
}

void UWpnModMuzzleDeviceBaseItemData::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UWpnModMuzzleDeviceBaseItemData, Caliber);
	DOREPLIFETIME(UWpnModMuzzleDeviceBaseItemData, Suppression);
	DOREPLIFETIME(UWpnModMuzzleDeviceBaseItemData, AddAccuracyMoa);
	DOREPLIFETIME(UWpnModMuzzleDeviceBaseItemData, AddErgonomics);
	DOREPLIFETIME(UWpnModMuzzleDeviceBaseItemData, AddRecoilVertical);
	DOREPLIFETIME(UWpnModMuzzleDeviceBaseItemData, AddRecoilHorizontal);
	DOREPLIFETIME(UWpnModMuzzleDeviceBaseItemData, AddRapidity);
	DOREPLIFETIME(UWpnModMuzzleDeviceBaseItemData, AddMuzzleVelocity);
	DOREPLIFETIME(UWpnModMuzzleDeviceBaseItemData, AddSolidity);
	DOREPLIFETIME(UWpnModMuzzleDeviceBaseItemData, AddRange);
}

UWpnModMagBaseItemData::UWpnModMagBaseItemData()
{
	DisplayName = FText::FromString(TEXT("Магазин"));
	AuthoritativePickupActorClass = AWpnModMagBase::StaticClass();
}

void UWpnModMagBaseItemData::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UWpnModMagBaseItemData, Caliber);
	DOREPLIFETIME(UWpnModMagBaseItemData, AddErgonomics);
	DOREPLIFETIME(UWpnModMagBaseItemData, AddSolidity);
	DOREPLIFETIME(UWpnModMagBaseItemData, AddJamRate);
	DOREPLIFETIME(UWpnModMagBaseItemData, AmmoCapacity);
	DOREPLIFETIME(UWpnModMagBaseItemData, CurrentCapacity);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadSpeed);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmoItemDataClassPath);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_AddRecoil);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_AddAccuracy);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_AddRapidity);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_MuzzleVelocity);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_AddHeat);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_WearoutFactor);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_WearoutChance);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_JamChance);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_RicochetChance);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_RicochetMinAngleDeg);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_RicochetMaxAngleDeg);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_RicochetEnergyLoss);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_DamageHuman);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_WeightKg);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_BulletDiameterMm);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_BulletLengthMm);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_MagnusCoef);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_BallisticModel);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_BallisticCoefficient);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_PenetrationMmRHA);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmo_PenetrationEnergyLossPerCm);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmoMaxStack);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmoIcon);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmoWorldMesh);
	DOREPLIFETIME(UWpnModMagBaseItemData, LoadedAmmoAuthoritativePickupActorClass);
	DOREPLIFETIME(UWpnModMagBaseItemData, bCycleActive);
	DOREPLIFETIME(UWpnModMagBaseItemData, bCycleLoading);
}
