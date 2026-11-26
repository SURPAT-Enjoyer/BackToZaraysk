// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AssetTypeActions_Base.h"

class UBTZDialogueAsset;

class FBTZDialogueAssetTypeActions : public FAssetTypeActions_Base
{
public:
	explicit FBTZDialogueAssetTypeActions(uint32 InAssetCategory);

	virtual FText GetName() const override;
	virtual FColor GetTypeColor() const override;
	virtual UClass* GetSupportedClass() const override;
	virtual uint32 GetCategories() override;
	virtual void OpenAssetEditor(const TArray<UObject*>& InObjects, TSharedPtr<class IToolkitHost> EditWithinLevelEditor) override;
	virtual const TArray<FText>& GetSubMenus() const override;

private:
	uint32 AssetCategory = 0;
};
