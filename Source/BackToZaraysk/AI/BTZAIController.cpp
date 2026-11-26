#include "BTZAIController.h"

#include "BTZBotCombatVisibility.h"
#include "BTZBotCharacter.h"
#include "BTZBotCombatComponent.h"
#include "BTZBotJobComponent.h"
#include "BTZBotLootComponent.h"
#include "BTZBotMindComponent.h"
#include "BTZBotMotivationComponent.h"
#include "BackToZaraysk/AI/Behavior/BTZBotBehaviorApplicator.h"
#include "BackToZaraysk/AI/Behavior/BTZBotBehaviorArchetype.h"
#include "BackToZaraysk/AI/Behavior/BTZBotBehaviorRegistry.h"
#include "BackToZaraysk/AI/Loadout/BTZBotLoadoutProfile.h"
#include "BackToZaraysk/AI/Loadout/BTZBotLoadoutRegistry.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumSubsystem.h"
#include "BackToZaraysk/AI/Continuum/BTZGlobalContinuumSubsystem.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumTypes.h"
#include "BackToZaraysk/AI/Continuum/BTZGlobalWorldGraphAsset.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquad.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadBehaviorApplicator.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadMemberComponent.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadAwareness.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadSettings.h"
#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Characters/PlayerCharacter.h"
#include "BackToZaraysk/Health/BTZKnockdownSettings.h"
#include "BackToZaraysk/Faction/BTZFactionLibrary.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BackToZaraysk/Actors/ContainerBase.h"
#include "BackToZaraysk/GameData/Items/FirearmBase.h"
#include "BackToZaraysk/GameData/Items/WpnModBase.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"
#include "BackToZaraysk/Inventory/BTZInventoryAuthorityService.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Debug/BTZDebugGlobals.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISenseConfig_Hearing.h"
#include "Perception/AISense.h"
#include "Perception/AISense_Sight.h"
#include "Perception/AISense_Hearing.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "AI/Navigation/NavigationTypes.h"
#include "EngineUtils.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "DrawDebugHelpers.h"
#include "BackToZaraysk/Core/BTZGameInstance.h"
#include "BackToZaraysk/Travel/BTZLevelChanger.h"

namespace
{
	static FString MindStateToShortString(const EBTZBotMindState S)
	{
		switch (S)
		{
		case EBTZBotMindState::Combat: return TEXT("Combat");
		case EBTZBotMindState::Rest: return TEXT("Rest");
		case EBTZBotMindState::Panic: return TEXT("Panic");
		case EBTZBotMindState::SearchEnemy: return TEXT("SearchEnemy");
		case EBTZBotMindState::Patrol: return TEXT("Patrol");
		case EBTZBotMindState::Work: return TEXT("Work");
		case EBTZBotMindState::Migration: return TEXT("Migration");
		default: return TEXT("?");
		}
	}
}

ABTZAIController::ABTZAIController()
{
	PrimaryActorTick.bCanEverTick = true;

	PerceptionComp = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("AIPerception"));
	SetPerceptionComponent(*PerceptionComp);

	SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));
	HearingConfig = CreateDefaultSubobject<UAISenseConfig_Hearing>(TEXT("HearingConfig"));

	if (SightConfig)
	{
		SightConfig->SightRadius = 2500.f;
		SightConfig->LoseSightRadius = 3200.f;
		SightConfig->PeripheralVisionAngleDegrees = 70.f;
		SightConfig->SetMaxAge(1.5f);
		SightConfig->AutoSuccessRangeFromLastSeenLocation = 900.f;
		SightConfig->DetectionByAffiliation.bDetectEnemies = true;
		// IMPORTANT: perceive everyone, then filter by our faction library.
		// UE affiliation/teams may classify other bots as Neutral/Friendly, which would otherwise block perception entirely.
		SightConfig->DetectionByAffiliation.bDetectFriendlies = true;
		SightConfig->DetectionByAffiliation.bDetectNeutrals = true;
	}

	if (HearingConfig)
	{
		HearingConfig->HearingRange = 2000.f;
		HearingConfig->SetMaxAge(2.5f);
		HearingConfig->DetectionByAffiliation.bDetectEnemies = true;
		HearingConfig->DetectionByAffiliation.bDetectFriendlies = true;
		HearingConfig->DetectionByAffiliation.bDetectNeutrals = true;
	}

	if (PerceptionComp)
	{
		if (SightConfig) PerceptionComp->ConfigureSense(*SightConfig);
		if (HearingConfig) PerceptionComp->ConfigureSense(*HearingConfig);
		PerceptionComp->SetDominantSense(UAISense_Sight::StaticClass());
		PerceptionComp->OnTargetPerceptionUpdated.AddDynamic(this, &ABTZAIController::OnPerceptionUpdated);
	}
}

void ABTZAIController::ConfigureNavigationFromPawn(APawn* InPawn)
{
	if (!InPawn)
	{
		return;
	}

	if (const UCapsuleComponent* Cap = InPawn->FindComponentByClass<UCapsuleComponent>())
	{
		CachedNavAgentRadius = Cap->GetScaledCapsuleRadius();
		CachedNavAgentHeight = Cap->GetScaledCapsuleHalfHeight() * 2.f;
	}

	if (ACharacter* Char = Cast<ACharacter>(InPawn))
	{
		if (UCharacterMovementComponent* Move = Char->GetCharacterMovement())
		{
			Move->bUseRVOAvoidance = true;
			Move->AvoidanceConsiderationRadius = 400.f;
			Move->AvoidanceWeight = 0.5f;
			Move->bConstrainToPlane = false;
		}
	}

	if (UPathFollowingComponent* PF = GetPathFollowingComponent())
	{
		PF->SetAcceptanceRadius(FollowAcceptanceRadius);
		PF->OnRequestFinished.RemoveAll(this);
		PF->OnRequestFinished.AddUObject(this, &ABTZAIController::OnPathFollowFinished);
	}
}

void ABTZAIController::ResetStuckTracking()
{
	StuckCheckAccum = 0.f;
	StuckRecoveryAttempt = 0;
	StuckLastSampleLocation = FVector::ZeroVector;
	ResetCombatStationaryTracking();
}

void ABTZAIController::ResetCombatStationaryTracking()
{
	CombatStationarySeconds = 0.f;
	CombatStationarySampleAccum = 0.f;
	CombatStationaryAnchor = FVector::ZeroVector;
}

bool ABTZAIController::ProjectPointToNavigation(FVector& InOutLocation) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!NavSys)
	{
		return false;
	}

	FNavAgentProperties Props;
	Props.AgentRadius = CachedNavAgentRadius;
	Props.AgentHeight = CachedNavAgentHeight;
	Props.AgentStepHeight = 35.f;

	const FVector Extent(NavProjectExtentXY, NavProjectExtentXY, NavProjectExtentZ);
	FNavLocation Projected;
	if (NavSys->ProjectPointToNavigation(InOutLocation, Projected, Extent, &Props))
	{
		InOutLocation = Projected.Location;
		return true;
	}
	return false;
}

bool ABTZAIController::ProjectLootPickupGoalToNavigation(const FVector& PickupLoc, FVector& OutGoal) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!NavSys)
	{
		return false;
	}

	FNavAgentProperties Props;
	Props.AgentRadius = CachedNavAgentRadius;
	Props.AgentHeight = CachedNavAgentHeight;
	Props.AgentStepHeight = 35.f;

	const FVector HorizExtent(NavProjectExtentXY, NavProjectExtentXY, NavLootProjectionZBandCm);
	const APawn* ControlledPawn = GetPawn();
	const FVector PawnLoc = ControlledPawn ? ControlledPawn->GetActorLocation() : PickupLoc;

	FNavLocation BestProjected;
	float BestScore = MAX_FLT;
	bool bFound = false;

	auto ConsiderProjection = [&](const FVector& QueryPoint, const float MaxVertGapFromPickup)
	{
		FNavLocation Projected;
		if (!NavSys->ProjectPointToNavigation(QueryPoint, Projected, HorizExtent, &Props))
		{
			return;
		}
		const float VertGap = FMath::Abs(Projected.Location.Z - PickupLoc.Z);
		if (VertGap > MaxVertGapFromPickup)
		{
			return;
		}
		const float HorizToPickup = FVector::Dist2D(Projected.Location, PickupLoc);
		const float HorizToPawn = FVector::Dist2D(Projected.Location, PawnLoc);
		const float Score = HorizToPickup * 1.5f + VertGap * 3.f + HorizToPawn * 0.25f;
		if (Score < BestScore)
		{
			BestScore = Score;
			BestProjected = Projected;
			bFound = true;
		}
	};

	ConsiderProjection(PickupLoc, NavLootMaxVerticalGapCm);
	for (float Drop = 25.f; Drop <= 220.f; Drop += 35.f)
	{
		ConsiderProjection(PickupLoc - FVector(0.f, 0.f, Drop), NavLootMaxVerticalGapCm);
	}
	for (int32 Ring = 0; Ring < 8; ++Ring)
	{
		const float Angle = (2.f * PI * Ring) / 8.f;
		const FVector Offset(FMath::Cos(Angle) * 70.f, FMath::Sin(Angle) * 70.f, 0.f);
		ConsiderProjection(PickupLoc + Offset, NavLootMaxVerticalGapCm + 30.f);
	}

	if (bFound)
	{
		OutGoal = BestProjected.Location;
		return true;
	}

	FVector Fallback = PickupLoc;
	if (ProjectPointToNavigation(Fallback)
		&& FMath::Abs(Fallback.Z - PickupLoc.Z) <= NavLootMaxVerticalGapCm)
	{
		OutGoal = Fallback;
		return true;
	}
	return false;
}

bool ABTZAIController::FindAlternateNavGoal(const FVector& Desired, FVector& OutGoal, const int32 AttemptIndex) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!NavSys)
	{
		return false;
	}

	const APawn* ControlledPawn = GetPawn();
	const FVector PawnLoc = ControlledPawn ? ControlledPawn->GetActorLocation() : Desired;
	const int32 Strategy = FMath::Max(0, AttemptIndex) % 4;

	auto TryProject = [&](const FVector& Point) -> bool
	{
		FVector Candidate = Point;
		if (ProjectPointToNavigation(Candidate))
		{
			OutGoal = Candidate;
			return true;
		}
		return false;
	};

	switch (Strategy)
	{
	case 0:
		return TryProject(Desired);
	case 1:
	{
		FNavLocation Reachable;
		const float Radius = StuckAlternateGoalRadiusCm + static_cast<float>(AttemptIndex) * 60.f;
		if (NavSys->GetRandomReachablePointInRadius(Desired, Radius, Reachable))
		{
			OutGoal = Reachable.Location;
			return true;
		}
		break;
	}
	case 2:
	{
		const FVector Mid = FMath::Lerp(PawnLoc, Desired, 0.45f);
		if (TryProject(Mid))
		{
			return true;
		}
		FNavLocation Reachable;
		if (NavSys->GetRandomReachablePointInRadius(Mid, StuckAlternateGoalRadiusCm, Reachable))
		{
			OutGoal = Reachable.Location;
			return true;
		}
		break;
	}
	case 3:
	default:
	{
		FNavLocation Reachable;
		const float EscapeRadius = StuckAlternateGoalRadiusCm * 1.25f;
		if (NavSys->GetRandomReachablePointInRadius(PawnLoc, EscapeRadius, Reachable))
		{
			OutGoal = Reachable.Location;
			return true;
		}
		break;
	}
	}
	return false;
}

EPathFollowingRequestResult::Type ABTZAIController::RequestMoveToNavGoal(
	const FVector& DesiredGoal,
	const float AcceptanceRadius)
{
	FVector Goal = DesiredGoal;
	if (!ProjectPointToNavigation(Goal))
	{
		FVector Alternate = DesiredGoal;
		if (!FindAlternateNavGoal(DesiredGoal, Alternate, StuckRecoveryAttempt))
		{
			return EPathFollowingRequestResult::Failed;
		}
		Goal = Alternate;
	}

	FAIMoveRequest MoveReq;
	MoveReq.SetGoalLocation(Goal);
	MoveReq.SetAcceptanceRadius(AcceptanceRadius);
	MoveReq.SetUsePathfinding(true);
	MoveReq.SetAllowPartialPath(true);
	MoveReq.SetProjectGoalLocation(false);
	MoveReq.SetCanStrafe(true);
	MoveReq.SetReachTestIncludesAgentRadius(true);
	return MoveTo(MoveReq);
}

EPathFollowingRequestResult::Type ABTZAIController::RequestFollowPathMove(AActor* MoveTarget)
{
	if (!IsValid(MoveTarget))
	{
		return EPathFollowingRequestResult::Failed;
	}

	FAIMoveRequest MoveReq;
	MoveReq.SetGoalActor(MoveTarget);
	MoveReq.SetAcceptanceRadius(FollowAcceptanceRadius);
	MoveReq.SetUsePathfinding(true);
	MoveReq.SetAllowPartialPath(true);
	MoveReq.SetProjectGoalLocation(true);
	MoveReq.SetCanStrafe(true);
	MoveReq.SetReachTestIncludesAgentRadius(true);
	return MoveTo(MoveReq);
}

void ABTZAIController::AbandonActiveMoveGoal()
{
	StopMovement();
	if (State == EBTZAIState::Loot)
	{
		if (AActor* Target = ActiveLootTarget.Actor.Get())
		{
			if (UBTZBotLootComponent* LootComp = GetBotLootComponent())
			{
				LootComp->BlockLootActor(Target, LootFailureBlockSeconds);
				LootComp->ClearAllTargets();
				LootComp->ScanNow();
			}
		}
		ActiveLootTarget = FBTZBotLootTarget();
		SetState(EBTZAIState::Idle);
	}
	else if (State == EBTZAIState::Search)
	{
		SetState(EBTZAIState::Idle);
	}
}

void ABTZAIController::HandleStuckRecovery()
{
	++StuckRecoveryAttempt;
	RepathAccum = FollowRepathSeconds;

	FVector DesiredGoal = LastKnownTargetLocation;
	if (State == EBTZAIState::Loot && ActiveLootTarget.IsValid())
	{
		if (AActor* Target = ActiveLootTarget.Actor.Get())
		{
			DesiredGoal = Target->GetActorLocation();
			if (ActiveLootTarget.Kind == EBTZBotLootTargetKind::WorldPickup)
			{
				if (const APickupBase* Pickup = Cast<APickupBase>(Target))
				{
					DesiredGoal = UBTZBotLootComponent::GetPickupWorldLocation(Pickup);
				}
			}
		}
	}
	else if (State == EBTZAIState::Follow)
	{
		if (AActor* T = TargetActor.Get())
		{
			DesiredGoal = T->GetActorLocation();
		}
	}

	FVector AlternateGoal = DesiredGoal;
	if (State == EBTZAIState::Loot && ActiveLootTarget.Kind == EBTZBotLootTargetKind::WorldPickup)
	{
		// World pickup: в текущей логике мы могли бесконечно репатчиться к той же цели,
		// поэтому бот "упирался" в препятствие. Сначала пробуем альтернативную nav-цель,
		// чтобы обходить препятствия и не застревать локально.
		if (FindAlternateNavGoal(DesiredGoal, AlternateGoal, StuckRecoveryAttempt))
		{
			const float Acceptance = FMath::Max(40.f, LootAcceptanceRadius);
			const EPathFollowingRequestResult::Type R = RequestMoveToNavGoal(AlternateGoal, Acceptance);
			if (R != EPathFollowingRequestResult::Failed)
			{
				return;
			}
		}

		// Фоллбек: старое поведение (если альтернативная точка не нашлась).
		const EPathFollowingRequestResult::Type LootMove = RequestLootPathMove();
		if (LootMove != EPathFollowingRequestResult::Failed)
		{
			return;
		}
	}
	else if (FindAlternateNavGoal(DesiredGoal, AlternateGoal, StuckRecoveryAttempt))
	{
		const float Acceptance = (State == EBTZAIState::Loot)
			? FMath::Max(40.f, LootAcceptanceRadius)
			: FollowAcceptanceRadius;
		const EPathFollowingRequestResult::Type R = RequestMoveToNavGoal(AlternateGoal, Acceptance);
		if (R != EPathFollowingRequestResult::Failed)
		{
			return;
		}
	}

	if (StuckRecoveryAttempt >= StuckMaxRecoveryAttempts)
	{
		AbandonActiveMoveGoal();
		ResetStuckTracking();
	}
}

