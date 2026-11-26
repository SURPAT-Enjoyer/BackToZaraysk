// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Quest/AssetEditor/BTZQuestAssetEditorCommands.h"

#include "Styling/AppStyle.h"
#include "InputCoreTypes.h"

#define LOCTEXT_NAMESPACE "BTZQuestAssetEditorCommands"

FBTZQuestAssetEditorCommands::FBTZQuestAssetEditorCommands()
	: TCommands<FBTZQuestAssetEditorCommands>(
		TEXT("BTZQuestAssetEditor"),
		LOCTEXT("ContextDescription", "BTZ Quest Asset Editor"),
		NAME_None,
		FAppStyle::GetAppStyleSetName())
{
}

void FBTZQuestAssetEditorCommands::RegisterCommands()
{
	UI_COMMAND(RefreshValidation, "Validate", "Refresh quest validation results", EUserInterfaceActionType::Button, FInputChord(EKeys::F8));
	UI_COMMAND(RegisterInSettings, "Register in Settings", "Add this quest to Project Settings → BTZ Narrative → Quest Definition Assets", EUserInterfaceActionType::Button, FInputChord(EKeys::F7));
	UI_COMMAND(FindReferences, "Find References", "Scan dialogue assets for Start/Advance/Complete/Fail referencing this QuestId", EUserInterfaceActionType::Button, FInputChord(EKeys::F5));
}

#undef LOCTEXT_NAMESPACE
