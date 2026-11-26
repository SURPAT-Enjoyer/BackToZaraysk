// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Framework/Commands/Commands.h"

class FBTZDialogueAssetEditorCommands : public TCommands<FBTZDialogueAssetEditorCommands>
{
public:
	FBTZDialogueAssetEditorCommands();

	virtual void RegisterCommands() override;

	TSharedPtr<FUICommandInfo> CompileGraph;
	TSharedPtr<FUICommandInfo> RebuildFromFlat;
	TSharedPtr<FUICommandInfo> AutoLayout;
	TSharedPtr<FUICommandInfo> RefreshValidation;
	TSharedPtr<FUICommandInfo> CopyMissingLocalizationKeys;
	TSharedPtr<FUICommandInfo> AddMissingLocalizationStubs;
	TSharedPtr<FUICommandInfo> FindNext;
	TSharedPtr<FUICommandInfo> FindPrevious;
	TSharedPtr<FUICommandInfo> FocusGraphSearch;
	TSharedPtr<FUICommandInfo> StartPreview;
	TSharedPtr<FUICommandInfo> AdvancePreview;
	TSharedPtr<FUICommandInfo> AssignLocalizationKeys;
};
