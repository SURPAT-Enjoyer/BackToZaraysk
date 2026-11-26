#include "BTZContinuumAnchor.h"

#include "BTZContinuumSubsystem.h"
#include "BackToZaraysk/Faction/BTZFactionLibrary.h"
#include "BackToZaraysk/Narrative/Components/BTZNarrativeParticipantComponent.h"
#include "BackToZaraysk/Trade/BTZShopDefinition.h"
#include "Components/ArrowComponent.h"
#include "Components/BillboardComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SplineComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	int32 GNextContinuumAnchorId = 1;

	const TCHAR* EditorIconTexturePath = TEXT("/Engine/EditorResources/S_Note.S_Note");
	constexpr float PatrolPointSphereRadiusCm = 55.f;
}

ABTZContinuumAnchor::ABTZContinuumAnchor()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	EditorIcon = CreateDefaultSubobject<UBillboardComponent>(TEXT("EditorIcon"));
	EditorIcon->SetupAttachment(SceneRoot);
	EditorIcon->SetHiddenInGame(true);
	static ConstructorHelpers::FObjectFinder<UTexture2D> IconFinder(EditorIconTexturePath);
	if (IconFinder.Succeeded())
	{
		EditorIcon->SetSprite(IconFinder.Object);
	}

	InfluenceRadiusVisual = CreateDefaultSubobject<USphereComponent>(TEXT("InfluenceRadius"));
	InfluenceRadiusVisual->SetupAttachment(SceneRoot);
	ConfigureEditorOnlySphere(InfluenceRadiusVisual, FColor(255, 196, 64), InfluenceRadiusCm);

	PatrolRadiusVisual = CreateDefaultSubobject<USphereComponent>(TEXT("PatrolRadius"));
	PatrolRadiusVisual->SetupAttachment(SceneRoot);
	ConfigureEditorOnlySphere(PatrolRadiusVisual, FColor(128, 220, 96), PatrolRadiusCm);

	PatrolRouteSpline = CreateDefaultSubobject<USplineComponent>(TEXT("PatrolRoute"));
	PatrolRouteSpline->SetupAttachment(SceneRoot);
	PatrolRouteSpline->SetHiddenInGame(true);
	PatrolRouteSpline->SetClosedLoop(false);

#if WITH_EDITORONLY_DATA
	bIsSpatiallyLoaded = false;
#endif
}

void ABTZContinuumAnchor::ConfigureEditorOnlySphere(
	USphereComponent* Sphere,
	const FColor& Color,
	const float RadiusCm) const
{
	if (!Sphere)
	{
		return;
	}

	Sphere->InitSphereRadius(RadiusCm);
	Sphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sphere->SetGenerateOverlapEvents(false);
	Sphere->SetHiddenInGame(true);
	Sphere->SetVisibility(true);
	Sphere->ShapeColor = Color;
	Sphere->bDrawOnlyIfSelected = false;
	Sphere->SetLineThickness(2.5f);
}

FVector ABTZContinuumAnchor::GetPatrolPointWorldLocation(const FBTZContinuumPatrolPoint& Point) const
{
	return GetActorTransform().TransformPosition(Point.RelativeLocation);
}

namespace
{
	bool IsHourInsideScheduleSlot(const float Hour, const float StartHour, const float EndHour)
	{
		if (FMath::IsNearlyEqual(StartHour, EndHour))
		{
			return false;
		}
		if (StartHour < EndHour)
		{
			return Hour >= StartHour && Hour < EndHour;
		}
		return Hour >= StartHour || Hour < EndHour;
	}
}

EBTZContinuumAnchorJobHint ABTZContinuumAnchor::GetEffectiveJobHint(const float SimulatedHourOfDay) const
{
	if (!bUseDailySchedule || DailySchedule.Num() == 0)
	{
		return JobHint;
	}

	const float Hour = FMath::Fmod(SimulatedHourOfDay, 24.f);
	for (const FBTZContinuumAnchorScheduleSlot& Slot : DailySchedule)
	{
		if (IsHourInsideScheduleSlot(Hour, Slot.StartHour, Slot.EndHour))
		{
			return Slot.JobHint;
		}
	}

	return JobHint;
}

float ABTZContinuumAnchor::GetGoalValue(const EBTZBotLongTermGoal Goal) const
{
	switch (Goal)
	{
	case EBTZBotLongTermGoal::Money: return MoneyGoalValue;
	case EBTZBotLongTermGoal::RevealZone: return RevealZoneGoalValue;
	case EBTZBotLongTermGoal::Migration: return MigrationGoalValue;
	case EBTZBotLongTermGoal::Trade: return TradeGoalValue;
	case EBTZBotLongTermGoal::KillTarget: return KillTargetGoalValue;
	case EBTZBotLongTermGoal::Survive: return SurviveGoalValue;
	case EBTZBotLongTermGoal::None:
	default:
		return 0.f;
	}
}

