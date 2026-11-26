#include "BackToZaraysk/Faction/BTZFactionLibrary.h"

#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Faction/BTZFactionSettings.h"

bool UBTZFactionLibrary::IsHumanSpecies(const EBTZSpeciesId Species)
{
	return Species == EBTZSpeciesId::Human;
}

bool UBTZFactionLibrary::IsAnimalSpecies(const EBTZSpeciesId Species)
{
	switch (Species)
	{
	case EBTZSpeciesId::Wolf:
	case EBTZSpeciesId::Boar:
	case EBTZSpeciesId::Dog:
		return true;
	default:
		return false;
	}
}

bool UBTZFactionLibrary::IsMonsterSpecies(const EBTZSpeciesId Species)
{
	switch (Species)
	{
	case EBTZSpeciesId::Bloodsucker:
	case EBTZSpeciesId::Zombie:
	case EBTZSpeciesId::PseudoGiant:
		return true;
	default:
		return false;
	}
}

AActor* UBTZFactionLibrary::ResolveDamageSourceActor(AActor* DamageCauser)
{
	if (!DamageCauser)
	{
		return nullptr;
	}

	if (Cast<ABTZBaseCharacter>(DamageCauser))
	{
		return DamageCauser;
	}

	if (AActor* Instigator = DamageCauser->GetInstigator())
	{
		if (Cast<ABTZBaseCharacter>(Instigator))
		{
			return Instigator;
		}
	}

	if (AActor* Owner = DamageCauser->GetOwner())
	{
		if (Cast<ABTZBaseCharacter>(Owner))
		{
			return Owner;
		}
		if (AActor* OwnerInstigator = Owner->GetInstigator())
		{
			if (Cast<ABTZBaseCharacter>(OwnerInstigator))
			{
				return OwnerInstigator;
			}
		}
	}

	return DamageCauser;
}

bool UBTZFactionLibrary::GetIdentityFromActor(const AActor* Actor, EBTZFactionId& OutFaction, EBTZSpeciesId& OutSpecies)
{
	OutFaction = EBTZFactionId::None;
	OutSpecies = EBTZSpeciesId::None;

	const ABTZBaseCharacter* Char = Cast<ABTZBaseCharacter>(Actor);
	if (!Char)
	{
		return false;
	}

	OutFaction = Char->GetFactionId();
	OutSpecies = Char->GetSpeciesId();
	return true;
}

EBTZAttitude UBTZFactionLibrary::QueryAttitudeBetweenCharacters(const ABTZBaseCharacter* From, const ABTZBaseCharacter* To)
{
	if (!From || !To || From == To)
	{
		return EBTZAttitude::Friendly;
	}

	if (From->bOverrideOutgoingAttitude)
	{
		return From->GetOutgoingAttitudeOverride();
	}

	const UBTZFactionSettings* Settings = UBTZFactionSettings::Get();
	if (!Settings)
	{
		return EBTZAttitude::Neutral;
	}

	const EBTZSpeciesId FromSpecies = From->GetSpeciesId();
	const EBTZSpeciesId ToSpecies = To->GetSpeciesId();
	const bool bFromHuman = IsHumanSpecies(FromSpecies);
	const bool bToHuman = IsHumanSpecies(ToSpecies);

	if (!bFromHuman || !bToHuman)
	{
		EBTZAttitude SpeciesAttitude = EBTZAttitude::Neutral;
		if (Settings->TryGetSpeciesAttitude(FromSpecies, ToSpecies, SpeciesAttitude))
		{
			return SpeciesAttitude;
		}

		if (bFromHuman && !bToHuman)
		{
			return Settings->DefaultHumanToNonHuman;
		}
		if (!bFromHuman && bToHuman)
		{
			return Settings->DefaultNonHumanToHuman;
		}
		return Settings->DefaultNonHumanToNonHuman;
	}

	EBTZAttitude FactionAttitude = EBTZAttitude::Neutral;
	if (Settings->TryGetFactionAttitude(From->GetFactionId(), To->GetFactionId(), FactionAttitude))
	{
		return FactionAttitude;
	}

	return Settings->DefaultHumanFactionAttitude;
}

EBTZAttitude UBTZFactionLibrary::QueryAttitude(const AActor* From, const AActor* To)
{
	const ABTZBaseCharacter* FromChar = Cast<ABTZBaseCharacter>(ResolveDamageSourceActor(const_cast<AActor*>(From)));
	const ABTZBaseCharacter* ToChar = Cast<ABTZBaseCharacter>(To);
	return QueryAttitudeBetweenCharacters(FromChar, ToChar);
}

bool UBTZFactionLibrary::ShouldTreatAsCombatTarget(const AActor* From, const AActor* To)
{
	return QueryAttitude(From, To) == EBTZAttitude::Hostile;
}
