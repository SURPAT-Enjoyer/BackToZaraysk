#include "BackToZaraysk/UI/Menu/BTZPauseMenuWidget.h"

#include "BackToZaraysk/Core/BTZGameInstance.h"
#include "BackToZaraysk/Save/BTZSaveSubsystem.h"
#include "BackToZaraysk/UI/Menu/BTZMenuUIBuilder.h"
#include "BackToZaraysk/UI/Menu/BTZSettingsMenuWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Kismet/KismetSystemLibrary.h"

UBTZPauseMenuWidget::UBTZPauseMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

void UBTZPauseMenuWidget::NativeOnInitialized()
{
	EnsureBuilt();
	Super::NativeOnInitialized();
}

void UBTZPauseMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	RefreshNetworkSection();
}

void UBTZPauseMenuWidget::EnsureBuilt()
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
		FText::FromString(TEXT("Пауза")),
		FVector2D(440.f, 660.f));
	MainPanel = Shell.Panel;

	if (!Shell.ButtonBox)
	{
		return;
	}

	ResumeButton = BTZMenuUIBuilder::MakeMenuButton(WidgetTree, TEXT("ResumeButton"), FText::FromString(TEXT("Продолжить")), true, this);
	SaveButton = BTZMenuUIBuilder::MakeMenuButton(WidgetTree, TEXT("SaveButton"), FText::FromString(TEXT("Сохранить")), true, this);
	OpenNetworkButton = BTZMenuUIBuilder::MakeMenuButton(
		WidgetTree,
		TEXT("OpenNetworkButton"),
		FText::FromString(TEXT("Открыть для сети")),
		true,
		this);
	CopyAddressButton = BTZMenuUIBuilder::MakeMenuButton(
		WidgetTree,
		TEXT("CopyAddressButton"),
		FText::FromString(TEXT("Скопировать адрес")),
		true,
		this);
	MainMenuButton = BTZMenuUIBuilder::MakeMenuButton(
		WidgetTree,
		TEXT("MainMenuButton"),
		FText::FromString(TEXT("В главное меню")),
		true,
		this);
	SettingsButton = BTZMenuUIBuilder::MakeMenuButton(WidgetTree, TEXT("SettingsButton"), FText::FromString(TEXT("Настройки")), true, this);
	QuitButton = BTZMenuUIBuilder::MakeMenuButton(WidgetTree, TEXT("QuitButton"), FText::FromString(TEXT("Выход")), true, this);

	BTZMenuUIBuilder::AddMenuButtonRow(WidgetTree, Shell.ButtonBox, ResumeButton);
	BTZMenuUIBuilder::AddMenuButtonRow(WidgetTree, Shell.ButtonBox, SaveButton);
	BTZMenuUIBuilder::AddMenuButtonRow(WidgetTree, Shell.ButtonBox, OpenNetworkButton);
	NetworkStatusText = BTZMenuUIBuilder::AddMenuLabel(
		WidgetTree,
		Shell.ButtonBox,
		TEXT("NetworkStatus"),
		FText::GetEmpty());
	BTZMenuUIBuilder::AddMenuButtonRow(WidgetTree, Shell.ButtonBox, CopyAddressButton);
	BTZMenuUIBuilder::AddMenuButtonRow(WidgetTree, Shell.ButtonBox, MainMenuButton);
	BTZMenuUIBuilder::AddMenuButtonRow(WidgetTree, Shell.ButtonBox, SettingsButton);
	BTZMenuUIBuilder::AddMenuButtonRow(WidgetTree, Shell.ButtonBox, QuitButton);

	if (ResumeButton)
	{
		ResumeButton->OnClicked.AddDynamic(this, &UBTZPauseMenuWidget::HandleResumeClicked);
	}

	if (SaveButton)
	{
		SaveButton->OnClicked.AddDynamic(this, &UBTZPauseMenuWidget::HandleSaveClicked);
	}

	if (OpenNetworkButton)
	{
		OpenNetworkButton->OnClicked.AddDynamic(this, &UBTZPauseMenuWidget::HandleOpenNetworkClicked);
	}

	if (CopyAddressButton)
	{
		CopyAddressButton->OnClicked.AddDynamic(this, &UBTZPauseMenuWidget::HandleCopyAddressClicked);
	}

	if (MainMenuButton)
	{
		MainMenuButton->OnClicked.AddDynamic(this, &UBTZPauseMenuWidget::HandleMainMenuClicked);
	}

	if (SettingsButton)
	{
		SettingsButton->OnClicked.AddDynamic(this, &UBTZPauseMenuWidget::HandleSettingsClicked);
	}

	if (QuitButton)
	{
		QuitButton->OnClicked.AddDynamic(this, &UBTZPauseMenuWidget::HandleQuitClicked);
	}

	bBuilt = true;
}

