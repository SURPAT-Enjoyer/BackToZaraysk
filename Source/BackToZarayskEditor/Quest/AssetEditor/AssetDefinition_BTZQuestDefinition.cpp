// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Quest/AssetEditor/AssetDefinition_BTZQuestDefinition.h"

#include "BackToZarayskEditor/Quest/AssetEditor/BTZQuestAssetEditor.h"
#include "BackToZaraysk/Narrative/Quest/BTZQuestDefinition.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(AssetDefinition_BTZQuestDefinition)

#define LOCTEXT_NAMESPACE "AssetDefinition_BTZQuestDefinition"

FText UAssetDefinition_BTZQuestDefinition::GetAssetDisplayName() const
{
	return LOCTEXT("DisplayName", "BTZ Quest");
}

FLinearColor UAssetDefinition_BTZQuestDefinition::GetAssetColor() const
{
	return FLinearColor(FColor(180, 120, 48));
}

TSoftClassPtr<UObject> UAssetDefinition_BTZQuestDefinition::GetAssetClass() const
{
	return UBTZQuestDefinition::StaticClass();
}

TConstArrayView<FAssetCategoryPath> UAssetDefinition_BTZQuestDefinition::GetAssetCategories() const
{
	static const FAssetCategoryPath Categories[] = { EAssetCategoryPaths::Misc };
	return Categories;
}

EAssetCommandResult UAssetDefinition_BTZQuestDefinition::OpenAssets(const FAssetOpenArgs& OpenArgs) const
{
	const EToolkitMode::Type Mode = OpenArgs.GetToolkitMode();

	for (UBTZQuestDefinition* Asset : OpenArgs.LoadObjects<UBTZQuestDefinition>())
	{
		const TSharedRef<FBTZQuestAssetEditor> Editor = MakeShared<FBTZQuestAssetEditor>();
		Editor->InitQuestAssetEditor(Mode, OpenArgs.ToolkitHost, Asset);
	}

	return EAssetCommandResult::Handled;
}

#undef LOCTEXT_NAMESPACE
