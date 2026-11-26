// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Framework/Commands/Commands.h"

class FBTZQuestAssetEditorCommands : public TCommands<FBTZQuestAssetEditorCommands>
{
public:
	FBTZQuestAssetEditorCommands();

	virtual void RegisterCommands() override;

	TSharedPtr<FUICommandInfo> RefreshValidation;
	TSharedPtr<FUICommandInfo> RegisterInSettings;
	TSharedPtr<FUICommandInfo> FindReferences;
};
