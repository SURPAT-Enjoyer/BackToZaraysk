#include "BTZContinuumJobPathNode.h"

#include "BTZContinuumJobLookArrow.h"
#include "Components/BillboardComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/Texture2D.h"
#include "UObject/ConstructorHelpers.h"

ABTZContinuumJobPathNode::ABTZContinuumJobPathNode()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	EditorSphere = CreateDefaultSubobject<USphereComponent>(TEXT("EditorSphere"));
	EditorSphere->SetupAttachment(SceneRoot);
	EditorSphere->InitSphereRadius(80.f);
	EditorSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EditorSphere->SetGenerateOverlapEvents(false);
	EditorSphere->SetHiddenInGame(true);
	EditorSphere->SetVisibility(true);
	EditorSphere->ShapeColor = FColor(120, 200, 255);
	EditorSphere->SetLineThickness(2.f);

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

#if WITH_EDITOR
void ABTZContinuumJobPathNode::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	if (NodeId.IsNone())
	{
		NodeId = FName(*GetActorLabel());
	}
}
#endif

void ABTZContinuumJobPathNode::GetSortedLookArrows(TArray<ABTZContinuumJobLookArrow*>& OutArrows) const
{
	OutArrows.Reset();
	for (const TObjectPtr<ABTZContinuumJobLookArrow>& Soft : LookArrows)
	{
		if (ABTZContinuumJobLookArrow* Arrow = Soft.Get())
		{
			OutArrows.Add(Arrow);
		}
	}
	OutArrows.Sort([](const ABTZContinuumJobLookArrow& A, const ABTZContinuumJobLookArrow& B)
	{
		return A.LookId < B.LookId;
	});
}
