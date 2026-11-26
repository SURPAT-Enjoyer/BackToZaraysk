#include "BackToZaraysk/AI/Continuum/BTZContinuumRespawnSquadDefinition.h"

#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadTemplate.h"

FPrimaryAssetId UBTZContinuumRespawnSquadDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("BTZContinuumRespawnSquad"), GetFName());
}

EBTZSpeciesId UBTZContinuumRespawnSquadDefinition::ResolveSpeciesFromBotClass() const
{
	if (BotClass)
	{
		if (const ABTZBotCharacter* CDO = BotClass->GetDefaultObject<ABTZBotCharacter>())
		{
			return CDO->Species;
		}
	}
	if (ManualEntries.Num() > 0 && ManualEntries[0].BotClass)
	{
		if (const ABTZBotCharacter* CDO = ManualEntries[0].BotClass->GetDefaultObject<ABTZBotCharacter>())
		{
			return CDO->Species;
		}
	}
	return EBTZSpeciesId::Human;
}

EBTZFactionId UBTZContinuumRespawnSquadDefinition::ResolveFactionChoice(
	const EBTZPopulationFactionChoice Choice,
	FRandomStream& Rng) const
{
	switch (Choice)
	{
	case EBTZPopulationFactionChoice::Neutral: return EBTZFactionId::Neutral;
	case EBTZPopulationFactionChoice::Bandits: return EBTZFactionId::Bandits;
	case EBTZPopulationFactionChoice::Military: return EBTZFactionId::Military;
	case EBTZPopulationFactionChoice::Duty: return EBTZFactionId::Duty;
	case EBTZPopulationFactionChoice::Civilians: return EBTZFactionId::Civilians;
	case EBTZPopulationFactionChoice::Wildlife: return EBTZFactionId::Wildlife;
	case EBTZPopulationFactionChoice::Mutants: return EBTZFactionId::Mutants;
	case EBTZPopulationFactionChoice::Random:
	default:
	{
		static const EBTZFactionId Options[] = {
			EBTZFactionId::Bandits,
			EBTZFactionId::Military,
			EBTZFactionId::Duty,
			EBTZFactionId::Civilians,
			EBTZFactionId::Neutral,
			EBTZFactionId::Wildlife,
			EBTZFactionId::Mutants,
		};
		return Options[Rng.RandRange(0, UE_ARRAY_COUNT(Options) - 1)];
	}
	}
}

EBTZSpeciesId UBTZContinuumRespawnSquadDefinition::ResolveSpeciesChoice(
	const EBTZRespawnSpeciesChoice Choice,
	FRandomStream& Rng) const
{
	switch (Choice)
	{
	case EBTZRespawnSpeciesChoice::FromBotClass:
		return ResolveSpeciesFromBotClass();
	case EBTZRespawnSpeciesChoice::Human: return EBTZSpeciesId::Human;
	case EBTZRespawnSpeciesChoice::Wolf: return EBTZSpeciesId::Wolf;
	case EBTZRespawnSpeciesChoice::Boar: return EBTZSpeciesId::Boar;
	case EBTZRespawnSpeciesChoice::Dog: return EBTZSpeciesId::Dog;
	case EBTZRespawnSpeciesChoice::Bloodsucker: return EBTZSpeciesId::Bloodsucker;
	case EBTZRespawnSpeciesChoice::Zombie: return EBTZSpeciesId::Zombie;
	case EBTZRespawnSpeciesChoice::PseudoGiant: return EBTZSpeciesId::PseudoGiant;
	case EBTZRespawnSpeciesChoice::Random:
	default:
	{
		static const EBTZSpeciesId Options[] = {
			EBTZSpeciesId::Human,
			EBTZSpeciesId::Wolf,
			EBTZSpeciesId::Boar,
			EBTZSpeciesId::Dog,
			EBTZSpeciesId::Bloodsucker,
			EBTZSpeciesId::Zombie,
			EBTZSpeciesId::PseudoGiant,
		};
		return Options[Rng.RandRange(0, UE_ARRAY_COUNT(Options) - 1)];
	}
	}
}

