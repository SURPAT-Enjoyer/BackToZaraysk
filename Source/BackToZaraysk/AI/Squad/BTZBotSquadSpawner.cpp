#include "BTZBotSquadSpawner.h"



#include "BTZBotSquad.h"

#include "BackToZaraysk/AI/Continuum/BTZContinuumAnchor.h"

#include "BackToZaraysk/AI/Continuum/BTZContinuumSubsystem.h"

#include "BTZBotSquadMemberComponent.h"

#include "BTZBotSquadTemplate.h"

#include "BackToZaraysk/AI/BTZBotCharacter.h"

#include "Components/ArrowComponent.h"

#include "Components/BillboardComponent.h"

#include "Components/SceneComponent.h"

#include "Components/SphereComponent.h"

#include "Components/TextRenderComponent.h"

#include "Engine/Texture2D.h"

#include "NavigationSystem.h"

#include "Engine/World.h"

#include "UObject/ConstructorHelpers.h"



namespace BTZBotSquadSpawnerPrivate

{

	static int32 GNextSquadId = 1;



	const TCHAR* SpawnerIconTexturePath = TEXT("/Engine/EditorResources/S_TargetPoint.S_TargetPoint");

	constexpr float MemberPreviewSphereRadiusCm = 42.f;

}



ABTZBotSquadSpawner::ABTZBotSquadSpawner()

{

	PrimaryActorTick.bCanEverTick = false;



	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));

	SetRootComponent(SceneRoot);



	EditorIcon = CreateDefaultSubobject<UBillboardComponent>(TEXT("EditorIcon"));

	EditorIcon->SetupAttachment(SceneRoot);

	EditorIcon->SetHiddenInGame(true);



	static ConstructorHelpers::FObjectFinder<UTexture2D> IconFinder(BTZBotSquadSpawnerPrivate::SpawnerIconTexturePath);

	if (IconFinder.Succeeded())

	{

		EditorIcon->SetSprite(IconFinder.Object);

	}



	SpawnFacingArrow = CreateDefaultSubobject<UArrowComponent>(TEXT("SpawnFacing"));

	SpawnFacingArrow->SetupAttachment(SceneRoot);

	SpawnFacingArrow->SetHiddenInGame(true);

	SpawnFacingArrow->ArrowColor = FColor(255, 196, 64);

	SpawnFacingArrow->ArrowSize = 1.35f;



	FormationRadiusVisual = CreateDefaultSubobject<USphereComponent>(TEXT("FormationRadius"));

	FormationRadiusVisual->SetupAttachment(SceneRoot);

	FormationRadiusVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	FormationRadiusVisual->SetGenerateOverlapEvents(false);

	FormationRadiusVisual->SetHiddenInGame(true);

	FormationRadiusVisual->ShapeColor = FColor(120, 200, 255);

	FormationRadiusVisual->bDrawOnlyIfSelected = false;

	FormationRadiusVisual->SetLineThickness(2.f);



	EditorLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("EditorLabel"));

	EditorLabel->SetupAttachment(SceneRoot);

	EditorLabel->SetRelativeLocation(FVector(0.f, 0.f, 140.f));

	EditorLabel->SetHiddenInGame(true);

	EditorLabel->SetHorizontalAlignment(EHTA_Center);

	EditorLabel->SetVerticalAlignment(EVRTA_TextBottom);

	EditorLabel->SetWorldSize(48.f);

	EditorLabel->SetTextRenderColor(FColor(220, 235, 255));



#if WITH_EDITORONLY_DATA

	bIsSpatiallyLoaded = false;

#endif

}



void ABTZBotSquadSpawner::OnConstruction(const FTransform& Transform)

{

	Super::OnConstruction(Transform);

	UpdateEditorVisualization();

}



#if WITH_EDITOR

void ABTZBotSquadSpawner::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)

{

	Super::PostEditChangeProperty(PropertyChangedEvent);

	UpdateEditorVisualization();

}



void ABTZBotSquadSpawner::PostEditMove(bool bFinished)

{

	Super::PostEditMove(bFinished);

	if (bFinished)

	{

		UpdateEditorVisualization();

	}

}

