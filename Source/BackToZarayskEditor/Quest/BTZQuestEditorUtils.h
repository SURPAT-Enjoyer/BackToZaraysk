// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BackToZarayskEditor/Quest/BTZQuestValidator.h"

class UBTZQuestDefinition;

struct FBTZQuestReferenceHit
{
	FSoftObjectPath AssetPath;
	FString Context;
};

namespace BTZQuestEditorUtils
{
	bool IsQuestRegisteredInSettings(const UBTZQuestDefinition* Quest);
	bool RegisterQuestInSettings(UBTZQuestDefinition* Quest, FString* OutError = nullptr);
	bool CanSaveQuestAsset(const UBTZQuestDefinition* Quest, FBTZQuestValidationResult& OutResult);
	void ShowValidationFeedback(const FText& Title, const FBTZQuestValidationResult& Result);
	void CollectDialogueReferences(const UBTZQuestDefinition* Quest, TArray<FBTZQuestReferenceHit>& OutHits);
}