void ABTZAIController::UpdateMovementStuckRecovery(const float DeltaSeconds)
{
	if (State == EBTZAIState::Idle)
	{
		ResetStuckTracking();
		return;
	}

	const APawn* ControlledPawn = GetPawn();
	const UPathFollowingComponent* PF = GetPathFollowingComponent();
	if (!ControlledPawn || !PF)
	{
		return;
	}

	const EPathFollowingStatus::Type PathStatus = PF->GetStatus();
	if (PathStatus == EPathFollowingStatus::Idle)
	{
		StuckCheckAccum = 0.f;
		return;
	}

	if (StuckLastSampleLocation.IsNearlyZero())
	{
		StuckLastSampleLocation = ControlledPawn->GetActorLocation();
	}

	StuckCheckAccum += DeltaSeconds;
	if (StuckCheckAccum < StuckDetectionInterval)
	{
		return;
	}
	StuckCheckAccum = 0.f;

	const FVector CurrentLoc = ControlledPawn->GetActorLocation();
	const float MovedDist2D = FVector::Dist2D(CurrentLoc, StuckLastSampleLocation);
	StuckLastSampleLocation = CurrentLoc;

	const bool bStuckByDistance = MovedDist2D < StuckMinMoveDistanceCm
		&& PathStatus == EPathFollowingStatus::Moving;

	if (bStuckByDistance)
	{
		HandleStuckRecovery();
	}
	else
	{
		StuckRecoveryAttempt = 0;
	}
}

void ABTZAIController::OnPathFollowFinished(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
	(void)RequestID;
	if (Result.Code == EPathFollowingResult::Blocked || Result.Code == EPathFollowingResult::OffPath)
	{
		HandleStuckRecovery();
	}
}

FText ABTZAIController::GetActiveBehaviorLabel() const
{
	if (ActiveBehaviorArchetype)
	{
		return ActiveBehaviorArchetype->DisplayName;
	}
	return ActiveBehaviorDisplayName;
}

void ABTZAIController::SetActiveBehaviorArchetype(const UBTZBotBehaviorArchetype* Archetype)
{
	ActiveBehaviorArchetype = Archetype;
	if (Archetype)
	{
		ActiveBehaviorDisplayName = Archetype->DisplayName;
	}
}

void ABTZAIController::SetActiveBehaviorDisplayName(const FText Name)
{
	ActiveBehaviorDisplayName = Name;
	ActiveBehaviorArchetype = nullptr;
}

void ABTZAIController::CacheCombatBaseTuning()
{
	if (bCombatBaseTuningCached)
	{
		return;
	}
	BaseCombatDesiredDistanceMinCm = CombatDesiredDistanceMinCm;
	BaseCombatDesiredDistanceMaxCm = CombatDesiredDistanceMaxCm;
	BaseCombatDistanceToleranceCm = CombatDistanceToleranceCm;
	BaseCombatStrafeIntervalMinSeconds = CombatStrafeIntervalMinSeconds;
	BaseCombatStrafeIntervalMaxSeconds = CombatStrafeIntervalMaxSeconds;
	BaseCombatStrafeDistanceCm = CombatStrafeDistanceCm;
	BaseCombatLeanPeekHoldSeconds = CombatLeanPeekHoldSeconds;
	BaseCombatStationaryMaxSeconds = CombatStationaryMaxSeconds;
	BaseSearchEnemyDurationSeconds = SearchEnemyDurationSeconds;
	BaseCombatCoverTacticalMoveSeconds = CombatCoverTacticalMoveSeconds;
	bCombatBaseTuningCached = true;
}

void ABTZAIController::SetPersonalityCoverTuning(
	const float CoverWhileGoodFire,
	const float CoverSeek,
	const float SideStepMul,
	const float ForwardStepMul)
{
	PersonalityCoverWhileGoodFireChance = CoverWhileGoodFire;
	PersonalityCoverSeekChance = CoverSeek;
	PersonalityOffFireSideStepMul = SideStepMul;
	PersonalityOffFireForwardStepMul = ForwardStepMul;
}

void ABTZAIController::SetCombatRangeTuning(const float MinCm, const float MaxCm, const float ToleranceCm)
{
	CombatDesiredDistanceMinCm = MinCm;
	CombatDesiredDistanceMaxCm = MaxCm;
	CombatDistanceToleranceCm = ToleranceCm;
}

void ABTZAIController::SetCombatMovementTuning(
	const float StrafeIntervalMin,
	const float StrafeIntervalMax,
	const float StrafeDistance,
	const float LeanPeekHold,
	const float StationaryMax,
	const float SearchDuration,
	const float CoverTacticalMove)
{
	CombatStrafeIntervalMinSeconds = StrafeIntervalMin;
	CombatStrafeIntervalMaxSeconds = StrafeIntervalMax;
	CombatStrafeDistanceCm = StrafeDistance;
	CombatLeanPeekHoldSeconds = LeanPeekHold;
	CombatStationaryMaxSeconds = StationaryMax;
	SearchEnemyDurationSeconds = SearchDuration;
	CombatCoverTacticalMoveSeconds = CoverTacticalMove;
}

void ABTZAIController::AuthorityRollAndApplyBehaviorArchetype(APawn* InPawn)
{
	if (!InPawn || !IsBotLogicServer())
	{
		return;
	}

	CacheCombatBaseTuning();
	const int32 Seed = UBTZBotBehaviorApplicator::MakeBehaviorSeed(InPawn);

	const UBTZBotBehaviorRegistry* Registry = UBTZBotBehaviorRegistry::Get();
	const ABTZBotCharacter* BotChar = Cast<ABTZBotCharacter>(InPawn);
	const EBTZFactionId Faction = BotChar ? BotChar->GetFactionId() : EBTZFactionId::Neutral;
	const EBTZBotRank Rank = BotChar ? BotChar->BotRank : EBTZBotRank::Regular;

	const UBTZBotBehaviorArchetype* Archetype = nullptr;
	if (BotChar && BotChar->BehaviorArchetypeOverride)
	{
		Archetype = BotChar->BehaviorArchetypeOverride;
	}
	if (!Archetype)
	{
		const UBTZBotLoadoutProfile* Profile = BotChar ? BotChar->LoadoutProfileOverride : nullptr;
		if (!Profile && Registry)
		{
			if (const UBTZBotLoadoutRegistry* LoadoutReg = UBTZBotLoadoutRegistry::Get())
			{
				Profile = LoadoutReg->FindProfile(Faction, Rank);
			}
		}
		if (Profile && !Profile->BehaviorArchetype.IsNull())
		{
			Archetype = Profile->BehaviorArchetype.LoadSynchronous();
		}
	}
	if (!Archetype && Registry)
	{
		Archetype = Registry->PickArchetype(Faction, Rank, Seed);
	}

	if (Archetype)
	{
		UBTZBotBehaviorApplicator::ApplyArchetype(InPawn, this, Archetype, Seed);
	}
	else
	{
		const EBTZBotBehaviorFallbackPreset Preset =
			Registry ? Registry->PickFallbackPreset(Seed) : EBTZBotBehaviorFallbackPreset::Balanced;
		UBTZBotBehaviorApplicator::ApplyFallbackPreset(InPawn, this, Preset, Seed);
	}
}

void ABTZAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	ConfigureNavigationFromPawn(InPawn);
	ResetStuckTracking();

	if (InPawn && IsBotLogicServer())
	{
		IdleWanderHomeLocation = InPawn->GetActorLocation();
		IdleWanderNextPickTimeSeconds = 0.f;

		if (!InPawn->FindComponentByClass<UBTZBotCombatComponent>())
		{
			UBTZBotCombatComponent* Combat = NewObject<UBTZBotCombatComponent>(
				InPawn, UBTZBotCombatComponent::StaticClass(), TEXT("BotCombat"));
			Combat->RegisterComponent();
		}
		if (!InPawn->FindComponentByClass<UBTZBotJobComponent>())
		{
			UBTZBotJobComponent* Job = NewObject<UBTZBotJobComponent>(
				InPawn, UBTZBotJobComponent::StaticClass(), TEXT("BotJob"));
			Job->RegisterComponent();
		}
		if (!InPawn->FindComponentByClass<UBTZBotMotivationComponent>())
		{
			UBTZBotMotivationComponent* Mot = NewObject<UBTZBotMotivationComponent>(
				InPawn, UBTZBotMotivationComponent::StaticClass(), TEXT("BotMotivation"));
			Mot->RegisterComponent();
		}
		if (!InPawn->FindComponentByClass<UBTZBotLootComponent>())
		{
			UBTZBotLootComponent* Loot = NewObject<UBTZBotLootComponent>(
				InPawn, UBTZBotLootComponent::StaticClass(), TEXT("BotLoot"));
			Loot->RegisterComponent();
		}
		if (!InPawn->FindComponentByClass<UBTZBotMindComponent>())
		{
			UBTZBotMindComponent* Mind = NewObject<UBTZBotMindComponent>(
				InPawn, UBTZBotMindComponent::StaticClass(), TEXT("BotMind"));
			Mind->RegisterComponent();
		}
		if (UBTZBotLootComponent* Loot = GetBotLootComponent())
		{
			Loot->ScanNow();
		}
	}

	if (InPawn && IsBotLogicServer())
	{
		AuthorityRollAndApplyBehaviorArchetype(InPawn);
		if (ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(InPawn))
		{
			if (UBTZBotSquadMemberComponent* SMC = Bot->GetSquadMemberComponent())
			{
				if (ABTZBotSquad* Squad = SMC->GetSquad())
				{
					UBTZBotSquadBehaviorApplicator::ApplyMemberModifiers(Bot, Squad);
					if (UBTZBotMotivationComponent* Mot = Bot->FindComponentByClass<UBTZBotMotivationComponent>())
					{
						const EBTZBotLongTermGoal SquadGoal = Squad->GetSquadLongTermGoal();
						if (SquadGoal != EBTZBotLongTermGoal::None)
						{
							Mot->ApplySquadLongTermGoal(SquadGoal);
						}
					}
				}
			}
		}
	}

	SetState(EBTZAIState::Idle);
}

void ABTZAIController::TryIdleWander()
{
	if (!IsBotLogicServer())
	{
		return;
	}
	if (State != EBTZAIState::Idle)
	{
		return;
	}
	if (IdleWanderRadiusCm <= 0.f)
	{
		return;
	}
	// Only wander when there is no current target.
	if (TargetActor.IsValid())
	{
		return;
	}
	// Don't fight the path follower if we're already moving.
	if (const UPathFollowingComponent* PF = GetPathFollowingComponent())
	{
		if (PF->GetStatus() == EPathFollowingStatus::Moving)
		{
			return;
		}
	}
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	const float Now = W->GetTimeSeconds();
	if (IdleWanderNextPickTimeSeconds > 0.f && Now < IdleWanderNextPickTimeSeconds)
	{
		return;
	}

	const float MinI = FMath::Max(0.2f, IdleWanderIntervalMin);
	const float MaxI = FMath::Max(MinI, IdleWanderIntervalMax);
	IdleWanderNextPickTimeSeconds = Now + FMath::FRandRange(MinI, MaxI);

	const APawn* P = GetPawn();
	const FVector Center = !IdleWanderHomeLocation.IsNearlyZero()
		? IdleWanderHomeLocation
		: (P ? P->GetActorLocation() : FVector::ZeroVector);

	if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W))
	{
		FNavLocation Reachable;
		if (NavSys->GetRandomReachablePointInRadius(Center, IdleWanderRadiusCm, Reachable))
		{
			LastKnownTargetLocation = Reachable.Location;
			// Reuse Search movement logic (MoveTo -> Idle when reached).
			SetState(EBTZAIState::Search);
			// Make the first move request promptly.
			RepathAccum = FollowRepathSeconds;
		}
	}
}

bool ABTZAIController::IsBotLogicServer() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

UBTZBotLootComponent* ABTZAIController::GetBotLootComponent() const
{
	const APawn* P = GetPawn();
	return P ? P->FindComponentByClass<UBTZBotLootComponent>() : nullptr;
}

UBTZBotMindComponent* ABTZAIController::GetBotMindComponent() const
{
	const APawn* P = GetPawn();
	return P ? P->FindComponentByClass<UBTZBotMindComponent>() : nullptr;
}

UBTZBotJobComponent* ABTZAIController::GetBotJobComponent() const
{
	const APawn* P = GetPawn();
	return P ? P->FindComponentByClass<UBTZBotJobComponent>() : nullptr;
}

UBTZBotSquadMemberComponent* ABTZAIController::GetSquadMemberComponent() const
{
	const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetPawn());
	return Bot ? Bot->GetSquadMemberComponent() : nullptr;
}

void ABTZAIController::SquadReportCoverFromCombat(const bool bInCover, const FVector& CoverLocation)
{
	if (UBTZBotSquadMemberComponent* MC = GetSquadMemberComponent())
	{
		MC->ReportCoverState(bInCover, CoverLocation);
	}
}

void ABTZAIController::TryApplySquadSharedEnemyTarget()
{
	const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetPawn());
	ABTZBotSquad* Squad = UBTZBotSquadAwareness::GetSquad(Bot);
	if (!Bot || !Squad)
	{
		return;
	}

	const FBTZSquadBlackboard& BB = Squad->GetBlackboard();
	AActor* Shared = BB.SharedEnemy.Get();
	if (!IsValid(Shared))
	{
		return;
	}

	const ABTZBaseCharacter* EnemyChar = Cast<ABTZBaseCharacter>(Shared);
	if (!EnemyChar || EnemyChar->IsDead())
	{
		return;
	}
	if (const ABTZBotCharacter* EnemyBot = Cast<ABTZBotCharacter>(EnemyChar))
	{
		if (EnemyBot->IsContinuumSuspended())
		{
			return;
		}
	}

	if (UBTZFactionLibrary::QueryAttitudeBetweenCharacters(Bot, EnemyChar) != EBTZAttitude::Hostile)
	{
		return;
	}

	if (!UBTZBotSquadAwareness::SquadShouldEngageHostiles(Squad))
	{
		return;
	}

	const EBTZSquadDoctrine Doctrine = BB.Doctrine;
	if (Doctrine != EBTZSquadDoctrine::Engage
		&& Doctrine != EBTZSquadDoctrine::Hold
		&& Doctrine != EBTZSquadDoctrine::Regroup)
	{
		return;
	}

	if (UBTZBotSquadMemberComponent* MC = GetSquadMemberComponent())
	{
		MC->AuthorityReportCombatTarget(Shared, BB.SharedEnemyLastKnown);
	}

	const FVector KnownLoc = BB.SharedEnemyLastKnown.IsNearlyZero()
		? Shared->GetActorLocation()
		: BB.SharedEnemyLastKnown;

	const bool bVisible = UBTZBotCombatVisibility::BotHasLineOfSightToTarget(Bot, Shared);
	const AActor* Current = TargetActor.Get();

	if (!IsValid(Current) || Current != Shared)
	{
		if (!IsBotInActiveCombat() || Doctrine == EBTZSquadDoctrine::Engage)
		{
			TryRegisterCombatTarget(Shared, KnownLoc, bVisible);
		}
	}
	else if (bVisible && State == EBTZAIState::Search)
	{
		TryRegisterCombatTarget(Shared, KnownLoc, true);
	}
}

void ABTZAIController::UpdateSquadCoordination(const float DeltaSeconds)
{
	(void)DeltaSeconds;
	if (!IsBotLogicServer() || IsBotBrainSuspended())
	{
		return;
	}

	if (State == EBTZAIState::Loot)
	{
		return;
	}

	TryApplySquadSharedEnemyTarget();

	const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetPawn());
	ABTZBotSquad* Squad = UBTZBotSquadAwareness::GetSquad(Bot);
	const UBTZBotSquadMemberComponent* MC = GetSquadMemberComponent();
	if (!Bot || !Squad || !MC)
	{
		return;
	}

	if (AActor* T = TargetActor.Get())
	{
		if (UBTZBotSquadMemberComponent* MCMut = GetSquadMemberComponent())
		{
			MCMut->AuthorityReportCombatTarget(T, LastKnownTargetLocation);
		}
	}

	const FBTZSquadBlackboard& BB = Squad->GetBlackboard();
	const EBTZSquadOrder Order = MC->GetSquadOrder();

	if (Order == EBTZSquadOrder::RetreatToRally
		&& (BB.Doctrine == EBTZSquadDoctrine::Retreat || BB.Doctrine == EBTZSquadDoctrine::Regroup))
	{
		if (!bTacticalMoveActive && !IsBotInActiveCombat())
		{
			TryMoveToSquadRally();
		}
	}

	if (Order == EBTZSquadOrder::AssistWounded && !IsBotInActiveCombat())
	{
		TryMoveToAssistWoundedAlly();
	}

	if (Order == EBTZSquadOrder::MergeMeetLeader)
	{
		TryMoveToMergeMeetLeader();
	}

	if (!IsBotInActiveCombat())
	{
		if (MC->IsSquadLeader())
		{
			if (!TryStartContinuumMigrationMove())
			{
				TryStartContinuumPatrolMove();
			}
		}
		else if (Order == EBTZSquadOrder::FollowLeader)
		{
			if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(GetWorld()))
			{
				const bool bMigrating = Continuum->IsAgentMigratingZone(Bot->GetContinuumAgentId());
				if (bMigrating || BB.Doctrine == EBTZSquadDoctrine::Patrol || State == EBTZAIState::Idle)
				{
					TryMoveToSquadFollowSlot();
				}
			}
		}
	}
}

