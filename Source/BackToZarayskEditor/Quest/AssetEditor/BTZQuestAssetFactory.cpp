// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Quest/AssetEditor/BTZQuestAssetFactory.h"

#include "BackToZaraysk/Narrative/Quest/BTZQuestDefinition.h"
#include "IAssetTools.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(BTZQuestAssetFactory)

#define LOCTEXT_NAMESPACE "BTZQuestAssetFactory"

UBTZQuestAssetFactory::UBTZQuestAssetFactory(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SupportedClass = UBTZQuestDefinition::StaticClass();
	bCreateNew = true;
	bEditAfterNew = true;
}

UObject* UBTZQuestAssetFactory::FactoryCreateNew(
	UClass* InClass,
	UObject* InParent,
	const FName InName,
	const EObjectFlags Flags,
	UObject* Context,
	FFeedbackContext* Warn)
{
	check(InClass->IsChildOf(UBTZQuestDefinition::StaticClass()));
	UBTZQuestDefinition* Quest = NewObject<UBTZQuestDefinition>(InParent, InClass, InName, Flags);
	if (Quest)
	{
		Quest->QuestId.Value = InName;
		if (Quest->DisplayName.IsEmpty())
		{
			Quest->DisplayName = FText::FromName(InName);
		}
	}
	return Quest;
}

FText UBTZQuestAssetFactory::GetDisplayName() const
{
	return LOCTEXT("FactoryDisplayName", "BTZ Quest");
}

uint32 UBTZQuestAssetFactory::GetMenuCategories() const
{
	return EAssetTypeCategories::Misc;
}

#undef LOCTEXT_NAMESPACE