#endif



void ABTZBotSquadSpawner::ClearMemberPreviewMarkers()

{

	for (USphereComponent* Marker : MemberPreviewMarkers)

	{

		if (IsValid(Marker))

		{

			Marker->DestroyComponent();

		}

	}

	MemberPreviewMarkers.Reset();

}



int32 ABTZBotSquadSpawner::GetEditorPreviewMemberCount() const

{

	if (ManualEntries.Num() > 0)

	{

		return ManualEntries.Num();

	}

	if (SpawnMode == EBTZSquadSpawnMode::Template && SquadTemplate)

	{

		return FMath::Clamp(SquadTemplate->MemberCountMax, 1, 5) + 1;

	}

	return FMath::Clamp(RandomMemberCountMax, 1, 5);

}



FVector ABTZBotSquadSpawner::GetEditorPreviewOffset(const int32 MemberIndex, const int32 TotalCount) const

{

	if (ManualEntries.Num() > 0 && ManualEntries.IsValidIndex(MemberIndex))

	{

		return ManualEntries[MemberIndex].RelativeLocation;

	}

	return ComputeSpawnOffset(MemberIndex, TotalCount);

}



void ABTZBotSquadSpawner::RebuildMemberPreviewMarkers()

{

	ClearMemberPreviewMarkers();



	if (!bShowEditorVisualization || !SceneRoot)

	{

		return;

	}



	const int32 PreviewCount = GetEditorPreviewMemberCount();

	for (int32 i = 0; i < PreviewCount; ++i)

	{

		const FVector Offset = GetEditorPreviewOffset(i, PreviewCount);



		const bool bLeaderSlot = ManualEntries.Num() > 0 && ManualEntries.IsValidIndex(i)

			? ManualEntries[i].Role == EBTZBotSquadRole::Leader

			: (i == 0);



		USphereComponent* Marker = NewObject<USphereComponent>(

			this,

			USphereComponent::StaticClass(),

			*FString::Printf(TEXT("MemberPreview_%d"), i));

		Marker->SetupAttachment(SceneRoot);

		Marker->SetRelativeLocation(Offset);

		Marker->InitSphereRadius(BTZBotSquadSpawnerPrivate::MemberPreviewSphereRadiusCm);

		Marker->SetCollisionEnabled(ECollisionEnabled::NoCollision);

		Marker->SetGenerateOverlapEvents(false);

		Marker->SetHiddenInGame(true);

		Marker->ShapeColor = bLeaderSlot ? FColor(255, 210, 64) : FColor(96, 180, 255);

		Marker->bDrawOnlyIfSelected = false;

		Marker->SetLineThickness(2.f);

		Marker->RegisterComponent();

		MemberPreviewMarkers.Add(Marker);

	}

}



void ABTZBotSquadSpawner::UpdateEditorVisualization()

{

	const bool bShow = bShowEditorVisualization;



	if (EditorIcon)

	{

		EditorIcon->SetVisibility(bShow);

	}

	if (SpawnFacingArrow)

	{

		SpawnFacingArrow->SetVisibility(bShow);

	}

	if (FormationRadiusVisual)

	{

		const int32 PreviewCount = GetEditorPreviewMemberCount();

		const float Radius = PreviewCount <= 1 ? 50.f : FMath::Max(MemberSpacingCm, 50.f);

		FormationRadiusVisual->SetSphereRadius(Radius);

		FormationRadiusVisual->SetVisibility(bShow && PreviewCount > 1);

	}

	if (EditorLabel)

	{

		EditorLabel->SetVisibility(bShow);



		int32 PreviewCount = GetEditorPreviewMemberCount();

		FString CountStr;

		if (ManualEntries.Num() > 0)

		{

			CountStr = FString::Printf(TEXT("%d manual"), ManualEntries.Num());

		}

		else if (SpawnMode == EBTZSquadSpawnMode::Template && SquadTemplate)

		{

			CountStr = FString::Printf(TEXT("%d-%d tpl"),

				FMath::Clamp(SquadTemplate->MemberCountMin, 1, 5) + 1,

				FMath::Clamp(SquadTemplate->MemberCountMax, 1, 5) + 1);

		}

		else

		{

			CountStr = FString::Printf(TEXT("%d-%d"),

				FMath::Clamp(RandomMemberCountMin, 1, 5),

				FMath::Clamp(RandomMemberCountMax, 1, 5));

		}



		const UEnum* FactionEnum = StaticEnum<EBTZFactionId>();

		const FString FactionStr = FactionEnum

			? FactionEnum->GetDisplayNameTextByValue(static_cast<int64>(FactionOverride)).ToString()

			: TEXT("?");



		FString AnchorStr = TEXT("no anchor");

		if (ContinuumHomeAnchor)

		{

			AnchorStr = FString::Printf(TEXT("anchor#%d"), ContinuumHomeAnchor->GetAnchorId());

		}



		EditorLabel->SetText(FText::FromString(FString::Printf(

			TEXT("Squad Spawner\n%s | %s\n%s"),

			*FactionStr,

			*CountStr,

			*AnchorStr)));

	}



	RebuildMemberPreviewMarkers();

}



