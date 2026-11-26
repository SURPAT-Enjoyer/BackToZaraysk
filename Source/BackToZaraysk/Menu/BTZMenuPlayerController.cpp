#include "BackToZaraysk/Menu/BTZMenuPlayerController.h"

#include "BackToZaraysk/Core/BTZGameInstance.h"
#include "Kismet/GameplayStatics.h"

namespace BTZMenuPaths
{
	static const TCHAR* DefaultGymMap = TEXT("/Game/BackToZaraysk/Maps/Gym/Gym_Default");
	static const TCHAR* DefaultDemoMap = TEXT("/Game/BackToZaraysk/Maps/Demo/L_Demo");
}

ABTZMenuPlayerController::ABTZMenuPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
}

namespace
{
	bool IsMainMenuMap(const UWorld* World)
	{
		return World && World->GetMapName().Contains(TEXT("MainMenu"));
	}
}

void ABTZMenuPlayerController::ReceivedPlayer()
{
	Super::ReceivedPlayer();

	if (!IsLocalPlayerController())
	{
		return;
	}

	if (!IsMainMenuMap(GetWorld()))
	{
		return;
	}

	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	SetShowMouseCursor(true);
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
}

void ABTZMenuPlayerController::RequestStartNewGame()
{
	RequestStartTestLevel();
}

void ABTZMenuPlayerController::RequestStartTestLevel()
{
	UE_LOG(LogTemp, Log, TEXT("[BTZMenu] RequestStartTestLevel PC=%s Local=%d Auth=%d NetMode=%d"),
		*GetName(),
		IsLocalPlayerController() ? 1 : 0,
		HasAuthority() ? 1 : 0,
		GetWorld() ? static_cast<int32>(GetWorld()->GetNetMode()) : -1);

	if (!IsLocalPlayerController())
	{
		return;
	}

	if (GetWorld() && GetWorld()->GetNetMode() == NM_Client)
	{
		Server_RequestStartTestLevel();
		return;
	}

	AuthorityTravelToTestLevel();
}

void ABTZMenuPlayerController::RequestStartDemoLevel()
{
	UE_LOG(LogTemp, Log, TEXT("[BTZMenu] RequestStartDemoLevel PC=%s Local=%d Auth=%d NetMode=%d"),
		*GetName(),
		IsLocalPlayerController() ? 1 : 0,
		HasAuthority() ? 1 : 0,
		GetWorld() ? static_cast<int32>(GetWorld()->GetNetMode()) : -1);

	if (!IsLocalPlayerController())
	{
		return;
	}

	if (GetWorld() && GetWorld()->GetNetMode() == NM_Client)
	{
		Server_RequestStartDemoLevel();
		return;
	}

	AuthorityTravelToDemoLevel();
}

void ABTZMenuPlayerController::RequestContinueCampaign()
{
	if (!IsLocalPlayerController())
	{
		return;
	}

	if (GetWorld() && GetWorld()->GetNetMode() == NM_Client)
	{
		Server_RequestContinueCampaign();
		return;
	}

	AuthorityTravelToContinueCampaign();
}

void ABTZMenuPlayerController::Server_RequestStartNewGame_Implementation()
{
	AuthorityTravelToTestLevel();
}

void ABTZMenuPlayerController::Server_RequestStartTestLevel_Implementation()
{
	AuthorityTravelToTestLevel();
}

void ABTZMenuPlayerController::Server_RequestStartDemoLevel_Implementation()
{
	AuthorityTravelToDemoLevel();
}

void ABTZMenuPlayerController::Server_RequestContinueCampaign_Implementation()
{
	AuthorityTravelToContinueCampaign();
}

void ABTZMenuPlayerController::AuthorityTravelToNewGame()
{
	AuthorityTravelToTestLevel();
}

void ABTZMenuPlayerController::AuthorityTravelToTestLevel()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		UE_LOG(LogTemp, Error, TEXT("[BTZMenu] AuthorityTravelToTestLevel: no world"));
		return;
	}

	const ENetMode NetMode = World->GetNetMode();
	if (NetMode == NM_Client)
	{
		UE_LOG(LogTemp, Warning, TEXT("[BTZMenu] AuthorityTravelToTestLevel called on client world"));
		return;
	}

	if (UBTZGameInstance* GI = Cast<UBTZGameInstance>(World->GetGameInstance()))
	{
		GI->AuthorityStartTestLevelOnWorld(*World);
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("[BTZMenu] BTZGameInstance not found, using default gym map"));
	if (NetMode == NM_Standalone)
	{
		if (!GIsEditor)
		{
			UGameplayStatics::OpenLevel(this, FName(TEXT("Gym_Default")), true, TEXT("listen"));
		}
		else
		{
			UGameplayStatics::OpenLevel(this, FName(TEXT("Gym_Default")), true);
		}
		return;
	}

	FString TravelURL = BTZMenuPaths::DefaultGymMap;
	if (!TravelURL.Contains(TEXT("?")))
	{
		TravelURL += TEXT("?listen");
	}
	World->ServerTravel(TravelURL, /*bAbsolute*/ true);
}

void ABTZMenuPlayerController::AuthorityTravelToDemoLevel()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		UE_LOG(LogTemp, Error, TEXT("[BTZMenu] AuthorityTravelToDemoLevel: no world"));
		return;
	}

	const ENetMode NetMode = World->GetNetMode();
	if (NetMode == NM_Client)
	{
		UE_LOG(LogTemp, Warning, TEXT("[BTZMenu] AuthorityTravelToDemoLevel called on client world"));
		return;
	}

	if (UBTZGameInstance* GI = Cast<UBTZGameInstance>(World->GetGameInstance()))
	{
		GI->AuthorityStartDemoLevelOnWorld(*World);
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("[BTZMenu] BTZGameInstance not found, using default demo map"));
	if (NetMode == NM_Standalone)
	{
		if (!GIsEditor)
		{
			UGameplayStatics::OpenLevel(this, FName(TEXT("L_Demo")), true, TEXT("listen"));
		}
		else
		{
			UGameplayStatics::OpenLevel(this, FName(TEXT("L_Demo")), true);
		}
		return;
	}

	FString TravelURL = BTZMenuPaths::DefaultDemoMap;
	if (!TravelURL.Contains(TEXT("?")))
	{
		TravelURL += TEXT("?listen");
	}
	World->ServerTravel(TravelURL, /*bAbsolute*/ true);
}

void ABTZMenuPlayerController::AuthorityTravelToContinueCampaign()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (UBTZGameInstance* GI = Cast<UBTZGameInstance>(World->GetGameInstance()))
	{
		GI->AuthorityContinueCampaignOnWorld(*World);
	}
}