void UBTZPauseMenuWidget::RefreshNetworkSection()
{
	UBTZGameInstance* GI = GetGameInstance<UBTZGameInstance>();
	const bool bClient = GI && GI->IsNetworkClient();
	const bool bHosting = GI && GI->IsListenServerHost();
	const bool bCanSave = GI && GI->CanPersistCampaignProgress();

	if (SaveButton)
	{
		SaveButton->SetVisibility(bCanSave ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}

	if (OpenNetworkButton)
	{
		OpenNetworkButton->SetVisibility(bClient ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
		if (bHosting)
		{
			if (UTextBlock* Label = Cast<UTextBlock>(OpenNetworkButton->GetContent()))
			{
				Label->SetText(FText::FromString(TEXT("Сессия открыта")));
			}
			OpenNetworkButton->SetIsEnabled(false);
		}
		else if (!bClient)
		{
			if (UTextBlock* Label = Cast<UTextBlock>(OpenNetworkButton->GetContent()))
			{
				Label->SetText(FText::FromString(TEXT("Открыть для сети")));
			}
			OpenNetworkButton->SetIsEnabled(true);
		}
	}

	if (CopyAddressButton)
	{
		CopyAddressButton->SetVisibility(bHosting ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}

	if (NetworkStatusText)
	{
		if (bHosting && GI)
		{
			const TArray<FString> Addresses = GI->GetAdvertisedConnectAddresses();
			FString Body = TEXT("Мир хоста (кампания сохраняется у вас):\n");
			for (const FString& Addr : Addresses)
			{
				Body += Addr;
				Body += TEXT("\n");
			}
			Body += TEXT("(Radmin — IP из Radmin VPN)");
			NetworkStatusText->SetText(FText::FromString(Body));
			NetworkStatusText->SetVisibility(ESlateVisibility::Visible);
		}
		else if (bClient)
		{
			NetworkStatusText->SetText(FText::FromString(
				TEXT("Гость в мире хоста.\n"
					 "Сюжет и квесты — у хоста.\n"
					 "Ваш локальный сейв не меняется.")));
			NetworkStatusText->SetVisibility(ESlateVisibility::Visible);
		}
		else
		{
			const FString StatusText = GIsEditor
				? TEXT("Одиночная игра. «Открыть для сети» перезагрузит уровень.")
				: TEXT("Сессия закрыта. «Открыть для сети» перезагрузит уровень.");
			NetworkStatusText->SetText(FText::FromString(StatusText));
			NetworkStatusText->SetVisibility(ESlateVisibility::Visible);
		}
	}

	if (MainMenuButton)
	{
		if (UTextBlock* Label = Cast<UTextBlock>(MainMenuButton->GetContent()))
		{
			Label->SetText(FText::FromString(bClient ? TEXT("Отключиться") : TEXT("В главное меню")));
		}
	}
}

void UBTZPauseMenuWidget::CloseSettingsIfOpen()
{
	if (!SettingsWidget)
	{
		return;
	}

	SettingsWidget->OnBackRequested.RemoveDynamic(this, &UBTZPauseMenuWidget::HandleSettingsClosed);
	SettingsWidget->RemoveFromParent();
	SettingsWidget = nullptr;

	if (MainPanel)
	{
		MainPanel->SetVisibility(ESlateVisibility::Visible);
	}
}

void UBTZPauseMenuWidget::HandleResumeClicked()
{
	OnResumeRequested.Broadcast();
}

void UBTZPauseMenuWidget::HandleSaveClicked()
{
	UBTZGameInstance* GI = GetGameInstance<UBTZGameInstance>();
	if (!GI || !GI->CanPersistCampaignProgress())
	{
		return;
	}

	if (UBTZSaveSubsystem* SaveSubsystem = UBTZSaveSubsystem::Get(GI))
	{
		const bool bSaved = SaveSubsystem->SaveCampaign(GetWorld());
		if (NetworkStatusText)
		{
			NetworkStatusText->SetText(FText::FromString(
				bSaved ? TEXT("Игра сохранена.") : TEXT("Не удалось сохранить игру.")));
			NetworkStatusText->SetVisibility(ESlateVisibility::Visible);
		}
	}
}

void UBTZPauseMenuWidget::HandleOpenNetworkClicked()
{
	UBTZGameInstance* GI = GetGameInstance<UBTZGameInstance>();
	if (!GI || GI->IsNetworkClient())
	{
		return;
	}

	if (GI->IsListenServerHost())
	{
		RefreshNetworkSection();
		return;
	}

	if (NetworkStatusText)
	{
		NetworkStatusText->SetText(FText::FromString(TEXT("Открываем сессию… уровень перезагрузится")));
	}

	GI->HostCurrentMapAsListenServer();
}

void UBTZPauseMenuWidget::HandleCopyAddressClicked()
{
	UBTZGameInstance* GI = GetGameInstance<UBTZGameInstance>();
	if (!GI)
	{
		return;
	}

	const FString Address = GI->GetAdvertisedConnectAddress();
	FPlatformApplicationMisc::ClipboardCopy(*Address);

	if (NetworkStatusText)
	{
		NetworkStatusText->SetText(FText::FromString(FString::Printf(TEXT("Скопировано: %s"), *Address)));
	}
}

void UBTZPauseMenuWidget::HandleMainMenuClicked()
{
	if (UBTZGameInstance* GI = GetGameInstance<UBTZGameInstance>())
	{
		GI->ReturnToMainMenu();
	}
}

void UBTZPauseMenuWidget::HandleSettingsClicked()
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

	SettingsWidget->OnBackRequested.AddDynamic(this, &UBTZPauseMenuWidget::HandleSettingsClosed);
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

void UBTZPauseMenuWidget::HandleSettingsClosed()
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

void UBTZPauseMenuWidget::HandleQuitClicked()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
	}
}

FReply UBTZPauseMenuWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		if (SettingsWidget)
		{
			return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
		}

		HandleResumeClicked();
		return FReply::Handled();
	}

	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}
