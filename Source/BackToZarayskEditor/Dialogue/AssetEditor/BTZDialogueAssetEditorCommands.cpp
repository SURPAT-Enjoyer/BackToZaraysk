// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/AssetEditor/BTZDialogueAssetEditorCommands.h"

#include "Styling/AppStyle.h"

#include "InputCoreTypes.h"

#define LOCTEXT_NAMESPACE "BTZDialogueAssetEditorCommands"

FBTZDialogueAssetEditorCommands::FBTZDialogueAssetEditorCommands()
	: TCommands<FBTZDialogueAssetEditorCommands>(
		TEXT("BTZDialogueAssetEditor"),
		LOCTEXT("ContextDescription", "BTZ Dialogue Asset Editor"),
		NAME_None,
		FAppStyle::GetAppStyleSetName())
{
}

void FBTZDialogueAssetEditorCommands::RegisterCommands()
{
	UI_COMMAND(CompileGraph, "Compile", "Compile graph into runtime dialogue data", EUserInterfaceActionType::Button, FInputChord(EKeys::F7));
	UI_COMMAND(RebuildFromFlat, "Import Flat", "Rebuild graph from flat Nodes[] (legacy migration)", EUserInterfaceActionType::Button, FInputChord());
	UI_COMMAND(AutoLayout, "Auto Layout", "Arrange graph nodes left-to-right from Start nodes", EUserInterfaceActionType::Button, FInputChord(EKeys::F6));
	UI_COMMAND(RefreshValidation, "Validate", "Refresh validation results", EUserInterfaceActionType::Button, FInputChord(EKeys::F8));
	UI_COMMAND(CopyMissingLocalizationKeys, "Copy Missing Keys", "Copy missing localization keys to clipboard", EUserInterfaceActionType::Button, FInputChord());
	UI_COMMAND(AddMissingLocalizationStubs, "Add Localization Stubs", "Add missing keys to Dialogue String Table using fallback text", EUserInterfaceActionType::Button, FInputChord());
	UI_COMMAND(FindNext, "Find Next", "Go to next graph search match", EUserInterfaceActionType::Button, FInputChord(EKeys::F3));
	UI_COMMAND(FindPrevious, "Find Previous", "Go to previous graph search match", EUserInterfaceActionType::Button, FInputChord(EKeys::F3, EModifierKey::Shift));
	UI_COMMAND(FocusGraphSearch, "Focus Search", "Focus the graph search box", EUserInterfaceActionType::Button, FInputChord(EKeys::F, EModifierKey::Control));
	UI_COMMAND(StartPreview, "Start Preview", "Start dialogue preview simulation", EUserInterfaceActionType::Button, FInputChord(EKeys::F5));
	UI_COMMAND(AdvancePreview, "Advance Preview", "Advance dialogue preview line", EUserInterfaceActionType::Button, FInputChord(EKeys::SpaceBar));
	UI_COMMAND(AssignLocalizationKeys, "Assign Keys", "Auto-assign missing LineId and ChoiceTextKey values", EUserInterfaceActionType::Button, FInputChord(EKeys::F9));
}

#undef LOCTEXT_NAMESPACE
