// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphContent.h"

class UDataTable;
class UStringTable;

namespace BTZDialogueNarrativeSettingsEditorUtils
{
	FSoftObjectPath GetDialogueStringTablePath();
	FSoftObjectPath GetDialogueVODataTablePath();
	FSoftObjectPath GetDialogueGestureDataTablePath();

	bool SetDialogueStringTable(UStringTable* StringTable);
	bool SetDialogueVODataTable(UDataTable* DataTable);
	bool SetDialogueGestureDataTable(UDataTable* DataTable);

	bool SaveSettings();
}