void ABTZContinuumAnchor::AuthorityRerollGoalValues()
{
	MoneyGoalValue = MoneyGoalValueRange.RollRandom();
	RevealZoneGoalValue = RevealZoneGoalValueRange.RollRandom();
	MigrationGoalValue = MigrationGoalValueRange.RollRandom();
	TradeGoalValue = TradeGoalValueRange.RollRandom();
	KillTargetGoalValue = KillTargetGoalValueRange.RollRandom();
	SurviveGoalValue = SurviveGoalValueRange.RollRandom();
}

void ABTZContinuumAnchor::AuthorityTickGoalValueRefresh(const float GameMinutesDelta)
{
	if (GoalValueRefreshIntervalGameMinutes <= KINDA_SMALL_NUMBER || GameMinutesDelta <= 0.f)
	{
		return;
	}

	GoalValueRefreshRemainingGameMinutes -= GameMinutesDelta;
	while (GoalValueRefreshRemainingGameMinutes <= KINDA_SMALL_NUMBER)
	{
		AuthorityRerollGoalValues();
		GoalValueRefreshRemainingGameMinutes += GoalValueRefreshIntervalGameMinutes;
	}
}

void ABTZContinuumAnchor::ClearPatrolPointEditorComponents()
{
	for (USphereComponent* Marker : PatrolPointVisuals)
	{
		if (IsValid(Marker))
		{
			Marker->DestroyComponent();
		}
	}
	PatrolPointVisuals.Reset();

	for (UArrowComponent* Arrow : PatrolPointArrows)
	{
		if (IsValid(Arrow))
		{
			Arrow->DestroyComponent();
		}
	}
	PatrolPointArrows.Reset();

	for (UTextRenderComponent* Label : PatrolPointLabels)
	{
		if (IsValid(Label))
		{
			Label->DestroyComponent();
		}
	}
	PatrolPointLabels.Reset();
}

void ABTZContinuumAnchor::RebuildPatrolRouteSpline(const TArray<FVector>& WorldPoints) const
{
	if (!PatrolRouteSpline)
	{
		return;
	}

	PatrolRouteSpline->ClearSplinePoints(false);
	if (WorldPoints.Num() < 2)
	{
		PatrolRouteSpline->UpdateSpline();
		PatrolRouteSpline->SetVisibility(false);
		return;
	}

	for (int32 i = 0; i < WorldPoints.Num(); ++i)
	{
		const FVector Local = PatrolRouteSpline->GetComponentTransform().InverseTransformPosition(WorldPoints[i]);
		PatrolRouteSpline->AddSplinePoint(Local, ESplineCoordinateSpace::Local, false);
	}

	if (bClosePatrolRoute && WorldPoints.Num() >= 3)
	{
		PatrolRouteSpline->SetClosedLoop(true);
	}
	else
	{
		PatrolRouteSpline->SetClosedLoop(false);
	}

	PatrolRouteSpline->UpdateSpline();
	PatrolRouteSpline->SetVisibility(bShowEditorVisualization);
}

