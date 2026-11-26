#include "BTZContinuumZoneNode.h"

#include "BTZContinuumSubsystem.h"
#include "BTZContinuumZoneGraph.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "KismetProceduralMeshLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace BTZContinuumZoneNodePrivate
{
	int32 GNextContinuumZoneId = 1;

	const FLinearColor LilacColor(0.78f, 0.52f, 1.f, 0.92f);
	const FLinearColor LilacDiscColor(0.78f, 0.52f, 1.f, 0.14f);
	const FColor LilacWireColor(200, 140, 255);

	constexpr float PyramidBaseHalfCm = 27.5f;
	constexpr float PyramidHeightCm = 65.f;
	constexpr float ZoneDiscLiftCm = 8.f;
	constexpr int32 ZoneDiscSegments = 72;
}

ABTZContinuumZoneNode::ABTZContinuumZoneNode()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	PyramidVisual = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("PyramidVisual"));
	PyramidVisual->SetupAttachment(SceneRoot);
	PyramidVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PyramidVisual->SetGenerateOverlapEvents(false);
	PyramidVisual->SetHiddenInGame(true);
	PyramidVisual->bUseAsyncCooking = false;
	PyramidVisual->CastShadow = false;

	ZoneDiscVisual = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("ZoneDiscVisual"));
	ZoneDiscVisual->SetupAttachment(SceneRoot);
	ZoneDiscVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ZoneDiscVisual->SetGenerateOverlapEvents(false);
	ZoneDiscVisual->SetHiddenInGame(true);
	ZoneDiscVisual->bUseAsyncCooking = false;
	ZoneDiscVisual->CastShadow = false;

	ZoneRadiusVisual = CreateDefaultSubobject<USphereComponent>(TEXT("ZoneRadius"));
	ZoneRadiusVisual->SetupAttachment(SceneRoot);

#if WITH_EDITORONLY_DATA
	bIsSpatiallyLoaded = false;
#endif

	ConfigureZoneRadiusSphere();
}

FVector ABTZContinuumZoneNode::GetZoneCenter() const
{
	return GetActorLocation();
}

bool ABTZContinuumZoneNode::ContainsLocation2D(const FVector& WorldLocation) const
{
	return FVector::DistSquared2D(WorldLocation, GetZoneCenter()) <= FMath::Square(ZoneRadiusCm);
}

float ABTZContinuumZoneNode::GetTravelCostTo(const int32 TargetZoneId) const
{
	for (const FBTZContinuumZoneEdge& Edge : OutgoingEdges)
	{
		if (Edge.TargetZoneId == TargetZoneId)
		{
			return FMath::Max(1.f, Edge.TravelCostSec);
		}
	}
	return 60.f;
}