bool ABTZAIController::TryMoveToMergeMeetLeader()
{
	const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetPawn());
	ABTZBotSquad* Squad = UBTZBotSquadAwareness::GetSquad(Bot);
	const UBTZBotSquadMemberComponent* MC = GetSquadMemberComponent();
	if (!Bot || !Squad || !MC || !MC->IsSquadLeader())
	{
		return false;
	}

	ABTZBotSquad* PartnerSquad = Squad->GetMergePartner();
	if (!PartnerSquad)
	{
		return false;
	}

	const ABTZBotCharacter* PartnerLeader = PartnerSquad->GetLeader();
	if (!IsValid(PartnerLeader) || PartnerLeader->IsDead())
	{
		return false;
	}

	FVector Goal = PartnerLeader->GetActorLocation();
	Goal = (Bot->GetActorLocation() + Goal) * 0.5f;
	ProjectPointToNavigation(Goal);

	const UBTZBotSquadSettings* Settings = UBTZBotSquadSettings::Get();
	const float AcceptCm = Settings
		? FMath::Max(SquadHoldAcceptanceCm, Settings->MergeMeetCompleteRadiusCm * 0.85f)
		: SquadHoldAcceptanceCm;

	const float Dist2D = FVector::Dist2D(Bot->GetActorLocation(), Goal);
	if (Dist2D < AcceptCm)
	{
		if (UPathFollowingComponent* PF = GetPathFollowingComponent())
		{
			if (PF->GetStatus() == EPathFollowingStatus::Moving)
			{
				StopMovement();
			}
		}
		return true;
	}

	if (State != EBTZAIState::Search && !IsBotInActiveCombat())
	{
		SetState(EBTZAIState::Search);
	}

	if (RepathAccum < FollowRepathSeconds)
	{
		return false;
	}
	RepathAccum = 0.f;
	MoveToLocation(Goal, AcceptCm, true, true, true, false);
	return true;
}

bool ABTZAIController::TryMoveToSquadRally()
{
	const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetPawn());
	ABTZBotSquad* Squad = UBTZBotSquadAwareness::GetSquad(Bot);
	if (!Bot || !Squad)
	{
		return false;
	}

	FVector Rally = Squad->GetBlackboard().RallyPoint;
	if (Rally.IsNearlyZero())
	{
		if (const ABTZBotCharacter* Leader = Squad->GetLeader())
		{
			Rally = Leader->GetActorLocation();
		}
	}
	if (Rally.IsNearlyZero())
	{
		return false;
	}

	ProjectPointToNavigation(Rally);
	const float Dist2D = FVector::Dist2D(Bot->GetActorLocation(), Rally);
	if (Dist2D < SquadHoldAcceptanceCm * 1.5f)
	{
		return true;
	}

	if (State != EBTZAIState::Search)
	{
		SetState(EBTZAIState::Search);
	}
	LastKnownTargetLocation = Rally;
	StartTacticalMoveTo(Rally, CombatCoverTacticalMoveSeconds * 1.5f, true);
	return true;
}

bool ABTZAIController::TryMoveToSquadFollowSlot()
{
	const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetPawn());
	ABTZBotSquad* Squad = UBTZBotSquadAwareness::GetSquad(Bot);
	if (!Bot || !Squad)
	{
		return false;
	}

	FVector SlotGoal;
	if (!UBTZBotSquadAwareness::ComputeFollowSlotGoal(Bot, Squad, SlotGoal))
	{
		return false;
	}

	ProjectPointToNavigation(SlotGoal);
	const float Dist2D = FVector::Dist2D(Bot->GetActorLocation(), SlotGoal);
	if (Dist2D < SquadHoldAcceptanceCm)
	{
		SquadReportCoverFromCombat(false, FVector::ZeroVector);
		return true;
	}

	if (RepathAccum < FollowRepathSeconds)
	{
		return false;
	}
	RepathAccum = 0.f;
	MoveToLocation(SlotGoal, SquadHoldAcceptanceCm, true, true, true, false);
	return true;
}

bool ABTZAIController::TryMoveToSquadHoldPosition(AActor* ThreatActor)
{
	const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetPawn());
	const UBTZBotSquadMemberComponent* MC = GetSquadMemberComponent();
	if (!Bot || !MC || !MC->HasHoldAnchor())
	{
		return false;
	}

	FVector Hold = MC->GetHoldAnchor();
	ProjectPointToNavigation(Hold);

	const float Dist2D = FVector::Dist2D(Bot->GetActorLocation(), Hold);
	if (Dist2D <= SquadHoldAcceptanceCm)
	{
		if (IsValid(ThreatActor))
		{
			AuthorityFaceCombatTarget(ThreatActor);
		}
		if (UPathFollowingComponent* PF = GetPathFollowingComponent())
		{
			if (PF->GetStatus() == EPathFollowingStatus::Moving)
			{
				StopMovement();
			}
		}
		SquadReportCoverFromCombat(true, Hold);
		return true;
	}

	if (RepathAccum < FollowRepathSeconds)
	{
		return false;
	}
	RepathAccum = 0.f;
	MoveToLocation(Hold, SquadHoldAcceptanceCm, true, true, true, false);
	SquadReportCoverFromCombat(false, FVector::ZeroVector);
	return true;
}

bool ABTZAIController::ApplySquadOrderCombatMovement(AActor* ThreatActor)
{
	if (State == EBTZAIState::Loot)
	{
		return false;
	}

	const UBTZBotSquadMemberComponent* MC = GetSquadMemberComponent();
	const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetPawn());
	ABTZBotSquad* Squad = UBTZBotSquadAwareness::GetSquad(Bot);
	if (!MC || !Squad || MC->GetSquadId() == 0)
	{
		return false;
	}

	const EBTZSquadOrder Order = MC->GetSquadOrder();
	const EBTZSquadDoctrine Doctrine = Squad->GetBlackboard().Doctrine;

	if ((Doctrine == EBTZSquadDoctrine::Patrol || Doctrine == EBTZSquadDoctrine::Idle)
		&& !IsBotInActiveCombat())
	{
		return false;
	}

	if (Order == EBTZSquadOrder::RetreatToRally
		|| Doctrine == EBTZSquadDoctrine::Retreat)
	{
		if (TryMoveToSquadRally())
		{
			return true;
		}
	}

	if (Order == EBTZSquadOrder::MergeMeetLeader || Doctrine == EBTZSquadDoctrine::Merge)
	{
		if (TryMoveToMergeMeetLeader())
		{
			return true;
		}
	}

	if (Order == EBTZSquadOrder::HoldPosition || Doctrine == EBTZSquadDoctrine::Hold)
	{
		if (TryMoveToSquadHoldPosition(ThreatActor))
		{
			return true;
		}
	}

	if (Order == EBTZSquadOrder::FollowLeader && !MC->IsSquadLeader())
	{
		const APawn* P = GetPawn();
		const bool bCanShoot = P && IsValid(ThreatActor)
			&& UBTZBotCombatVisibility::BotHasLineOfSightToTarget(P, ThreatActor);
		if (!bCanShoot || Doctrine == EBTZSquadDoctrine::Regroup)
		{
			if (TryMoveToSquadFollowSlot())
			{
				return true;
			}
		}
	}

	if (Order == EBTZSquadOrder::AssistWounded)
	{
		if (TryMoveToAssistWoundedAlly())
		{
			return true;
		}
	}

	if (Order == EBTZSquadOrder::FlankLeft)
	{
		if (TryMoveToSquadFlank(ThreatActor, true))
		{
			return true;
		}
	}
	if (Order == EBTZSquadOrder::FlankRight)
	{
		if (TryMoveToSquadFlank(ThreatActor, false))
		{
			return true;
		}
	}

	if (Order == EBTZSquadOrder::SuppressFire)
	{
		if (TryMoveToSquadSuppress(ThreatActor))
		{
			return true;
		}
	}

	if (Order == EBTZSquadOrder::AdvanceWithSquad || Doctrine == EBTZSquadDoctrine::Engage)
	{
		SquadReportCoverFromCombat(false, FVector::ZeroVector);
	}

	return false;
}

float ABTZAIController::GetSquadRoleCombatDistanceMul() const
{
	const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetPawn());
	if (!Bot)
	{
		return 1.f;
	}
	return UBTZBotSquadAwareness::GetRoleCombatDistanceMul(Bot->GetSquadRole());
}

bool ABTZAIController::TryMoveToSquadFlank(AActor* ThreatActor, const bool bFlankLeft)
{
	const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetPawn());
	ABTZBotSquad* Squad = UBTZBotSquadAwareness::GetSquad(Bot);
	if (!Bot || !Squad)
	{
		return false;
	}

	FVector FlankGoal;
	if (!UBTZBotSquadAwareness::ComputeFlankGoal(Bot, Squad, bFlankLeft, FlankGoal))
	{
		return false;
	}
	ProjectPointToNavigation(FlankGoal);

	const float Dist2D = FVector::Dist2D(Bot->GetActorLocation(), FlankGoal);
	if (Dist2D < SquadHoldAcceptanceCm * 1.2f)
	{
		if (IsValid(ThreatActor))
		{
			AuthorityFaceCombatTarget(ThreatActor);
		}
		SquadReportCoverFromCombat(true, FlankGoal);
		return true;
	}

	if (RepathAccum < FollowRepathSeconds)
	{
		return false;
	}
	RepathAccum = 0.f;
	MoveToLocation(FlankGoal, SquadHoldAcceptanceCm, true, true, true, false);
	SquadReportCoverFromCombat(false, FVector::ZeroVector);
	return true;
}

bool ABTZAIController::TryMoveToSquadSuppress(AActor* ThreatActor)
{
	const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetPawn());
	const APawn* P = GetPawn();
	ABTZBotSquad* Squad = UBTZBotSquadAwareness::GetSquad(Bot);
	if (!Bot || !P || !Squad || !IsValid(ThreatActor))
	{
		return false;
	}

	const UBTZBotSquadSettings* Settings = UBTZBotSquadSettings::Get();
	const float SuppressMul = Settings ? Settings->SuppressDistanceMul : 1.12f;
	const float Desired = FMath::Clamp(DesiredCombatDistanceCm * SuppressMul, CombatDesiredDistanceMinCm, CombatDesiredDistanceMaxCm);
	const float Dist2D = FVector::Dist2D(P->GetActorLocation(), ThreatActor->GetActorLocation());
	const float Tolerance = FMath::Max(80.f, CombatDistanceToleranceCm * 0.85f);

	const bool bCanShoot = UBTZBotCombatVisibility::BotHasLineOfSightToTarget(P, ThreatActor);
	if (bCanShoot && Dist2D >= Desired - Tolerance && Dist2D <= Desired + Tolerance * 1.5f)
	{
		AuthorityFaceCombatTarget(ThreatActor);
		if (UPathFollowingComponent* PF = GetPathFollowingComponent())
		{
			if (PF->GetStatus() == EPathFollowingStatus::Moving)
			{
				StopMovement();
			}
		}
		SquadReportCoverFromCombat(bCanShoot, P->GetActorLocation());
		return true;
	}

	if (Dist2D < Desired - Tolerance)
	{
		const FVector Away = (P->GetActorLocation() - ThreatActor->GetActorLocation()).GetSafeNormal2D();
		FVector Goal = ThreatActor->GetActorLocation() + Away * Desired;
		ProjectPointToNavigation(Goal);
		if (RepathAccum >= FollowRepathSeconds)
		{
			RepathAccum = 0.f;
			MoveToLocation(Goal, SquadHoldAcceptanceCm, true, true, true, false);
		}
		return true;
	}

	if (TryMoveToSquadHoldPosition(ThreatActor))
	{
		return true;
	}
	return false;
}

bool ABTZAIController::TryMoveToAssistWoundedAlly()
{
	const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetPawn());
	UBTZBotSquadMemberComponent* MC = GetSquadMemberComponent();
	if (!Bot || !MC)
	{
		return false;
	}

	const UBTZKnockdownSettings* KnockdownSettings = GetDefault<UBTZKnockdownSettings>();
	const float ReviveDist = KnockdownSettings ? KnockdownSettings->ReviveMaxDistanceCm : 200.f;
	const float MedicChannelSec = KnockdownSettings ? KnockdownSettings->BotMedicReviveChannelSec : 4.f;

	ABTZBaseCharacter* Ally = MC->GetAssistTarget();
	if (!IsValid(Ally) || Ally->IsDead())
	{
		Ally = nullptr;
		if (ABTZBotSquad* Squad = UBTZBotSquadAwareness::GetSquad(Bot))
		{
			if (ABTZBotCharacter* KDAlly = UBTZBotSquadAwareness::FindKnockedDownAllyNeedingRevive(Squad))
			{
				Ally = KDAlly;
			}
			else
			{
				const UBTZBotSquadSettings* Settings = UBTZBotSquadSettings::Get();
				const float Thresh = Settings ? Settings->MedicAssistHealthRatio : 0.45f;
				Ally = UBTZBotSquadAwareness::FindWoundedAllyNeedingAssist(Squad, Thresh);
			}
		}
		if (!IsValid(Ally) && MC->GetSquadRole() == EBTZBotSquadRole::Medic)
		{
			const float SearchRadius = KnockdownSettings
				? KnockdownSettings->MedicKnockdownSearchRadiusCm
				: 2500.f;
			Ally = UBTZBotSquadAwareness::FindKnockedDownCharacterNearMedic(Bot, SearchRadius);
		}
		MC->AuthoritySetAssistTarget(Ally);
	}
	if (!IsValid(Ally) || Ally == Bot)
	{
		MedicReviveChannelAccum = 0.f;
		MedicReviveTarget.Reset();
		return false;
	}

	const bool bKnockdownRevive = Ally->IsKnockedDown();
	FVector AllyLoc = bKnockdownRevive
		? UBTZKnockdownSettings::GetKnockdownInteractPoint(Ally)
		: Ally->GetActorLocation();

	const float Dist2D = FVector::Dist2D(Bot->GetActorLocation(), AllyLoc);
	const float AcceptRadius = bKnockdownRevive ? ReviveDist : SquadHoldAcceptanceCm;
	if (Dist2D < AcceptRadius)
	{
		AuthorityFaceCombatTarget(Ally);
		if (UPathFollowingComponent* PF = GetPathFollowingComponent())
		{
			if (PF->GetStatus() == EPathFollowingStatus::Moving)
			{
				StopMovement();
			}
		}

		if (bKnockdownRevive && IsBotLogicServer())
		{
			if (MedicReviveTarget.Get() != Ally)
			{
				MedicReviveTarget = Ally;
				MedicReviveChannelAccum = 0.f;
			}
			const float Dt = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.f;
			MedicReviveChannelAccum += Dt;
			if (MedicReviveChannelAccum >= MedicChannelSec
				&& UBTZKnockdownSettings::CanReviveKnockdownTarget(Bot, Ally, ReviveDist))
			{
				Ally->AuthorityReviveFromKnockdown(const_cast<ABTZBotCharacter*>(Bot));
				MC->AuthoritySetAssistTarget(nullptr);
				MedicReviveChannelAccum = 0.f;
				MedicReviveTarget.Reset();
			}
		}
		return true;
	}

	MedicReviveChannelAccum = 0.f;
	MedicReviveTarget.Reset();

	if (RepathAccum < FollowRepathSeconds)
	{
		return false;
	}
	RepathAccum = 0.f;
	FVector Goal = AllyLoc;
	ProjectPointToNavigation(Goal);
	MoveToLocation(Goal, AcceptRadius, true, true, true, false);
	return true;
}

bool ABTZAIController::IsLootingAllowedByMind() const
{
	const UBTZBotMindComponent* Mind = GetBotMindComponent();
	if (!Mind)
	{
		return true;
	}
	return Mind->AllowsLooting();
}

void ABTZAIController::AbandonLootDueToMindState()
{
	if (State != EBTZAIState::Loot)
	{
		return;
	}
	StopMovement();
	if (UBTZBotLootComponent* LootComp = GetBotLootComponent())
	{
		LootComp->ClearAllTargets();
	}
	ActiveLootTarget = FBTZBotLootTarget();
	LootAttemptAccum = 0.f;
	SetState(EBTZAIState::Idle);
}

bool ABTZAIController::IsMindRest() const
{
	const UBTZBotMindComponent* Mind = GetBotMindComponent();
	return Mind && Mind->GetMindState() == EBTZBotMindState::Rest;
}

bool ABTZAIController::HasContinuumPatrolGoal(FVector* OutGoal) const
{
	// Assigned Continuum Job Point: always use live destination (JobComponent TargetLocation is stale across path phases).
	if (const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetPawn()))
	{
		if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(GetWorld()))
		{
			FVector JobGoal;
			if (Continuum->GetAssignedJobDestinationForBot(Bot, JobGoal))
			{
				if (OutGoal)
				{
					*OutGoal = JobGoal;
				}
				return true;
			}

			FVector PatrolGoal;
			if (Continuum->GetPatrolDestinationForBot(Bot, PatrolGoal))
			{
				if (OutGoal)
				{
					*OutGoal = PatrolGoal;
				}
				return true;
			}
		}
	}

	if (const UBTZBotJobComponent* Job = GetBotJobComponent())
	{
		const FBTZBotJob& CJ = Job->GetCurrentJob();
		if (CJ.Type == EBTZBotJobType::PatrolIdle && !CJ.TargetLocation.IsNearlyZero())
		{
			if (OutGoal)
			{
				*OutGoal = CJ.TargetLocation;
			}
			return true;
		}
	}

	return false;
}

