#include "BackToZaraysk/Menu/BTZMenuUISubsystem.h"

#include "BackToZaraysk/UI/Menu/BTZMainMenuWidget.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

bool UBTZMenuUISubsystem::ShouldShowMenuInWorld(const UWorld& InWorld)
{
	if (!InWorld.IsGameWorld())
	{
		return false;
	}

	const FString MapName = InWorld.GetMapName();
	if (!MapName.Contains(TEXT("MainMenu")))
	{
		return false;
	}

	if (InWorld.GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}

	return InWorld.GetFirstLocalPlayerFromController() != nullptr;
}

void UBTZMenuUISubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (!ShouldShowMenuInWorld(InWorld))
	{
		return;
	}

	FTimerHandle ShowTimer;
	InWorld.GetTimerManager().SetTimer(
		ShowTimer,
		this,
		&UBTZMenuUISubsystem::ShowMainMenuDeferred,
		0.1f,
		false);
}

void UBTZMenuUISubsystem::ShowMainMenuDeferred()
{
	if (UWorld* World = GetWorld())
	{
		ShowMainMenu(*World);
	}
}

void UBTZMenuUISubsystem::ShowMainMenu(UWorld& InWorld)
{
	if (bMenuShown || !ShouldShowMenuInWorld(InWorld))
	{
		return;
	}

	ULocalPlayer* LocalPlayer = InWorld.GetFirstLocalPlayerFromController();
	if (!LocalPlayer)
	{
		return;
	}

	APlayerController* PlayerController = LocalPlayer->PlayerController;
	if (!PlayerController || !PlayerController->IsLocalPlayerController())
	{
		return;
	}

	UBTZMainMenuWidget* MenuWidget = CreateWidget<UBTZMainMenuWidget>(PlayerController, UBTZMainMenuWidget::StaticClass());
	if (!MenuWidget)
	{
		return;
	}

	bMenuShown = true;
	MenuWidget->SetIsFocusable(true);
	MenuWidget->AddToViewport(0);

	if (APlayerController* PC = LocalPlayer->PlayerController)
	{
		PC->bShowMouseCursor = true;
		PC->bEnableClickEvents = true;
		PC->bEnableMouseOverEvents = true;

		FInputModeUIOnly InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetWidgetToFocus(MenuWidget->TakeWidget());
		PC->SetInputMode(InputMode);
		PC->SetShowMouseCursor(true);
	}
}
