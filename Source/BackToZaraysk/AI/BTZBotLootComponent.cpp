#include "BTZBotLootComponent.h"

#include "BackToZaraysk/Actors/ContainerBase.h"
#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/GameData/Items/EquipmentBase.h"
#include "BackToZaraysk/GameData/Items/WeaponBase.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"
#include "BackToZaraysk/Inventory/BTZInventoryAuthorityService.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"

FVector UBTZBotLootComponent::GetPickupWorldLocation(const APickupBase* Pickup)
{
	return Pickup ? Pickup->GetWorldInteractionLocation() : FVector::ZeroVector;
}

bool UBTZBotLootComponent::IsWorldPickupEligibleForBot(const APickupBase* Pickup)
{
	if (!IsValid(Pickup))
	{
		return false;
	}
	if (const AEquipmentBase* Eq = Cast<AEquipmentBase>(Pickup))
	{
		if (Eq->bIsEquipped)
		{
			return false;
		}
	}
	if (Pickup->ItemInstance || Pickup->ItemClass)
	{
		return true;
	}
	if (Cast<AWeaponBase>(Pickup) || Cast<AEquipmentBase>(Pickup))
	{
		const APickupBase* CDO = Pickup->GetClass()->GetDefaultObject<APickupBase>();
		return CDO && CDO->ItemClass != nullptr;
	}
	return false;
}

UBTZBotLootComponent::UBTZBotLootComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(false);
}

void UBTZBotLootComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || !bEnableScan)
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			ScanTimerHandle,
			this,
			&UBTZBotLootComponent::OnScanTimer,
			FMath::Max(0.1f, ScanInterval),
			true);
	}

	ScanNow();
}

void UBTZBotLootComponent::OnScanTimer()
{
	ScanNow();
}

void UBTZBotLootComponent::ClearAllTargets()
{
	NearestPickup = nullptr;
	NearestCorpse = nullptr;
	NearestContainer = nullptr;
}

void UBTZBotLootComponent::ClearLootTarget()
{
	ClearAllTargets();
}

void UBTZBotLootComponent::AuthorityStopScan()
{
	bEnableScan = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ScanTimerHandle);
	}
	ClearAllTargets();
}

void UBTZBotLootComponent::BlockLootActor(AActor* Actor, float BlockDurationSeconds)
{
	if (!Actor)
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const double Until = World->GetTimeSeconds() + FMath::Max(1.f, BlockDurationSeconds);
	BlockedLootActorsUntilTime.Add(Actor, Until);
	if (NearestPickup.Get() == Actor)
	{
		NearestPickup = nullptr;
	}
	if (NearestCorpse.Get() == Actor)
	{
		NearestCorpse = nullptr;
	}
	if (NearestContainer.Get() == Actor)
	{
		NearestContainer = nullptr;
	}
}

bool UBTZBotLootComponent::IsLootActorBlocked(const AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	const double Now = World->GetTimeSeconds();
	for (const TPair<TWeakObjectPtr<AActor>, double>& Pair : BlockedLootActorsUntilTime)
	{
		if (Pair.Key.Get() == Actor && Now < Pair.Value)
		{
			return true;
		}
	}
	return false;
}

void UBTZBotLootComponent::PruneExpiredLootBlocks()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	TArray<TWeakObjectPtr<AActor>> Expired;
	for (const TPair<TWeakObjectPtr<AActor>, double>& Pair : BlockedLootActorsUntilTime)
	{
		if (!Pair.Key.IsValid() || Now >= Pair.Value)
		{
			Expired.Add(Pair.Key);
		}
	}
	for (const TWeakObjectPtr<AActor>& Key : Expired)
	{
		BlockedLootActorsUntilTime.Remove(Key);
	}
}

FBTZBotLootTarget UBTZBotLootComponent::GetBestLootTarget() const
{
	FBTZBotLootTarget Result;
	if (NearestPickup.IsValid())
	{
		if (!IsLootActorBlocked(NearestPickup.Get()))
		{
			Result.Kind = EBTZBotLootTargetKind::WorldPickup;
			Result.Actor = NearestPickup.Get();
			return Result;
		}
	}
	if (NearestCorpse.IsValid() && !IsLootActorBlocked(NearestCorpse.Get()))
	{
		Result.Kind = EBTZBotLootTargetKind::Corpse;
		Result.Actor = NearestCorpse.Get();
		return Result;
	}
	if (NearestContainer.IsValid() && !IsLootActorBlocked(NearestContainer.Get()))
	{
		Result.Kind = EBTZBotLootTargetKind::Container;
		Result.Actor = NearestContainer.Get();
		return Result;
	}
	return Result;
}

