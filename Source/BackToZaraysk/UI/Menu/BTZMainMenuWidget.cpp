#include "BackToZaraysk/UI/Menu/BTZMainMenuWidget.h"

#include "BackToZaraysk/Core/BTZGameInstance.h"
#include "BackToZaraysk/Menu/BTZMenuPlayerController.h"
#include "BackToZaraysk/Save/BTZSaveSubsystem.h"
#include "BackToZaraysk/UI/Menu/BTZJoinGameMenuWidget.h"
#include "BackToZaraysk/UI/Menu/BTZMenuUIBuilder.h"
#include "BackToZaraysk/UI/Menu/BTZNewGameMenuWidget.h"
#include "BackToZaraysk/UI/Menu/BTZSettingsMenuWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

UBTZMainMenuWidget::UBTZMainMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

void UBTZMainMenuWidget::NativeOnInitialized()
{
	EnsureBuilt();
	RefreshContinueButton();
	Super::NativeOnInitialized();
}

void UBTZMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	RefreshContinueButton();
}

void UBTZMainMenuWidget::RefreshContinueButton()
{
	if (!ContinueButton)
	{
		return;
	}

	const UBTZSaveSubsystem* SaveSubsystem = UBTZSaveSubsystem::Get(GetGameInstance());
	const bool bCanContinue = SaveSubsystem && SaveSubsystem->HasContinueData();
	ContinueButton->SetIsEnabled(bCanContinue);

	if (UTextBlock* Label = Cast<UTextBlock>(ContinueButton->GetContent()))
	{
		const FText ButtonText = bCanContinue
			? SaveSubsystem->GetContinueButtonLabel()
			: FText::FromString(TEXT("Продолжить"));
		Label->SetText(ButtonText);
	}
}

void UBTZMainMenuWidget::EnsureBuilt()
{
	if (bBuilt)
	{
		return;
	}

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	}

	const FBTZMenuShellBuildResult Shell = BTZMenuUIBuilder::BuildMainMenuShell(
		this,
		WidgetTree,
		FText::FromString(TEXT("Back To Zaraysk")));
	MainPanel = Shell.Panel;

	if (!Shell.ButtonBox)
	{
		return;
	}

	NewGameButton = BTZMenuUIBuilder::MakeMenuButton(WidgetTree, TEXT("NewGameButton"), FText::FromString(TEXT("Новая игра")), true, this);
	ContinueButton = BTZMenuUIBuilder::MakeMenuButton(WidgetTree, TEXT("ContinueButton"), FText::FromString(TEXT("Продолжить")), true, this);
	MultiplayerButton = BTZMenuUIBuilder::MakeMenuButton(WidgetTree, TEXT("MultiplayerButton"), FText::FromString(TEXT("Мультиплеер")), true, this);
	SettingsButton = BTZMenuUIBuilder::MakeMenuButton(WidgetTree, TEXT("SettingsButton"), FText::FromString(TEXT("Настройки")), true, this);
	QuitButton = BTZMenuUIBuilder::MakeMenuButton(WidgetTree, TEXT("QuitButton"), FText::FromString(TEXT("Выход")), true, this);

	BTZMenuUIBuilder::AddMenuButtonRow(WidgetTree, Shell.ButtonBox, NewGameButton);
	BTZMenuUIBuilder::AddMenuButtonRow(WidgetTree, Shell.ButtonBox, ContinueButton);
	BTZMenuUIBuilder::AddMenuButtonRow(WidgetTree, Shell.ButtonBox, MultiplayerButton);
	BTZMenuUIBuilder::AddMenuButtonRow(WidgetTree, Shell.ButtonBox, SettingsButton);
	BTZMenuUIBuilder::AddMenuButtonRow(WidgetTree, Shell.ButtonBox, QuitButton);

	if (NewGameButton)
	{
		NewGameButton->OnClicked.AddDynamic(this, &UBTZMainMenuWidget::HandleNewGameClicked);
	}

	if (ContinueButton)
	{
		ContinueButton->OnClicked.AddDynamic(this, &UBTZMainMenuWidget::HandleContinueClicked);
	}

	if (MultiplayerButton)
	{
		MultiplayerButton->OnClicked.AddDynamic(this, &UBTZMainMenuWidget::HandleMultiplayerClicked);
	}

	if (QuitButton)
	{
		QuitButton->OnClicked.AddDynamic(this, &UBTZMainMenuWidget::HandleQuitClicked);
	}

	if (SettingsButton)
	{
		SettingsButton->OnClicked.AddDynamic(this, &UBTZMainMenuWidget::HandleSettingsClicked);
	}

	bBuilt = true;
}

