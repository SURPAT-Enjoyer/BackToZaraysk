#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueVoting.h"

#include "BackToZaraysk/Characters/Controllers/BTZPlayerController.h"

int32 BTZDialogueVoting::ResolveWinningChoiceIndex(
	const TArray<int32>& VoteCounts,
	const TMap<TWeakObjectPtr<ABTZPlayerController>, int32>& PlayerVotes,
	ABTZPlayerController* HostController)
{
	if (VoteCounts.Num() == 0)
	{
		return 0;
	}

	int32 BestCount = -1;
	TArray<int32> TiedChoices;
	for (int32 Index = 0; Index < VoteCounts.Num(); ++Index)
	{
		const int32 Count = VoteCounts[Index];
		if (Count > BestCount)
		{
			BestCount = Count;
			TiedChoices.Reset();
			TiedChoices.Add(Index);
		}
		else if (Count == BestCount && Count > 0)
		{
			TiedChoices.Add(Index);
		}
	}

	if (TiedChoices.Num() == 0)
	{
		return 0;
	}
	if (TiedChoices.Num() == 1)
	{
		return TiedChoices[0];
	}

	if (HostController)
	{
		for (const TPair<TWeakObjectPtr<ABTZPlayerController>, int32>& Pair : PlayerVotes)
		{
			if (Pair.Key.Get() == HostController)
			{
				if (TiedChoices.Contains(Pair.Value))
				{
					return Pair.Value;
				}
				break;
			}
		}
	}

	return TiedChoices[0];
}