void ABTZAIController::AuthorityRequestContinuumJobMove()
{
	if (!IsBotLogicServer() || IsBotBrainSuspended())
	{
		return;
	}
	if (UBTZBotJobComponent* JobMut = GetBotJobComponent())
	{
		JobMut->AuthorityRefreshJobNow();
	}
	TryStartContinuumPatrolMove();
}

bool ABTZAIController::TryStartContinuumPatrolMove()
{
	if (HasContinuumMigrationGoal())
	{
		return false;
	}

	FVector PatrolGoal;
	if (!HasContinuumPatrolGoal(&PatrolGoal))
	{
		return false;
	}

	const bool bWasSearching = State == EBTZAIState::Search;
	const bool bGoalChanged = !LastKnownTargetLocation.Equals(PatrolGoal, 25.f);
	LastKnownTargetLocation = PatrolGoal;
	if (!bWasSearching)
	{
		SetState(EBTZAIState::Search);
		RepathAccum = FollowRepathSeconds;
	}
	else if (bGoalChanged)
	{
		RepathAccum = FollowRepathSeconds;
	}
	return true;
}

bool ABTZAIController::HasContinuumMigrationGoal(FVector* OutGoal) const
{
	if (const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetPawn()))
	{
		if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(GetWorld()))
		{
			FVector MigrationGoal;
			if (Continuum->GetZoneMigrationDestinationForBot(Bot, MigrationGoal)
				|| Continuum->GetAnchorMigrationDestinationForBot(Bot, MigrationGoal))
			{
				if (OutGoal)
				{
					*OutGoal = MigrationGoal;
				}
				return true;
			}
		}
	}

	return false;
}

bool ABTZAIController::TryStartContinuumMigrationMove()
{
	if (IsBotInActiveCombat() || bCombatSearchEnemyActive)
	{
		return false;
	}

	FVector MigrationGoal;
	if (!HasContinuumMigrationGoal(&MigrationGoal))
	{
		return false;
	}

	const bool bWasSearching = State == EBTZAIState::Search;
	const bool bGoalChanged = !LastKnownTargetLocation.Equals(MigrationGoal, 25.f);
	LastKnownTargetLocation = MigrationGoal;
	if (!bWasSearching)
	{
		SetState(EBTZAIState::Search);
		RepathAccum = FollowRepathSeconds;
	}
	else if (bGoalChanged)
	{
		RepathAccum = FollowRepathSeconds;
	}
	return true;
}

bool ABTZAIController::HasInterMapLevelChangerMoveGoal(FVector* OutGoal) const
{
	const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetPawn());
	if (!Bot)
	{
		return false;
	}

	const UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(GetWorld());
	if (!Continuum)
	{
		return false;
	}

	const FBTZContinuumAgentId AgentId = Bot->GetContinuumAgentId();
	if (!AgentId.IsValid())
	{
		return false;
	}

	FBTZContinuumAgentRecord Record;
	if (!Continuum->TryGetAgentRecord(AgentId, Record))
	{
		return false;
	}

	const EBTZBotLongTermGoal Goal = Record.ActiveLongTermGoal != EBTZBotLongTermGoal::None
		? Record.ActiveLongTermGoal
		: Record.SpawnLongTermGoal;

	if (Goal != EBTZBotLongTermGoal::RevealZone && Goal != EBTZBotLongTermGoal::Migration)
	{
		return false;
	}

	if (!Record.CurrentMapId.IsValid())
	{
		return false;
	}

	const UGameInstance* GI = GetGameInstance();
	if (!GI)
	{
		return false;
	}

	FName TargetMapId = NAME_None;
	float TravelCostSec = 0.f;
	const UBTZGlobalContinuumSubsystem* Global = GI->GetSubsystem<UBTZGlobalContinuumSubsystem>();
	if (!Global
		|| !Global->TryResolvePreferredInterMapDestination(
			AgentId.Value,
			Record.CurrentMapId,
			Goal,
			TargetMapId,
			TravelCostSec,
			NAME_None,
			Record.bStoryCritical)
		|| !TargetMapId.IsValid())
	{
		return false;
	}

	const FVector BotLoc = Bot->GetActorLocation();
	ABTZLevelChanger* BestChanger = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();

	for (TActorIterator<ABTZLevelChanger> It(GetWorld()); It; ++It)
	{
		ABTZLevelChanger* Changer = *It;
		if (!IsValid(Changer))
		{
			continue;
		}

		if (Changer->GetResolvedTargetMapId() != TargetMapId)
		{
			continue;
		}

		const FVector GoalLoc = Changer->GetTriggerLocation();
		const float DistSq = FVector::DistSquared(BotLoc, GoalLoc);
		if (!BestChanger || DistSq < BestDistSq)
		{
			BestChanger = Changer;
			BestDistSq = DistSq;
		}
	}

	if (!BestChanger)
	{
		return false;
	}

	if (OutGoal)
	{
		*OutGoal = BestChanger->GetTriggerLocation();
	}

	return true;
}

bool ABTZAIController::TryStartInterMapLevelChangerMove()
{
	if (IsBotInActiveCombat() || bCombatSearchEnemyActive)
	{
		return false;
	}

	FVector InterMapGoal;
	if (!HasInterMapLevelChangerMoveGoal(&InterMapGoal))
	{
		return false;
	}

	const bool bWasSearching = State == EBTZAIState::Search;
	const bool bGoalChanged = !LastKnownTargetLocation.Equals(InterMapGoal, 25.f);
	LastKnownTargetLocation = InterMapGoal;
	if (!bWasSearching)
	{
		SetState(EBTZAIState::Search);
		RepathAccum = FollowRepathSeconds;
	}
	else if (bGoalChanged)
	{
		RepathAccum = FollowRepathSeconds;
	}

	return true;
}

void ABTZAIController::AbandonFollowOrSearchIfMindRest()
{
	if (!IsMindRest())
	{
		return;
	}

	if (HasContinuumPatrolGoal() || HasContinuumMigrationGoal() || HasInterMapLevelChangerMoveGoal())
	{
		return;
	}

	if (State == EBTZAIState::Follow || State == EBTZAIState::Search)
	{
		StopMovement();
		TargetActor = nullptr;
		SetState(EBTZAIState::Idle);
	}
}

bool ABTZAIController::IsBotBrainSuspended() const
{
	if (const ABTZBaseCharacter* Bot = Cast<ABTZBaseCharacter>(GetPawn()))
	{
		return Bot->IsDead() || Bot->IsKnockedDown();
	}
	return false;
}

bool ABTZAIController::IsCombatEngagedOrSearching() const
{
	return bCombatSearchEnemyActive || IsBotInActiveCombat();
}

bool ABTZAIController::CanUseLeanPeekAtTarget(const AActor* Target) const
{
	const UWorld* World = GetWorld();
	const APlayerCharacter* BotChar = Cast<APlayerCharacter>(GetPawn());
	if (!World || !BotChar || !IsValid(Target) || LeanPeekTarget.Get() != Target)
	{
		return false;
	}
	if (World->GetTimeSeconds() > LeanPeekUntilTimeSeconds)
	{
		return false;
	}
	const FVector ToThreat = (Target->GetActorLocation() - BotChar->GetActorLocation()).GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, ToThreat).GetSafeNormal();
	const float Sign = BotChar->GetCurrentLeanAngleDeg() >= 0.f ? 1.f : -1.f;
	const FVector LeanEye = UBTZBotCombatVisibility::GetCombatEyeLocation(BotChar)
		+ Right * (Sign * FMath::Max(20.f, BotChar->MaxLeanSideOffsetCm));
	return UBTZBotCombatVisibility::HasClearVisibilityTrace(
		BotChar,
		LeanEye,
		UBTZBotCombatVisibility::GetCombatEyeLocation(Target),
		BotChar,
		Target);
}

void ABTZAIController::AuthorityFaceCombatTarget(const AActor* Target)
{
	if (!IsBotLogicServer() || !IsValid(Target))
	{
		return;
	}

	APawn* P = GetPawn();
	if (!P)
	{
		return;
	}

	const FVector ToTarget = (Target->GetActorLocation() - P->GetActorLocation()).GetSafeNormal2D();
	if (ToTarget.IsNearlyZero())
	{
		return;
	}

	SetControlRotation(ToTarget.Rotation());
	SetFocalPoint(Target->GetActorLocation(), EAIFocusPriority::Gameplay);

	// Bot sight/visual forward is mesh +Y, so align that axis instead of blindly using ActorForward (+X).
	if (const ACharacter* Char = Cast<ACharacter>(P))
	{
		if (const USkeletalMeshComponent* Mesh = Char->GetMesh())
		{
			const FVector MeshY = Mesh->GetComponentQuat().GetAxisY().GetSafeNormal2D();
			if (!MeshY.IsNearlyZero())
			{
				const float CrossZ = FVector::CrossProduct(MeshY, ToTarget).Z;
				const float Dot = FMath::Clamp(FVector::DotProduct(MeshY, ToTarget), -1.f, 1.f);
				const float DeltaYaw = FMath::RadiansToDegrees(FMath::Atan2(CrossZ, Dot));
				FRotator NewRot = P->GetActorRotation();
				NewRot.Yaw = FRotator::NormalizeAxis(NewRot.Yaw + DeltaYaw);
				P->SetActorRotation(NewRot);
				return;
			}
		}
	}

	FRotator NewRot = P->GetActorRotation();
	NewRot.Yaw = ToTarget.Rotation().Yaw;
	P->SetActorRotation(NewRot);
}

float ABTZAIController::ComputeDesiredCombatDistanceCm() const
{
	APlayerCharacter* BotChar = Cast<APlayerCharacter>(GetPawn());
	UInventoryComponent* Inv = BotChar ? BotChar->InventoryComponent : nullptr;
	if (!Inv)
	{
		return DesiredCombatDistanceCm;
	}

	const EEquipmentSlotType Slots[] = { Holster, PrimaryWeapon, WeaponBack, SecondaryWeapon };
	for (const EEquipmentSlotType Slot : Slots)
	{
		const UFirearmBaseItemData* Firearm = Cast<UFirearmBaseItemData>(Inv->GetEquippedItem(Slot));
		if (!Firearm)
		{
			continue;
		}
		const int32 EffectiveRangeM = Firearm->EffectiveRangeM > 0
			? Firearm->EffectiveRangeM
			: (Firearm->SightingRangeM > 0 ? Firearm->SightingRangeM : Firearm->MaxRangeM);
		if (EffectiveRangeM <= 0)
		{
			return FMath::Clamp(DesiredCombatDistanceCm, CombatDesiredDistanceMinCm, CombatDesiredDistanceMaxCm);
		}
		// Бот держится примерно на 45% эффективной дальности, чтобы не убегать на край оружейного range.
		return FMath::Clamp(EffectiveRangeM * 100.f * 0.45f, CombatDesiredDistanceMinCm, CombatDesiredDistanceMaxCm);
	}

	return CombatDesiredDistanceMinCm;
}

bool ABTZAIController::TryRegisterCombatTarget(AActor* Target, const FVector& KnownLocation, const bool bVisible)
{
	if (!IsBotLogicServer() || !IsValid(Target) || IsBotBrainSuspended())
	{
		return false;
	}

	ABTZBaseCharacter* MyChar = Cast<ABTZBaseCharacter>(GetPawn());
	ABTZBaseCharacter* OtherChar = Cast<ABTZBaseCharacter>(Target);
	if (!MyChar || !OtherChar || OtherChar->IsDead() || OtherChar->IsKnockedDown())
	{
		return false;
	}
	if (const ABTZBotCharacter* OtherBot = Cast<ABTZBotCharacter>(OtherChar))
	{
		if (OtherBot->IsContinuumSuspended())
		{
			if (TargetActor.Get() == Target)
			{
				ExitCombatMemory();
				SetState(EBTZAIState::Idle);
			}
			return false;
		}
	}
	if (UBTZFactionLibrary::QueryAttitudeBetweenCharacters(MyChar, OtherChar) != EBTZAttitude::Hostile)
	{
		return false;
	}

	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	CombatMemoryTarget = Target;
	TargetActor = Target;
	LastKnownTargetLocation = KnownLocation.IsNearlyZero() ? Target->GetActorLocation() : KnownLocation;
	LastCombatContactTimeSeconds = Now;
	CombatSearchUntilTimeSeconds = 0.f;
	bCombatSearchEnemyActive = false;
	DesiredCombatDistanceCm = ComputeDesiredCombatDistanceCm();
	PendingCorpseLootTarget = nullptr;

	if (UBTZBotMindComponent* Mind = GetBotMindComponent())
	{
		Mind->SetMindState(EBTZBotMindState::Combat);
	}

	if (bVisible)
	{
		SetFocus(Target);
		AuthorityFaceCombatTarget(Target);
		SetState(EBTZAIState::Follow);
	}
	else
	{
		AuthorityAimAtLastKnownTarget();
		SetState(EBTZAIState::Search);
	}

	if (UBTZBotSquadMemberComponent* MC = GetSquadMemberComponent())
	{
		MC->AuthorityReportCombatTarget(Target, LastKnownTargetLocation);
	}
	return true;
}

void ABTZAIController::StartSearchEnemy(AActor* LostTarget, const FVector& SearchLocation)
{
	if (!IsBotLogicServer())
	{
		return;
	}

	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	CombatMemoryTarget = LostTarget;
	TargetActor = nullptr;
	LastKnownTargetLocation = SearchLocation.IsNearlyZero()
		? (IsValid(LostTarget) ? LostTarget->GetActorLocation() : LastKnownTargetLocation)
		: SearchLocation;
	bCombatSearchEnemyActive = true;
	CombatSearchUntilTimeSeconds = Now + FMath::Max(0.5f, SearchEnemyDurationSeconds);
	ResetCombatLean();
	ClearFocus(EAIFocusPriority::Gameplay);
	AuthorityAimAtLastKnownTarget();

	if (UBTZBotMindComponent* Mind = GetBotMindComponent())
	{
		Mind->SetMindState(EBTZBotMindState::SearchEnemy);
	}
	SetState(EBTZAIState::Search);
}

void ABTZAIController::ExitCombatMemory()
{
	bCombatSearchEnemyActive = false;
	CombatSearchUntilTimeSeconds = 0.f;
	LastCombatContactTimeSeconds = 0.f;
	CombatMemoryTarget = nullptr;
	TargetActor = nullptr;
	ResetCombatLean();
	ClearFocus(EAIFocusPriority::Gameplay);

	if (UBTZBotMindComponent* Mind = GetBotMindComponent())
	{
		if (Mind->GetMindState() == EBTZBotMindState::Combat || Mind->GetMindState() == EBTZBotMindState::SearchEnemy)
		{
			Mind->SetMindState(EBTZBotMindState::Patrol);
		}
	}
	if (State == EBTZAIState::Follow || State == EBTZAIState::Search)
	{
		SetState(EBTZAIState::Idle);
	}
}

void ABTZAIController::UpdateCombatMemory(const float DeltaSeconds)
{
	(void)DeltaSeconds;
	if (!IsBotLogicServer())
	{
		return;
	}

	AActor* MemoryTarget = CombatMemoryTarget.Get();
	if (!IsValid(MemoryTarget))
	{
		MemoryTarget = TargetActor.Get();
	}

	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	if (ABTZBaseCharacter* TargetChar = Cast<ABTZBaseCharacter>(MemoryTarget))
	{
		if (TargetChar->IsDead())
		{
			if (PendingCorpseLootTarget.Get() == TargetChar && bCombatSearchEnemyActive)
			{
				if (Now >= CombatSearchUntilTimeSeconds)
				{
					ExitCombatMemory();
				}
				return;
			}
			AuthorityOnCombatTargetEliminated(TargetChar);
			return;
		}
		if (TargetChar->IsKnockedDown())
		{
			ExitCombatMemory();
			return;
		}
	}

	const APawn* P = GetPawn();
	const bool bVisible = IsValid(MemoryTarget)
		&& P
		&& UBTZBotCombatVisibility::BotHasLineOfSightToTarget(P, MemoryTarget);
	if (bVisible)
	{
		TryRegisterCombatTarget(MemoryTarget, MemoryTarget->GetActorLocation(), true);
		return;
	}

	if (bCombatSearchEnemyActive)
	{
		if (Now >= CombatSearchUntilTimeSeconds)
		{
			ExitCombatMemory();
		}
		return;
	}

	if ((State == EBTZAIState::Follow || State == EBTZAIState::Search)
		&& IsValid(MemoryTarget)
		&& !LastKnownTargetLocation.IsNearlyZero())
	{
		StartSearchEnemy(MemoryTarget, LastKnownTargetLocation);
	}
}

