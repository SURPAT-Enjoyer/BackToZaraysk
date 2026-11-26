#include "BackToZaraysk/AI/Continuum/BTZContinuumRespawn.h"

#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumAnchor.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumRespawnSquadDefinition.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumSaveGame.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumSettings.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumSubsystem.h"
#include "BackToZaraysk/AI/Continuum/BTZGlobalContinuumSubsystem.h"
#include "BackToZaraysk/Faction/BTZFactionLibrary.h"
#include "BackToZaraysk/Faction/BTZFactionSettings.h"
#include "BackToZaraysk/Narrative/BTZNarrativeConditions.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSubsystem.h"
#include "Engine/World.h"

namespace
{
	bool AreFactionsHostile(const EBTZFactionId A, const EBTZFactionId B)
	{
		if (A == B || A == EBTZFactionId::None || B == EBTZFactionId::None)
		{
			return false;
		}
		const UBTZFactionSettings* FactionSettings = UBTZFactionSettings::Get();
		if (!FactionSettings)
		{
			return false;
		}
		EBTZAttitude Attitude = EBTZAttitude::Neutral;
		if (FactionSettings->TryGetFactionAttitude(A, B, Attitude))
		{
			return Attitude == EBTZAttitude::Hostile;
		}
		return FactionSettings->DefaultHumanFactionAttitude == EBTZAttitude::Hostile;
	}

	bool IsHumanFaction(const EBTZFactionId Faction)
	{
		switch (Faction)
		{
		case EBTZFactionId::Neutral:
		case EBTZFactionId::Bandits:
		case EBTZFactionId::Military:
		case EBTZFactionId::Duty:
		case EBTZFactionId::Civilians:
		case EBTZFactionId::Player:
			return true;
		default:
			return false;
		}
	}

	bool IsFactionSpeciesCompatible(const EBTZFactionId Faction, const EBTZSpeciesId Species)
	{
		if (Faction == EBTZFactionId::None || Species == EBTZSpeciesId::None)
		{
			return true;
		}
		if (Faction == EBTZFactionId::Wildlife)
		{
			return UBTZFactionLibrary::IsAnimalSpecies(Species);
		}
		if (Faction == EBTZFactionId::Mutants)
		{
			return UBTZFactionLibrary::IsMonsterSpecies(Species);
		}
		if (IsHumanFaction(Faction))
		{
			return UBTZFactionLibrary::IsHumanSpecies(Species);
		}
		return true;
	}

	EBTZFactionId DefaultFactionForSpecies(const EBTZSpeciesId Species)
	{
		if (UBTZFactionLibrary::IsAnimalSpecies(Species))
		{
			return EBTZFactionId::Wildlife;
		}
		if (UBTZFactionLibrary::IsMonsterSpecies(Species))
		{
			return EBTZFactionId::Mutants;
		}
		if (UBTZFactionLibrary::IsHumanSpecies(Species))
		{
			return EBTZFactionId::Bandits;
		}
		return EBTZFactionId::None;
	}

	EBTZSpeciesId DefaultSpeciesForFaction(const EBTZFactionId Faction)
	{
		if (Faction == EBTZFactionId::Wildlife)
		{
			return EBTZSpeciesId::Wolf;
		}
		if (Faction == EBTZFactionId::Mutants)
		{
			return EBTZSpeciesId::Bloodsucker;
		}
		if (IsHumanFaction(Faction))
		{
			return EBTZSpeciesId::Human;
		}
		return EBTZSpeciesId::None;
	}

	EBTZFactionId MapInitialFactionChoice(const EBTZAnchorInitialFactionChoice Choice)
	{
		switch (Choice)
		{
		case EBTZAnchorInitialFactionChoice::Neutral: return EBTZFactionId::Neutral;
		case EBTZAnchorInitialFactionChoice::Bandits: return EBTZFactionId::Bandits;
		case EBTZAnchorInitialFactionChoice::Military: return EBTZFactionId::Military;
		case EBTZAnchorInitialFactionChoice::Duty: return EBTZFactionId::Duty;
		case EBTZAnchorInitialFactionChoice::Civilians: return EBTZFactionId::Civilians;
		case EBTZAnchorInitialFactionChoice::Wildlife: return EBTZFactionId::Wildlife;
		case EBTZAnchorInitialFactionChoice::Mutants: return EBTZFactionId::Mutants;
		default: return EBTZFactionId::None;
		}
	}