void UBTZMainMenuWidget::HandleNewGameClicked()
{
	if (NewGameMenuWidget)
	{
		return;
	}
	APlayerController* PC = GetOwningPlayer();
	if (!PC)
	{
		return;
	}

	NewGameMenuWidget = CreateWidget<UBTZNewGameMenuWidget>(PC, UBTZNewGameMenuWidget::StaticClass());
	if (!NewGameMenuWidget)
	{
		return;
	}

	NewGameMenuWidget->OnBackRequested.AddDynamic(this, &UBTZMainMenuWidget::HandleNewGameMenuClosed);
	NewGameMenuWidget->AddToViewport(1);
	NewGameMenuWidget->SetIsFocusable(true);

	if (MainPanel)
	{
		MainPanel->SetVisibility(ESlateVisibility::Collapsed);
	}

	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetWidgetToFocus(NewGameMenuWidget->TakeWidget());
	PC->SetInputMode(InputMode);
	PC->bShowMouseCursor = true;
}

void UBTZMainMenuWidget::HandleContinueClicked()
{
	if (UBTZGameInstance* GI = GetGameInstance<UBTZGameInstance>())
	{
		GI->ContinueCampaign();
	}
}

void UBTZMainMenuWidget::HandleNewGameMenuClosed()
{
	NewGameMenuWidget = nullptr;

	if (MainPanel)
	{
		MainPanel->SetVisibility(ESlateVisibility::Visible);
	}

	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeUIOnly InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetWidgetToFocus(TakeWidget());
		PC->SetInputMode(InputMode);
		PC->bShowMouseCursor = true;
	}
}

void UBTZMainMenuWidget::HandleMultiplayerClicked()
{
	if (JoinGameMenuWidget)
	{
		return;
	}

	APlayerController* PC = GetOwningPlayer();
	if (!PC)
	{
		return;
	}

	JoinGameMenuWidget = CreateWidget<UBTZJoinGameMenuWidget>(PC, UBTZJoinGameMenuWidget::StaticClass());
	if (!JoinGameMenuWidget)
	{
		return;
	}

	JoinGameMenuWidget->OnBackRequested.AddDynamic(this, &UBTZMainMenuWidget::HandleJoinGameMenuClosed);
	JoinGameMenuWidget->AddToViewport(1);
	JoinGameMenuWidget->SetIsFocusable(true);

	if (MainPanel)
	{
		MainPanel->SetVisibility(ESlateVisibility::Collapsed);
	}

	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetWidgetToFocus(JoinGameMenuWidget->TakeWidget());
	PC->SetInputMode(InputMode);
	PC->bShowMouseCursor = true;
}

void UBTZMainMenuWidget::HandleJoinGameMenuClosed()
{
	JoinGameMenuWidget = nullptr;

	if (MainPanel)
	{
		MainPanel->SetVisibility(ESlateVisibility::Visible);
	}

	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeUIOnly InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetWidgetToFocus(TakeWidget());
		PC->SetInputMode(InputMode);
		PC->bShowMouseCursor = true;
	}
}

void UBTZMainMenuWidget::HandleSettingsClicked()
{
	if (SettingsWidget)
	{
		return;
	}

	APlayerController* PC = GetOwningPlayer();
	if (!PC)
	{
		return;
	}

	SettingsWidget = CreateWidget<UBTZSettingsMenuWidget>(PC, UBTZSettingsMenuWidget::StaticClass());
	if (!SettingsWidget)
	{
		return;
	}

	SettingsWidget->OnBackRequested.AddDynamic(this, &UBTZMainMenuWidget::HandleSettingsClosed);
	SettingsWidget->AddToViewport(1);
	SettingsWidget->SetIsFocusable(true);

	if (MainPanel)
	{
		MainPanel->SetVisibility(ESlateVisibility::Collapsed);
	}

	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetWidgetToFocus(SettingsWidget->TakeWidget());
	PC->SetInputMode(InputMode);
	PC->bShowMouseCursor = true;
}

void UBTZMainMenuWidget::HandleSettingsClosed()
{
	SettingsWidget = nullptr;

	if (MainPanel)
	{
		MainPanel->SetVisibility(ESlateVisibility::Visible);
	}

	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeUIOnly InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetWidgetToFocus(TakeWidget());
		PC->SetInputMode(InputMode);
		PC->bShowMouseCursor = true;
	}
}

void UBTZMainMenuWidget::HandleQuitClicked()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
	}
}