void ABTZAIController::ResetCombatLean()
{
	LeanPeekTarget = nullptr;
	LeanPeekUntilTimeSeconds = 0.f;
	if (APlayerCharacter* BotChar = Cast<APlayerCharacter>(GetPawn()))
	{
		BotChar->AuthoritySetLeanTarget(0.f);
	}
}

void ABTZAIController::UpdateCombatLean(AActor* ThreatActor)
{
	APlayerCharacter* BotChar = Cast<APlayerCharacter>(GetPawn());
	UWorld* World = GetWorld();
	if (!BotChar || !World || !IsValid(ThreatActor))
	{
		ResetCombatLean();
		return;
	}

	if (UBTZBotCombatVisibility::BotHasLineOfSightToTarget(BotChar, ThreatActor))
	{
		ResetCombatLean();
		return;
	}

	const FVector BotLoc = BotChar->GetActorLocation();
	if (!UBTZBotCombatVisibility::IsCoverLocationFromThreat(BotChar, ThreatActor, BotLoc))
	{
		ResetCombatLean();
		return;
	}

	const FVector ToThreat = (ThreatActor->GetActorLocation() - BotLoc).GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, ToThreat).GetSafeNormal();
	const FVector TargetEye = UBTZBotCombatVisibility::GetCombatEyeLocation(ThreatActor);
	const float SideOffset = FMath::Max(20.f, BotChar->MaxLeanSideOffsetCm);

	for (const int32 Sign : {-1, 1})
	{
		const FVector LeanEye = UBTZBotCombatVisibility::GetCombatEyeLocation(BotChar) + Right * (Sign * SideOffset);
		if (UBTZBotCombatVisibility::HasClearVisibilityTrace(BotChar, LeanEye, TargetEye, BotChar, ThreatActor))
		{
			BotChar->AuthoritySetLeanTarget(Sign > 0 ? BotChar->MaxLeanAngleDeg : -BotChar->MaxLeanAngleDeg);
			LeanPeekTarget = ThreatActor;
			LeanPeekUntilTimeSeconds = World->GetTimeSeconds() + CombatLeanPeekHoldSeconds;
			return;
		}
	}

	ResetCombatLean();
}

bool ABTZAIController::TryCombatStrafe(AActor* ThreatActor)
{
	APawn* P = GetPawn();
	UWorld* W = GetWorld();
	if (!P || !W || !IsValid(ThreatActor))
	{
		return false;
	}

	const float Now = W->GetTimeSeconds();
	if (NextCombatStrafeTimeSeconds > 0.f && Now < NextCombatStrafeTimeSeconds)
	{
		return false;
	}

	const FVector From = P->GetActorLocation();
	const FVector ToThreat = (ThreatActor->GetActorLocation() - From).GetSafeNormal2D();
	if (ToThreat.IsNearlyZero())
	{
		return false;
	}
	const FVector Right = FVector::CrossProduct(FVector::UpVector, ToThreat).GetSafeNormal();
	const float Sign = FMath::FRand() < 0.5f ? -1.f : 1.f;
	const FVector Desired = From + Right * Sign * CombatStrafeDistanceCm;

	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W))
	{
		FNavLocation Reachable;
		if (Nav->GetRandomReachablePointInRadius(Desired, 180.f, Reachable))
		{
			MoveToLocation(Reachable.Location, 120.f, true, true, true, false);
			NextCombatStrafeTimeSeconds = Now + FMath::FRandRange(
				FMath::Max(0.2f, CombatStrafeIntervalMinSeconds),
				FMath::Max(CombatStrafeIntervalMinSeconds, CombatStrafeIntervalMaxSeconds));
			return true;
		}
	}
	return false;
}

bool ABTZAIController::RequestCombatPositionMove(AActor* ThreatActor)
{
	APawn* P = GetPawn();
	UWorld* W = GetWorld();
	if (!P || !W || !IsValid(ThreatActor))
	{
		return false;
	}

	const FVector From = P->GetActorLocation();
	const FVector ThreatLoc = ThreatActor->GetActorLocation();
	const float Dist2D = FVector::Dist2D(From, ThreatLoc);
	const float RoleMul = GetSquadRoleCombatDistanceMul();
	const float Desired = FMath::Clamp(DesiredCombatDistanceCm * RoleMul, CombatDesiredDistanceMinCm, CombatDesiredDistanceMaxCm);
	const float Tolerance = FMath::Max(50.f, CombatDistanceToleranceCm);

	const UBTZBotSquadMemberComponent* SquadMC = GetSquadMemberComponent();
	if (SquadMC && SquadMC->GetSquadOrder() == EBTZSquadOrder::SuppressFire
		&& UBTZBotCombatVisibility::BotHasLineOfSightToTarget(P, ThreatActor))
	{
		const UBTZBotSquadSettings* Settings = UBTZBotSquadSettings::Get();
		const float SuppressMul = Settings ? Settings->SuppressDistanceMul : 1.12f;
		const float SuppressDesired = FMath::Clamp(DesiredCombatDistanceCm * SuppressMul * RoleMul, CombatDesiredDistanceMinCm, CombatDesiredDistanceMaxCm);
		if (Dist2D >= SuppressDesired - Tolerance && Dist2D <= SuppressDesired + Tolerance * 1.5f)
		{
			return TryCombatStrafe(ThreatActor);
		}
	}
	if (SquadMC && SquadMC->GetSquadRole() == EBTZBotSquadRole::Sniper
		&& SquadMC->GetSquadOrder() == EBTZSquadOrder::SuppressFire
		&& Dist2D >= Desired - Tolerance
		&& UBTZBotCombatVisibility::BotHasLineOfSightToTarget(P, ThreatActor))
	{
		return false;
	}

	FVector DesiredGoal = FVector::ZeroVector;
	if (Dist2D > Desired + Tolerance)
	{
		const FVector DirToThreat = (ThreatLoc - From).GetSafeNormal2D();
		DesiredGoal = ThreatLoc - DirToThreat * Desired;
	}
	else if (Dist2D < Desired - Tolerance)
	{
		const FVector Away = (From - ThreatLoc).GetSafeNormal2D();
		DesiredGoal = From + Away * FMath::Min(Desired - Dist2D + 150.f, 900.f);
	}
	else
	{
		return TryCombatStrafe(ThreatActor);
	}

	if (DesiredGoal.IsNearlyZero())
	{
		return false;
	}

	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W))
	{
		FNavLocation Reachable;
		if (Nav->ProjectPointToNavigation(DesiredGoal, Reachable, FVector(NavProjectExtentXY, NavProjectExtentXY, NavProjectExtentZ)))
		{
			MoveToLocation(Reachable.Location, FMath::Max(120.f, Tolerance * 0.5f), true, true, true, false);
			return true;
		}
	}
	return false;
}

void ABTZAIController::UpdateCombatPositioning(AActor* ThreatActor)
{
	if (!IsValid(ThreatActor) || bTacticalMoveActive)
	{
		return;
	}

	if (ApplySquadOrderCombatMovement(ThreatActor))
	{
		return;
	}

	DesiredCombatDistanceCm = ComputeDesiredCombatDistanceCm();
	UpdateCombatLean(ThreatActor);

	const APawn* P = GetPawn();
	const bool bBotCanShoot = P && UBTZBotCombatVisibility::BotHasLineOfSightToTarget(P, ThreatActor);
	const bool bThreatHasLine = P && UBTZBotCombatVisibility::ThreatHasLineOfSightToBodyAtLocation(
		ThreatActor,
		P,
		P->GetActorLocation());

	const float Dist2D = P ? FVector::Dist2D(P->GetActorLocation(), ThreatActor->GetActorLocation()) : 0.f;
	const float RoleMul = GetSquadRoleCombatDistanceMul();
	const float Desired = FMath::Clamp(DesiredCombatDistanceCm * RoleMul, CombatDesiredDistanceMinCm, CombatDesiredDistanceMaxCm);
	const float Tolerance = FMath::Max(50.f, CombatDistanceToleranceCm);
	const float MinHoldFireDistanceCm = FMath::Min(CombatDesiredDistanceMinCm, 450.f);
	const bool bGoodFirePosition =
		bBotCanShoot
		&& Dist2D >= MinHoldFireDistanceCm;

	const bool bCowardWantsCoverEvenWhenShooting =
		PersonalityCoverWhileGoodFireChance > 0.f
		&& (FMath::FRand() < PersonalityCoverWhileGoodFireChance);

	if (bGoodFirePosition && !bCowardWantsCoverEvenWhenShooting)
	{
		AuthorityFaceCombatTarget(ThreatActor);
		if (UPathFollowingComponent* PF = GetPathFollowingComponent())
		{
			if (PF->GetStatus() == EPathFollowingStatus::Moving)
			{
				StopMovement();
			}
		}
		if (P)
		{
			SquadReportCoverFromCombat(true, P->GetActorLocation());
		}
		NextCombatStrafeTimeSeconds = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f)
			+ FMath::Max(CombatStrafeIntervalMaxSeconds, 1.5f);
		return;
	}

	if (P && bThreatHasLine && (!bBotCanShoot || (PersonalityCoverSeekChance > 0.f && FMath::FRand() < PersonalityCoverSeekChance)))
	{
		if (TryMoveToNearestCover(ThreatActor))
		{
			return;
		}
	}

	if (RepathAccum >= FollowRepathSeconds)
	{
		RepathAccum = 0.f;
		if (!RequestCombatPositionMove(ThreatActor))
		{
			RequestFollowPathMove(ThreatActor);
		}
	}
}

void ABTZAIController::AuthorityDeactivateBot()
{
	if (!HasAuthority())
	{
		return;
	}

	StopMovement();
	ClearFocus(EAIFocusPriority::Gameplay);
	bDialogueEncounterActive = false;
	DialogueInterlocutor = nullptr;
	TargetActor = nullptr;
	bTacticalMoveActive = false;
	TacticalMoveGoal = FVector::ZeroVector;
	TacticalMoveUntilTimeSeconds = 0.f;
	ActiveLootTarget = FBTZBotLootTarget();
	AbandonActiveMoveGoal();
	SetState(EBTZAIState::Idle);

	if (PerceptionComp)
	{
		PerceptionComp->Deactivate();
		if (SightConfig)
		{
			PerceptionComp->SetSenseEnabled(UAISense_Sight::StaticClass(), false);
		}
		if (HearingConfig)
		{
			PerceptionComp->SetSenseEnabled(UAISense_Hearing::StaticClass(), false);
		}
	}

	APawn* P = GetPawn();
	auto DisablePawnComponentTick = [P](const TSubclassOf<UActorComponent> CompClass)
	{
		if (!P || !CompClass)
		{
			return;
		}
		if (UActorComponent* Comp = P->FindComponentByClass(CompClass))
		{
			Comp->SetComponentTickEnabled(false);
		}
	};

	DisablePawnComponentTick(UBTZBotCombatComponent::StaticClass());
	DisablePawnComponentTick(UBTZBotJobComponent::StaticClass());
	DisablePawnComponentTick(UBTZBotMindComponent::StaticClass());
	DisablePawnComponentTick(UBTZBotMotivationComponent::StaticClass());

	if (UBTZBotLootComponent* Loot = GetBotLootComponent())
	{
		Loot->AuthorityStopScan();
		Loot->SetComponentTickEnabled(false);
	}

	SetActorTickEnabled(false);
}

void ABTZAIController::AuthorityBeginDialogueWith(AActor* Interlocutor)
{
	if (!IsBotLogicServer() || IsBotBrainSuspended() || !IsValid(Interlocutor))
	{
		return;
	}

	StopMovement();
	AbandonActiveMoveGoal();
	bTacticalMoveActive = false;
	TacticalMoveGoal = FVector::ZeroVector;
	TacticalMoveUntilTimeSeconds = 0.f;

	if (UBTZBotLootComponent* Loot = GetBotLootComponent())
	{
		Loot->AuthorityStopScan();
	}

	bDialogueEncounterActive = true;
	DialogueInterlocutor = Interlocutor;
	SetState(EBTZAIState::Idle);
	AuthorityFaceCombatTarget(Interlocutor);
}

void ABTZAIController::AuthorityEndDialogueEncounter()
{
	if (!IsBotLogicServer())
	{
		return;
	}

	if (!bDialogueEncounterActive)
	{
		return;
	}

	bDialogueEncounterActive = false;
	DialogueInterlocutor = nullptr;
	ClearFocus(EAIFocusPriority::Gameplay);
	RepathAccum = FollowRepathSeconds;

	if (UBTZBotLootComponent* Loot = GetBotLootComponent())
	{
		Loot->bEnableScan = true;
		Loot->ScanNow();
	}

	if (UBTZBotJobComponent* Job = GetBotJobComponent())
	{
		Job->AuthorityRefreshJobNow();
	}
}

void ABTZAIController::AuthorityActivateBot()
{
	if (!HasAuthority())
	{
		return;
	}

	SetActorTickEnabled(true);

	if (PerceptionComp)
	{
		PerceptionComp->Activate();
		if (SightConfig)
		{
			PerceptionComp->SetSenseEnabled(UAISense_Sight::StaticClass(), true);
		}
		if (HearingConfig)
		{
			PerceptionComp->SetSenseEnabled(UAISense_Hearing::StaticClass(), true);
		}
	}

	APawn* P = GetPawn();
	auto EnablePawnComponentTick = [P](const TSubclassOf<UActorComponent> CompClass)
	{
		if (!P || !CompClass)
		{
			return;
		}
		if (UActorComponent* Comp = P->FindComponentByClass(CompClass))
		{
			Comp->SetComponentTickEnabled(true);
		}
	};

	EnablePawnComponentTick(UBTZBotCombatComponent::StaticClass());
	EnablePawnComponentTick(UBTZBotJobComponent::StaticClass());
	EnablePawnComponentTick(UBTZBotMindComponent::StaticClass());
	EnablePawnComponentTick(UBTZBotMotivationComponent::StaticClass());

	if (UBTZBotLootComponent* Loot = GetBotLootComponent())
	{
		Loot->bEnableScan = true;
		Loot->SetComponentTickEnabled(true);
		Loot->ScanNow();
	}
	if (UBTZBotJobComponent* Job = GetBotJobComponent())
	{
		Job->AuthorityRefreshJobNow();
	}

	RepathAccum = FollowRepathSeconds;
}

void ABTZAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsBotBrainSuspended())
	{
		return;
	}

	if (bDialogueEncounterActive)
	{
		if (AActor* Interlocutor = DialogueInterlocutor.Get())
		{
			AuthorityFaceCombatTarget(Interlocutor);
		}
		return;
	}

	// AI should be authoritative. Still draw debug on clients if placed there.
	UpdateLogic(DeltaSeconds);
	if (IsBotLogicServer())
	{
		UpdateMovementStuckRecovery(DeltaSeconds);
		UpdateCombatStationaryReposition(DeltaSeconds);
	}
	if (BTZDebug::IsEnabled() && bDebugAI)
	{
		DebugDraw();
	}
}

void ABTZAIController::AuthorityNotifyUnderFire(AActor* Attacker, const FVector& HitLocation)
{
	if (!IsBotLogicServer() || IsBotBrainSuspended() || bDialogueEncounterActive)
	{
		return;
	}
	if (!GetPawn() || !IsValid(Attacker))
	{
		return;
	}
	// Ignore non-hostile sources.
	if (const ABTZBaseCharacter* MyChar = Cast<ABTZBaseCharacter>(GetPawn()))
	{
		if (const ABTZBaseCharacter* Other = Cast<ABTZBaseCharacter>(Attacker))
		{
			if (UBTZFactionLibrary::QueryAttitudeBetweenCharacters(MyChar, Other) != EBTZAttitude::Hostile)
			{
				return;
			}
		}
	}

	TryRegisterCombatTarget(Attacker, Attacker->GetActorLocation(), true);

	if (BTZDebug::IsEnabled())
	{
		UE_LOG(LogTemp, Warning, TEXT("BTZBotUnderFire: bot=%s attacker=%s state=%s"),
			GetPawn() ? *GetPawn()->GetName() : TEXT("<null>"),
			*GetNameSafe(Attacker),
			*UEnum::GetValueAsString(State));
	}

	// Уже ведём бой с этим противником — не уходим в Search после каждого попадания.
	if (TargetActor.Get() == Attacker && State == EBTZAIState::Follow)
	{
		if (UBTZBotCombatVisibility::BotHasLineOfSightToTarget(GetPawn(), Attacker))
		{
			SetState(EBTZAIState::Follow);
			return;
		}
	}

	// Реакция на неожиданный огонь: короткий уход с линии огня.
	TryMoveOffFireLine(Attacker, HitLocation);

	// Follow if we can see the attacker (360°); they already engaged us.
	if (UBTZBotCombatVisibility::BotHasLineOfSightToTarget(GetPawn(), Attacker))
	{
		SetState(EBTZAIState::Follow);
	}
	else
	{
		SetState(EBTZAIState::Search);
	}
}

