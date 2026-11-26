#include "BackToZaraysk/Menu/BTZMenuGameMode.h"

#include "BackToZaraysk/Menu/BTZMenuPlayerController.h"
#include "GameFramework/SpectatorPawn.h"

ABTZMenuGameMode::ABTZMenuGameMode()
{
	DefaultPawnClass = ASpectatorPawn::StaticClass();
	PlayerControllerClass = ABTZMenuPlayerController::StaticClass();
	HUDClass = nullptr;
	bUseSeamlessTravel = true;
}
