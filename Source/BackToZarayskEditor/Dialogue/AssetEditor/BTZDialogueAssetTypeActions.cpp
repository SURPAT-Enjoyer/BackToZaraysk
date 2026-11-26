// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/AssetEditor/BTZDialogueAssetTypeActions.h"

#include "BackToZarayskEditor/Dialogue/AssetEditor/BTZDialogueAssetEditor.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"

#define LOCTEXT_NAMESPACE "BTZDialogueAssetTypeActions"

FBTZDialogueAssetTypeActions::FBTZDialogueAssetTypeActions(const uint32 InAssetCategory)
	: AssetCategory(InAssetCategory)
{
}

FText FBTZDialogueAssetTypeActions::GetName() const
{
	return LOCTEXT("AssetName", "BTZ Dialogue");
}

FColor FBTZDialogueAssetTypeActions::GetTypeColor() const
{
	return FColor(72, 140, 72);
}

UClass* FBTZDialogueAssetTypeActions::GetSupportedClass() const
{
	return UBTZDialogueAsset::StaticClass();
}

uint32 FBTZDialogueAssetTypeActions::GetCategories()
{
	return AssetCategory;
}

void FBTZDialogueAssetTypeActions::OpenAssetEditor(
	const TArray<UObject*>& InObjects,
	TSharedPtr<IToolkitHost> EditWithinLevelEditor)
{
	const EToolkitMode::Type Mode = EditWithinLevelEditor.IsValid() ? EToolkitMode::WorldCentric : EToolkitMode::Standalone;

	for (UObject* Object : InObjects)
	{
		if (UBTZDialogueAsset* Asset = Cast<UBTZDialogueAsset>(Object))
		{
			const TSharedRef<FBTZDialogueAssetEditor> Editor = MakeShared<FBTZDialogueAssetEditor>();
			Editor->InitDialogueAssetEditor(Mode, EditWithinLevelEditor, Asset);
		}
	}
}

const TArray<FText>& FBTZDialogueAssetTypeActions::GetSubMenus() const
{
	static const TArray<FText> SubMenus = {
		LOCTEXT("BTZNarrativeSubMenu", "BTZ Narrative")
	};
	return SubMenus;
}

#undef LOCTEXT_NAMESPACE