void ABTZContinuumZoneNode::RebuildPyramidVisual()
{
	if (!PyramidVisual)
	{
		return;
	}

	PyramidVisual->ClearAllMeshSections();

	if (!bShowEditorVisualization)
	{
		PyramidVisual->SetVisibility(false);
		return;
	}

	const float BaseHalf = BTZContinuumZoneNodePrivate::PyramidBaseHalfCm;
	const float Height = BTZContinuumZoneNodePrivate::PyramidHeightCm;

	TArray<FVector> Vertices;
	Vertices.Reserve(5);
	Vertices.Add(FVector(-BaseHalf, -BaseHalf, 0.f));
	Vertices.Add(FVector(BaseHalf, -BaseHalf, 0.f));
	Vertices.Add(FVector(BaseHalf, BaseHalf, 0.f));
	Vertices.Add(FVector(-BaseHalf, BaseHalf, 0.f));
	Vertices.Add(FVector(0.f, 0.f, Height));

	TArray<int32> Triangles;
	Triangles.Reserve(18);
	auto AddTri = [&Triangles](const int32 A, const int32 B, const int32 C)
	{
		Triangles.Add(A);
		Triangles.Add(B);
		Triangles.Add(C);
	};
	AddTri(0, 1, 4);
	AddTri(1, 2, 4);
	AddTri(2, 3, 4);
	AddTri(3, 0, 4);
	AddTri(0, 3, 2);
	AddTri(0, 2, 1);

	TArray<FVector2D> UV0;
	UV0.Init(FVector2D::ZeroVector, Vertices.Num());

	TArray<FLinearColor> VertexColors;
	VertexColors.Init(BTZContinuumZoneNodePrivate::LilacColor, Vertices.Num());

	TArray<FVector> Normals;
	TArray<FProcMeshTangent> Tangents;
	UKismetProceduralMeshLibrary::CalculateTangentsForMesh(Vertices, Triangles, UV0, Normals, Tangents);

	PyramidVisual->CreateMeshSection_LinearColor(
		0,
		Vertices,
		Triangles,
		Normals,
		UV0,
		VertexColors,
		Tangents,
		false);

	if (!PyramidMaterial)
	{
		if (UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(
			nullptr,
			TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			PyramidMaterial = UMaterialInstanceDynamic::Create(BaseMat, this);
		}
	}
	if (PyramidMaterial)
	{
		PyramidMaterial->SetVectorParameterValue(TEXT("Color"), BTZContinuumZoneNodePrivate::LilacColor);
		PyramidVisual->SetMaterial(0, PyramidMaterial);
	}

	PyramidVisual->SetVisibility(true);
}

void ABTZContinuumZoneNode::ConfigureZoneRadiusSphere()
{
	if (!ZoneRadiusVisual)
	{
		return;
	}

	ZoneRadiusVisual->InitSphereRadius(FMath::Max(500.f, ZoneRadiusCm));
	ZoneRadiusVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ZoneRadiusVisual->SetGenerateOverlapEvents(false);
	ZoneRadiusVisual->SetHiddenInGame(true);
	ZoneRadiusVisual->SetVisibility(true);
	ZoneRadiusVisual->ShapeColor = BTZContinuumZoneNodePrivate::LilacWireColor;
	ZoneRadiusVisual->bDrawOnlyIfSelected = false;
	ZoneRadiusVisual->SetLineThickness(4.f);
}

void ABTZContinuumZoneNode::RebuildZoneDiscVisual()
{
	if (!ZoneDiscVisual)
	{
		return;
	}

	ZoneDiscVisual->ClearAllMeshSections();

	if (!bShowEditorVisualization)
	{
		ZoneDiscVisual->SetVisibility(false);
		return;
	}

	const float Radius = FMath::Max(500.f, ZoneRadiusCm);
	const int32 Segments = BTZContinuumZoneNodePrivate::ZoneDiscSegments;
	const float Z = BTZContinuumZoneNodePrivate::ZoneDiscLiftCm;

	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	Vertices.Reserve(Segments + 2);
	Triangles.Reserve(Segments * 3);

	Vertices.Add(FVector(0.f, 0.f, Z));
	for (int32 SegmentIndex = 0; SegmentIndex <= Segments; ++SegmentIndex)
	{
		const float Angle = (2.f * PI * SegmentIndex) / static_cast<float>(Segments);
		Vertices.Add(FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, Z));
	}

	for (int32 SegmentIndex = 0; SegmentIndex < Segments; ++SegmentIndex)
	{
		Triangles.Add(0);
		Triangles.Add(SegmentIndex + 1);
		Triangles.Add(SegmentIndex + 2);
	}

	TArray<FVector2D> UV0;
	UV0.Init(FVector2D::ZeroVector, Vertices.Num());

	TArray<FLinearColor> VertexColors;
	VertexColors.Init(BTZContinuumZoneNodePrivate::LilacDiscColor, Vertices.Num());

	TArray<FVector> Normals;
	TArray<FProcMeshTangent> Tangents;
	UKismetProceduralMeshLibrary::CalculateTangentsForMesh(Vertices, Triangles, UV0, Normals, Tangents);

	ZoneDiscVisual->CreateMeshSection_LinearColor(
		0,
		Vertices,
		Triangles,
		Normals,
		UV0,
		VertexColors,
		Tangents,
		false);

	if (!ZoneDiscMaterial)
	{
		if (UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(
			nullptr,
			TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			ZoneDiscMaterial = UMaterialInstanceDynamic::Create(BaseMat, this);
		}
	}
	if (ZoneDiscMaterial)
	{
		ZoneDiscMaterial->SetVectorParameterValue(TEXT("Color"), BTZContinuumZoneNodePrivate::LilacDiscColor);
		ZoneDiscVisual->SetMaterial(0, ZoneDiscMaterial);
	}

	ZoneDiscVisual->SetVisibility(true);
}

void ABTZContinuumZoneNode::UpdateEditorVisualization()
{
	ConfigureZoneRadiusSphere();
	if (ZoneRadiusVisual)
	{
		ZoneRadiusVisual->SetVisibility(bShowEditorVisualization);
	}

	RebuildZoneDiscVisual();
	RebuildPyramidVisual();

	if (!bShowEditorVisualization)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector Center = GetZoneCenter();
	for (const FBTZContinuumZoneEdge& Edge : OutgoingEdges)
	{
		if (Edge.TargetZoneId <= 0)
		{
			continue;
		}
		if (UBTZContinuumSubsystem* Sub = UBTZContinuumSubsystem::Get(World))
		{
			if (const ABTZContinuumZoneNode* Target = Sub->FindZoneNodeById(Edge.TargetZoneId))
			{
				DrawDebugLine(
					World,
					Center,
					Target->GetZoneCenter(),
					BTZContinuumZoneNodePrivate::LilacWireColor,
					false,
					-1.f,
					0,
					6.f);
			}
		}
	}
}

void ABTZContinuumZoneNode::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	UpdateEditorVisualization();
}

#if WITH_EDITOR
void ABTZContinuumZoneNode::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	UpdateEditorVisualization();
}

void ABTZContinuumZoneNode::PostEditMove(const bool bFinished)
{
	Super::PostEditMove(bFinished);
	UpdateEditorVisualization();
}
#endif

void ABTZContinuumZoneNode::BeginPlay()
{
	Super::BeginPlay();

	if (ZoneId <= 0)
	{
		ZoneId = BTZContinuumZoneNodePrivate::GNextContinuumZoneId++;
	}
	else
	{
		BTZContinuumZoneNodePrivate::GNextContinuumZoneId =
			FMath::Max(BTZContinuumZoneNodePrivate::GNextContinuumZoneId, ZoneId + 1);
	}

	RegisterWithContinuum();

	if (ZoneRadiusVisual)
	{
		ZoneRadiusVisual->SetVisibility(false);
	}
	if (ZoneDiscVisual)
	{
		ZoneDiscVisual->SetVisibility(false);
	}
	if (PyramidVisual)
	{
		PyramidVisual->SetVisibility(false);
	}
}

void ABTZContinuumZoneNode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnregisterFromContinuum();
	Super::EndPlay(EndPlayReason);
}

void ABTZContinuumZoneNode::RegisterWithContinuum()
{
	if (UWorld* World = GetWorld())
	{
		if (UBTZContinuumSubsystem* Sub = UBTZContinuumSubsystem::Get(World))
		{
			Sub->RegisterZoneNode(this);
		}
	}
}

void ABTZContinuumZoneNode::UnregisterFromContinuum()
{
	if (UWorld* World = GetWorld())
	{
		if (UBTZContinuumSubsystem* Sub = UBTZContinuumSubsystem::Get(World))
		{
			Sub->UnregisterZoneNode(this);
		}
	}
}
