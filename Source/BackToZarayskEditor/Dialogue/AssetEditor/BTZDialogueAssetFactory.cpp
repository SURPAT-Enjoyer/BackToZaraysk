// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/AssetEditor/BTZDialogueAssetFactory.h"

#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"
#include "IAssetTools.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(BTZDialogueAssetFactory)

#define LOCTEXT_NAMESPACE "BTZDialogueAssetFactory"

UBTZDialogueAssetFactory::UBTZDialogueAssetFactory(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SupportedClass = UBTZDialogueAsset::StaticClass();
	bCreateNew = true;
	bEditAfterNew = true;
}

UObject* UBTZDialogueAssetFactory::FactoryCreateNew(
	UClass* InClass,
	UObject* InParent,
	const FName InName,
	const EObjectFlags Flags,
	UObject* Context,
	FFeedbackContext* Warn)
{
	check(InClass->IsChildOf(UBTZDialogueAsset::StaticClass()));
	return NewObject<UBTZDialogueAsset>(InParent, InClass, InName, Flags);
}

FText UBTZDialogueAssetFactory::GetDisplayName() const
{
	return LOCTEXT("FactoryDisplayName", "BTZ Dialogue");
}

uint32 UBTZDialogueAssetFactory::GetMenuCategories() const
{
	return EAssetTypeCategories::Misc;
}

#undef LOCTEXT_NAMESPACE
