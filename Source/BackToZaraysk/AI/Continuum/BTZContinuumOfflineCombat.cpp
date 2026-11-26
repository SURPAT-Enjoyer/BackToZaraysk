#include "BTZContinuumOfflineCombat.h"

#include "BackToZaraysk/AI/Economy/BTZBotQuestSubsystem.h"

#include "BTZContinuumOfflineEconomy.h"
#include "BTZContinuumSettings.h"
#include "BTZContinuumSubsystem.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/Faction/BTZFactionSettings.h"

namespace
{
	bool IsCombatEligibleFaction(const EBTZFactionId Faction, const UBTZContinuumSettings& Settings)
	{
		if (Faction == EBTZFactionId::None)
		{
			return false;
		}
		if (Settings.bOfflineCombatSkipPlayerFaction && Faction == EBTZFactionId::Player)
		{
			return false;
		}
		if (Settings.bOfflineCombatSkipNeutralFaction && Faction == EBTZFactionId::Neutral)
		{
			return false;
		}
		return true;
	}

	bool AreFactionsHostile(const EBTZFactionId A, const EBTZFactionId B)
	{
		if (A == B)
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

	int32 MakeSideKey(const FBTZContinuumAgentRecord& Record)
	{
		return Record.SquadId != 0 ? Record.SquadId : Record.AgentId.Value;
	}

	bool HasVisibleOnlinePawn(const FBTZContinuumAgentRecord& Record)
	{
		const ABTZBotCharacter* Pawn = Record.OnlinePawn.Get();
		return IsValid(Pawn) && !Pawn->IsDead() && !Pawn->IsContinuumSuspended();
	}

	bool RequiresCombatZoneMembership(
		const UBTZContinuumSettings& Settings,
		const UBTZContinuumSubsystem& Subsystem)
	{
		return Settings.bOfflineCombatRequireSameZone
			&& Settings.bEnableZoneGraph
			&& Subsystem.GetRegisteredZoneNodeCount() > 0;
	}

	float GetEffectiveCombatProximityCm(
		const UBTZContinuumSettings& Settings,
		const bool bUseZoneBuckets)
	{
		if (Settings.OfflineCombatProximityCm > 0.f)
		{
			return Settings.OfflineCombatProximityCm;
		}
		// Without zone graph, require proximity or hostile sides on opposite map ends never meet.
		return bUseZoneBuckets ? 0.f : 15000.f;
	}

	/** All living squad members must be offline (no visible online pawn). */
	bool IsSquadFullyOffline(const int32 SquadId, const TMap<int32, FBTZContinuumAgentRecord>& Agents)
	{
		if (SquadId == 0)
		{
			return true;
		}

		bool bHasLivingMember = false;
		for (const TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
		{
			if (Pair.Value.SquadId != SquadId)
			{
				continue;
			}
			if (Pair.Value.Presence == EBTZContinuumPresence::Dead)
			{
				continue;
			}

			bHasLivingMember = true;
			if (Pair.Value.Presence == EBTZContinuumPresence::Online)
			{
				return false;
			}
			if (HasVisibleOnlinePawn(Pair.Value))
			{
				return false;
			}
		}

		return bHasLivingMember;
	}

	bool IsSideFullyOfflineForCombat(
		const FBTZOfflineCombatSide& Side,
		const TMap<int32, FBTZContinuumAgentRecord>& Agents)
	{
		if (Side.SquadId != 0)
		{
			return IsSquadFullyOffline(Side.SquadId, Agents);
		}

		for (const int32 AgentId : Side.AgentIds)
		{
			const FBTZContinuumAgentRecord* Record = Agents.Find(AgentId);
			if (!Record || Record->Presence != EBTZContinuumPresence::Offline)
			{
				return false;
			}
		}
		return Side.AgentIds.Num() > 0;
	}

	bool CanAgentFight(
		const FBTZContinuumAgentRecord& Record,
		const UBTZContinuumSettings& Settings,
		const UBTZContinuumSubsystem& Subsystem)
	{
		if (Record.Presence != EBTZContinuumPresence::Offline)
		{
			return false;
		}
		if (HasVisibleOnlinePawn(Record))
		{
			return false;
		}
		if (Record.HealthRatio <= KINDA_SMALL_NUMBER)
		{
			return false;
		}
		if (!IsCombatEligibleFaction(Record.FactionId, Settings))
		{
			return false;
		}
		if (RequiresCombatZoneMembership(Settings, Subsystem) && Record.CurrentZoneId <= 0)
		{
			return false;
		}
		if (Record.bStoryCritical)
		{
			return false;
		}
		return true;
	}

	void AccumulateSide(
		TMap<int32, FBTZOfflineCombatSide>& SidesByKey,
		const int32 AgentId,
		FBTZContinuumAgentRecord& Record)
	{
		const int32 SideKey = MakeSideKey(Record);
		FBTZOfflineCombatSide& Side = SidesByKey.FindOrAdd(SideKey);
		if (Side.AgentIds.Num() == 0)
		{
			Side.Faction = Record.FactionId;
			Side.SquadId = Record.SquadId;
			Side.Center = Record.WorldLocation;
		}
		else
		{
			Side.Center = (Side.Center * static_cast<float>(Side.AgentIds.Num()) + Record.WorldLocation)
				/ static_cast<float>(Side.AgentIds.Num() + 1);
		}

		Side.AgentIds.Add(AgentId);
		Side.CombatPower += FMath::Max(0.01f, Record.HealthRatio);
	}

	bool AreSidesWithinProximity(
		const FBTZOfflineCombatSide& A,
		const FBTZOfflineCombatSide& B,
		const float ProximityCm)
	{
		if (ProximityCm <= 0.f)
		{
			return true;
		}

		FVector Delta = A.Center - B.Center;
		Delta.Z = 0.f;
		return Delta.SizeSquared() <= FMath::Square(ProximityCm);
	}

	void ApplySideDamage(
		const FBTZOfflineCombatSide& Side,
		const float DamagePerAgent,
		const FVector& EncounterCenter,
		TMap<int32, FBTZContinuumAgentRecord>& Agents,
		UBTZContinuumSubsystem& Subsystem)
	{
		if (Side.AgentIds.Num() == 0 || DamagePerAgent <= 0.f)
		{
			return;
		}

		for (const int32 AgentId : Side.AgentIds)
		{
			FBTZContinuumAgentRecord* Record = Agents.Find(AgentId);
			if (!Record || Record->Presence == EBTZContinuumPresence::Dead)
			{
				continue;
			}

			const float DamageJitter = FMath::FRandRange(0.85f, 1.15f);
			Record->HealthRatio = FMath::Max(0.f, Record->HealthRatio - DamagePerAgent * DamageJitter);
			if (Record->HealthRatio <= KINDA_SMALL_NUMBER)
			{
				const FVector OffsetFromSide = Record->WorldLocation - Side.Center;
				FVector DeathLocation = EncounterCenter + OffsetFromSide;
				DeathLocation.Z = Record->WorldLocation.Z;
				Record->WorldLocation = DeathLocation;
				Subsystem.AuthorityApplyOfflineCombatDeath(AgentId);
			}
		}
	}

	void ResolveEncounter(
		FBTZOfflineCombatSide& SideA,
		FBTZOfflineCombatSide& SideB,
		const UBTZContinuumSettings& Settings,
		TMap<int32, FBTZContinuumAgentRecord>& Agents,
		UBTZContinuumSubsystem& Subsystem)
	{
		const float PowerA = FMath::Max(0.01f, SideA.CombatPower);
		const float PowerB = FMath::Max(0.01f, SideB.CombatPower);
		const float TotalPower = PowerA + PowerB;
		const FVector EncounterCenter = (SideA.Center + SideB.Center) * 0.5f;

		float WinChanceA = PowerA / TotalPower;
		WinChanceA = FMath::Clamp(WinChanceA + FMath::FRandRange(-0.12f, 0.12f), 0.1f, 0.9f);

		const bool bAWins = FMath::FRand() < WinChanceA;
		const float LoserDamage = FMath::FRandRange(
			FMath::Min(Settings.OfflineCombatLoserDamageMin, Settings.OfflineCombatLoserDamageMax),
			FMath::Max(Settings.OfflineCombatLoserDamageMin, Settings.OfflineCombatLoserDamageMax));
		const float WinnerDamage = LoserDamage * FMath::Clamp(Settings.OfflineCombatWinnerDamageScale, 0.f, 1.f);

		if (bAWins)
		{
			ApplySideDamage(SideB, LoserDamage, EncounterCenter, Agents, Subsystem);
			ApplySideDamage(SideA, WinnerDamage, EncounterCenter, Agents, Subsystem);
			UBTZContinuumOfflineEconomy::AuthorityApplyOfflineCombatLootTransfer(
				SideA, SideB, Settings, Agents);
		}
		else
		{
			ApplySideDamage(SideA, LoserDamage, EncounterCenter, Agents, Subsystem);
			ApplySideDamage(SideB, WinnerDamage, EncounterCenter, Agents, Subsystem);
			UBTZContinuumOfflineEconomy::AuthorityApplyOfflineCombatLootTransfer(
				SideB, SideA, Settings, Agents);
		}

		const FBTZOfflineCombatSide& WinnerSide = bAWins ? SideA : SideB;
		for (const int32 AgentId : WinnerSide.AgentIds)
		{
			if (FBTZContinuumAgentRecord* Record = Agents.Find(AgentId))
			{
				UBTZBotQuestSubsystem::AuthorityNotifyBotOfflineCombatWin(*Record);
			}
		}

		Subsystem.AuthorityNotifyOfflineCombatResolved(
			EncounterCenter,
			SideA.Faction,
			SideB.Faction,
			bAWins);
	}
}

int32 UBTZContinuumOfflineCombat::Evaluate(
	TMap<int32, FBTZContinuumAgentRecord>& Agents,
	const UBTZContinuumSettings& Settings,
	UBTZContinuumSubsystem& Subsystem)
{
	if (!Settings.bEnableOfflineCombat || Agents.Num() == 0)
	{
		return 0;
	}

	const bool bUseZoneBuckets = RequiresCombatZoneMembership(Settings, Subsystem);
	const float EffectiveProximityCm = GetEffectiveCombatProximityCm(Settings, bUseZoneBuckets);

	for (TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		FBTZContinuumAgentRecord& Record = Pair.Value;
		if (Record.Presence == EBTZContinuumPresence::Offline && Record.HealthRatio > KINDA_SMALL_NUMBER)
		{
			Subsystem.AuthorityResolveAgentZone(Record);
		}
	}

	TMap<int32, TMap<int32, FBTZOfflineCombatSide>> SidesByZone;
	for (TPair<int32, FBTZContinuumAgentRecord>& Pair : Agents)
	{
		FBTZContinuumAgentRecord& Record = Pair.Value;
		if (!CanAgentFight(Record, Settings, Subsystem))
		{
			continue;
		}
		if (Record.SquadId != 0 && !IsSquadFullyOffline(Record.SquadId, Agents))
		{
			continue;
		}

		const int32 ZoneKey = bUseZoneBuckets ? Record.CurrentZoneId : 0;
		AccumulateSide(SidesByZone.FindOrAdd(ZoneKey), Pair.Key, Record);
	}

	int32 CombatsResolved = 0;
	const int32 MaxCombats = Settings.MaxOfflineCombatsPerStep > 0
		? Settings.MaxOfflineCombatsPerStep
		: MAX_int32;

	for (TPair<int32, TMap<int32, FBTZOfflineCombatSide>>& ZonePair : SidesByZone)
	{
		TArray<FBTZOfflineCombatSide> Sides;
		ZonePair.Value.GenerateValueArray(Sides);
		if (Sides.Num() < 2)
		{
			continue;
		}

		struct FHostilePair
		{
			int32 IndexA = 0;
			int32 IndexB = 0;
		};

		TArray<FHostilePair> HostilePairs;
		for (int32 i = 0; i < Sides.Num(); ++i)
		{
			for (int32 j = i + 1; j < Sides.Num(); ++j)
			{
				if (!AreFactionsHostile(Sides[i].Faction, Sides[j].Faction))
				{
					continue;
				}
				if (!IsSideFullyOfflineForCombat(Sides[i], Agents)
					|| !IsSideFullyOfflineForCombat(Sides[j], Agents))
				{
					continue;
				}
				if (!AreSidesWithinProximity(Sides[i], Sides[j], EffectiveProximityCm))
				{
					continue;
				}
				HostilePairs.Add({ i, j });
			}
		}

		if (HostilePairs.Num() == 0)
		{
			continue;
		}

		if (FMath::FRand() > Settings.OfflineCombatChancePerStep)
		{
			continue;
		}

		const FHostilePair& Pick = HostilePairs[FMath::RandRange(0, HostilePairs.Num() - 1)];
		ResolveEncounter(Sides[Pick.IndexA], Sides[Pick.IndexB], Settings, Agents, Subsystem);
		++CombatsResolved;
		if (CombatsResolved >= MaxCombats)
		{
			break;
		}
	}

	return CombatsResolved;
}
