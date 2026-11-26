// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/AssetEditor/AssetDefinition_BTZDialogueAsset.h"

#include "BackToZarayskEditor/Dialogue/AssetEditor/BTZDialogueAssetEditor.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(AssetDefinition_BTZDialogueAsset)

#define LOCTEXT_NAMESPACE "AssetDefinition_BTZDialogueAsset"

FText UAssetDefinition_BTZDialogueAsset::GetAssetDisplayName() const
{
	return LOCTEXT("DisplayName", "BTZ Dialogue");
}

FLinearColor UAssetDefinition_BTZDialogueAsset::GetAssetColor() const
{
	return FLinearColor(FColor(72, 140, 72));
}

TSoftClassPtr<UObject> UAssetDefinition_BTZDialogueAsset::GetAssetClass() const
{
	return UBTZDialogueAsset::StaticClass();
}

TConstArrayView<FAssetCategoryPath> UAssetDefinition_BTZDialogueAsset::GetAssetCategories() const
{
	static const FAssetCategoryPath Categories[] = { EAssetCategoryPaths::Misc };
	return Categories;
}

EAssetCommandResult UAssetDefinition_BTZDialogueAsset::OpenAssets(const FAssetOpenArgs& OpenArgs) const
{
	const EToolkitMode::Type Mode = OpenArgs.GetToolkitMode();

	for (UBTZDialogueAsset* Asset : OpenArgs.LoadObjects<UBTZDialogueAsset>())
	{
		const TSharedRef<FBTZDialogueAssetEditor> Editor = MakeShared<FBTZDialogueAssetEditor>();
		Editor->InitDialogueAssetEditor(Mode, OpenArgs.ToolkitHost, Asset);
	}

	return EAssetCommandResult::Handled;
}

#undef LOCTEXT_NAMESPACE
