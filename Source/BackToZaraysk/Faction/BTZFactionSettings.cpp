#include "BackToZaraysk/Faction/BTZFactionSettings.h"

const UBTZFactionSettings* UBTZFactionSettings::Get()
{
	return GetDefault<UBTZFactionSettings>();
}

UBTZFactionSettings::UBTZFactionSettings()
{
	// Human factions — typical STALKER-like defaults.
	FactionRelations = {
		{ EBTZFactionId::Player, EBTZFactionId::Bandits, EBTZAttitude::Hostile },
		{ EBTZFactionId::Player, EBTZFactionId::Military, EBTZAttitude::Neutral },
		{ EBTZFactionId::Player, EBTZFactionId::Duty, EBTZAttitude::Friendly },
		{ EBTZFactionId::Player, EBTZFactionId::Civilians, EBTZAttitude::Friendly },
		{ EBTZFactionId::Player, EBTZFactionId::Wildlife, EBTZAttitude::Hostile },
		{ EBTZFactionId::Player, EBTZFactionId::Mutants, EBTZAttitude::Hostile },
		{ EBTZFactionId::Bandits, EBTZFactionId::Military, EBTZAttitude::Hostile },
		{ EBTZFactionId::Bandits, EBTZFactionId::Duty, EBTZAttitude::Hostile },
		{ EBTZFactionId::Bandits, EBTZFactionId::Civilians, EBTZAttitude::Hostile },
		{ EBTZFactionId::Military, EBTZFactionId::Duty, EBTZAttitude::Hostile },
		{ EBTZFactionId::Military, EBTZFactionId::Civilians, EBTZAttitude::Neutral },
		{ EBTZFactionId::Duty, EBTZFactionId::Civilians, EBTZAttitude::Friendly },
		{ EBTZFactionId::Wildlife, EBTZFactionId::Mutants, EBTZAttitude::Hostile },
	};

	SpeciesRelations = {
		{ EBTZSpeciesId::Wolf, EBTZSpeciesId::Boar, EBTZAttitude::Hostile },
		{ EBTZSpeciesId::Wolf, EBTZSpeciesId::Dog, EBTZAttitude::Hostile },
		{ EBTZSpeciesId::Dog, EBTZSpeciesId::Boar, EBTZAttitude::Hostile },
		{ EBTZSpeciesId::Bloodsucker, EBTZSpeciesId::Human, EBTZAttitude::Hostile },
		{ EBTZSpeciesId::Zombie, EBTZSpeciesId::Human, EBTZAttitude::Hostile },
		{ EBTZSpeciesId::PseudoGiant, EBTZSpeciesId::Human, EBTZAttitude::Hostile },
	};
}

bool UBTZFactionSettings::TryGetFactionAttitude(const EBTZFactionId A, const EBTZFactionId B, EBTZAttitude& OutAttitude) const
{
	if (A == B)
	{
		OutAttitude = EBTZAttitude::Friendly;
		return true;
	}

	for (const FBTZFactionRelationRow& Row : FactionRelations)
	{
		if ((Row.FactionA == A && Row.FactionB == B) || (Row.FactionA == B && Row.FactionB == A))
		{
			OutAttitude = Row.Attitude;
			return true;
		}
	}
	return false;
}

bool UBTZFactionSettings::TryGetSpeciesAttitude(const EBTZSpeciesId A, const EBTZSpeciesId B, EBTZAttitude& OutAttitude) const
{
	if (A == B)
	{
		OutAttitude = EBTZAttitude::Friendly;
		return true;
	}

	for (const FBTZSpeciesRelationRow& Row : SpeciesRelations)
	{
		if ((Row.SpeciesA == A && Row.SpeciesB == B) || (Row.SpeciesA == B && Row.SpeciesB == A))
		{
			OutAttitude = Row.Attitude;
			return true;
		}
	}
	return false;
}
