#include "BTZBodyPartBoneMapAsset.h"

bool UBTZBodyPartBoneMapAsset::TryResolve(const FName BoneName, EBTZBodyPart& OutPart) const
{
	OutPart = EBTZBodyPart::Thorax;
	if (BoneName.IsNone())
	{
		return false;
	}

	if (const EBTZBodyPart* Found = Exact.Find(BoneName))
	{
		OutPart = *Found;
		return true;
	}

	const FString BoneLower = BoneName.ToString().ToLower();
	for (const FBTZBoneMatchRule& R : Rules)
	{
		if (R.Match.IsEmpty())
		{
			continue;
		}
		const FString MatchLower = R.Match.ToLower();
		const bool bOk = R.bPrefix ? BoneLower.StartsWith(MatchLower) : BoneLower.Contains(MatchLower);
		if (bOk)
		{
			OutPart = R.Part;
			return true;
		}
	}

	return false;
}