float ABTZAIController::GetPeripheralSightHalfAngleDegrees() const
{
	return SightConfig ? SightConfig->PeripheralVisionAngleDegrees : 70.f;
}

void ABTZAIController::AuthorityNoteCombatTarget(AActor* Target)
{
	if (!IsBotLogicServer() || !IsValid(Target))
	{
		return;
	}
	CombatMemoryTarget = Target;
	LastKnownTargetLocation = Target->GetActorLocation();
	LastCombatContactTimeSeconds = GetWorld() ? GetWorld()->GetTimeSeconds() : LastCombatContactTimeSeconds;
	DesiredCombatDistanceCm = ComputeDesiredCombatDistanceCm();
	SetFocus(Target);
	AuthorityFaceCombatTarget(Target);
}

void ABTZAIController::AuthorityRememberCombatTargetPosition(AActor* Target)
{
	if (!IsBotLogicServer() || !IsValid(Target))
	{
		return;
	}
	CombatMemoryTarget = Target;
	LastKnownTargetLocation = Target->GetActorLocation();
}

void ABTZAIController::AuthorityAimAtLastKnownTarget()
{
	if (!IsBotLogicServer() || LastKnownTargetLocation.IsNearlyZero())
	{
		return;
	}
	SetFocalPoint(LastKnownTargetLocation, EAIFocusPriority::Gameplay);
}

void ABTZAIController::StartTacticalMoveTo(const FVector& Goal, float DurationSeconds, const bool bSwitchToSearchState)
{
	if (!IsBotLogicServer())
	{
		return;
	}
	if (!GetWorld())
	{
		return;
	}
	bTacticalMoveActive = true;
	TacticalMoveGoal = Goal;
	TacticalMoveUntilTimeSeconds = GetWorld()->GetTimeSeconds() + FMath::Max(0.25f, DurationSeconds);
	if (bSwitchToSearchState)
	{
		LastKnownTargetLocation = Goal;
		SetState(EBTZAIState::Search);
	}
	RepathAccum = FollowRepathSeconds;
}

void ABTZAIController::AuthorityStartTacticalMoveTo(const FVector& Goal, float DurationSeconds)
{
	StartTacticalMoveTo(Goal, DurationSeconds);
}

void ABTZAIController::UpdatePanicRetreat(const float DeltaSeconds)
{
	(void)DeltaSeconds;
	if (bTacticalMoveActive || !IsBotLogicServer())
	{
		return;
	}

	const UBTZBotMindComponent* Mind = GetBotMindComponent();
	if (!Mind || Mind->GetMindState() != EBTZBotMindState::Panic)
	{
		return;
	}

	AActor* Threat = TargetActor.Get();
	if (!Threat)
	{
		Threat = CombatMemoryTarget.Get();
	}
	const APawn* BotPawn = GetPawn();
	if (!Threat || !BotPawn || !HasLivingHostileThreat())
	{
		return;
	}

	FVector Away = BotPawn->GetActorLocation() - Threat->GetActorLocation();
	Away.Z = 0.f;
	if (!Away.Normalize())
	{
		Away = BotPawn->GetActorForwardVector();
		Away.Z = 0.f;
		Away.Normalize();
	}

	if (TryMoveToSquadRally())
	{
		return;
	}

	const float RetreatStep = FMath::Max(500.f, PersonalityOffFireSideStepMul * 700.f);
	FVector Goal = BotPawn->GetActorLocation() + Away * RetreatStep;
	ProjectPointToNavigation(Goal);
	StartTacticalMoveTo(Goal, CombatCoverTacticalMoveSeconds, true);
}

void ABTZAIController::UpdateCombatStationaryReposition(const float DeltaSeconds)
{
	if (bTacticalMoveActive)
	{
		ResetCombatStationaryTracking();
		return;
	}

	const UBTZBotMindComponent* Mind = GetBotMindComponent();
	if (!Mind || Mind->GetMindState() != EBTZBotMindState::Combat)
	{
		ResetCombatStationaryTracking();
		return;
	}

	if (State != EBTZAIState::Follow && State != EBTZAIState::Search)
	{
		ResetCombatStationaryTracking();
		return;
	}

	AActor* Threat = TargetActor.Get();
	if (!IsValid(Threat))
	{
		Threat = GetFocusActor();
	}
	if (!IsValid(Threat))
	{
		ResetCombatStationaryTracking();
		return;
	}

	const APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn)
	{
		return;
	}

	CombatStationarySampleAccum += DeltaSeconds;
	if (CombatStationarySampleAccum < CombatStationarySampleInterval)
	{
		return;
	}
	const float SampleDt = CombatStationarySampleAccum;
	CombatStationarySampleAccum = 0.f;

	const FVector Loc = ControlledPawn->GetActorLocation();
	if (CombatStationaryAnchor.IsNearlyZero())
	{
		CombatStationaryAnchor = Loc;
	}

	const float Moved2D = FVector::Dist2D(Loc, CombatStationaryAnchor);
	if (Moved2D >= CombatStationaryMinMoveCm)
	{
		CombatStationarySeconds = 0.f;
		CombatStationaryAnchor = Loc;
		return;
	}

	CombatStationarySeconds += SampleDt;
	if (CombatStationarySeconds < CombatStationaryMaxSeconds)
	{
		return;
	}

	if (TryMoveToNearestCover(Threat))
	{
		UE_LOG(LogTemp, Warning, TEXT("BTZBotCombatCover: bot=%s threat=%s stationary=%.1fs"),
			*ControlledPawn->GetName(),
			*GetNameSafe(Threat),
			CombatStationarySeconds);
		ResetCombatStationaryTracking();
	}
}

bool ABTZAIController::TryMoveToNearestCover(AActor* ThreatActor)
{
	APawn* P = GetPawn();
	UWorld* W = GetWorld();
	if (!P || !W || !IsValid(ThreatActor))
	{
		return false;
	}

	const FVector From = P->GetActorLocation();
	const FVector ThreatLoc = ThreatActor->GetActorLocation();
	const FVector AwayDir = (From - ThreatLoc).GetSafeNormal2D();
	if (AwayDir.IsNearlyZero())
	{
		return false;
	}
	const FVector Right = FVector::CrossProduct(FVector::UpVector, AwayDir).GetSafeNormal();

	auto ThreatSeesPoint = [&](const FVector& Loc) -> bool
	{
		return !UBTZBotCombatVisibility::IsCoverLocationFromThreat(P, ThreatActor, Loc);
	};

	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
	if (!Nav)
	{
		return false;
	}

	FNavLocation BestReachable;
	float BestScore = -FLT_MAX;
	bool bFoundReachable = false;
	bool bFoundCover = false;

	for (const int32 SideSign : {-1, 1})
	{
		for (int32 Attempt = 0; Attempt < 12; ++Attempt)
		{
			const float LateralCm = 350.f + Attempt * 90.f;
			const float BackCm = 80.f + Attempt * 35.f;
			const FVector Desired = From + Right * (SideSign * LateralCm) + AwayDir * BackCm;
			const float SearchRadius = 180.f + Attempt * 55.f;

			FNavLocation Reachable;
			if (!Nav->GetRandomReachablePointInRadius(Desired, SearchRadius, Reachable))
			{
				continue;
			}

			const bool bExposed = ThreatSeesPoint(Reachable.Location);
			const ABTZBotCharacter* BotChar = Cast<ABTZBotCharacter>(P);
			const ABTZBotSquad* Squad = UBTZBotSquadAwareness::GetSquad(BotChar);
			if (Squad && UBTZBotSquadAwareness::IsCoverOccupiedByAlly(Squad, BotChar, Reachable.Location, SquadCoverSeparationCm))
			{
				continue;
			}

			float Score = bExposed ? 0.f : 1000.f;
			Score -= FVector::Dist2D(Reachable.Location, From);
			if (!bExposed)
			{
				Score += 200.f - FMath::Abs(LateralCm - 500.f) * 0.1f;
			}

			if (Score > BestScore)
			{
				BestScore = Score;
				BestReachable = Reachable;
				bFoundReachable = true;
				bFoundCover = !bExposed;
			}

			if (bFoundCover)
			{
				break;
			}
		}
		if (bFoundCover)
		{
			break;
		}
	}

	if (!bFoundReachable)
	{
		return false;
	}

	StopMovement();
	MoveToLocation(BestReachable.Location, 150.f, true, true, true, false);
	StartTacticalMoveTo(BestReachable.Location, CombatCoverTacticalMoveSeconds);
	SquadReportCoverFromCombat(bFoundCover, BestReachable.Location);
	return true;
}

void ABTZAIController::TryMoveOffFireLine(AActor* Attacker, const FVector& HitLocation)
{
	APawn* P = GetPawn();
	UWorld* W = GetWorld();
	if (!P || !W || !IsValid(Attacker))
	{
		return;
	}

	const FVector From = P->GetActorLocation();
	const FVector AttLoc = Attacker->GetActorLocation();
	const FVector FireDir = (From - AttLoc).GetSafeNormal();

	// Prefer lateral step to get off the current firing line.
	const FVector Right = FVector::CrossProduct(FVector::UpVector, FireDir).GetSafeNormal();
	const float SideSign = (FMath::FRand() < 0.5f) ? -1.f : 1.f;
	const float SideStep = 650.f * FMath::Max(0.25f, PersonalityOffFireSideStepMul);
	const float ForwardStep = 250.f * FMath::Max(0.25f, PersonalityOffFireForwardStepMul);
	const FVector Desired = From + Right * SideSign * SideStep + FireDir * ForwardStep;

	auto ThreatSeesPoint = [&](const FVector& Loc) -> bool
	{
		return !UBTZBotCombatVisibility::IsCoverLocationFromThreat(P, Attacker, Loc);
	};

	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W))
	{
		FNavLocation Reachable;
		bool bHasAnyReachable = false;
		bool bFoundCover = false;
		for (int32 Attempt = 0; Attempt < 10; ++Attempt)
		{
			const float R = 250.f + Attempt * 120.f;
			if (Nav->GetRandomReachablePointInRadius(Desired, R, Reachable))
			{
				bHasAnyReachable = true;
				if (!ThreatSeesPoint(Reachable.Location))
				{
					bFoundCover = true;
					break;
				}
			}
		}
		if (!bHasAnyReachable)
		{
			return;
		}
		StopMovement();
		MoveToLocation(Reachable.Location, 150.f, true, true, true, false);

		// Короткий уход без сброса Follow — иначе боты разбегаются после первого попадания.
		StartTacticalMoveTo(Reachable.Location, 0.85f, false);
	}
}

void ABTZAIController::OnPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus)
{
	if (!IsValid(Actor) || !IsBotLogicServer() || IsBotBrainSuspended() || bDialogueEncounterActive)
	{
		return;
	}

	const ABTZBaseCharacter* MyChar = Cast<ABTZBaseCharacter>(GetPawn());
	const ABTZBaseCharacter* OtherChar = Cast<ABTZBaseCharacter>(Actor);
	if (MyChar && OtherChar)
	{
		if (const ABTZBotCharacter* OtherBot = Cast<ABTZBotCharacter>(OtherChar))
		{
			if (OtherBot->IsContinuumSuspended())
			{
				if (TargetActor.Get() == Actor)
				{
					ExitCombatMemory();
					SetState(EBTZAIState::Idle);
				}
				return;
			}
		}
		if (UBTZFactionLibrary::QueryAttitudeBetweenCharacters(MyChar, OtherChar) != EBTZAttitude::Hostile)
		{
			if (TargetActor.Get() == Actor)
			{
				TargetActor = nullptr;
				SetState(EBTZAIState::Idle);
			}
			return;
		}
	}

	// Prefer sight, but accept hearing as "search" stimulus.
	const bool bSensedNow = Stimulus.WasSuccessfullySensed();
	if (bSensedNow)
	{
		const bool bSight = Stimulus.Type == UAISense::GetSenseID<UAISense_Sight>();
		TryRegisterCombatTarget(Actor, Stimulus.StimulusLocation, bSight);
	}
	else
	{
		// Lost stimulus: keep last known location and search.
		if (TargetActor.Get() == Actor)
		{
			LastKnownTargetLocation = Stimulus.StimulusLocation;
			StartSearchEnemy(Actor, LastKnownTargetLocation);
		}
	}
}

void ABTZAIController::TryLootAtTarget(APlayerCharacter* BotChar)
{
	if (!BotChar || !ActiveLootTarget.IsValid())
	{
		return;
	}

	// Сначала экипируем рюкзак/разгрузку из карманов — появляются доп. гриды, затем подбор.
	UBTZInventoryAuthorityService::AuthorityOptimizeBotInventory(this, BotChar);

	AActor* Target = ActiveLootTarget.Actor.Get();
	if (!IsValid(Target))
	{
		SetState(EBTZAIState::Idle);
		return;
	}

	auto TryLootOnce = [&]() -> bool
	{
		switch (ActiveLootTarget.Kind)
		{
		case EBTZBotLootTargetKind::WorldPickup:
			if (APickupBase* Pickup = Cast<APickupBase>(Target))
			{
				return UBTZInventoryAuthorityService::AuthorityPickupWorldActor(
					this, BotChar, Pickup, LootPickupDistanceCm);
			}
			break;
		case EBTZBotLootTargetKind::Corpse:
			if (ABTZBaseCharacter* Corpse = Cast<ABTZBaseCharacter>(Target))
			{
				return UBTZInventoryAuthorityService::AuthorityTakeOneItemFromCorpse(
					this, BotChar, Corpse, LootInteractDistanceCm);
			}
			break;
		case EBTZBotLootTargetKind::Container:
			if (AContainerBase* Container = Cast<AContainerBase>(Target))
			{
				return UBTZInventoryAuthorityService::AuthorityTakeOneItemFromContainer(
					this, BotChar, Container, LootInteractDistanceCm);
			}
			break;
		default:
			break;
		}
		return false;
	};

	const int32 MaxTakes = ActiveLootTarget.Kind == EBTZBotLootTargetKind::Corpse
		? FMath::Max(1, CorpseLootMaxItemsPerAttempt)
		: 1;
	bool bDidLoot = false;
	for (int32 TakeIdx = 0; TakeIdx < MaxTakes; ++TakeIdx)
	{
		if (!TryLootOnce())
		{
			break;
		}
		bDidLoot = true;
	}

	if (!bDidLoot)
	{
		UBTZInventoryAuthorityService::AuthorityOptimizeBotInventory(this, BotChar);
		for (int32 TakeIdx = 0; TakeIdx < MaxTakes; ++TakeIdx)
		{
			if (!TryLootOnce())
			{
				break;
			}
			bDidLoot = true;
		}
	}

	if (bDidLoot)
	{
		UBTZInventoryAuthorityService::AuthorityOptimizeBotInventory(this, BotChar);
	}

	UBTZBotLootComponent* LootComp = GetBotLootComponent();

	const bool bIsCorpseOrContainer =
		ActiveLootTarget.Kind == EBTZBotLootTargetKind::Corpse
		|| ActiveLootTarget.Kind == EBTZBotLootTargetKind::Container;
	const bool bHasRemainingForBot = bIsCorpseOrContainer
		? UBTZInventoryAuthorityService::ActorHasRemainingBotLoot(BotChar, Target)
		: UBTZInventoryAuthorityService::ActorHasRemainingLoot(Target);

	const bool bKeepLooting =
		bIsCorpseOrContainer
		&& IsValid(Target)
		&& bHasRemainingForBot;

	if (!bKeepLooting)
	{
		if (!bDidLoot && IsValid(Target) && LootComp)
		{
			const float BlockSec = ActiveLootTarget.Kind == EBTZBotLootTargetKind::WorldPickup
				? LootComp->WorldPickupRetryBlockSeconds
				: LootFailureBlockSeconds;
			LootComp->BlockLootActor(Target, BlockSec);
		}
		if (LootComp)
		{
			LootComp->ClearAllTargets();
			LootComp->ScanNow();
		}
		ActiveLootTarget = FBTZBotLootTarget();
		LootAttemptAccum = 0.f;
		SetState(EBTZAIState::Idle);
	}
	else if (LootComp)
	{
		LootComp->ScanNow();
		RepathAccum = FollowRepathSeconds;
	}
}

void ABTZAIController::SetState(EBTZAIState NewState)
{
	if (State == NewState)
	{
		return;
	}
	if (NewState != EBTZAIState::Loot)
	{
		ActiveLootTarget = FBTZBotLootTarget();
	}
	State = NewState;
	RepathAccum = 0.f;
	ResetStuckTracking();
	if (NewState == EBTZAIState::Loot && IsBotLogicServer())
	{
		RequestLootPathMove();
	}
}

