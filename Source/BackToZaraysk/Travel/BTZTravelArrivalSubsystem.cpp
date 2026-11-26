#include "BackToZaraysk/Travel/BTZTravelArrivalSubsystem.h"

#include "BackToZaraysk/Core/BTZGameInstance.h"
#include "BackToZaraysk/Travel/BTZTravelSpawnZone.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

namespace
{
	constexpr float GTravelArrivalRetryDelaysSec[] = { 0.f, 0.05f, 0.15f, 0.35f, 0.75f, 1.5f };
}

bool UBTZTravelArrivalSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UBTZTravelArrivalSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	UWorld* World = GetWorld();
	if (!World || !World->GetAuthGameMode())
	{
		return;
	}

	const UBTZGameInstance* GI = World->GetGameInstance<UBTZGameInstance>();
	FBTZPendingTravelSpawnContext Ctx;
	if (!GI || !GI->GetPendingTravelSpawnContext(Ctx))
	{
		return;
	}

	ArrivalAttemptIndex = 0;
	RequestNextArrivalAttempt();
}

void UBTZTravelArrivalSubsystem::ScheduleArrivalAttempts()
{
	RequestNextArrivalAttempt();
}

void UBTZTravelArrivalSubsystem::RequestNextArrivalAttempt()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (ArrivalAttemptIndex >= UE_ARRAY_COUNT(GTravelArrivalRetryDelaysSec))
	{
		if (UBTZGameInstance* GI = World->GetGameInstance<UBTZGameInstance>())
		{
			UE_LOG(LogTemp, Warning, TEXT("[TravelArrival] Failed to apply TravelSpawnZone after retries; clearing pending."));
			GI->ClearPendingTravelSpawnContext();
		}
		return;
	}

	const float Delay = GTravelArrivalRetryDelaysSec[ArrivalAttemptIndex];
	++ArrivalAttemptIndex;

	auto RunAttempt = [this]()
	{
		if (TryApplyPendingTravelSpawns())
		{
			return;
		}
		RequestNextArrivalAttempt();
	};

	if (Delay <= KINDA_SMALL_NUMBER)
	{
		RunAttempt();
		return;
	}

	World->GetTimerManager().SetTimer(
		ArrivalRetryHandle,
		FTimerDelegate::CreateWeakLambda(this, RunAttempt),
		Delay,
		false);
}

bool UBTZTravelArrivalSubsystem::TryApplyPendingTravelSpawns()
{
	UWorld* World = GetWorld();
	if (!World || !World->GetAuthGameMode())
	{
		return false;
	}

	UBTZGameInstance* GI = World->GetGameInstance<UBTZGameInstance>();
	FBTZPendingTravelSpawnContext Ctx;
	if (!GI || !GI->GetPendingTravelSpawnContext(Ctx))
	{
		return true;
	}

	FTransform TravelTransform;
	if (!ABTZTravelSpawnZone::TryResolveSpawnTransform(World, Ctx.TravelSpawnZoneId, TravelTransform))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[TravelArrival] No TravelSpawnZone on map (preferred id=%d)."),
			Ctx.TravelSpawnZoneId);
		return false;
	}

	int32 MovedPawns = 0;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		if (!Pawn)
		{
			continue;
		}

		Pawn->SetActorLocationAndRotation(
			TravelTransform.GetLocation(),
			TravelTransform.Rotator(),
			false,
			nullptr,
			ETeleportType::TeleportPhysics);

		if (UCharacterMovementComponent* Move = Pawn->FindComponentByClass<UCharacterMovementComponent>())
		{
			Move->StopMovementImmediately();
			Move->SetBase(nullptr);
		}

		++MovedPawns;
	}

	if (MovedPawns <= 0)
	{
		return false;
	}

	UE_LOG(LogTemp, Log,
		TEXT("[TravelArrival] Moved %d player pawn(s) to TravelSpawnZone id=%d loc=%s"),
		MovedPawns,
		Ctx.TravelSpawnZoneId,
		*TravelTransform.GetLocation().ToString());

	GI->ClearPendingTravelSpawnContext();
	return true;
}