void ABTZBotSquadSpawner::BeginPlay()

{

	Super::BeginPlay();

	if (HasAuthority())

	{

		AuthoritySpawnSquad();

	}

}



int32 ABTZBotSquadSpawner::ResolveMemberCount(FRandomStream& Rng) const

{

	if (ManualEntries.Num() > 0)

	{

		return ManualEntries.Num();

	}

	if (SpawnMode == EBTZSquadSpawnMode::Template && SquadTemplate)

	{

		const int32 MinC = FMath::Clamp(SquadTemplate->MemberCountMin, 1, 5);

		const int32 MaxC = FMath::Clamp(SquadTemplate->MemberCountMax, MinC, 5);

		return Rng.RandRange(MinC, MaxC) + 1; // +1 leader

	}

	const int32 MinC = FMath::Clamp(RandomMemberCountMin, 1, 5);

	const int32 MaxC = FMath::Clamp(RandomMemberCountMax, MinC, 5);

	return Rng.RandRange(MinC, MaxC);

}



FVector ABTZBotSquadSpawner::ComputeSpawnOffset(const int32 MemberIndex, const int32 TotalCount) const

{

	if (TotalCount <= 1)

	{

		return FVector::ZeroVector;

	}

	const float Angle = (2.f * PI * static_cast<float>(MemberIndex)) / static_cast<float>(TotalCount);

	return FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * MemberSpacingCm;

}



void ABTZBotSquadSpawner::AssignRolesAfterSpawn(

	ABTZBotSquad* Squad,

	const TArray<ABTZBotCharacter*>& Bots,

	FRandomStream& Rng) const

{

	if (!Squad || Bots.Num() == 0)

	{

		return;

	}



	TArray<ABTZBotCharacter*> Living = Bots;

	const int32 LeaderIdx = Rng.RandRange(0, Living.Num() - 1);

	ABTZBotCharacter* LeaderBot = Living[LeaderIdx];



	for (int32 i = 0; i < Living.Num(); ++i)

	{

		ABTZBotCharacter* B = Living[i];

		EBTZBotSquadRole MemberRole = (B == LeaderBot) ? EBTZBotSquadRole::Leader : EBTZBotSquadRole::Assault;

		if (B != LeaderBot)

		{

			if (SquadTemplate)

			{

				MemberRole = SquadTemplate->PickNonLeaderRole(Rng);

			}

			else

			{

				const EBTZBotSquadRole Pool[] = {

					EBTZBotSquadRole::Assault,

					EBTZBotSquadRole::Sniper,

					EBTZBotSquadRole::Support,

					EBTZBotSquadRole::Heavy,

					EBTZBotSquadRole::Medic,

					EBTZBotSquadRole::Engineer,

				};

				MemberRole = Pool[Rng.RandRange(0, UE_ARRAY_COUNT(Pool) - 1)];

			}

		}

		if (UBTZBotSquadMemberComponent* MC = B->GetSquadMemberComponent())

		{

			MC->AuthoritySetSquadRole(MemberRole);

		}

	}

}



