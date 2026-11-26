#include "BackToZaraysk/UI/Menu/BTZJoinGameMenuWidget.h"

#include "BackToZaraysk/Core/BTZGameInstance.h"
#include "BackToZaraysk/UI/Menu/BTZMenuUIBuilder.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Input/Events.h"

UBTZJoinGameMenuWidget::UBTZJoinGameMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

void UBTZJoinGameMenuWidget::NativeOnInitialized()
{
	EnsureBuilt();
	Super::NativeOnInitialized();
}

FReply UBTZJoinGameMenuWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		HandleBackClicked();
		return FReply::Handled();
	}

	if (InKeyEvent.GetKey() == EKeys::Enter)
	{
		HandleConnectClicked();
		return FReply::Handled();
	}

	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

void UBTZJoinGameMenuWidget::EnsureBuilt()
{
	if (bBuilt)
	{
		return;
	}

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("JoinGameWidgetTree"));
	}

	const FBTZMenuShellBuildResult Shell = BTZMenuUIBuilder::BuildMainMenuShell(
		this,
		WidgetTree,
		FText::FromString(TEXT("Мультиплеер")),
		FVector2D(440.f, 560.f));

	if (!Shell.ButtonBox)
	{
		return;
	}

	if (UTextBlock* Warning = BTZMenuUIBuilder::AddMenuLabel(
		WidgetTree,
		Shell.ButtonBox,
		TEXT("JoinCampaignWarning"),
		FText::FromString(
			TEXT("Вы войдёте в мир хоста.\n"
				 "Сюжет, квесты и состояние локации — у хоста.\n"
				 "Ваш локальный прогресс в этой сессии не используется."))))
	{
		Warning->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.82f, 0.55f, 1.f)));
	}

	BTZMenuUIBuilder::AddMenuLabel(
		WidgetTree,
		Shell.ButtonBox,
		TEXT("JoinHint"),
		FText::FromString(TEXT("IP сервера (для Radmin — IP из Radmin VPN)")));

	FString InitialAddress;
	if (const UBTZGameInstance* GI = GetGameInstance<UBTZGameInstance>())
	{
		InitialAddress = GI->GetLastJoinAddress();
		if (InitialAddress.IsEmpty())
		{
			InitialAddress = FString::Printf(TEXT("127.0.0.1:%d"), GI->ListenPort);
		}
	}
	else
	{
		InitialAddress = TEXT("127.0.0.1:7777");
	}

	AddressTextBox = BTZMenuUIBuilder::AddMenuEditableText(
		WidgetTree,
		Shell.ButtonBox,
		TEXT("JoinAddressBox"),
		FText::FromString(TEXT("192.168.0.1:7777")),
		FText::FromString(InitialAddress));

	StatusText = BTZMenuUIBuilder::AddMenuLabel(
		WidgetTree,
		Shell.ButtonBox,
		TEXT("JoinStatus"),
		FText::GetEmpty());

	ConnectButton = BTZMenuUIBuilder::MakeMenuButton(
		WidgetTree,
		TEXT("ConnectButton"),
		FText::FromString(TEXT("Подключиться")),
		true,
		this);
	BackButton = BTZMenuUIBuilder::MakeMenuButton(
		WidgetTree,
		TEXT("BackButton"),
		FText::FromString(TEXT("Назад")),
		true,
		this);

	BTZMenuUIBuilder::AddMenuButtonRow(WidgetTree, Shell.ButtonBox, ConnectButton);
	BTZMenuUIBuilder::AddMenuButtonRow(WidgetTree, Shell.ButtonBox, BackButton);

	if (ConnectButton)
	{
		ConnectButton->OnClicked.AddDynamic(this, &UBTZJoinGameMenuWidget::HandleConnectClicked);
	}

	if (BackButton)
	{
		BackButton->OnClicked.AddDynamic(this, &UBTZJoinGameMenuWidget::HandleBackClicked);
	}

	bBuilt = true;
}

void UBTZJoinGameMenuWidget::HandleConnectClicked()
{
	UBTZGameInstance* GI = GetGameInstance<UBTZGameInstance>();
	if (!GI || !AddressTextBox)
	{
		return;
	}

	const FString Address = AddressTextBox->GetText().ToString();
	if (Address.TrimStartAndEnd().IsEmpty())
	{
		if (StatusText)
		{
			StatusText->SetText(FText::FromString(TEXT("Введите IP и порт")));
			StatusText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.45f, 0.35f, 1.f)));
		}
		return;
	}

	if (StatusText)
	{
		StatusText->SetText(FText::FromString(TEXT("Подключение…")));
		StatusText->SetColorAndOpacity(FSlateColor(FLinearColor(0.75f, 0.85f, 1.f, 1.f)));
	}

	if (ConnectButton)
	{
		ConnectButton->SetIsEnabled(false);
	}

	GI->JoinServerByAddress(Address);
}

void UBTZJoinGameMenuWidget::HandleBackClicked()
{
	RemoveFromParent();
	OnBackRequested.Broadcast();
}