	EBTZSpeciesId MapInitialSpeciesChoice(const EBTZAnchorInitialSpeciesChoice Choice)
	{
		switch (Choice)
		{
		case EBTZAnchorInitialSpeciesChoice::Human: return EBTZSpeciesId::Human;
		case EBTZAnchorInitialSpeciesChoice::Wolf: return EBTZSpeciesId::Wolf;
		case EBTZAnchorInitialSpeciesChoice::Boar: return EBTZSpeciesId::Boar;
		case EBTZAnchorInitialSpeciesChoice::Dog: return EBTZSpeciesId::Dog;
		case EBTZAnchorInitialSpeciesChoice::Bloodsucker: return EBTZSpeciesId::Bloodsucker;
		case EBTZAnchorInitialSpeciesChoice::Zombie: return EBTZSpeciesId::Zombie;
		case EBTZAnchorInitialSpeciesChoice::PseudoGiant: return EBTZSpeciesId::PseudoGiant;
		default: return EBTZSpeciesId::None;
		}
	}

	EBTZFactionId PickRandomFaction(FRandomStream& Rng)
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

	EBTZFactionId PickRandomCompatibleFaction(const EBTZSpeciesId Species, FRandomStream& Rng)
	{
		if (UBTZFactionLibrary::IsAnimalSpecies(Species))
		{
			return EBTZFactionId::Wildlife;
		}
		if (UBTZFactionLibrary::IsMonsterSpecies(Species))
		{
			return EBTZFactionId::Mutants;
		}
		static const EBTZFactionId HumanOptions[] = {
			EBTZFactionId::Bandits,
			EBTZFactionId::Military,
			EBTZFactionId::Duty,
			EBTZFactionId::Civilians,
			EBTZFactionId::Neutral,
		};
		return HumanOptions[Rng.RandRange(0, UE_ARRAY_COUNT(HumanOptions) - 1)];
	}

	EBTZSpeciesId PickRandomCompatibleSpecies(const EBTZFactionId Faction, FRandomStream& Rng)
	{
		if (Faction == EBTZFactionId::Wildlife)
		{
			static const EBTZSpeciesId Animals[] = {
				EBTZSpeciesId::Wolf,
				EBTZSpeciesId::Boar,
				EBTZSpeciesId::Dog,
			};
			return Animals[Rng.RandRange(0, UE_ARRAY_COUNT(Animals) - 1)];
		}
		if (Faction == EBTZFactionId::Mutants)
		{
			static const EBTZSpeciesId Monsters[] = {
				EBTZSpeciesId::Bloodsucker,
				EBTZSpeciesId::Zombie,
				EBTZSpeciesId::PseudoGiant,
			};
			return Monsters[Rng.RandRange(0, UE_ARRAY_COUNT(Monsters) - 1)];
		}
		return EBTZSpeciesId::Human;
	}

	EBTZSpeciesId PickRandomSpecies(FRandomStream& Rng)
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

