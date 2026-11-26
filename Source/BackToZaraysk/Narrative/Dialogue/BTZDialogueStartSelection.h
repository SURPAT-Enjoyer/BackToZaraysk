#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"

namespace BTZDialogueStartSelection
{
	/** Higher priority wins; equal priority uses lexicographically smaller StartNodeId. */
	BACKTOZARAYSK_API bool IsBetterStartCandidate(
		const FBTZDialogueStartCandidate& Candidate,
		int32 BestPriority,
		const FBTZDialogueNodeId& BestNode);

	/** Stable ordering for compile output and diff. */
	BACKTOZARAYSK_API void SortStartCandidates(TArray<FBTZDialogueStartCandidate>& Candidates);

	BACKTOZARAYSK_API bool AreStartCandidatesEqual(
		const FBTZDialogueStartCandidate& A,
		const FBTZDialogueStartCandidate& B);
}
