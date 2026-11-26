#include "BackToZaraysk/Travel/BTZTravelSpawnZone.h"

#include "Components/ArrowComponent.h"
#include "Components/BillboardComponent.h"
#include "Components/BoxComponent.h"
#include "EngineUtils.h"

ABTZTravelSpawnZone::ABTZTravelSpawnZone()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	PreviewBounds = CreateDefaultSubobject<UBoxComponent>(TEXT("PreviewBounds"));
	PreviewBounds->SetupAttachment(SceneRoot);
	PreviewBounds->SetBoxExtent(FVector(120.f, 120.f, 120.f));
	PreviewBounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PreviewBounds->SetGenerateOverlapEvents(false);
	PreviewBounds->SetHiddenInGame(true);

	FacingArrow = CreateDefaultSubobject<UArrowComponent>(TEXT("FacingArrow"));
	FacingArrow->SetupAttachment(SceneRoot);
	FacingArrow->SetHiddenInGame(true);
	FacingArrow->ArrowSize = 1.5f;

	EditorIcon = CreateDefaultSubobject<UBillboardComponent>(TEXT("EditorIcon"));
	EditorIcon->SetupAttachment(SceneRoot);
	EditorIcon->SetHiddenInGame(true);
}

FTransform ABTZTravelSpawnZone::GetSpawnTransform() const
{
	return GetActorTransform();
}

ABTZTravelSpawnZone* ABTZTravelSpawnZone::FindById(const UWorld* World, const int32 TravelSpawnZoneId)
{
	if (!World || TravelSpawnZoneId <= 0)
	{
		return nullptr;
	}

	for (TActorIterator<ABTZTravelSpawnZone> It(World); It; ++It)
	{
		ABTZTravelSpawnZone* Zone = *It;
		if (Zone && Zone->GetTravelSpawnZoneId() == TravelSpawnZoneId)
		{
			return Zone;
		}
	}

	return nullptr;
}

ABTZTravelSpawnZone* ABTZTravelSpawnZone::FindAny(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<ABTZTravelSpawnZone> It(World); It; ++It)
	{
		if (ABTZTravelSpawnZone* Zone = *It)
		{
			return Zone;
		}
	}

	return nullptr;
}

bool ABTZTravelSpawnZone::TryResolveSpawnTransform(
	const UWorld* World,
	const int32 PreferredTravelSpawnZoneId,
	FTransform& OutTransform)
{
	if (ABTZTravelSpawnZone* Zone = ResolveZone(World, PreferredTravelSpawnZoneId))
	{
		OutTransform = Zone->GetSpawnTransform();
		return true;
	}
	return false;
}

ABTZTravelSpawnZone* ABTZTravelSpawnZone::ResolveZone(
	const UWorld* World,
	const int32 PreferredTravelSpawnZoneId)
{
	if (ABTZTravelSpawnZone* Zone = FindById(World, PreferredTravelSpawnZoneId))
	{
		return Zone;
	}
	return FindAny(World);
}
