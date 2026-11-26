#include "BackToZaraysk/UI/Menu/BTZNewGameMenuWidget.h"

#include "BackToZaraysk/Core/BTZGameInstance.h"
#include "BackToZaraysk/Menu/BTZMenuPlayerController.h"
#include "BackToZaraysk/UI/Menu/BTZMenuUIBuilder.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Input/Events.h"

UBTZNewGameMenuWidget::UBTZNewGameMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

void UBTZNewGameMenuWidget::NativeOnInitialized()
{
	EnsureBuilt();
	Super::NativeOnInitialized();
}

FReply UBTZNewGameMenuWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		HandleBackClicked();
		return FReply::Handled();
	}

	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

void UBTZNewGameMenuWidget::EnsureBuilt()
{
	if (bBuilt)
	{
		return;
	}

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("NewGameWidgetTree"));
	}

	const FBTZMenuShellBuildResult Shell = BTZMenuUIBuilder::BuildMainMenuShell(
		this,
		WidgetTree,
		FText::FromString(TEXT("Новая игра")));

	if (!Shell.ButtonBox)
	{
		return;
	}

	TestLevelButton = BTZMenuUIBuilder::MakeMenuButton(
		WidgetTree,
		TEXT("TestLevelButton"),
		FText::FromString(TEXT("Тестовый уровень")),
		true,
		this);
	DemoLevelButton = BTZMenuUIBuilder::MakeMenuButton(
		WidgetTree,
		TEXT("DemoLevelButton"),
		FText::FromString(TEXT("Демо-уровень")),
		true,
		this);
	BackButton = BTZMenuUIBuilder::MakeMenuButton(
		WidgetTree,
		TEXT("BackButton"),
		FText::FromString(TEXT("Назад")),
		true,
		this);

	BTZMenuUIBuilder::AddMenuButtonRow(WidgetTree, Shell.ButtonBox, TestLevelButton);
	BTZMenuUIBuilder::AddMenuButtonRow(WidgetTree, Shell.ButtonBox, DemoLevelButton);
	BTZMenuUIBuilder::AddMenuButtonRow(WidgetTree, Shell.ButtonBox, BackButton);

	if (TestLevelButton)
	{
		TestLevelButton->OnClicked.AddDynamic(this, &UBTZNewGameMenuWidget::HandleTestLevelClicked);
	}

	if (DemoLevelButton)
	{
		DemoLevelButton->OnClicked.AddDynamic(this, &UBTZNewGameMenuWidget::HandleDemoLevelClicked);
	}

	if (BackButton)
	{
		BackButton->OnClicked.AddDynamic(this, &UBTZNewGameMenuWidget::HandleBackClicked);
	}

	bBuilt = true;
}

void UBTZNewGameMenuWidget::HandleTestLevelClicked()
{
	if (ABTZMenuPlayerController* MenuPC = Cast<ABTZMenuPlayerController>(GetOwningPlayer()))
	{
		MenuPC->RequestStartTestLevel();
		return;
	}

	if (UBTZGameInstance* GI = GetGameInstance<UBTZGameInstance>())
	{
		GI->StartTestLevel();
	}
}

void UBTZNewGameMenuWidget::HandleDemoLevelClicked()
{
	if (ABTZMenuPlayerController* MenuPC = Cast<ABTZMenuPlayerController>(GetOwningPlayer()))
	{
		MenuPC->RequestStartDemoLevel();
		return;
	}

	if (UBTZGameInstance* GI = GetGameInstance<UBTZGameInstance>())
	{
		GI->StartDemoLevel();
	}
}

void UBTZNewGameMenuWidget::HandleBackClicked()
{
	RemoveFromParent();
	OnBackRequested.Broadcast();
}