EBTZBotRank UBTZContinuumRespawnSquadDefinition::ResolveRankChoice(
	const EBTZPopulationRankChoice Choice,
	FRandomStream& Rng) const
{
	switch (Choice)
	{
	case EBTZPopulationRankChoice::Recruit: return EBTZBotRank::Recruit;
	case EBTZPopulationRankChoice::Regular: return EBTZBotRank::Regular;
	case EBTZPopulationRankChoice::Veteran: return EBTZBotRank::Veteran;
	case EBTZPopulationRankChoice::Elite: return EBTZBotRank::Elite;
	case EBTZPopulationRankChoice::Random:
	default:
	{
		static const EBTZBotRank Options[] = {
			EBTZBotRank::Recruit,
			EBTZBotRank::Regular,
			EBTZBotRank::Veteran,
			EBTZBotRank::Elite,
		};
		return Options[Rng.RandRange(0, UE_ARRAY_COUNT(Options) - 1)];
	}
	}
}

EBTZBotLongTermGoal UBTZContinuumRespawnSquadDefinition::ResolveGoalChoice(
	const EBTZPopulationGoalChoice Choice,
	FRandomStream& Rng) const
{
	switch (Choice)
	{
	case EBTZPopulationGoalChoice::None: return EBTZBotLongTermGoal::None;
	case EBTZPopulationGoalChoice::Money: return EBTZBotLongTermGoal::Money;
	case EBTZPopulationGoalChoice::RevealZone: return EBTZBotLongTermGoal::RevealZone;
	case EBTZPopulationGoalChoice::Migration: return EBTZBotLongTermGoal::Migration;
	case EBTZPopulationGoalChoice::Trade: return EBTZBotLongTermGoal::Trade;
	case EBTZPopulationGoalChoice::KillTarget: return EBTZBotLongTermGoal::KillTarget;
	case EBTZPopulationGoalChoice::Survive: return EBTZBotLongTermGoal::Survive;
	case EBTZPopulationGoalChoice::Random:
	default:
	{
		static const EBTZBotLongTermGoal Options[] = {
			EBTZBotLongTermGoal::Money,
			EBTZBotLongTermGoal::RevealZone,
			EBTZBotLongTermGoal::Migration,
			EBTZBotLongTermGoal::Trade,
			EBTZBotLongTermGoal::KillTarget,
			EBTZBotLongTermGoal::Survive,
		};
		return Options[Rng.RandRange(0, UE_ARRAY_COUNT(Options) - 1)];
	}
	}
}

bool UBTZContinuumRespawnSquadDefinition::IsEligibleForControl(
	const EBTZFactionId ControllingFaction,
	const EBTZSpeciesId ControllingSpecies) const
{
	if (ControllingFaction == EBTZFactionId::None && ControllingSpecies == EBTZSpeciesId::None)
	{
		return false;
	}

	bool bFactionOk = false;
	if (Faction == EBTZPopulationFactionChoice::Random)
	{
		bFactionOk = ControllingFaction != EBTZFactionId::None;
	}
	else if (ControllingFaction != EBTZFactionId::None)
	{
		FRandomStream Dummy(0);
		bFactionOk = ResolveFactionChoice(Faction, Dummy) == ControllingFaction;
	}

	bool bSpeciesOk = false;
	if (Species == EBTZRespawnSpeciesChoice::Random)
	{
		bSpeciesOk = ControllingSpecies != EBTZSpeciesId::None;
	}
	else if (ControllingSpecies != EBTZSpeciesId::None)
	{
		FRandomStream Dummy(0);
		bSpeciesOk = ResolveSpeciesChoice(Species, Dummy) == ControllingSpecies;
	}

	return bFactionOk || bSpeciesOk;
}

