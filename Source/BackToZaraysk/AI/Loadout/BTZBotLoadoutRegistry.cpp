#include "BTZBotLoadoutRegistry.h"
#include "BTZBotLoadoutProfile.h"

UBTZBotLoadoutRegistry::UBTZBotLoadoutRegistry()
{
	CategoryName = TEXT("Game");
	SectionName = TEXT("BTZ Bot Loadout");
}

const UBTZBotLoadoutRegistry* UBTZBotLoadoutRegistry::Get()
{
	return GetDefault<UBTZBotLoadoutRegistry>();
}

const UBTZBotLoadoutProfile* UBTZBotLoadoutRegistry::FindProfile(const EBTZFactionId Faction, const EBTZBotRank Rank) const
{
	const FBTZBotLoadoutKey Want{Faction, Rank};
	for (const FBTZBotLoadoutRegistryEntry& E : Profiles)
	{
		if (E.Key == Want && !E.Profile.IsNull())
		{
			return E.Profile.LoadSynchronous();
		}
	}
	return nullptr;
}
