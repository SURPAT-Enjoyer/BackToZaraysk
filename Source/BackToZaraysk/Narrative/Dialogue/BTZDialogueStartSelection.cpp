#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueStartSelection.h"

namespace BTZDialogueStartSelection
{
bool AreConditionsEqual(const TArray<FBTZNarrativeCondition>& A, const TArray<FBTZNarrativeCondition>& B)
{
	if (A.Num() != B.Num())
	{
		return false;
	}

	for (int32 Index = 0; Index < A.Num(); ++Index)
	{
		const FBTZNarrativeCondition& Left = A[Index];
		const FBTZNarrativeCondition& Right = B[Index];
		if (Left.Type != Right.Type
			|| Left.ParamA != Right.ParamA
			|| Left.ParamB != Right.ParamB
			|| Left.IntParam != Right.IntParam
			|| Left.bInvert != Right.bInvert)
		{
			return false;
		}
	}

	return true;
}

bool IsBetterStartCandidate(
	const FBTZDialogueStartCandidate& Candidate,
	const int32 BestPriority,
	const FBTZDialogueNodeId& BestNode)
{
	if (!Candidate.StartNodeId.IsValid())
	{
		return false;
	}

	if (Candidate.Priority > BestPriority)
	{
		return true;
	}

	if (Candidate.Priority == BestPriority)
	{
		if (!BestNode.IsValid())
		{
			return true;
		}

		return Candidate.StartNodeId.Value.LexicalLess(BestNode.Value);
	}

	return false;
}

void SortStartCandidates(TArray<FBTZDialogueStartCandidate>& Candidates)
{
	Candidates.StableSort([](const FBTZDialogueStartCandidate& A, const FBTZDialogueStartCandidate& B)
	{
		if (A.Priority != B.Priority)
		{
			return A.Priority > B.Priority;
		}

		return A.StartNodeId.Value.LexicalLess(B.StartNodeId.Value);
	});
}

bool AreStartCandidatesEqual(
	const FBTZDialogueStartCandidate& A,
	const FBTZDialogueStartCandidate& B)
{
	return A.StartNodeId.Value == B.StartNodeId.Value
		&& A.Priority == B.Priority
		&& AreConditionsEqual(A.Conditions, B.Conditions);
}
}
