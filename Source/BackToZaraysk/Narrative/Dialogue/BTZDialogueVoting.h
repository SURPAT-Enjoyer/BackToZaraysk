#pragma once

#include "CoreMinimal.h"

class ABTZPlayerController;

class BACKTOZARAYSK_API BTZDialogueVoting
{
public:
	static int32 ResolveWinningChoiceIndex(
		const TArray<int32>& VoteCounts,
		const TMap<TWeakObjectPtr<ABTZPlayerController>, int32>& PlayerVotes,
		ABTZPlayerController* HostController);
};
