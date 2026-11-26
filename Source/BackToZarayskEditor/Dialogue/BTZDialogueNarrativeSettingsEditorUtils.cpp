// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/BTZDialogueNarrativeSettingsEditorUtils.h"

#include "BackToZaraysk/Narrative/BTZNarrativeSettings.h"

#include "Engine/DataTable.h"
#include "Internationalization/StringTable.h"

FSoftObjectPath BTZDialogueNarrativeSettingsEditorUtils::GetDialogueStringTablePath()
{
	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	return Settings ? Settings->DialogueStringTable.ToSoftObjectPath() : FSoftObjectPath();
}

FSoftObjectPath BTZDialogueNarrativeSettingsEditorUtils::GetDialogueVODataTablePath()
{
	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	return Settings ? Settings->DialogueVODataTable : FSoftObjectPath();
}

FSoftObjectPath BTZDialogueNarrativeSettingsEditorUtils::GetDialogueGestureDataTablePath()
{
	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	return Settings ? Settings->DialogueGestureDataTable : FSoftObjectPath();
}

bool BTZDialogueNarrativeSettingsEditorUtils::SaveSettings()
{
	UBTZNarrativeSettings* Settings = GetMutableDefault<UBTZNarrativeSettings>();
	if (!Settings)
	{
		return false;
	}

	Settings->SaveConfig();
	Settings->TryUpdateDefaultConfigFile();
	return true;
}

bool BTZDialogueNarrativeSettingsEditorUtils::SetDialogueStringTable(UStringTable* StringTable)
{
	UBTZNarrativeSettings* Settings = GetMutableDefault<UBTZNarrativeSettings>();
	if (!Settings)
	{
		return false;
	}

	Settings->Modify();
	Settings->DialogueStringTable = StringTable;
	return SaveSettings();
}

bool BTZDialogueNarrativeSettingsEditorUtils::SetDialogueVODataTable(UDataTable* DataTable)
{
	UBTZNarrativeSettings* Settings = GetMutableDefault<UBTZNarrativeSettings>();
	if (!Settings)
	{
		return false;
	}

	Settings->Modify();
	Settings->DialogueVODataTable = DataTable;
	return SaveSettings();
}

bool BTZDialogueNarrativeSettingsEditorUtils::SetDialogueGestureDataTable(UDataTable* DataTable)
{
	UBTZNarrativeSettings* Settings = GetMutableDefault<UBTZNarrativeSettings>();
	if (!Settings)
	{
		return false;
	}

	Settings->Modify();
	Settings->DialogueGestureDataTable = DataTable;
	return SaveSettings();
}