bool UBTZBotLootComponent::ScanNow()
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	PruneExpiredLootBlocks();

	const FVector Origin = Owner->GetActorLocation();
	const float Radius = FMath::Max(100.f, LootScanRadius);
	const float RadiusSq = FMath::Square(Radius);
	UInventoryComponent* OwnerInv = Owner->FindComponentByClass<UInventoryComponent>();

	NearestPickup = nullptr;
	NearestCorpse = nullptr;
	NearestContainer = nullptr;

	float BestPickupDistSq = FLT_MAX;
	int32 BestPickupPriority = MIN_int32;
	const float PickupTieBreakDistSq = FMath::Square(FMath::Max(5.f, PickupSameDistanceTieBreakCm));
	float BestCorpseSq = FLT_MAX;
	float BestContainerSq = FLT_MAX;

	if (bScanWorldPickups)
	{
		for (TActorIterator<APickupBase> It(World); It; ++It)
		{
			APickupBase* Pickup = *It;
			if (!IsWorldPickupEligibleForBot(Pickup) || IsLootActorBlocked(Pickup))
			{
				continue;
			}
			if (OwnerInv && !UBTZInventoryAuthorityService::BotCanAcceptWorldPickup(OwnerInv, Pickup))
			{
				continue;
			}
			const FVector PickupLoc = GetPickupWorldLocation(Pickup);
			const float DistSq = bUseHorizontalDistanceForPickups
				? FVector::DistSquared2D(Origin, PickupLoc)
				: FVector::DistSquared(Origin, PickupLoc);
			if (DistSq > RadiusSq)
			{
				continue;
			}
			const int32 Priority = UBTZInventoryAuthorityService::GetWorldPickupLootPriority(Pickup);

			const bool bStrictlyCloser = DistSq + KINDA_SMALL_NUMBER < BestPickupDistSq;
			const bool bSameDistanceBetterType = DistSq <= BestPickupDistSq + PickupTieBreakDistSq
				&& Priority > BestPickupPriority;
			if (bStrictlyCloser || bSameDistanceBetterType)
			{
				BestPickupDistSq = DistSq;
				BestPickupPriority = Priority;
				NearestPickup = Pickup;
			}
		}
	}

	if (bScanCorpses)
	{
		for (TActorIterator<ABTZBaseCharacter> It(World); It; ++It)
		{
			ABTZBaseCharacter* Char = *It;
			if (!IsValid(Char) || Char == Owner || !Char->IsDead() || IsLootActorBlocked(Char))
			{
				continue;
			}
			if (!UBTZInventoryAuthorityService::ActorHasRemainingLoot(Char))
			{
				continue;
			}
			if (OwnerInv && !UBTZInventoryAuthorityService::BotCanLootActor(OwnerInv, Char))
			{
				continue;
			}
			const float DistSq = FVector::DistSquared(Origin, Char->GetActorLocation());
			if (DistSq <= RadiusSq && DistSq < BestCorpseSq)
			{
				BestCorpseSq = DistSq;
				NearestCorpse = Char;
			}
		}
	}

	if (bScanContainers)
	{
		for (TActorIterator<AContainerBase> It(World); It; ++It)
		{
			AContainerBase* Container = *It;
			if (!IsValid(Container) || IsLootActorBlocked(Container))
			{
				continue;
			}
			if (!UBTZInventoryAuthorityService::ActorHasRemainingLoot(Container))
			{
				continue;
			}
			if (OwnerInv && !UBTZInventoryAuthorityService::BotCanLootActor(OwnerInv, Container))
			{
				continue;
			}
			const float DistSq = FVector::DistSquared(Origin, Container->GetActorLocation());
			if (DistSq <= RadiusSq && DistSq < BestContainerSq)
			{
				BestContainerSq = DistSq;
				NearestContainer = Container;
			}
		}
	}

	return GetBestLootTarget().IsValid();
}
