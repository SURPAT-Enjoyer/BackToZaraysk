#include "BTZContinuumJobLookArrow.h"

#include "Components/ArrowComponent.h"
#include "Components/BillboardComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Texture2D.h"
#include "UObject/ConstructorHelpers.h"

ABTZContinuumJobLookArrow::ABTZContinuumJobLookArrow()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	FacingArrow = CreateDefaultSubobject<UArrowComponent>(TEXT("FacingArrow"));
	FacingArrow->SetupAttachment(SceneRoot);
	FacingArrow->SetHiddenInGame(true);
	FacingArrow->SetVisibility(true);
	FacingArrow->ArrowColor = FColor(80, 180, 255);
	FacingArrow->ArrowSize = 1.2f;

	EditorIcon = CreateDefaultSubobject<UBillboardComponent>(TEXT("EditorIcon"));
	EditorIcon->SetupAttachment(SceneRoot);
	EditorIcon->SetHiddenInGame(true);
	static ConstructorHelpers::FObjectFinder<UTexture2D> IconFinder(TEXT("/Engine/EditorResources/S_Note.S_Note"));
	if (IconFinder.Succeeded())
	{
		EditorIcon->SetSprite(IconFinder.Object);
	}

#if WITH_EDITORONLY_DATA
	bIsSpatiallyLoaded = false;
#endif
}

FVector ABTZContinuumJobLookArrow::GetLookDirection() const
{
	return GetActorForwardVector().GetSafeNormal2D();
}

float ABTZContinuumJobLookArrow::GetLookYawDegrees() const
{
	return GetActorRotation().Yaw;
}