FBTZContinuumRespawnResolvedIdentity UBTZContinuumRespawnSquadDefinition::ResolveIdentity(
	FRandomStream& Rng,
	const EBTZFactionId PreferredFaction,
	const EBTZSpeciesId PreferredSpecies) const
{
	FBTZContinuumRespawnResolvedIdentity Out;

	if (Faction == EBTZPopulationFactionChoice::Random && PreferredFaction != EBTZFactionId::None)
	{
		Out.FactionId = PreferredFaction;
	}
	else
	{
		Out.FactionId = ResolveFactionChoice(Faction, Rng);
	}

	if (Species == EBTZRespawnSpeciesChoice::Random && PreferredSpecies != EBTZSpeciesId::None)
	{
		Out.SpeciesId = PreferredSpecies;
	}
	else
	{
		Out.SpeciesId = ResolveSpeciesChoice(Species, Rng);
	}

	Out.BotRank = ResolveRankChoice(BotRank, Rng);
	Out.LongTermGoal = ResolveGoalChoice(InitialLongTermGoal, Rng);
	return Out;
}

void UBTZContinuumRespawnSquadDefinition::BuildSpawnMembers(
	FRandomStream& Rng,
	TArray<FBTZSquadManualSpawnEntry>& OutMembers) const
{
	OutMembers.Reset();

	if (ManualEntries.Num() > 0)
	{
		OutMembers = ManualEntries;
		bool bHasLeader = false;
		for (const FBTZSquadManualSpawnEntry& Entry : OutMembers)
		{
			if (Entry.Role == EBTZBotSquadRole::Leader)
			{
				bHasLeader = true;
				break;
			}
		}
		if (!bHasLeader && OutMembers.Num() > 0)
		{
			OutMembers[0].Role = EBTZBotSquadRole::Leader;
		}
		return;
	}

	int32 Count = 1;
	if (SpawnMode == EBTZSquadSpawnMode::Template && SquadTemplate)
	{
		const int32 MinC = FMath::Max(1, SquadTemplate->MemberCountMin);
		const int32 MaxC = FMath::Max(MinC, SquadTemplate->MemberCountMax);
		Count = Rng.RandRange(MinC, MaxC);
	}
	else
	{
		const int32 MinC = FMath::Clamp(RandomMemberCountMin, 1, 5);
		const int32 MaxC = FMath::Clamp(FMath::Max(MinC, RandomMemberCountMax), 1, 5);
		Count = Rng.RandRange(MinC, MaxC);
	}

	OutMembers.Reserve(Count);
	for (int32 i = 0; i < Count; ++i)
	{
		FBTZSquadManualSpawnEntry Entry;
		Entry.BotClass = BotClass;
		Entry.Role = (i == 0) ? EBTZBotSquadRole::Leader : EBTZBotSquadRole::Assault;
		if (i > 0 && SquadTemplate)
		{
			Entry.Role = SquadTemplate->PickNonLeaderRole(Rng);
		}
		else if (i > 0)
		{
			static const EBTZBotSquadRole NonLeaderRoles[] = {
				EBTZBotSquadRole::Assault,
				EBTZBotSquadRole::Sniper,
				EBTZBotSquadRole::Support,
				EBTZBotSquadRole::Heavy,
				EBTZBotSquadRole::Medic,
				EBTZBotSquadRole::Engineer
			};
			Entry.Role = NonLeaderRoles[Rng.RandRange(0, UE_ARRAY_COUNT(NonLeaderRoles) - 1)];
		}

		const float Angle = (Count > 1) ? (360.f * static_cast<float>(i) / static_cast<float>(Count)) : 0.f;
		const float Rad = FMath::DegreesToRadians(Angle);
		Entry.RelativeLocation = FVector(FMath::Cos(Rad), FMath::Sin(Rad), 0.f) * MemberSpacingCm;
		OutMembers.Add(Entry);
	}
}
