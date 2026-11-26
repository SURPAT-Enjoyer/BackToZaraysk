#include "BTZBotSquadTemplate.h"

FPrimaryAssetId UBTZBotSquadTemplate::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("BTZBotSquadTemplate"), GetFName());
}

EBTZBotSquadRole UBTZBotSquadTemplate::PickNonLeaderRole(FRandomStream& Rng) const
{
	float Total = 0.f;
	for (const FBTZSquadRoleWeight& W : NonLeaderRoleWeights)
	{
		if (W.Weight > 0.f && W.Role != EBTZBotSquadRole::Leader)
		{
			Total += W.Weight;
		}
	}
	if (Total <= KINDA_SMALL_NUMBER)
	{
		return EBTZBotSquadRole::Assault;
	}

	const float Roll = Rng.FRandRange(0.f, Total);
	float Acc = 0.f;
	for (const FBTZSquadRoleWeight& W : NonLeaderRoleWeights)
	{
		if (W.Weight <= 0.f || W.Role == EBTZBotSquadRole::Leader)
		{
			continue;
		}
		Acc += W.Weight;
		if (Roll <= Acc)
		{
			return W.Role;
		}
	}
	return EBTZBotSquadRole::Assault;
}
