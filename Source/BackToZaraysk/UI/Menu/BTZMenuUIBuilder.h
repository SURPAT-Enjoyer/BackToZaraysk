#pragma once

#include "CoreMinimal.h"

class UBorder;
class UButton;
class UCanvasPanel;
class UEditableTextBox;
class UTextBlock;
class UUserWidget;
class UVerticalBox;
class UWidgetTree;

struct FBTZMenuShellBuildResult
{
	UCanvasPanel* Root = nullptr;
	UBorder* FullscreenBg = nullptr;
	UBorder* Panel = nullptr;
	UVerticalBox* ButtonBox = nullptr;
	UTextBlock* Title = nullptr;
};

class BACKTOZARAYSK_API BTZMenuUIBuilder
{
public:
	static UButton* MakeMenuButton(
		UWidgetTree* Tree,
		FName Name,
		const FText& Label,
		bool bEnabled = true,
		UUserWidget* AudioOwner = nullptr);

	static void AddMenuButtonRow(UWidgetTree* Tree, UVerticalBox* Box, UButton* Button);

	static UTextBlock* AddMenuLabel(UWidgetTree* Tree, UVerticalBox* Box, FName Name, const FText& Label);

	static UEditableTextBox* AddMenuEditableText(
		UWidgetTree* Tree,
		UVerticalBox* Box,
		FName Name,
		const FText& HintText,
		const FText& InitialText);

	static FBTZMenuShellBuildResult BuildMainMenuShell(
		UUserWidget* Owner,
		UWidgetTree* Tree,
		const FText& TitleText,
		FVector2D PanelSize = FVector2D(360.f, 420.f));
};
