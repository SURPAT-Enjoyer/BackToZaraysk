// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphCompileDiff.h"

#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueStartSelection.h"

namespace
{
FString NodeKindLabel(const FBTZDialogueNode& Node)
{
	return Node.bIsChoiceNode ? TEXT("Choice") : TEXT("Line");
}

void AppendNodeFieldChanges(const FBTZDialogueNode& Before, const FBTZDialogueNode& After, TArray<FString>& OutChanges)
{
	if (Before.SpeakerTag != After.SpeakerTag)
	{
		OutChanges.Add(TEXT("SpeakerTag"));
	}
	if (!Before.SpeakerDisplayName.EqualTo(After.SpeakerDisplayName))
	{
		OutChanges.Add(TEXT("SpeakerDisplayName"));
	}
	if (!Before.LineText.EqualTo(After.LineText))
	{
		OutChanges.Add(TEXT("LineText"));
	}
	if (Before.LineId.Value != After.LineId.Value)
	{
		OutChanges.Add(TEXT("LineId"));
	}
	if (Before.GestureTag != After.GestureTag)
	{
		OutChanges.Add(TEXT("GestureTag"));
	}
	if (!FMath::IsNearlyEqual(Before.MinDisplaySec, After.MinDisplaySec))
	{
		OutChanges.Add(TEXT("MinDisplaySec"));
	}
	if (Before.bIsChoiceNode != After.bIsChoiceNode)
	{
		OutChanges.Add(TEXT("bIsChoiceNode"));
	}
	if (Before.bIsHubNode != After.bIsHubNode)
	{
		OutChanges.Add(TEXT("bIsHubNode"));
	}
	if (Before.bRequirePartyVote != After.bRequirePartyVote)
	{
		OutChanges.Add(TEXT("bRequirePartyVote"));
	}
	if (Before.bEndsDialogue != After.bEndsDialogue)
	{
		OutChanges.Add(TEXT("bEndsDialogue"));
	}
	if (Before.NextNodeId.Value != After.NextNodeId.Value)
	{
		OutChanges.Add(TEXT("NextNodeId"));
	}
	if (Before.Choices.Num() != After.Choices.Num())
	{
		OutChanges.Add(TEXT("Choices.Count"));
	}
	else
	{
		for (int32 ChoiceIndex = 0; ChoiceIndex < Before.Choices.Num(); ++ChoiceIndex)
		{
			const FBTZDialogueChoice& OldChoice = Before.Choices[ChoiceIndex];
			const FBTZDialogueChoice& NewChoice = After.Choices[ChoiceIndex];
			if (!OldChoice.ChoiceText.EqualTo(NewChoice.ChoiceText)
				|| OldChoice.ChoiceTextKey != NewChoice.ChoiceTextKey
				|| OldChoice.TargetNodeId.Value != NewChoice.TargetNodeId.Value
				|| OldChoice.ShowConditions.Num() != NewChoice.ShowConditions.Num()
				|| OldChoice.OnPickEffects.Num() != NewChoice.OnPickEffects.Num())
			{
				OutChanges.Add(FString::Printf(TEXT("Choices[%d]"), ChoiceIndex));
			}
		}
	}
	if (Before.EnterConditions.Num() != After.EnterConditions.Num())
	{
		OutChanges.Add(TEXT("EnterConditions"));
	}
	if (Before.OnEnterEffects.Num() != After.OnEnterEffects.Num())
	{
		OutChanges.Add(TEXT("OnEnterEffects"));
	}
}

FString JoinChanges(const TArray<FString>& Changes)
{
	FString Joined;
	for (int32 Index = 0; Index < Changes.Num(); ++Index)
	{
		if (Index > 0)
		{
			Joined += TEXT(", ");
		}
		Joined += Changes[Index];
	}
	return Joined;
}
}

FBTZDialogueCompileSnapshot FBTZDialogueCompileSnapshot::FromAsset(const UBTZDialogueAsset* Asset)
{
	FBTZDialogueCompileSnapshot Snapshot;
	if (!Asset)
	{
		return Snapshot;
	}

	Snapshot.Nodes = Asset->Nodes;
	Snapshot.StartNodeCandidates = Asset->StartNodeCandidates;
	return Snapshot;
}

int32 FBTZDialogueCompileDiffResult::GetAddedCount() const
{
	int32 Count = 0;
	for (const FBTZDialogueCompileDiffEntry& Entry : Entries)
	{
		if (!Entry.bIsRemoval && Entry.Message.StartsWith(TEXT("+")))
		{
			++Count;
		}
	}
	return Count;
}

int32 FBTZDialogueCompileDiffResult::GetRemovedCount() const
{
	int32 Count = 0;
	for (const FBTZDialogueCompileDiffEntry& Entry : Entries)
	{
		if (Entry.bIsRemoval)
		{
			++Count;
		}
	}
	return Count;
}