void ABTZContinuumAnchor::UpdateEditorVisualization()
{
	const bool bShow = bShowEditorVisualization;
	const auto SetSphereVisible = [bShow](USphereComponent* Sphere)
	{
		if (Sphere)
		{
			Sphere->SetVisibility(bShow);
		}
	};

	if (EditorIcon)
	{
		EditorIcon->SetVisibility(bShow);
	}

	if (InfluenceRadiusVisual)
	{
		InfluenceRadiusVisual->SetSphereRadius(FMath::Max(100.f, InfluenceRadiusCm));
		SetSphereVisible(InfluenceRadiusVisual);
	}

	if (PatrolRadiusVisual)
	{
		PatrolRadiusVisual->SetSphereRadius(FMath::Max(50.f, PatrolRadiusCm));
		SetSphereVisible(PatrolRadiusVisual);
	}

	ClearPatrolPointEditorComponents();

	TArray<FVector> RouteWorldPoints;
	RouteWorldPoints.Reserve(PatrolPoints.Num() + EditorPatrolPreviewSamples);

	if (!bShow)
	{
		RebuildPatrolRouteSpline(RouteWorldPoints);
		return;
	}

	const FVector Center = GetAnchorCenter();

	if (PatrolPoints.Num() > 0)
	{
		int32 PointIdx = 0;
		for (const FBTZContinuumPatrolPoint& Pt : PatrolPoints)
		{
			const FVector WorldPt = GetPatrolPointWorldLocation(Pt);
			RouteWorldPoints.Add(WorldPt);

			const FName CompName = *FString::Printf(TEXT("PatrolPoint_%d"), PointIdx);
			USphereComponent* Marker = NewObject<USphereComponent>(this, CompName);
			if (Marker)
			{
				Marker->SetupAttachment(SceneRoot);
				ConfigureEditorOnlySphere(Marker, FColor(72, 168, 255), PatrolPointSphereRadiusCm);
				Marker->SetWorldLocation(WorldPt);
				Marker->RegisterComponent();
				PatrolPointVisuals.Add(Marker);
			}

			const FName ArrowName = *FString::Printf(TEXT("PatrolArrow_%d"), PointIdx);
			UArrowComponent* Arrow = NewObject<UArrowComponent>(this, ArrowName);
			if (Arrow)
			{
				Arrow->SetupAttachment(SceneRoot);
				Arrow->SetHiddenInGame(true);
				Arrow->SetVisibility(true);
				Arrow->ArrowColor = FColor(72, 168, 255);
				Arrow->ArrowSize = 1.2f;
				Arrow->SetWorldLocation(WorldPt);
				const FVector ToCenter = (Center - WorldPt).GetSafeNormal2D();
				if (!ToCenter.IsNearlyZero())
				{
					Arrow->SetWorldRotation(ToCenter.Rotation());
				}
				Arrow->RegisterComponent();
				PatrolPointArrows.Add(Arrow);
			}

			const FString LabelText = Pt.Label.IsEmpty()
				? FString::Printf(TEXT("P%d"), PointIdx + 1)
				: Pt.Label;
			const FName LabelName = *FString::Printf(TEXT("PatrolLabel_%d"), PointIdx);
			UTextRenderComponent* Label = NewObject<UTextRenderComponent>(this, LabelName);
			if (Label)
			{
				Label->SetupAttachment(SceneRoot);
				Label->SetHiddenInGame(true);
				Label->SetVisibility(true);
				Label->SetText(FText::FromString(LabelText));
				Label->SetTextRenderColor(FColor(200, 230, 255));
				Label->SetHorizontalAlignment(EHTA_Center);
				Label->SetWorldLocation(WorldPt + FVector(0.f, 0.f, 90.f));
				Label->SetWorldScale3D(FVector(1.2f));
				Label->RegisterComponent();
				PatrolPointLabels.Add(Label);
			}

			++PointIdx;
		}
	}
	else if (EditorPatrolPreviewSamples > 0)
	{
		const int32 Samples = FMath::Clamp(EditorPatrolPreviewSamples, 0, 32);
		for (int32 i = 0; i < Samples; ++i)
		{
			const float Angle = (2.f * PI * static_cast<float>(i)) / static_cast<float>(Samples);
			const FVector Offset(FMath::Cos(Angle) * PatrolRadiusCm, FMath::Sin(Angle) * PatrolRadiusCm, 0.f);
			const FVector WorldPt = Center + Offset;
			RouteWorldPoints.Add(WorldPt);

			const FName CompName = *FString::Printf(TEXT("PatrolPreview_%d"), i);
			USphereComponent* Marker = NewObject<USphereComponent>(this, CompName);
			if (Marker)
			{
				Marker->SetupAttachment(SceneRoot);
				ConfigureEditorOnlySphere(Marker, FColor(96, 96, 96), 40.f);
				Marker->SetWorldLocation(WorldPt);
				Marker->RegisterComponent();
				PatrolPointVisuals.Add(Marker);
			}
		}
	}

	RebuildPatrolRouteSpline(RouteWorldPoints);
}

void ABTZContinuumAnchor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	UpdateEditorVisualization();
}

#if WITH_EDITOR
void ABTZContinuumAnchor::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	UpdateEditorVisualization();
}

void ABTZContinuumAnchor::PostEditMove(const bool bFinished)
{
	Super::PostEditMove(bFinished);
	if (bFinished)
	{
		UpdateEditorVisualization();
	}
}
#endif