void ABTZBotSquadSpawner::AuthoritySpawnSquad()

{

	if (!HasAuthority() || !BotClass)

	{

		return;

	}



	UWorld* World = GetWorld();

	if (!World)

	{

		return;

	}



	const int32 SquadId = BTZBotSquadSpawnerPrivate::GNextSquadId++;

	const int32 Seed = SquadRandomSeed != 0 ? SquadRandomSeed : FMath::Rand();

	FRandomStream Rng(Seed);



	const int32 MemberCount = ResolveMemberCount(Rng);

	const FVector Origin = GetActorLocation();



	FActorSpawnParameters SquadParams;

	SquadParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ABTZBotSquad* Squad = World->SpawnActor<ABTZBotSquad>(ABTZBotSquad::StaticClass(), Origin, FRotator::ZeroRotator, SquadParams);

	if (!Squad)

	{

		return;

	}

	Squad->InitializeSquad(SquadId, Seed, Origin, MemberCount, FactionOverride);

	SpawnedSquad = Squad;



	TArray<ABTZBotCharacter*> SpawnedBots;

	SpawnedBots.Reserve(MemberCount);



	for (int32 i = 0; i < MemberCount; ++i)

	{

		TSubclassOf<ABTZBotCharacter> ClassToSpawn = BotClass;

		EBTZBotSquadRole PresetRole = EBTZBotSquadRole::Assault;

		FVector Offset = ComputeSpawnOffset(i, MemberCount);



		if (ManualEntries.Num() > 0 && ManualEntries.IsValidIndex(i))

		{

			if (ManualEntries[i].BotClass)

			{

				ClassToSpawn = ManualEntries[i].BotClass;

			}

			PresetRole = ManualEntries[i].Role;

			Offset = ManualEntries[i].RelativeLocation;

		}



		FVector SpawnLoc = Origin + Offset;

		if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))

		{

			FNavLocation NavLoc;

			if (Nav->ProjectPointToNavigation(SpawnLoc, NavLoc, FVector(500.f, 500.f, 300.f)))

			{

				SpawnLoc = NavLoc.Location;

			}

		}



		FActorSpawnParameters BotParams;

		BotParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

		ABTZBotCharacter* Bot = World->SpawnActor<ABTZBotCharacter>(ClassToSpawn, SpawnLoc, GetActorRotation(), BotParams);

		if (!Bot)

		{

			continue;

		}



		Bot->Faction = FactionOverride;

		Bot->BotRank = BotRank;

		Bot->LoadoutRandomSeed = Seed ^ (i + 1) * 7919;

		Bot->bApplyLoadoutOnSpawn = bApplyLoadoutOnSpawn;



		EBTZBotSquadRole RegisterRole = PresetRole;

		if (ManualEntries.Num() == 0)

		{

			RegisterRole = EBTZBotSquadRole::Assault;

		}

		Squad->AuthorityRegisterMember(Bot, RegisterRole);

		SpawnedBots.Add(Bot);

	}



	if (ManualEntries.Num() > 0)

	{

		// Роли из manual entries уже на компонентах; лидер обязателен — Finalize поправит.

		for (ABTZBotCharacter* B : SpawnedBots)

		{

			if (UBTZBotSquadMemberComponent* MC = B->GetSquadMemberComponent())

			{

				const int32 Idx = SpawnedBots.Find(B);

				if (ManualEntries.IsValidIndex(Idx))

				{

					MC->AuthoritySetSquadRole(ManualEntries[Idx].Role);

				}

			}

		}

	}

	else

	{

		AssignRolesAfterSpawn(Squad, SpawnedBots, Rng);

	}



	Squad->AuthorityFinalizeSquad();



	if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(World))

	{

		Continuum->AuthorityRegisterSquadMembers(Squad, SpawnedBots);

		if (ContinuumHomeAnchor)

		{

			for (ABTZBotCharacter* Bot : SpawnedBots)

			{

				if (IsValid(Bot))

				{

					Continuum->AuthorityAssignAgentAnchor(Bot->GetContinuumAgentId(), ContinuumHomeAnchor);

				}

			}

		}

	}

}