EPathFollowingRequestResult::Type ABTZAIController::RequestLootPathMove()
{
	AActor* Target = ActiveLootTarget.Actor.Get();
	if (!IsValid(Target))
	{
		return EPathFollowingRequestResult::Failed;
	}

	FVector Goal = Target->GetActorLocation();
	if (ActiveLootTarget.Kind == EBTZBotLootTargetKind::WorldPickup)
	{
		if (const APickupBase* Pickup = Cast<APickupBase>(Target))
		{
			Goal = UBTZBotLootComponent::GetPickupWorldLocation(Pickup);
			FVector NavGoal = Goal;
			if (ProjectLootPickupGoalToNavigation(Goal, NavGoal))
			{
				Goal = NavGoal;
			}
			else if (!ProjectPointToNavigation(Goal))
			{
				return EPathFollowingRequestResult::Failed;
			}
		}
	}

	const float Acceptance = FMath::Max(
		40.f,
		ActiveLootTarget.Kind == EBTZBotLootTargetKind::WorldPickup
			? FMath::Min(LootAcceptanceRadius, LootApproachDistanceCm * 0.75f)
			: LootAcceptanceRadius);

	FAIMoveRequest MoveReq;
	MoveReq.SetGoalLocation(Goal);
	MoveReq.SetAcceptanceRadius(Acceptance);
	MoveReq.SetUsePathfinding(true);
	MoveReq.SetAllowPartialPath(true);
	MoveReq.SetProjectGoalLocation(false);
	MoveReq.SetCanStrafe(true);
	MoveReq.SetReachTestIncludesAgentRadius(true);
	return MoveTo(MoveReq);
}

bool ABTZAIController::TryBeginLootCorpse(ABTZBaseCharacter* Corpse)
{
	if (!IsBotLogicServer() || !bEnableLooting || !IsValid(Corpse) || !Corpse->IsDead())
	{
		return false;
	}

	APlayerCharacter* BotChar = Cast<APlayerCharacter>(GetPawn());
	if (!BotChar || !BotChar->InventoryComponent)
	{
		return false;
	}

	if (UInventoryComponent* CorpseInv = Corpse->FindComponentByClass<UInventoryComponent>())
	{
		CorpseInv->AuthorityPrepareCorpseLootReplication();
	}

	if (!UBTZInventoryAuthorityService::ActorHasRemainingBotLoot(BotChar, Corpse))
	{
		return false;
	}

	if (UBTZBotLootComponent* LootComp = GetBotLootComponent())
	{
		LootComp->ScanNow();
	}

	TargetActor = nullptr;
	ClearFocus(EAIFocusPriority::Gameplay);
	bTacticalMoveActive = false;
	StopMovement();
	PendingCorpseLootTarget = nullptr;

	ActiveLootTarget = FBTZBotLootTarget();
	ActiveLootTarget.Kind = EBTZBotLootTargetKind::Corpse;
	ActiveLootTarget.Actor = Corpse;
	SetState(EBTZAIState::Loot);

	UE_LOG(LogTemp, Warning, TEXT("BTZBotLootCorpse: bot=%s corpse=%s"),
		GetPawn() ? *GetPawn()->GetName() : TEXT("<null>"),
		*Corpse->GetName());
	return true;
}

bool ABTZAIController::HasLivingHostileThreat() const
{
	const APawn* P = GetPawn();
	const ABTZBaseCharacter* MyChar = Cast<ABTZBaseCharacter>(P);
	if (!P || !MyChar)
	{
		return false;
	}

	auto IsLivingHostile = [&](AActor* Actor) -> bool
	{
		const ABTZBaseCharacter* Other = Cast<ABTZBaseCharacter>(Actor);
		if (!Other || Other == MyChar || Other->IsDead())
		{
			return false;
		}
		return UBTZFactionLibrary::QueryAttitudeBetweenCharacters(MyChar, Other) == EBTZAttitude::Hostile;
	};

	if (IsLivingHostile(TargetActor.Get()) || IsLivingHostile(GetFocusActor()))
	{
		return true;
	}

	if (const UBTZBotJobComponent* Job = GetBotJobComponent())
	{
		const FBTZBotJob& J = Job->GetCurrentJob();
		if (J.Type == EBTZBotJobType::CombatEngage || J.Type == EBTZBotJobType::CombatSearch)
		{
			if (IsLivingHostile(J.TargetActor.Get()))
			{
				return true;
			}
		}
	}

	if (!PerceptionComp)
	{
		return false;
	}

	const float SightHalf = GetPeripheralSightHalfAngleDegrees();
	auto ScanPerceived = [&](const TSubclassOf<UAISense> SenseClass) -> bool
	{
		TArray<AActor*> Perceived;
		PerceptionComp->GetCurrentlyPerceivedActors(SenseClass, Perceived);
		for (AActor* A : Perceived)
		{
			if (!IsLivingHostile(A))
			{
				continue;
			}
			if (UBTZBotCombatVisibility::IsVisibleCombatThreat(P, A, SightHalf))
			{
				return true;
			}
		}
		return false;
	};

	return ScanPerceived(UAISense_Sight::StaticClass()) || ScanPerceived(UAISense_Hearing::StaticClass());
}

bool ABTZAIController::IsBotInActiveCombat() const
{
	if (IsBotBrainSuspended())
	{
		return false;
	}

	const UBTZBotMindComponent* Mind = GetBotMindComponent();
	if (Mind && Mind->GetMindState() == EBTZBotMindState::Combat)
	{
		return true;
	}

	if (State == EBTZAIState::Follow)
	{
		return true;
	}

	if (State == EBTZAIState::Search && !IsMindRest())
	{
		if (HasLivingHostileThreat())
		{
			return true;
		}
	}

	if (HasLivingHostileThreat())
	{
		return true;
	}

	return false;
}

void ABTZAIController::AuthorityQueueCorpseLootAfterCombat(ABTZBaseCharacter* Victim)
{
	if (!IsBotLogicServer() || !IsValid(Victim) || !Victim->IsDead())
	{
		return;
	}

	PendingCorpseLootTarget = Victim;
	StartSearchEnemy(Victim, Victim->GetActorLocation());

	UE_LOG(LogTemp, Warning, TEXT("BTZBotCombatEnd: bot=%s victim=%s queued corpse loot"),
		GetPawn() ? *GetPawn()->GetName() : TEXT("<null>"),
		*Victim->GetName());
}

void ABTZAIController::TryProcessPendingCorpseLoot()
{
	if (!IsBotLogicServer() || !bEnableLooting)
	{
		return;
	}

	ABTZBaseCharacter* Corpse = PendingCorpseLootTarget.Get();
	if (!IsValid(Corpse) || !Corpse->IsDead())
	{
		PendingCorpseLootTarget = nullptr;
		return;
	}

	if (State == EBTZAIState::Loot && ActiveLootTarget.Actor.Get() == Corpse)
	{
		PendingCorpseLootTarget = nullptr;
		return;
	}

	if (IsBotInActiveCombat())
	{
		return;
	}

	if (!IsLootingAllowedByMind())
	{
		return;
	}

	if (UBTZBotMindComponent* MindMut = GetBotMindComponent())
	{
		if (MindMut->GetMindState() == EBTZBotMindState::Combat)
		{
			MindMut->SetMindState(EBTZBotMindState::Patrol);
		}
	}

	PendingCorpseLootTarget = nullptr;
	if (!TryBeginLootCorpse(Corpse))
	{
		if (UBTZBotLootComponent* LootComp = GetBotLootComponent())
		{
			LootComp->BlockLootActor(Corpse, LootFailureBlockSeconds);
		}
	}
}

void ABTZAIController::AuthorityOnCombatTargetEliminated(ABTZBaseCharacter* Victim)
{
	if (!IsBotLogicServer() || !IsValid(Victim) || !Victim->IsDead())
	{
		return;
	}

	const UBTZBotMindComponent* Mind = GetBotMindComponent();
	const bool bWasEngaged =
		(TargetActor.Get() == Victim)
		|| (GetFocusActor() == Victim)
		|| (Mind && Mind->GetMindState() == EBTZBotMindState::Combat);
	if (!bWasEngaged)
	{
		return;
	}

	if (ActiveLootTarget.Actor.Get() == Victim && State == EBTZAIState::Loot)
	{
		return;
	}

	AuthorityQueueCorpseLootAfterCombat(Victim);
}

void ABTZAIController::UpdateCombatTargetDeathCheck()
{
	if (!IsBotLogicServer())
	{
		return;
	}

	AActor* Candidate = TargetActor.Get();
	if (!IsValid(Candidate))
	{
		Candidate = GetFocusActor();
	}
	if (ABTZBaseCharacter* Victim = Cast<ABTZBaseCharacter>(Candidate))
	{
		if (Victim->IsDead())
		{
			AuthorityOnCombatTargetEliminated(Victim);
		}
	}
}

bool ABTZAIController::TryAcquireLootTarget(const bool bAllowCombatInterrupt)
{
	if (!bEnableLooting || !IsLootingAllowedByMind())
	{
		return false;
	}
	if (const UBTZBotJobComponent* Job = GetBotJobComponent())
	{
		if (!Job->AllowsLooting())
		{
			return false;
		}
	}

	UBTZBotLootComponent* LootComp = GetBotLootComponent();
	if (!LootComp)
	{
		return false;
	}

	LootComp->ScanNow();
	const FBTZBotLootTarget Target = LootComp->GetBestLootTarget();
	if (!Target.IsValid())
	{
		return false;
	}

	const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetPawn());
	const ABTZBotSquad* Squad = UBTZBotSquadAwareness::GetSquad(Bot);
	const bool bSquadOpportunisticLoot =
		Squad && UBTZBotSquadAwareness::SquadAllowsOpportunisticLoot(Squad);

	if (State == EBTZAIState::Follow || State == EBTZAIState::Search)
	{
		const bool bCanInterruptCombat = bAllowCombatInterrupt || bSquadOpportunisticLoot;
		if (!bCanInterruptCombat)
		{
			return false;
		}
		if (!bSquadOpportunisticLoot && Target.Kind != EBTZBotLootTargetKind::WorldPickup)
		{
			return false;
		}
		if (!bSquadOpportunisticLoot)
		{
			const APickupBase* Pickup = Cast<APickupBase>(Target.Actor.Get());
			if (!Pickup || UBTZInventoryAuthorityService::GetWorldPickupLootPriority(Pickup) < 80)
			{
				return false;
			}
		}
	}

	ActiveLootTarget = Target;
	SetState(EBTZAIState::Loot);
	return true;
}

void ABTZAIController::UpdateLogic(float DeltaSeconds)
{
	if (!IsBotLogicServer() || IsBotBrainSuspended())
	{
		return;
	}

	if (const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetPawn()))
	{
		if (Bot->IsContinuumSuspended())
		{
			return;
		}
	}

	RepathAccum += DeltaSeconds;
	InventoryOptimizeAccum += DeltaSeconds;
	LootAttemptAccum += DeltaSeconds;

	// If a tactical move is active, force Search towards the tactical goal and
	// prevent Follow logic from overriding movement.
	if (bTacticalMoveActive && GetWorld())
	{
		const float Now = GetWorld()->GetTimeSeconds();
		if (Now >= TacticalMoveUntilTimeSeconds)
		{
			bTacticalMoveActive = false;
			TacticalMoveGoal = FVector::ZeroVector;
			TacticalMoveUntilTimeSeconds = 0.f;
		}
		else
		{
			LastKnownTargetLocation = TacticalMoveGoal;
			if (State != EBTZAIState::Search)
			{
				SetState(EBTZAIState::Search);
				RepathAccum = FollowRepathSeconds;
			}
		}
	}

	if (!IsLootingAllowedByMind())
	{
		AbandonLootDueToMindState();
	}
	AbandonFollowOrSearchIfMindRest();
	UpdateSquadCoordination(DeltaSeconds);
	UpdatePanicRetreat(DeltaSeconds);
	UpdateCombatMemory(DeltaSeconds);
	UpdateCombatTargetDeathCheck();
	TryProcessPendingCorpseLoot();

	if (!IsBotInActiveCombat() && !bCombatSearchEnemyActive)
	{
		if (State == EBTZAIState::Idle || State == EBTZAIState::Search)
		{
			if (!TryStartInterMapLevelChangerMove())
			{
				if (!TryStartContinuumMigrationMove())
				{
					TryStartContinuumPatrolMove();
				}
			}
		}
	}

	// Goal/Job слой: если Combat job выбран, но мы в Idle — инициируем Follow/Search.
	if (State == EBTZAIState::Idle)
	{
		if (const UBTZBotJobComponent* Job = GetBotJobComponent())
		{
			const FBTZBotJob& CJ = Job->GetCurrentJob();
			if (CJ.Type == EBTZBotJobType::CombatEngage || CJ.Type == EBTZBotJobType::CombatSearch)
			{
				if (!CJ.TargetActor.IsValid())
				{
					// Нет актуальной цели — остаёмся в Idle.
				}
				else
				{
					AActor* A = CJ.TargetActor.Get();
					const FVector KnownLoc = CJ.TargetLocation.IsNearlyZero() ? A->GetActorLocation() : CJ.TargetLocation;
					const float SightHalf = GetPeripheralSightHalfAngleDegrees();
					const bool bCanSeeTarget =
						UBTZBotCombatVisibility::BotHasLineOfSightToTarget(GetPawn(), A)
						|| UBTZBotCombatVisibility::ThreatSeesBot(GetPawn(), A, SightHalf);
					TryRegisterCombatTarget(A, KnownLoc, bCanSeeTarget);
				}
			}
			else if (CJ.Type == EBTZBotJobType::PatrolIdle)
			{
				if (!TryStartContinuumPatrolMove())
				{
					if (UWorld* W = GetWorld())
					{
						const FVector PawnLoc = GetPawn() ? GetPawn()->GetActorLocation() : FVector::ZeroVector;
						FVector GoalLoc = CJ.TargetLocation;
						if (GoalLoc.IsNearlyZero() && CJ.TargetActor.IsValid())
						{
							GoalLoc = CJ.TargetActor->GetActorLocation();
						}

						if (!GoalLoc.IsNearlyZero())
						{
							LastKnownTargetLocation = GoalLoc;
							SetState(EBTZAIState::Search);
							RepathAccum = FollowRepathSeconds;
						}
						else if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W))
						{
							FNavLocation Reachable;
							const float Radius = 600.f;
							if (NavSys->GetRandomReachablePointInRadius(PawnLoc, Radius, Reachable))
							{
								LastKnownTargetLocation = Reachable.Location;
								SetState(EBTZAIState::Search);
								RepathAccum = FollowRepathSeconds;
							}
						}
					}
				}
			}
			else
			{
				TryStartContinuumPatrolMove();
			}
		}
	}

	switch (State)
	{
	case EBTZAIState::Idle:
		if (InventoryOptimizeAccum >= InventoryOptimizeInterval)
		{
			InventoryOptimizeAccum = 0.f;
			if (APlayerCharacter* BotChar = Cast<APlayerCharacter>(GetPawn()))
			{
				UBTZInventoryAuthorityService::AuthorityOptimizeBotInventory(this, BotChar);
			}
		}
		if (!bCombatSearchEnemyActive && !PendingCorpseLootTarget.IsValid() && TryAcquireLootTarget(false))
		{
			break;
		}
		// Continuum job / patrol: don't idle-wander away from Job Point / path.
		if (TryStartContinuumMigrationMove() || TryStartContinuumPatrolMove() || TryStartInterMapLevelChangerMove())
		{
			break;
		}
		TryIdleWander();
		break;
	case EBTZAIState::Follow:
	{
		if (!bCombatSearchEnemyActive && !PendingCorpseLootTarget.IsValid() && TryAcquireLootTarget(true))
		{
			break;
		}
		AActor* T = TargetActor.Get();
		if (!IsValid(T))
		{
			SetState(EBTZAIState::Search);
			break;
		}
		if (ABTZBaseCharacter* Other = Cast<ABTZBaseCharacter>(T))
		{
			if (Other->IsDead())
			{
				AuthorityOnCombatTargetEliminated(Other);
				break;
			}
			if (const ABTZBaseCharacter* MyChar = Cast<ABTZBaseCharacter>(GetPawn()))
			{
				if (UBTZFactionLibrary::QueryAttitudeBetweenCharacters(MyChar, Other) != EBTZAttitude::Hostile)
				{
					TargetActor = nullptr;
					SetState(EBTZAIState::Idle);
					break;
				}
			}
		}
		LastKnownTargetLocation = T->GetActorLocation();
		SetFocus(T);

		UpdateCombatPositioning(T);
		break;
	}
	case EBTZAIState::Search:
	{
		if (!bCombatSearchEnemyActive && !PendingCorpseLootTarget.IsValid() && TryAcquireLootTarget(true))
		{
			break;
		}
		{
			FVector MoveGoal;
			const bool bInterMap = HasInterMapLevelChangerMoveGoal(&MoveGoal);
			if (bInterMap)
			{
				LastKnownTargetLocation = MoveGoal;
			}
			else if (HasContinuumMigrationGoal(&MoveGoal) || HasContinuumPatrolGoal(&MoveGoal))
			{
				LastKnownTargetLocation = MoveGoal;
			}
		}
		AuthorityAimAtLastKnownTarget();
		// Go to last known location and then idle.
		if (RepathAccum >= FollowRepathSeconds)
		{
			RepathAccum = 0.f;
			const float InterMapAcceptance = 80.f;
			float Acceptance = FollowAcceptanceRadius;
			if (HasInterMapLevelChangerMoveGoal())
			{
				Acceptance = InterMapAcceptance;
			}
			else if (const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetPawn()))
			{
				if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(GetWorld()))
				{
					const float JobAccept = Continuum->GetAssignedJobMoveAcceptanceForBot(Bot);
					if (JobAccept > KINDA_SMALL_NUMBER)
					{
						Acceptance = JobAccept;
					}
				}
			}
			const EPathFollowingRequestResult::Type R = RequestMoveToNavGoal(
				LastKnownTargetLocation, Acceptance);
			if (R == EPathFollowingRequestResult::Failed)
			{
				SetState(EBTZAIState::Idle);
			}
		}
		break;
	}
	case EBTZAIState::Loot:
	{
		AActor* Target = ActiveLootTarget.Actor.Get();
		if (!ActiveLootTarget.IsValid() || !IsValid(Target))
		{
			SetState(EBTZAIState::Idle);
			break;
		}
		APlayerCharacter* BotChar = Cast<APlayerCharacter>(GetPawn());
		if (!BotChar)
		{
			SetState(EBTZAIState::Idle);
			break;
		}

		if (ActiveLootTarget.Kind != EBTZBotLootTargetKind::WorldPickup
			&& !UBTZInventoryAuthorityService::ActorHasRemainingBotLoot(BotChar, Target))
		{
			SetState(EBTZAIState::Idle);
			break;
		}

		const float TryPickupHoriz = ActiveLootTarget.Kind == EBTZBotLootTargetKind::WorldPickup
			? FMath::Min(LootApproachDistanceCm, LootPickupDistanceCm)
			: LootInteractDistanceCm;
		const float TryPickupVert = ActiveLootTarget.Kind == EBTZBotLootTargetKind::WorldPickup
			? LootPickupVerticalToleranceCm
			: LootInteractDistanceCm;
		FVector TargetLoc = Target->GetActorLocation();
		if (ActiveLootTarget.Kind == EBTZBotLootTargetKind::WorldPickup)
		{
			if (const APickupBase* Pickup = Cast<APickupBase>(Target))
			{
				TargetLoc = UBTZBotLootComponent::GetPickupWorldLocation(Pickup);
			}
		}
		const bool bInPickupRange = ActiveLootTarget.Kind == EBTZBotLootTargetKind::WorldPickup
			? UBTZInventoryAuthorityService::IsWithinPickupReach(
				BotChar->GetActorLocation(), TargetLoc, TryPickupHoriz, TryPickupVert)
			: FVector::DistSquared(BotChar->GetActorLocation(), TargetLoc) <= FMath::Square(TryPickupHoriz);

		if (bInPickupRange && LootAttemptAccum >= LootAttemptInterval)
		{
			LootAttemptAccum = 0.f;
			TryLootAtTarget(BotChar);
			if (State != EBTZAIState::Loot)
			{
				break;
			}
		}

		const UPathFollowingComponent* PF = GetPathFollowingComponent();
		const bool bPathDoneButFar = PF && PF->DidMoveReachGoal() && !bInPickupRange;
		const bool bNeedsMove = !bInPickupRange || bPathDoneButFar;

		if (bNeedsMove && RepathAccum >= FollowRepathSeconds)
		{
			RepathAccum = 0.f;
			const EPathFollowingRequestResult::Type R = RequestLootPathMove();
			if (R == EPathFollowingRequestResult::Failed && !bInPickupRange)
			{
				if (UBTZBotLootComponent* LootComp = GetBotLootComponent())
				{
					LootComp->BlockLootActor(Target, LootFailureBlockSeconds);
					LootComp->ClearAllTargets();
					LootComp->ScanNow();
				}
				ActiveLootTarget = FBTZBotLootTarget();
				SetState(EBTZAIState::Idle);
			}
		}
		break;
	}
	default:
		break;
	}

	// If we reached the goal while searching, go idle (except timed SearchEnemy).
	if (State == EBTZAIState::Search)
	{
		if (GetPathFollowingComponent() && GetPathFollowingComponent()->DidMoveReachGoal())
		{
			if (!bCombatSearchEnemyActive)
			{
				if (HasInterMapLevelChangerMoveGoal())
				{
					// В inter-map режиме мы целимся в LevelChanger; реальный transfer произойдёт по overlap,
					// поэтому не переключаемся в Idle, даже если nav достиг acceptance.
				}
				else if (HasContinuumMigrationGoal())
				{
					if (const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetPawn()))
					{
						if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(GetWorld()))
						{
							Continuum->AuthorityCompleteOnlineZoneTravel(Bot->GetContinuumAgentId());
						}
					}
					if (UBTZBotJobComponent* JobMut = GetBotJobComponent())
					{
						JobMut->AuthorityRefreshJobNow();
					}
					if (!TryStartContinuumMigrationMove() && !TryStartContinuumPatrolMove())
					{
						SetState(EBTZAIState::Idle);
					}
				}
				else if (HasContinuumPatrolGoal())
				{
					if (const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetPawn()))
					{
						if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(GetWorld()))
						{
							FBTZContinuumAgentRecord Rec;
							const bool bOnAssignedJob = Continuum->TryGetAgentRecord(Bot->GetContinuumAgentId(), Rec)
								&& !Rec.AssignedJobId.IsNone();
							if (!bOnAssignedJob)
							{
								Continuum->AuthorityAdvanceAgentPatrolPoint(Bot->GetContinuumAgentId());
							}
						}
					}
					if (UBTZBotJobComponent* JobMut = GetBotJobComponent())
					{
						JobMut->AuthorityRefreshJobNow();
					}
					if (!TryStartContinuumPatrolMove())
					{
						SetState(EBTZAIState::Idle);
					}
				}
				else
				{
					SetState(EBTZAIState::Idle);
				}
			}
		}
	}

	if (State == EBTZAIState::Loot)
	{
		if (GetPathFollowingComponent() && GetPathFollowingComponent()->DidMoveReachGoal()
			&& LootAttemptAccum >= LootAttemptInterval)
		{
			LootAttemptAccum = 0.f;
			if (APlayerCharacter* BotChar = Cast<APlayerCharacter>(GetPawn()))
			{
				TryLootAtTarget(BotChar);
			}
		}
	}
}

