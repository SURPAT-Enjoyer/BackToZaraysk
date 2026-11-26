#include "BTZContinuumZonePortal.h"

#include "BTZContinuumSubsystem.h"
#include "Components/ArrowComponent.h"
#include "Components/BillboardComponent.h"
#include "Engine/Texture2D.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	int32 GNextContinuumPortalId = 1;
	const TCHAR* EditorIconTexturePath = TEXT("/Engine/EditorResources/S_Trigger.S_Trigger");
}

ABTZContinuumZonePortal::ABTZContinuumZonePortal()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	FacingArrow = CreateDefaultSubobject<UArrowComponent>(TEXT("FacingArrow"));
	FacingArrow->SetupAttachment(SceneRoot);
	FacingArrow->SetHiddenInGame(true);
	EditorIcon = CreateDefaultSubobject<UBillboardComponent>(TEXT("EditorIcon"));
	EditorIcon->SetupAttachment(SceneRoot);
	EditorIcon->SetHiddenInGame(true);
	static ConstructorHelpers::FObjectFinder<UTexture2D> IconFinder(EditorIconTexturePath);
	if (IconFinder.Succeeded())
	{
		EditorIcon->SetSprite(IconFinder.Object);
	}

#if WITH_EDITORONLY_DATA
	bIsSpatiallyLoaded = false;
#endif
}

FVector ABTZContinuumZonePortal::GetArrivalLocation() const
{
	return GetActorLocation();
}

void ABTZContinuumZonePortal::BeginPlay()
{
	Super::BeginPlay();

	if (PortalId <= 0)
	{
		PortalId = GNextContinuumPortalId++;
	}
	else
	{
		GNextContinuumPortalId = FMath::Max(GNextContinuumPortalId, PortalId + 1);
	}

	RegisterWithContinuum();
}

void ABTZContinuumZonePortal::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnregisterFromContinuum();
	Super::EndPlay(EndPlayReason);
}

void ABTZContinuumZonePortal::RegisterWithContinuum()
{
	if (UWorld* World = GetWorld())
	{
		if (UBTZContinuumSubsystem* Subsystem = UBTZContinuumSubsystem::Get(World))
		{
			Subsystem->RegisterZonePortal(this);
		}
	}
}

void ABTZContinuumZonePortal::UnregisterFromContinuum()
{
	if (UWorld* World = GetWorld())
	{
		if (UBTZContinuumSubsystem* Subsystem = UBTZContinuumSubsystem::Get(World))
		{
			Subsystem->UnregisterZonePortal(this);
		}
	}
}
