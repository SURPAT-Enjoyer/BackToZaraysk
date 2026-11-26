// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UBTZDialogueAsset;
class UBTZDialogueGraph;

struct FBTZDialogueKeyAssignResult
{
	int32 LineKeysAssigned = 0;
	int32 ChoiceKeysAssigned = 0;
	int32 DialogueIdAssigned = 0;
};

namespace BTZDialogueGraphKeyGeneration
{
	FString SanitizeKeyToken(FString Token);
	FString ResolveDialogueKeyPrefix(const UBTZDialogueAsset* Asset);
	FName MakeUniqueGraphNodeId(const UBTZDialogueGraph* Graph, const FString& BaseId);
	FName ProposeLineKey(const UBTZDialogueAsset* Asset, FName NodeId, const TSet<FName>& ReservedKeys);
	FName ProposeChoiceKey(const UBTZDialogueAsset* Asset, FName ChoiceNodeId, int32 ChoiceIndex, const TSet<FName>& ReservedKeys);
	bool AssignMissingLocalizationKeys(UBTZDialogueAsset* Asset, UBTZDialogueGraph* Graph, FBTZDialogueKeyAssignResult& OutResult);
}
