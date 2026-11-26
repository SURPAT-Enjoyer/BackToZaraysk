// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraph.h"

#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphSchema.h"

UBTZDialogueGraph::UBTZDialogueGraph()
{
	Schema = UBTZDialogueGraphSchema::StaticClass();
}

void UBTZDialogueGraph::OnCreated()
{
	NotifyGraphChanged();
}
