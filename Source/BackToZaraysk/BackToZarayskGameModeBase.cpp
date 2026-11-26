// Copyright Epic Games, Inc. All Rights Reserved.


#include "BackToZarayskGameModeBase.h"

#include "BackToZaraysk/AI/Continuum/BTZContinuumSubsystem.h"
#include "BackToZaraysk/AI/Continuum/BTZGlobalContinuumSubsystem.h"
#include "BackToZaraysk/Characters/BTZGameState.h"
#include "BackToZaraysk/Core/BTZGameInstance.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSubsystem.h"
#include "BackToZaraysk/Save/BTZSaveSubsystem.h"
#include "BackToZaraysk/Rendering/BTZOutdoorAtmosphere.h"
#include "BackToZaraysk/Rendering/BTZOutdoorVisualSettings.h"
#include "BackToZaraysk/Travel/BTZTravelSpawnZone.h"
#include "BackToZaraysk/UI/BTZHUD.h"
#include "Characters/Controllers/BTZPlayerController.h"
#include "Characters/PlayerCharacter.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/SpectatorPawn.h"
#include "Kismet/GameplayStatics.h"

ABackToZarayskGameModeBase::ABackToZarayskGameModeBase()
{
	PlayerControllerClass = ABTZPlayerController::StaticClass();
	HUDClass = ABTZHUD::StaticClass();
	GameStateClass = ABTZGameState::StaticClass();
	// Явный default pawn: на dedicated listen-server и headless dedicated одинаково нужен валидный класс.
	// Блюпринт BP_ThirdPersonGameMode может переопределить в редакторе.
	DefaultPawnClass = APlayerCharacter::StaticClass();
	bUseSeamlessTravel = true;
}

void ABackToZarayskGameModeBase::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	// Blueprint GM may override GameStateClass — world clock requires ABTZGameState.
	if (!GameStateClass || !GameStateClass->IsChildOf(ABTZGameState::StaticClass()))
	{
		GameStateClass = ABTZGameState::StaticClass();
	}

	Super::InitGame(MapName, Options, ErrorMessage);
#if !UE_BUILD_SHIPPING
	if (GEngine)
	{
		const bool bDedicated = (GetNetMode() == NM_DedicatedServer);
		GEngine->AddOnScreenDebugMessage(
			-1,
			8.f,
			bDedicated ? FColor::Orange : FColor::Green,
			FString::Printf(
				TEXT("[GameMode] %s | DefaultPawn=%s"),
				bDedicated ? TEXT("Dedicated server") : TEXT("Listen / non-dedicated"),
				*GetNameSafe(DefaultPawnClass)));
	}
#endif
}

void ABackToZarayskGameModeBase::ClearMenuSpectatorState(APlayerController* PlayerController)
{
	if (!PlayerController || !PlayerController->PlayerState)
	{
		return;
	}

	PlayerController->PlayerState->SetIsSpectator(false);
	PlayerController->PlayerState->SetIsOnlyASpectator(false);

	if (PlayerController->IsInState(NAME_Spectating))
	{
		PlayerController->ChangeState(NAME_Playing);
	}
}

bool ABackToZarayskGameModeBase::TryResolvePendingTravelSpawnTransform(FTransform& OutTransform) const
{
	const UBTZGameInstance* GI = GetGameInstance<UBTZGameInstance>();
	if (!GI)
	{
		return false;
	}

	FBTZPendingTravelSpawnContext SpawnContext;
	if (!GI->GetPendingTravelSpawnContext(SpawnContext))
	{
		return false;
	}

	return ABTZTravelSpawnZone::TryResolveSpawnTransform(
		GetWorld(),
		SpawnContext.TravelSpawnZoneId,
		OutTransform);
}

void ABackToZarayskGameModeBase::ApplyTravelSpawnToPawn(APawn* Pawn) const
{
	if (!Pawn)
	{
		return;
	}

	FTransform TravelTransform;
	if (!TryResolvePendingTravelSpawnTransform(TravelTransform))
	{
		return;
	}

	Pawn->SetActorLocationAndRotation(
		TravelTransform.GetLocation(),
		TravelTransform.Rotator(),
		false,
		nullptr,
		ETeleportType::TeleportPhysics);
}

void ABackToZarayskGameModeBase::RestartPlayer(AController* NewPlayer)
{
	// Inter-map travel (LevelChanger): spawn at TravelSpawnZone, never at PlayerStart.
	// New game / continue without pending travel still use default PlayerStart via Super.
	FTransform TravelTransform;
	if (TryResolvePendingTravelSpawnTransform(TravelTransform))
	{
		RestartPlayerAtTransform(NewPlayer, TravelTransform);
		return;
	}

	Super::RestartPlayer(NewPlayer);
}

void ABackToZarayskGameModeBase::FinalizeTravelingPlayer(APlayerController* PlayerController)
{
	if (!HasAuthority() || !PlayerController)
	{
		return;
	}

	ClearMenuSpectatorState(PlayerController);

	if (APawn* ExistingPawn = PlayerController->GetPawn())
	{
		if (ExistingPawn->IsA(ASpectatorPawn::StaticClass()))
		{
			ExistingPawn->Destroy();
			PlayerController->UnPossess();
		}
	}

	if (!Cast<APlayerCharacter>(PlayerController->GetPawn()))
	{
		if (!DefaultPawnClass)
		{
			UE_LOG(LogTemp, Error, TEXT("[GameMode] FinalizeTravelingPlayer: DefaultPawnClass is null on %s"), *GetName());
			return;
		}

		UE_LOG(LogTemp, Log, TEXT("[GameMode] Restart traveler %s -> pawn %s"),
			*PlayerController->GetName(),
			*GetNameSafe(DefaultPawnClass));

		RestartPlayer(PlayerController);
	}
	else
	{
		ApplyTravelSpawnToPawn(PlayerController->GetPawn());
	}

	if (APawn* Pawn = PlayerController->GetPawn())
	{
		PlayerController->ClientRestart(Pawn);
	}
}

