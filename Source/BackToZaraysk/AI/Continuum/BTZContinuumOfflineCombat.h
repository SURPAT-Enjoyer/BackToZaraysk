#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BTZContinuumAgentRecord.h"

class UBTZContinuumSettings;
class UBTZContinuumSubsystem;

/** Одна сторона offline-стычки: сквад или solo-бот. */
struct FBTZOfflineCombatSide
{
	TArray<int32> AgentIds;
	EBTZFactionId Faction = EBTZFactionId::None;
	int32 SquadId = 0;
	FVector Center = FVector::ZeroVector;
	float CombatPower = 0.f;
};

/**
 * Упрощённый offline-бой между записями Continuum (без pawn, NavMesh, перцепции).
 */
class BACKTOZARAYSK_API UBTZContinuumOfflineCombat
{
public:
	static int32 Evaluate(
		TMap<int32, FBTZContinuumAgentRecord>& Agents,
		const UBTZContinuumSettings& Settings,
		UBTZContinuumSubsystem& Subsystem);
};
