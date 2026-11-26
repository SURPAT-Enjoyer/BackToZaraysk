#include "BTZKnockdownSettings.h"

#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/Faction/BTZFactionLibrary.h"
#include "Components/SkeletalMeshComponent.h"

UBTZKnockdownSettings::UBTZKnockdownSettings()
{
	BotKnockdownChanceByRank.Add(EBTZBotRank::Recruit, 0.15f);
	BotKnockdownChanceByRank.Add(EBTZBotRank::Regular, 0.20f);
	BotKnockdownChanceByRank.Add(EBTZBotRank::Veteran, 0.35f);
	BotKnockdownChanceByRank.Add(EBTZBotRank::Elite, 0.50f);
}

float UBTZKnockdownSettings::GetBotKnockdownChance(const EBTZBotRank Rank) const
{
	if (const float* Chance = BotKnockdownChanceByRank.Find(Rank))
	{
		return FMath::Clamp(*Chance, 0.f, 1.f);
	}
	return FMath::Clamp(BotKnockdownBaseChance, 0.f, 1.f);
}

FBox UBTZKnockdownSettings::GetKnockdownInteractBounds(const ABTZBaseCharacter* Character)
{
	if (!IsValid(Character))
	{
		return FBox(ForceInit);
	}

	if (const USkeletalMeshComponent* Skel = Character->GetMesh())
	{
		const FBox SkelBounds = Skel->Bounds.GetBox();
		if (SkelBounds.IsValid)
		{
			return SkelBounds;
		}
	}

	const FBox ComponentBounds = Character->GetComponentsBoundingBox(true);
	if (ComponentBounds.IsValid)
	{
		return ComponentBounds;
	}

	const FVector Loc = Character->GetActorLocation();
	return FBox(Loc, Loc);
}

FVector UBTZKnockdownSettings::GetKnockdownInteractPoint(const ABTZBaseCharacter* Character)
{
	const FBox Bounds = GetKnockdownInteractBounds(Character);
	return Bounds.IsValid ? Bounds.GetCenter() : Character->GetActorLocation();
}

bool UBTZKnockdownSettings::IsWithinReviveDistance(
	const ABTZBaseCharacter* Rescuer,
	const ABTZBaseCharacter* Target,
	const float MaxDistanceCm)
{
	if (!IsValid(Rescuer) || !IsValid(Target))
	{
		return false;
	}

	const FVector RescuerLoc = Rescuer->GetActorLocation();
	const FBox Bounds = GetKnockdownInteractBounds(Target);
	const FVector TargetLoc = Bounds.IsValid
		? Bounds.GetClosestPointTo(RescuerLoc)
		: Target->GetActorLocation();

	return FVector::Dist(RescuerLoc, TargetLoc) <= MaxDistanceCm;
}

bool UBTZKnockdownSettings::CanReviveKnockdownTarget(
	const ABTZBaseCharacter* Rescuer,
	const ABTZBaseCharacter* Target,
	const float MaxDistanceCm)
{
	if (!IsValid(Rescuer) || !IsValid(Target) || !Target->IsKnockedDown())
	{
		return false;
	}

	// Co-op: игроки одной фракции Player всегда могут поднимать друг друга.
	if (Rescuer->GetFactionId() == EBTZFactionId::Player && Target->GetFactionId() == EBTZFactionId::Player)
	{
		return IsWithinReviveDistance(Rescuer, Target, MaxDistanceCm);
	}

	const EBTZAttitude Attitude = UBTZFactionLibrary::QueryAttitudeBetweenCharacters(Rescuer, Target);
	if (Attitude != EBTZAttitude::Friendly && Attitude != EBTZAttitude::Neutral)
	{
		return false;
	}

	return IsWithinReviveDistance(Rescuer, Target, MaxDistanceCm);
}

bool UBTZKnockdownSettings::CanMedicSearchKnockdownTarget(
	const ABTZBaseCharacter* Medic,
	const ABTZBaseCharacter* Target,
	const float SearchRadiusCm)
{
	if (!IsValid(Medic) || !IsValid(Target) || !Target->IsKnockedDown())
	{
		return false;
	}

	const EBTZAttitude Attitude = UBTZFactionLibrary::QueryAttitudeBetweenCharacters(Medic, Target);
	if (Attitude != EBTZAttitude::Friendly && Attitude != EBTZAttitude::Neutral)
	{
		return false;
	}

	return IsWithinReviveDistance(Medic, Target, SearchRadiusCm);
}

bool UBTZKnockdownSettings::AuthorityRollBotKnockdown(const ABTZBotCharacter* Bot, AActor* DamageCauser) const
{
	if (!IsValid(Bot))
	{
		return false;
	}

	const float Chance = GetBotKnockdownChance(Bot->BotRank);
	if (Chance <= 0.f)
	{
		return false;
	}
	if (Chance >= 1.f)
	{
		return true;
	}

	static uint32 RollCounter = 0;
	++RollCounter;
	const int32 BotId = Bot->GetUniqueID();
	const int32 CauserId = DamageCauser ? DamageCauser->GetUniqueID() : 0;
	FRandomStream Rand((uint32)(BotId ^ CauserId ^ (int32)RollCounter));
	return Rand.FRand() <= Chance;
}
