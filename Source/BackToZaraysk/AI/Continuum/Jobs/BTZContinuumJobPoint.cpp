#include "BTZContinuumJobPoint.h"

#include "BTZContinuumJobPathNode.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumAgentRecord.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumSubsystem.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadMemberComponent.h"
#include "BackToZaraysk/Faction/BTZFactionLibrary.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BackToZaraysk/Time/BTZTimeLibrary.h"
#include "Components/ArrowComponent.h"
#include "Components/BillboardComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/Texture2D.h"
#include "UObject/ConstructorHelpers.h"

ABTZContinuumJobPoint::ABTZContinuumJobPoint()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	EditorSphere = CreateDefaultSubobject<USphereComponent>(TEXT("EditorSphere"));
	EditorSphere->SetupAttachment(SceneRoot);
	EditorSphere->InitSphereRadius(100.f);
	EditorSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EditorSphere->SetGenerateOverlapEvents(false);
	EditorSphere->SetHiddenInGame(true);
	EditorSphere->SetVisibility(true);
	EditorSphere->ShapeColor = FColor(255, 170, 40);
	EditorSphere->SetLineThickness(2.5f);

	FacingArrow = CreateDefaultSubobject<UArrowComponent>(TEXT("FacingArrow"));
	FacingArrow->SetupAttachment(SceneRoot);
	FacingArrow->SetHiddenInGame(true);
	FacingArrow->SetVisibility(true);
	FacingArrow->ArrowColor = FColor(255, 140, 20);
	FacingArrow->ArrowSize = 1.5f;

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

void ABTZContinuumJobPoint::BeginPlay()
{
	Super::BeginPlay();
	RefreshEditorVisualization();
	if (UWorld* World = GetWorld())
	{
		if (World->GetAuthGameMode())
		{
			if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(World))
			{
				Continuum->RegisterJobPoint(this);
			}
		}
	}
}

void ABTZContinuumJobPoint::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(World))
		{
			Continuum->UnregisterJobPoint(this);
		}
	}
	Super::EndPlay(EndPlayReason);
}

#if WITH_EDITOR
void ABTZContinuumJobPoint::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshEditorVisualization();
}

void ABTZContinuumJobPoint::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	if (JobId.IsNone())
	{
		JobId = FName(*GetActorLabel());
	}
	RefreshEditorVisualization();
}
#endif

void ABTZContinuumJobPoint::RefreshEditorVisualization()
{
	if (EditorSphere)
	{
		EditorSphere->SetVisibility(bShowEditorVisualization);
		EditorSphere->SetHiddenInGame(true);
	}
	if (FacingArrow)
	{
		const bool bShowArrow = bShowEditorVisualization && !bPathMode;
		FacingArrow->SetVisibility(bShowArrow);
		FacingArrow->SetHiddenInGame(true);
	}
}

float ABTZContinuumJobPoint::GetDefaultFacingYaw() const
{
	if (FacingArrow)
	{
		return FacingArrow->GetComponentRotation().Yaw;
	}
	return GetActorRotation().Yaw;
}

bool ABTZContinuumJobPoint::IsScheduleActiveNow(const UWorld* World) const
{
	if (!bUseSchedule || Schedule.Num() == 0)
	{
		return true;
	}

	const float Hour = UBTZTimeLibrary::GetHourOfDay(World);
	for (const FBTZContinuumJobScheduleSlot& Slot : Schedule)
	{
		if (BTZContinuumJobSchedule::IsHourInsideSlot(Hour, Slot.StartHour, Slot.EndHour))
		{
			return true;
		}
	}
	return false;
}

bool ABTZContinuumJobPoint::AcceptsOccupant(const FBTZContinuumAgentRecord& Record) const
{
	if (!IsAssignable())
	{
		return false;
	}

	const FBTZContinuumJobOccupantFilter& F = OccupantFilter;
	if (F.bExclusiveFaction && F.FactionFilter != EBTZFactionId::Neutral && Record.FactionId != F.FactionFilter)
	{
		return false;
	}

	if (UBTZFactionLibrary::IsHumanSpecies(Record.SpeciesId) || Record.SpeciesId == EBTZSpeciesId::None)
	{
		if (!F.AvailableForHumans) return false;
	}
	else if (UBTZFactionLibrary::IsAnimalSpecies(Record.SpeciesId))
	{
		if (!F.AvailableForAnimals) return false;
	}
	else if (UBTZFactionLibrary::IsMonsterSpecies(Record.SpeciesId))
	{
		if (!F.AvailableForMonsters) return false;
	}

	if (F.AllowedRanks.Num() > 0 && !F.AllowedRanks.Contains(Record.BotRank))
	{
		return false;
	}

	if (F.AllowedSquadRoles.Num() > 0)
	{
		if (Record.SquadId == 0)
		{
			if (!F.AllowedSquadRoles.Contains(EBTZBotSquadRole::Leader)
				&& !F.AllowedSquadRoles.Contains(Record.SquadRole))
			{
				return false;
			}
		}
		else if (!F.AllowedSquadRoles.Contains(Record.SquadRole))
		{
			return false;
		}
	}

	return true;
}

bool ABTZContinuumJobPoint::AcceptsBot(const ABTZBotCharacter* Bot) const
{
	if (!Bot)
	{
		return false;
	}

	FBTZContinuumAgentRecord Temp;
	Temp.FactionId = Bot->GetFactionId();
	Temp.SpeciesId = Bot->GetSpeciesId();
	Temp.BotRank = Bot->BotRank;
	Temp.SquadRole = Bot->GetSquadRole();
	if (const UBTZBotSquadMemberComponent* MC = Bot->GetSquadMemberComponent())
	{
		if (MC->GetSquad())
		{
			Temp.SquadId = 1;
		}
	}
	return AcceptsOccupant(Temp);
}

ABTZContinuumJobPathNode* ABTZContinuumJobPoint::ResolveStartPathNode() const
{
	if (!bPathMode)
	{
		return nullptr;
	}
	for (const TObjectPtr<ABTZContinuumJobPathNode>& NodePtr : PathRoots)
	{
		if (ABTZContinuumJobPathNode* Node = NodePtr.Get())
		{
			return Node;
		}
	}
	return nullptr;
}

bool ABTZContinuumJobPoint::IsAssignable() const
{
	if (!bEnabled || JobId.IsNone() || AnchorId <= 0)
	{
		return false;
	}
	if (bPathMode && !ResolveStartPathNode())
	{
		return false;
	}
	return true;
}