void ABTZAIController::DebugDraw() const
{
	if (IsBotBrainSuspended())
	{
		return;
	}

	const APawn* P = GetPawn();
	const UWorld* W = GetWorld();
	if (!P || !W)
	{
		return;
	}

	// State string above bot.
	DrawDebugString(W, P->GetActorLocation() + FVector(0, 0, 110.f),
		FString::Printf(TEXT("AI: %s"), *UEnum::GetValueAsString(State)),
		nullptr, FColor::Yellow, 0.f, true);

	DrawDebugString(W, P->GetActorLocation() + FVector(0, 0, 95.f),
		FString::Printf(TEXT("Behavior: %s"), *GetActiveBehaviorLabel().ToString()),
		nullptr, FColor::Green, 0.f, true);

	if (const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(P))
	{
		if (const FBTZContinuumAgentId ContinuumId = Bot->GetContinuumAgentId(); ContinuumId.IsValid())
		{
			const TCHAR* PresenceStr = Bot->IsContinuumSuspended() ? TEXT(" OFF") : TEXT(" ON");
			DrawDebugString(W, P->GetActorLocation() + FVector(0, 0, 95.f),
				FString::Printf(TEXT("Continuum#%d%s"), ContinuumId.Value, PresenceStr),
				nullptr, Bot->IsContinuumSuspended() ? FColor(140, 140, 140) : FColor(180, 220, 255), 0.f, true);
		}
		if (const UBTZBotSquadMemberComponent* SMC = Bot->GetSquadMemberComponent())
		{
			if (SMC->GetSquadId() != 0)
			{
				DrawDebugString(W, P->GetActorLocation() + FVector(0, 0, 80.f),
					FString::Printf(TEXT("Squad#%d %s%s | %s"),
						SMC->GetSquadId(),
						*UEnum::GetValueAsString(SMC->GetSquadRole()),
						SMC->IsSquadLeader() ? TEXT(" [L]") : TEXT(""),
						*UEnum::GetValueAsString(SMC->GetSquadOrder())),
					nullptr, FColor::Cyan, 0.f, true);
				if (const ABTZBotSquad* Squad = SMC->GetSquad())
				{
					const FBTZSquadBlackboard& BB = Squad->GetBlackboard();
					DrawDebugString(W, P->GetActorLocation() + FVector(0, 0, 65.f),
						FString::Printf(TEXT("SquadDoc: %s  Alive=%d  Goal=%s"),
							*UEnum::GetValueAsString(BB.Doctrine),
							BB.AliveCount,
							*UEnum::GetValueAsString(BB.SquadLongTermGoal)),
						nullptr, FColor::Silver, 0.f, true);
				}
			}
		}
	}

	// Tactical move status.
	DrawDebugString(W, P->GetActorLocation() + FVector(0, 0, 95.f),
		FString::Printf(TEXT("TacticalMove: %s"), bTacticalMoveActive ? TEXT("YES") : TEXT("no")),
		nullptr, bTacticalMoveActive ? FColor::Orange : FColor::Silver, 0.f, true);

	// Combat snapshot: chamber/mag/ammo speed (helps verify why the bot is not shooting/reloading).
	if (const APlayerCharacter* PC = Cast<APlayerCharacter>(P))
	{
		if (const UInventoryComponent* Inv = PC->InventoryComponent)
		{
			const UFirearmBaseItemData* Firearm =
				Cast<UFirearmBaseItemData>(Inv->GetEquippedItem(PrimaryWeapon));
			if (!Firearm)
			{
				Firearm = Cast<UFirearmBaseItemData>(Inv->GetEquippedItem(Holster));
			}
			if (Firearm)
			{
				const UWpnModMagBaseItemData* Mag = nullptr;
				for (const FInstalledWeaponMod& Iw : Firearm->InstalledWeaponMods)
				{
					if (const UWpnModMagBaseItemData* AsMag = Cast<UWpnModMagBaseItemData>(Iw.ModItemData))
					{
						Mag = AsMag;
						break;
					}
				}
				DrawDebugString(W, P->GetActorLocation() + FVector(0, 0, 75.f),
					FString::Printf(TEXT("Wpn: chamber=%d ammoClass=%s v=%.0f | mag=%s %d/%d"),
						Firearm->CurrentChamberCapacity,
						*Firearm->LoadedAmmoItemDataClassPath.ToString(),
						(double)Firearm->LoadedAmmo_MuzzleVelocity,
						Mag ? *Mag->DisplayName.ToString() : TEXT("-"),
						Mag ? Mag->CurrentCapacity : -1,
						Mag ? Mag->AmmoCapacity : -1),
					nullptr, FColor::Cyan, 0.f, true);
			}
			else
			{
				DrawDebugString(W, P->GetActorLocation() + FVector(0, 0, 75.f),
					TEXT("Wpn: (none)"), nullptr, FColor::Red, 0.f, true);
			}
		}
	}

	// Mind state (component-based).
	if (const UBTZBotMindComponent* Mind = P->FindComponentByClass<UBTZBotMindComponent>())
	{
		const FBTZBotMindFactors& F = Mind->GetLastMindFactors();
		DrawDebugString(W, P->GetActorLocation() + FVector(0, 0, 130.f),
			FString::Printf(TEXT("Mind: %s  Threat=%.2f"), *MindStateToShortString(Mind->GetMindState()), F.Threat),
			nullptr, FColor::Cyan, 0.f, true);
	}
	else
	{
		DrawDebugString(W, P->GetActorLocation() + FVector(0, 0, 130.f),
			TEXT("Mind: (no component)"), nullptr, FColor::Red, 0.f, true);
	}

	// Vision cone + hearing sphere (approx).
	if (SightConfig)
	{
		FVector Eye = P->GetActorLocation() + FVector(0, 0, 70.f);
		FRotator EyeRot = P->GetActorRotation();
		P->GetActorEyesViewPoint(Eye, EyeRot);
		const FVector Fwd = EyeRot.Vector();
		const float Len = SightConfig->SightRadius;
		const float HalfAngleRad = FMath::DegreesToRadians(SightConfig->PeripheralVisionAngleDegrees);
		DrawDebugCone(W, Eye, Fwd, Len, HalfAngleRad, HalfAngleRad, 16, FColor(0, 180, 255), false, 0.f, 0, 1.5f);
	}
	if (HearingConfig)
	{
		DrawDebugSphere(W, P->GetActorLocation(), HearingConfig->HearingRange, 24, FColor(255, 140, 0), false, 0.f, 0, 1.0f);
	}

	// Target line + last known.
	if (AActor* T = TargetActor.Get())
	{
		DrawDebugLine(W, P->GetActorLocation(), T->GetActorLocation(), FColor::Green, false, 0.f, 0, 1.0f);
	}
	else if (!LastKnownTargetLocation.IsNearlyZero())
	{
		DrawDebugSphere(W, LastKnownTargetLocation, 28.f, 12, FColor::Purple, false, 0.f, 0, 1.5f);
	}

	if (const UBTZBotLootComponent* LootComp = GetBotLootComponent())
	{
		DrawDebugSphere(W, P->GetActorLocation(), LootComp->LootScanRadius, 24, FColor(255, 200, 0, 40), false, 0.f, 0, 1.f);
		if (const APickupBase* Scanned = LootComp->GetNearestPickup())
		{
			const FVector ScanLoc = UBTZBotLootComponent::GetPickupWorldLocation(Scanned);
			DrawDebugSphere(W, ScanLoc, 20.f, 8, FColor::Green, false, 0.f, 0, 1.5f);
			DrawDebugString(W, ScanLoc + FVector(0, 0, 40.f),
				FString::Printf(TEXT("Scan: %s pri=%d"), *Scanned->GetName(),
					UBTZInventoryAuthorityService::GetWorldPickupLootPriority(Scanned)),
				nullptr, FColor::Green, 0.f, true);
		}
	}

	// Job layer.
	if (const UBTZBotJobComponent* Job = P->FindComponentByClass<UBTZBotJobComponent>())
	{
		const FBTZBotJob& CJ = Job->GetCurrentJob();
		const FString TName = CJ.TargetActor.IsValid() ? CJ.TargetActor->GetName() : FString(TEXT("-"));
		DrawDebugString(W, P->GetActorLocation() + FVector(0, 0, 150.f),
			FString::Printf(TEXT("Job: %s  Target=%s"), *UEnum::GetValueAsString(CJ.Type), *TName),
			nullptr, FColor::White, 0.f, true);
	}

	// Motivation / long-term goal.
	if (const UBTZBotMotivationComponent* Mot = P->FindComponentByClass<UBTZBotMotivationComponent>())
	{
		DrawDebugString(W, P->GetActorLocation() + FVector(0, 0, 170.f),
			FString::Printf(TEXT("LTGoal: %s"), *UEnum::GetValueAsString(Mot->GetLongTermGoal())),
			nullptr, FColor::Green, 0.f, true);
	}
	else
	{
		DrawDebugString(W, P->GetActorLocation() + FVector(0, 0, 90.f),
			TEXT("NO BotLoot"), nullptr, FColor::Red, 0.f, true);
	}

	if (AActor* LootActor = ActiveLootTarget.Actor.Get())
	{
		const FColor LootColor = ActiveLootTarget.Kind == EBTZBotLootTargetKind::Corpse
			? FColor::Red
			: (ActiveLootTarget.Kind == EBTZBotLootTargetKind::Container ? FColor::Cyan : FColor::Orange);
		const FVector LootLoc = ActiveLootTarget.Kind == EBTZBotLootTargetKind::WorldPickup
			? UBTZBotLootComponent::GetPickupWorldLocation(Cast<APickupBase>(LootActor))
			: LootActor->GetActorLocation();
		DrawDebugLine(W, P->GetActorLocation(), LootLoc, LootColor, false, 0.f, 0, 2.f);
		DrawDebugSphere(W, LootLoc, 24.f, 10, LootColor, false, 0.f, 0, 1.5f);
	}

	DebugDrawPath();
}

void ABTZAIController::DebugDrawPath() const
{
	const UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}

	const UPathFollowingComponent* PF = GetPathFollowingComponent();
	if (!PF)
	{
		return;
	}

	const FNavPathSharedPtr Path = PF->GetPath();
	if (!Path.IsValid())
	{
		return;
	}

	const TArray<FNavPathPoint>& Pts = Path->GetPathPoints();
	for (int32 i = 1; i < Pts.Num(); ++i)
	{
		DrawDebugLine(W, Pts[i - 1].Location, Pts[i].Location, FColor::Cyan, false, 0.f, 0, 2.0f);
	}
}