	void ResolveInitialControlPair(
		const EBTZAnchorInitialFactionChoice FactionChoice,
		const EBTZAnchorInitialSpeciesChoice SpeciesChoice,
		FRandomStream& Rng,
		EBTZFactionId& OutFaction,
		EBTZSpeciesId& OutSpecies)
	{
		OutFaction = EBTZFactionId::None;
		OutSpecies = EBTZSpeciesId::None;

		const bool bFactionNone = FactionChoice == EBTZAnchorInitialFactionChoice::None;
		const bool bSpeciesNone = SpeciesChoice == EBTZAnchorInitialSpeciesChoice::None;
		const bool bFactionRandom = FactionChoice == EBTZAnchorInitialFactionChoice::Random;
		const bool bSpeciesRandom = SpeciesChoice == EBTZAnchorInitialSpeciesChoice::Random;

		if (bFactionNone && bSpeciesNone)
		{
			return;
		}

		EBTZFactionId Faction =
			(!bFactionNone && !bFactionRandom) ? MapInitialFactionChoice(FactionChoice) : EBTZFactionId::None;
		EBTZSpeciesId Species =
			(!bSpeciesNone && !bSpeciesRandom) ? MapInitialSpeciesChoice(SpeciesChoice) : EBTZSpeciesId::None;

		if (bFactionRandom && bSpeciesRandom)
		{
			Faction = PickRandomFaction(Rng);
			Species = PickRandomCompatibleSpecies(Faction, Rng);
		}
		else if (bFactionRandom)
		{
			if (Species != EBTZSpeciesId::None)
			{
				Faction = PickRandomCompatibleFaction(Species, Rng);
			}
			else
			{
				Faction = PickRandomFaction(Rng);
				Species = DefaultSpeciesForFaction(Faction);
			}
		}
		else if (bSpeciesRandom)
		{
			if (Faction != EBTZFactionId::None)
			{
				Species = PickRandomCompatibleSpecies(Faction, Rng);
			}
			else
			{
				Species = PickRandomSpecies(Rng);
				Faction = DefaultFactionForSpecies(Species);
			}
		}
		else
		{
			if (Faction != EBTZFactionId::None && Species != EBTZSpeciesId::None
				&& !IsFactionSpeciesCompatible(Faction, Species))
			{
				// Faction is the primary camp owner when both are authored — fix species.
				Species = DefaultSpeciesForFaction(Faction);
			}
			if (Faction != EBTZFactionId::None && Species == EBTZSpeciesId::None)
			{
				Species = DefaultSpeciesForFaction(Faction);
			}
			if (Faction == EBTZFactionId::None && Species != EBTZSpeciesId::None)
			{
				Faction = DefaultFactionForSpecies(Species);
			}
		}

		OutFaction = Faction;
		OutSpecies = Species;
	}

	bool AgentOccupiesAnchorMap(
		const FName MapId,
		const int32 AnchorId,
		const FName AgentMapId,
		const int32 AgentAnchorId,
		const EBTZContinuumPresence Presence,
		const float HealthRatio,
		const float InterMapTravelRemainingSec,
		const FName InterMapTravelDestinationMapId)
	{
		if (AnchorId <= 0 || AgentAnchorId != AnchorId || Presence == EBTZContinuumPresence::Dead
			|| HealthRatio <= KINDA_SMALL_NUMBER)
		{
			return false;
		}
		if (InterMapTravelRemainingSec > KINDA_SMALL_NUMBER)
		{
			return InterMapTravelDestinationMapId == MapId;
		}
		return AgentMapId == MapId;
	}