void ABTZContinuumAnchor::BeginPlay()
{
	Super::BeginPlay();

	if (EditorIcon)
	{
		EditorIcon->SetVisibility(false);
	}
	if (InfluenceRadiusVisual)
	{
		InfluenceRadiusVisual->SetVisibility(false);
	}
	if (PatrolRadiusVisual)
	{
		PatrolRadiusVisual->SetVisibility(false);
	}
	if (PatrolRouteSpline)
	{
		PatrolRouteSpline->SetVisibility(false);
	}
	ClearPatrolPointEditorComponents();

	if (AnchorId <= 0)
	{
		AnchorId = GNextContinuumAnchorId++;
	}
	else
	{
		GNextContinuumAnchorId = FMath::Max(GNextContinuumAnchorId, AnchorId + 1);
	}

	AuthorityRerollGoalValues();
	GoalValueRefreshRemainingGameMinutes = GoalValueRefreshIntervalGameMinutes;

	RegisterWithContinuum();
}

void ABTZContinuumAnchor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnregisterFromContinuum();
	Super::EndPlay(EndPlayReason);
}

FVector ABTZContinuumAnchor::GetAnchorCenter() const
{
	return GetActorLocation();
}

bool ABTZContinuumAnchor::AcceptsFaction(const EBTZFactionId FactionId) const
{
	if (!bExclusiveFaction)
	{
		return true;
	}
	return FactionFilter == EBTZFactionId::Neutral || FactionFilter == FactionId;
}

bool ABTZContinuumAnchor::AcceptsSpecies(const EBTZSpeciesId SpeciesId) const
{
	if (UBTZFactionLibrary::IsHumanSpecies(SpeciesId) || SpeciesId == EBTZSpeciesId::None)
	{
		return AvailableForHumans;
	}
	if (UBTZFactionLibrary::IsAnimalSpecies(SpeciesId))
	{
		return AvailableForAnimals;
	}
	if (UBTZFactionLibrary::IsMonsterSpecies(SpeciesId))
	{
		return AvailableForMonsters;
	}
	return AvailableForHumans;
}

bool ABTZContinuumAnchor::AcceptsOccupant(const EBTZFactionId FactionId, const EBTZSpeciesId SpeciesId) const
{
	return AcceptsFaction(FactionId) && AcceptsSpecies(SpeciesId);
}

FVector ABTZContinuumAnchor::PickPatrolDestination(const int32 Seed) const
{
	if (PatrolPoints.Num() > 0)
	{
		const int32 Idx = FMath::Abs(Seed) % PatrolPoints.Num();
		return GetPatrolPointWorldLocation(PatrolPoints[Idx]);
	}

	const FVector Center = GetAnchorCenter();
	FRandomStream Rng(Seed != 0 ? Seed : FMath::Rand());
	const float Angle = Rng.FRandRange(0.f, 2.f * PI);
	const float Dist = Rng.FRandRange(50.f, PatrolRadiusCm);
	return Center + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f);
}

bool ABTZContinuumAnchor::ContainsLocation2D(const FVector& WorldLocation) const
{
	return FVector::DistSquared2D(WorldLocation, GetAnchorCenter()) <= FMath::Square(InfluenceRadiusCm);
}

bool ABTZContinuumAnchor::HasTradeVendor() const
{
	return ResolveVendorActor() != nullptr;
}

AActor* ABTZContinuumAnchor::ResolveVendorActor() const
{
	if (VendorActor.IsValid())
	{
		return VendorActor.Get();
	}
	return VendorActor.LoadSynchronous();
}

bool ABTZContinuumAnchor::ResolveTradeVendor(AActor*& OutVendor, UBTZShopDefinition*& OutShop) const
{
	OutVendor = nullptr;
	OutShop = nullptr;

	OutVendor = ResolveVendorActor();
	if (!OutVendor)
	{
		return false;
	}

	if (ShopDefinitionOverride)
	{
		OutShop = ShopDefinitionOverride;
		return true;
	}

	if (const UBTZNarrativeParticipantComponent* Participant =
		OutVendor->FindComponentByClass<UBTZNarrativeParticipantComponent>())
	{
		OutShop = Participant->ShopDefinition;
	}

	return OutShop != nullptr;
}

void ABTZContinuumAnchor::RegisterWithContinuum()
{
	if (UWorld* World = GetWorld())
	{
		if (UBTZContinuumSubsystem* Sub = UBTZContinuumSubsystem::Get(World))
		{
			Sub->RegisterAnchor(this);
		}
	}
}

void ABTZContinuumAnchor::UnregisterFromContinuum()
{
	if (UWorld* World = GetWorld())
	{
		if (UBTZContinuumSubsystem* Sub = UBTZContinuumSubsystem::Get(World))
		{
			Sub->UnregisterAnchor(this);
		}
	}
}
