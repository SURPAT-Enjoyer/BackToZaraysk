// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "EdGraph/EdGraph.h"
#include "BTZDialogueGraph.generated.h"

UCLASS()
class BACKTOZARAYSKEDITOR_API UBTZDialogueGraph : public UEdGraph
{
	GENERATED_BODY()

public:
	UBTZDialogueGraph();

	void OnCreated();
};