	template <typename TGetFaction, typename TGetSpecies, typename TIsValid>
	void ComputeControl(
		EBTZFactionId& OutFaction,
		EBTZSpeciesId& OutSpecies,
		bool& OutContested,
		TGetFaction&& GetFaction,
		TGetSpecies&& GetSpecies,
		TIsValid&& IsValidAgent,
		const int32 Count)
	{
		OutContested = false;
		TMap<EBTZFactionId, int32> FactionCounts;
		TMap<EBTZSpeciesId, int32> SpeciesCounts;
		TArray<EBTZFactionId> PresentFactions;

		for (int32 i = 0; i < Count; ++i)
		{
			if (!IsValidAgent(i))
			{
				continue;
			}
			const EBTZFactionId Faction = GetFaction(i);
			const EBTZSpeciesId Species = GetSpecies(i);
			if (Faction != EBTZFactionId::None)
			{
				FactionCounts.FindOrAdd(Faction)++;
				PresentFactions.AddUnique(Faction);
			}
			if (Species != EBTZSpeciesId::None)
			{
				SpeciesCounts.FindOrAdd(Species)++;
			}
		}

		if (PresentFactions.Num() == 0)
		{
			// Пустой якорь — сохраняем предыдущий контроль снаружи (не затираем здесь).
			OutContested = false;
			return;
		}

		for (int32 i = 0; i < PresentFactions.Num(); ++i)
		{
			for (int32 j = i + 1; j < PresentFactions.Num(); ++j)
			{
				if (AreFactionsHostile(PresentFactions[i], PresentFactions[j]))
				{
					OutContested = true;
					OutFaction = EBTZFactionId::None;
					OutSpecies = EBTZSpeciesId::None;
					return;
				}
			}
		}

		EBTZFactionId BestFaction = EBTZFactionId::None;
		int32 BestFactionCount = -1;
		for (const TPair<EBTZFactionId, int32>& Pair : FactionCounts)
		{
			if (Pair.Value > BestFactionCount
				|| (Pair.Value == BestFactionCount && static_cast<uint8>(Pair.Key) < static_cast<uint8>(BestFaction)))
			{
				BestFactionCount = Pair.Value;
				BestFaction = Pair.Key;
			}
		}

		EBTZSpeciesId BestSpecies = EBTZSpeciesId::None;
		int32 BestSpeciesCount = -1;
		for (const TPair<EBTZSpeciesId, int32>& Pair : SpeciesCounts)
		{
			if (Pair.Value > BestSpeciesCount
				|| (Pair.Value == BestSpeciesCount && static_cast<uint8>(Pair.Key) < static_cast<uint8>(BestSpecies)))
			{
				BestSpeciesCount = Pair.Value;
				BestSpecies = Pair.Key;
			}
		}

		OutFaction = BestFaction;
		OutSpecies = BestSpecies;
		OutContested = false;
	}

	int32 CountLivingAtAnchor(
		const TMap<int32, FBTZContinuumAgentRecord>* LocalAgents,
		const TArray<FBTZContinuumAgentSaveData>* SaveAgents,
		const FName MapId,
		const int32 AnchorId)
	{
		int32 Count = 0;
		if (LocalAgents)
		{
			for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : *LocalAgents)
			{
				const FBTZContinuumAgentRecord& R = Pair.Value;
				if (AgentOccupiesAnchorMap(
					MapId, AnchorId, R.CurrentMapId, R.AnchorId, R.Presence, R.HealthRatio,
					R.InterMapTravelRemainingSec, R.InterMapTravelDestinationMapId))
				{
					++Count;
				}
			}
		}
		else if (SaveAgents)
		{
			for (const FBTZContinuumAgentSaveData& R : *SaveAgents)
			{
				if (AgentOccupiesAnchorMap(
					MapId, AnchorId, R.CurrentMapId, R.AnchorId, R.Presence, R.HealthRatio,
					R.InterMapTravelRemainingSec, R.InterMapTravelDestinationMapId))
				{
					++Count;
				}
			}
		}
		return Count;
	}
}

void FBTZContinuumRespawn::EnsureCooldownArraySize(FBTZContinuumAnchorRespawnRuntime& Runtime)
{
	const int32 N = Runtime.Entries.Num();
	if (Runtime.EntryCooldownRemainingGameMinutes.Num() != N)
	{
		const int32 Old = Runtime.EntryCooldownRemainingGameMinutes.Num();
		Runtime.EntryCooldownRemainingGameMinutes.SetNum(N);
		for (int32 i = Old; i < N; ++i)
		{
			Runtime.EntryCooldownRemainingGameMinutes[i] =
				FMath::Max(0.f, Runtime.Entries[i].MinGameMinutesBeforeSpawn);
		}
	}
}