int32 FBTZDialogueCompileDiffResult::GetChangedCount() const
{
	int32 Count = 0;
	for (const FBTZDialogueCompileDiffEntry& Entry : Entries)
	{
		if (!Entry.bIsRemoval && Entry.Message.StartsWith(TEXT("~")))
		{
			++Count;
		}
	}
	return Count;
}

void BTZDialogueGraphCompileDiff::ComputeDiff(
	const FBTZDialogueCompileSnapshot& Before,
	const FBTZDialogueCompileSnapshot& After,
	FBTZDialogueCompileDiffResult& OutResult)
{
	OutResult = FBTZDialogueCompileDiffResult();

	TMap<FName, const FBTZDialogueNode*> BeforeNodes;
	for (const FBTZDialogueNode& Node : Before.Nodes)
	{
		if (Node.NodeId.IsValid())
		{
			BeforeNodes.Add(Node.NodeId.Value, &Node);
		}
	}

	TMap<FName, const FBTZDialogueNode*> AfterNodes;
	for (const FBTZDialogueNode& Node : After.Nodes)
	{
		if (Node.NodeId.IsValid())
		{
			AfterNodes.Add(Node.NodeId.Value, &Node);
		}
	}

	for (const TPair<FName, const FBTZDialogueNode*>& Pair : AfterNodes)
	{
		if (!BeforeNodes.Contains(Pair.Key))
		{
			FBTZDialogueCompileDiffEntry Entry;
			Entry.Message = FString::Printf(
				TEXT("+ Node '%s' (%s)"),
				*Pair.Key.ToString(),
				*NodeKindLabel(*Pair.Value));
			OutResult.Entries.Add(MoveTemp(Entry));
		}
	}

	for (const TPair<FName, const FBTZDialogueNode*>& Pair : BeforeNodes)
	{
		if (!AfterNodes.Contains(Pair.Key))
		{
			FBTZDialogueCompileDiffEntry Entry;
			Entry.bIsRemoval = true;
			Entry.Message = FString::Printf(
				TEXT("- Node '%s' (%s)"),
				*Pair.Key.ToString(),
				*NodeKindLabel(*Pair.Value));
			OutResult.Entries.Add(MoveTemp(Entry));
		}
	}

	for (const TPair<FName, const FBTZDialogueNode*>& Pair : AfterNodes)
	{
		const FBTZDialogueNode* const* OldNodePtr = BeforeNodes.Find(Pair.Key);
		if (!OldNodePtr)
		{
			continue;
		}

		TArray<FString> Changes;
		AppendNodeFieldChanges(**OldNodePtr, *Pair.Value, Changes);
		if (Changes.Num() == 0)
		{
			continue;
		}

		FBTZDialogueCompileDiffEntry Entry;
		Entry.Message = FString::Printf(
			TEXT("~ Node '%s' (%s): %s"),
			*Pair.Key.ToString(),
			*NodeKindLabel(*Pair.Value),
			*JoinChanges(Changes));
		OutResult.Entries.Add(MoveTemp(Entry));
	}

	TArray<FBTZDialogueStartCandidate> BeforeStarts = Before.StartNodeCandidates;
	TArray<FBTZDialogueStartCandidate> AfterStarts = After.StartNodeCandidates;
	BTZDialogueStartSelection::SortStartCandidates(BeforeStarts);
	BTZDialogueStartSelection::SortStartCandidates(AfterStarts);

	TArray<FBTZDialogueStartCandidate> UnmatchedBefore = BeforeStarts;
	TArray<FBTZDialogueStartCandidate> UnmatchedAfter = AfterStarts;

	for (int32 AfterIndex = UnmatchedAfter.Num() - 1; AfterIndex >= 0; --AfterIndex)
	{
		for (int32 BeforeIndex = 0; BeforeIndex < UnmatchedBefore.Num(); ++BeforeIndex)
		{
			if (BTZDialogueStartSelection::AreStartCandidatesEqual(UnmatchedBefore[BeforeIndex], UnmatchedAfter[AfterIndex]))
			{
				UnmatchedBefore.RemoveAt(BeforeIndex);
				UnmatchedAfter.RemoveAt(AfterIndex);
				break;
			}
		}
	}

	for (const FBTZDialogueStartCandidate& Candidate : UnmatchedAfter)
	{
		FBTZDialogueCompileDiffEntry Entry;
		Entry.Message = FString::Printf(
			TEXT("+ Start -> '%s' (P=%d, conditions=%d)"),
			*Candidate.StartNodeId.Value.ToString(),
			Candidate.Priority,
			Candidate.Conditions.Num());
		OutResult.Entries.Add(MoveTemp(Entry));
	}

	for (const FBTZDialogueStartCandidate& Candidate : UnmatchedBefore)
	{
		FBTZDialogueCompileDiffEntry Entry;
		Entry.bIsRemoval = true;
		Entry.Message = FString::Printf(
			TEXT("- Start -> '%s' (P=%d, conditions=%d)"),
			*Candidate.StartNodeId.Value.ToString(),
			Candidate.Priority,
			Candidate.Conditions.Num());
		OutResult.Entries.Add(MoveTemp(Entry));
	}
}