void ABackToZarayskGameModeBase::HandleSeamlessTravelPlayer(AController*& C)
{
	if (APlayerController* PC = Cast<APlayerController>(C))
	{
		ClearMenuSpectatorState(PC);
	}

	Super::HandleSeamlessTravelPlayer(C);

	if (APlayerController* PC = Cast<APlayerController>(C))
	{
		FinalizeTravelingPlayer(PC);
	}
}

void ABackToZarayskGameModeBase::PostLogin(APlayerController* NewPlayer)
{
	ClearMenuSpectatorState(NewPlayer);
	Super::PostLogin(NewPlayer);

	// OpenLevel (non-seamless) path: Super already called RestartPlayer (our override).
	// Re-apply in case Blueprint GM / other code moved the pawn to PlayerStart afterward.
	if (HasAuthority())
	{
		ApplyTravelSpawnToPawn(NewPlayer ? NewPlayer->GetPawn() : nullptr);
	}
}

void ABackToZarayskGameModeBase::EnsureBTZOutdoorAtmosphere()
{
	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		return;
	}

	const UBTZOutdoorVisualSettings* VisualSettings = UBTZOutdoorVisualSettings::Get();
	if (!VisualSettings || !VisualSettings->bAutoSpawnAtmosphereActor)
	{
		return;
	}

	FString MapName = World->GetMapName();
	MapName.RemoveFromStart(World->StreamingLevelsPrefix);
	for (const FString& Excluded : VisualSettings->ExcludedMapNameSubstrings)
	{
		if (!Excluded.IsEmpty() && MapName.Contains(Excluded, ESearchCase::IgnoreCase))
		{
			return;
		}
	}

	TArray<AActor*> ExistingAtmosphere;
	UGameplayStatics::GetAllActorsOfClass(World, ABTZOutdoorAtmosphere::StaticClass(), ExistingAtmosphere);
	if (ExistingAtmosphere.Num() > 0)
	{
		return;
	}

	World->SpawnActor<ABTZOutdoorAtmosphere>();
}

void ABackToZarayskGameModeBase::StartPlay()
{
	Super::StartPlay();

	EnsureBTZOutdoorAtmosphere();

	if (!HasAuthority())
	{
		return;
	}

	const UBTZGameInstance* GI = GetGameInstance<UBTZGameInstance>();
	const EBTZCampaignSessionType SessionType =
		GI ? GI->GetActiveSessionType() : EBTZCampaignSessionType::None;
	const bool bShouldRestoreCampaignFromSlots =
		GI && const_cast<UBTZGameInstance*>(GI)->ConsumePendingCampaignRestore();

	if (SessionType == EBTZCampaignSessionType::Continue && bShouldRestoreCampaignFromSlots)
	{
		if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(GetWorld()))
		{
			Continuum->AuthorityLoadContinuum(UBTZGameInstance::ContinuumSaveSlot, 0);
		}

		if (UBTZNarrativeSubsystem* Narrative = UBTZNarrativeSubsystem::Get(GetWorld()))
		{
			Narrative->AuthorityLoadNarrative(UBTZGameInstance::NarrativeSaveSlot, 0);
		}
	}
	else if (SessionType == EBTZCampaignSessionType::None)
	{
		if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(GetWorld()))
		{
			Continuum->AuthorityTryLoadDefaultSlot();

			if (Continuum->GetAgentCount() == 0)
			{
				if (UBTZGlobalContinuumSubsystem* Global = GetGameInstance()->GetSubsystem<UBTZGlobalContinuumSubsystem>())
				{
					if (Global->AuthorityBootstrapPopulationFromGraph(true))
					{
						Global->RestoreToWorldContinuum(Continuum);
					}
				}
			}
		}

		if (UBTZNarrativeSubsystem* Narrative = UBTZNarrativeSubsystem::Get(GetWorld()))
		{
			Narrative->AuthorityTryLoadDefaultSlot();
		}
	}

	if (UBTZGameInstance* MutableGI = GetGameInstance<UBTZGameInstance>())
	{
		FBTZPendingTravelSpawnContext TravelSpawnContext;
		const bool bHasInterMapTravelSpawn = MutableGI->GetPendingTravelSpawnContext(TravelSpawnContext);

		if (SessionType == EBTZCampaignSessionType::Continue && bShouldRestoreCampaignFromSlots)
		{
			if (UBTZSaveSubsystem* SaveSubsystem = UBTZSaveSubsystem::Get(MutableGI))
			{
				SaveSubsystem->AuthorityApplyPendingPlayerTransform(GetWorld());
			}
		}

		// Inter-map travel wins over Continue saved transform / PlayerStart.
		// Note: Gym/Demo use Engine GameMode BP — arrival is also handled by UBTZTravelArrivalSubsystem.
		if (bHasInterMapTravelSpawn)
		{
			for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
			{
				if (APlayerController* PC = It->Get())
				{
					ApplyTravelSpawnToPawn(PC->GetPawn());
				}
			}
			// Do not clear here if no pawns yet — arrival subsystem will retry and clear.
			bool bAnyPawn = false;
			for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
			{
				if (const APlayerController* PC = It->Get(); PC && PC->GetPawn())
				{
					bAnyPawn = true;
					break;
				}
			}
			if (bAnyPawn)
			{
				MutableGI->ClearPendingTravelSpawnContext();
			}
		}

		MutableGI->ClearSessionFlags();
	}
}