void FBTZContinuumRespawn::UpsertRuntimeFromAnchor(
	FBTZContinuumAnchorRespawnRuntime& Runtime,
	const ABTZContinuumAnchor& Anchor,
	const FName MapId)
{
	const bool bSame =
		Runtime.MapId == MapId
		&& Runtime.AnchorId == Anchor.GetAnchorId()
		&& Runtime.Entries.Num() == Anchor.RespawnSquads.Num();

	Runtime.MapId = MapId;
	Runtime.AnchorId = Anchor.GetAnchorId();
	Runtime.bEnableRespawn = Anchor.bEnableRespawn;
	Runtime.Entries = Anchor.RespawnSquads;
	Runtime.AnchorWorldLocation = Anchor.GetActorLocation();
	Runtime.AnchorYawDegrees = Anchor.GetActorRotation().Yaw;
	Runtime.ZoneId = Anchor.ZoneId;
	Runtime.MaxOccupants = Anchor.MaxOccupants;

	if (!bSame)
	{
		Runtime.EntryCooldownRemainingGameMinutes.Reset();
	}
	EnsureCooldownArraySize(Runtime);
}

void FBTZContinuumRespawn::UpsertRuntimeFromWorldGraph(
	FBTZContinuumAnchorRespawnRuntime& Runtime,
	const FBTZGlobalWorldGraphAnchorRespawn& GraphRespawn,
	const FName MapId)
{
	const bool bPreserveLocation =
		Runtime.MapId == MapId
		&& Runtime.AnchorId == GraphRespawn.AnchorId
		&& !Runtime.AnchorWorldLocation.IsNearlyZero();

	Runtime.MapId = MapId;
	Runtime.AnchorId = GraphRespawn.AnchorId;
	Runtime.bEnableRespawn = GraphRespawn.bEnableRespawn;
	Runtime.Entries = GraphRespawn.RespawnSquads;
	if (!bPreserveLocation)
	{
		Runtime.AnchorWorldLocation = GraphRespawn.FallbackWorldLocation;
		Runtime.AnchorYawDegrees = GraphRespawn.FallbackYawDegrees;
	}
	Runtime.ZoneId = GraphRespawn.ZoneId;
	Runtime.MaxOccupants = GraphRespawn.MaxOccupants;
	EnsureCooldownArraySize(Runtime);
}

void FBTZContinuumRespawn::ApplyInitialControlFromChoices(
	FBTZContinuumAnchorRespawnRuntime& Runtime,
	const EBTZAnchorInitialFactionChoice FactionChoice,
	const EBTZAnchorInitialSpeciesChoice SpeciesChoice)
{
	if (Runtime.ControllingFaction != EBTZFactionId::None
		|| Runtime.ControllingSpecies != EBTZSpeciesId::None
		|| Runtime.bContested)
	{
		return;
	}

	const int32 Seed = HashCombine(
		GetTypeHash(Runtime.MapId),
		Runtime.AnchorId * 73856093);
	FRandomStream Rng(Seed);
	EBTZFactionId Faction = EBTZFactionId::None;
	EBTZSpeciesId Species = EBTZSpeciesId::None;
	ResolveInitialControlPair(FactionChoice, SpeciesChoice, Rng, Faction, Species);
	Runtime.ControllingFaction = Faction;
	Runtime.ControllingSpecies = Species;
	Runtime.bContested = false;
}

void FBTZContinuumRespawn::ApplyPermanentControlFromChoices(
	FBTZContinuumAnchorRespawnRuntime& Runtime,
	const EBTZAnchorInitialFactionChoice FactionChoice,
	const EBTZAnchorInitialSpeciesChoice SpeciesChoice)
{
	if (FactionChoice == EBTZAnchorInitialFactionChoice::None
		&& SpeciesChoice == EBTZAnchorInitialSpeciesChoice::None)
	{
		Runtime.bControlLocked = false;
		return;
	}

	Runtime.bControlLocked = true;
	Runtime.bContested = false;

	const bool bHasRandom =
		FactionChoice == EBTZAnchorInitialFactionChoice::Random
		|| SpeciesChoice == EBTZAnchorInitialSpeciesChoice::Random;

	// Random permanent base: keep already established owner (save / first resolve).
	if (bHasRandom
		&& (Runtime.ControllingFaction != EBTZFactionId::None
			|| Runtime.ControllingSpecies != EBTZSpeciesId::None))
	{
		return;
	}

	const int32 Seed = HashCombine(
		GetTypeHash(Runtime.MapId),
		Runtime.AnchorId * 73856093 ^ 0xA5A5A5A5);
	FRandomStream Rng(Seed);
	EBTZFactionId Faction = EBTZFactionId::None;
	EBTZSpeciesId Species = EBTZSpeciesId::None;
	ResolveInitialControlPair(FactionChoice, SpeciesChoice, Rng, Faction, Species);
	Runtime.ControllingFaction = Faction;
	Runtime.ControllingSpecies = Species;
}

void FBTZContinuumRespawn::UpdateControlFromAgents(
	FBTZContinuumAnchorRespawnRuntime& Runtime,
	const TMap<int32, FBTZContinuumAgentRecord>& Agents)
{
	if (Runtime.bControlLocked)
	{
		Runtime.bContested = false;
		return;
	}

	TArray<int32> Keys;
	Agents.GetKeys(Keys);

	const EBTZFactionId PrevFaction = Runtime.ControllingFaction;
	const EBTZSpeciesId PrevSpecies = Runtime.ControllingSpecies;

	bool bAny = false;
	for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		const FBTZContinuumAgentRecord& R = Pair.Value;
		if (AgentOccupiesAnchorMap(
			Runtime.MapId, Runtime.AnchorId, R.CurrentMapId, R.AnchorId, R.Presence, R.HealthRatio,
			R.InterMapTravelRemainingSec, R.InterMapTravelDestinationMapId))
		{
			bAny = true;
			break;
		}
	}

	if (!bAny)
	{
		Runtime.bContested = false;
		return;
	}

	EBTZFactionId NewFaction = EBTZFactionId::None;
	EBTZSpeciesId NewSpecies = EBTZSpeciesId::None;
	bool bContested = false;

	TArray<const FBTZContinuumAgentRecord*> Valid;
	for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		const FBTZContinuumAgentRecord& R = Pair.Value;
		if (AgentOccupiesAnchorMap(
			Runtime.MapId, Runtime.AnchorId, R.CurrentMapId, R.AnchorId, R.Presence, R.HealthRatio,
			R.InterMapTravelRemainingSec, R.InterMapTravelDestinationMapId))
		{
			Valid.Add(&R);
		}
	}

	ComputeControl(
		NewFaction,
		NewSpecies,
		bContested,
		[&](int32 i) { return Valid[i]->FactionId; },
		[&](int32 i) { return Valid[i]->SpeciesId; },
		[&](int32 i) { return i >= 0 && i < Valid.Num(); },
		Valid.Num());

	Runtime.bContested = bContested;
	if (!bContested)
	{
		Runtime.ControllingFaction = NewFaction;
		Runtime.ControllingSpecies = NewSpecies;
	}
	else
	{
		Runtime.ControllingFaction = EBTZFactionId::None;
		Runtime.ControllingSpecies = EBTZSpeciesId::None;
	}

	(void)PrevFaction;
	(void)PrevSpecies;
}

void FBTZContinuumRespawn::UpdateControlFromSaveAgents(
	FBTZContinuumAnchorRespawnRuntime& Runtime,
	const TArray<FBTZContinuumAgentSaveData>& Agents)
{
	if (Runtime.bControlLocked)
	{
		Runtime.bContested = false;
		return;
	}

	bool bAny = false;
	TArray<const FBTZContinuumAgentSaveData*> Valid;
	for (const FBTZContinuumAgentSaveData& R : Agents)
	{
		if (AgentOccupiesAnchorMap(
			Runtime.MapId, Runtime.AnchorId, R.CurrentMapId, R.AnchorId, R.Presence, R.HealthRatio,
			R.InterMapTravelRemainingSec, R.InterMapTravelDestinationMapId))
		{
			bAny = true;
			Valid.Add(&R);
		}
	}

	if (!bAny)
	{
		Runtime.bContested = false;
		return;
	}

	EBTZFactionId NewFaction = EBTZFactionId::None;
	EBTZSpeciesId NewSpecies = EBTZSpeciesId::None;
	bool bContested = false;
	ComputeControl(
		NewFaction,
		NewSpecies,
		bContested,
		[&](int32 i) { return Valid[i]->FactionId; },
		[&](int32 i) { return Valid[i]->SpeciesId; },
		[&](int32 i) { return i >= 0 && i < Valid.Num(); },
		Valid.Num());

	Runtime.bContested = bContested;
	if (!bContested)
	{
		Runtime.ControllingFaction = NewFaction;
		Runtime.ControllingSpecies = NewSpecies;
	}
	else
	{
		Runtime.ControllingFaction = EBTZFactionId::None;
		Runtime.ControllingSpecies = EBTZSpeciesId::None;
	}
}

bool FBTZContinuumRespawn::IsSquadEligibleForControl(
	const UBTZContinuumRespawnSquadDefinition& Def,
	const EBTZFactionId ControllingFaction,
	const EBTZSpeciesId ControllingSpecies)
{
	return Def.IsEligibleForControl(ControllingFaction, ControllingSpecies);
}

int32 FBTZContinuumRespawn::AuthorityEvaluateAnchor(
	FBTZContinuumAnchorRespawnRuntime& Runtime,
	const float GameMinutesDelta,
	UWorld* World,
	UBTZContinuumSubsystem* LocalContinuum,
	UBTZGlobalContinuumSubsystem* GlobalContinuum,
	const UBTZContinuumSettings& Settings)
{
	if (!Runtime.bEnableRespawn || Runtime.AnchorId <= 0 || !Runtime.MapId.IsValid())
	{
		return 0;
	}
	if (!GlobalContinuum)
	{
		return 0;
	}

	EnsureCooldownArraySize(Runtime);

	for (float& Cd : Runtime.EntryCooldownRemainingGameMinutes)
	{
		Cd = FMath::Max(0.f, Cd - GameMinutesDelta);
	}

	if (LocalContinuum)
	{
		UpdateControlFromAgents(Runtime, LocalContinuum->GetAgentsForRespawn());
	}
	else
	{
		UpdateControlFromSaveAgents(Runtime, GlobalContinuum->GetRuntimeAgentsForRespawn());
	}

	if (Runtime.bContested)
	{
		return 0;
	}
	if (Runtime.ControllingFaction == EBTZFactionId::None
		&& Runtime.ControllingSpecies == EBTZSpeciesId::None)
	{
		return 0;
	}

	if (!GlobalContinuum->CanMapAcceptIncomingNonStorySquad(Runtime.MapId))
	{
		return 0;
	}

	const int32 Occupants = LocalContinuum
		? CountLivingAtAnchor(&LocalContinuum->GetAgentsForRespawn(), nullptr, Runtime.MapId, Runtime.AnchorId)
		: CountLivingAtAnchor(nullptr, &GlobalContinuum->GetRuntimeAgentsForRespawn(), Runtime.MapId, Runtime.AnchorId);
	if (Runtime.MaxOccupants > 0 && Occupants >= Runtime.MaxOccupants)
	{
		return 0;
	}

	FBTZNarrativeContext NarrativeContext;
	NarrativeContext.World = World;
	if (World)
	{
		NarrativeContext.Narrative = World->GetSubsystem<UBTZNarrativeSubsystem>();
	}

	TArray<int32> ReadyIndices;
	TArray<float> Weights;
	float TotalWeight = 0.f;
	for (int32 i = 0; i < Runtime.Entries.Num(); ++i)
	{
		const FBTZContinuumRespawnSquadEntry& Entry = Runtime.Entries[i];
		if (!Entry.SquadDefinition || Entry.SpawnProbability <= KINDA_SMALL_NUMBER)
		{
			continue;
		}
		if (Runtime.EntryCooldownRemainingGameMinutes[i] > KINDA_SMALL_NUMBER)
		{
			continue;
		}
		if (!IsSquadEligibleForControl(
			*Entry.SquadDefinition, Runtime.ControllingFaction, Runtime.ControllingSpecies))
		{
			continue;
		}
		if (!UBTZNarrativeConditionLibrary::EvaluateAll(NarrativeContext, Entry.SpawnConditions))
		{
			continue;
		}
		ReadyIndices.Add(i);
		Weights.Add(Entry.SpawnProbability);
		TotalWeight += Entry.SpawnProbability;
	}

	if (ReadyIndices.Num() == 0 || TotalWeight <= KINDA_SMALL_NUMBER)
	{
		return 0;
	}

	float Roll = FMath::FRandRange(0.f, TotalWeight);
	int32 ChosenLocal = 0;
	for (int32 i = 0; i < Weights.Num(); ++i)
	{
		Roll -= Weights[i];
		if (Roll <= 0.f)
		{
			ChosenLocal = i;
			break;
		}
		ChosenLocal = i;
	}
	const int32 EntryIndex = ReadyIndices[ChosenLocal];
	const FBTZContinuumRespawnSquadEntry& Chosen = Runtime.Entries[EntryIndex];
	const UBTZContinuumRespawnSquadDefinition* Def = Chosen.SquadDefinition;
	if (!Def)
	{
		return 0;
	}

	const int32 BaseSeed =
		Def->SquadRandomSeed != 0
			? Def->SquadRandomSeed
			: (HashCombine(GetTypeHash(Runtime.MapId), Runtime.AnchorId * 73856093)
				^ (EntryIndex * 19349663)
				^ FMath::FloorToInt(GlobalContinuum->GetRuntimeSimulationSeconds()));
	FRandomStream Rng(BaseSeed);

	TArray<FBTZSquadManualSpawnEntry> Members;
	Def->BuildSpawnMembers(Rng, Members);
	if (Members.Num() == 0)
	{
		return 0;
	}

	const bool bUseSquad = Members.Num() > 1;
	const int32 SquadId = bUseSquad ? GlobalContinuum->AuthorityAllocateSquadId() : 0;
	const FBTZContinuumRespawnResolvedIdentity Identity = Def->ResolveIdentity(
		Rng,
		Runtime.ControllingFaction,
		Runtime.ControllingSpecies);
	const FVector AnchorLoc = Runtime.AnchorWorldLocation;
	const float Yaw = Runtime.AnchorYawDegrees;

	if (LocalContinuum)
	{
		LocalContinuum->AuthoritySpawnRespawnSquadRecords(
			Runtime.MapId,
			Runtime.AnchorId,
			Runtime.ZoneId,
			AnchorLoc,
			Yaw,
			SquadId,
			*Def,
			Members,
			Identity);
	}
	else
	{
		GlobalContinuum->AuthoritySpawnRespawnSquadRecords(
			Runtime.MapId,
			Runtime.AnchorId,
			Runtime.ZoneId,
			AnchorLoc,
			Yaw,
			SquadId,
			*Def,
			Members,
			Identity);
	}

	Runtime.EntryCooldownRemainingGameMinutes[EntryIndex] =
		FMath::Max(0.f, Chosen.MinGameMinutesBeforeSpawn);

	(void)Settings;
	return 1;
}

int32 FBTZContinuumRespawn::AuthorityEvaluateAll(
	TArray<FBTZContinuumAnchorRespawnRuntime>& Runtimes,
	const float GameMinutesDelta,
	UWorld* World,
	UBTZContinuumSubsystem* LocalContinuum,
	UBTZGlobalContinuumSubsystem* GlobalContinuum,
	const UBTZContinuumSettings& Settings)
{
	if (!Settings.bEnableAnchorRespawn)
	{
		return 0;
	}

	int32 Spawned = 0;
	const int32 MaxPerEval = Settings.MaxRespawnSquadsPerEvaluation > 0
		? Settings.MaxRespawnSquadsPerEvaluation
		: INT32_MAX;

	for (FBTZContinuumAnchorRespawnRuntime& Runtime : Runtimes)
	{
		if (Spawned >= MaxPerEval)
		{
			break;
		}
		Spawned += AuthorityEvaluateAnchor(
			Runtime, GameMinutesDelta, World, LocalContinuum, GlobalContinuum, Settings);
	}
	return Spawned;
}
