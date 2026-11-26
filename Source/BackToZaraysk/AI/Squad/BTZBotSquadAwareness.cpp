#include "BTZBotSquadAwareness.h"

#include "BTZBotSquad.h"
#include "BTZBotSquadMemberComponent.h"
#include "BTZBotSquadSettings.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Faction/BTZFactionLibrary.h"
#include "BackToZaraysk/Health/BTZKnockdownSettings.h"
#include "EngineUtils.h"

bool UBTZBotSquadAwareness::IsInSquad(const ABTZBotCharacter* Bot)
{
	if (!Bot)
	{
		return false;
	}
	const UBTZBotSquadMemberComponent* MC = Bot->GetSquadMemberComponent();
	return MC && MC->GetSquadId() != 0 && IsValid(MC->GetSquad());
}

ABTZBotSquad* UBTZBotSquadAwareness::GetSquad(const ABTZBotCharacter* Bot)
{
	if (!Bot)
	{
		return nullptr;
	}
	const UBTZBotSquadMemberComponent* MC = Bot->GetSquadMemberComponent();
	return MC ? MC->GetSquad() : nullptr;
}

bool UBTZBotSquadAwareness::SquadAnyMemberInActiveCombat(const ABTZBotSquad* Squad)
{
	if (!Squad)
	{
		return false;
	}

	const FBTZSquadBlackboard& BB = Squad->GetBlackboard();
	for (const FBTZSquadMemberSnapshot& Snap : BB.Members)
	{
		if (Snap.bIsDead)
		{
			continue;
		}

		const ABTZBotCharacter* Bot = Snap.Member.Get();
		AActor* Target = Snap.CombatTarget.Get();
		if (!Bot || !IsValid(Target))
		{
			continue;
		}

		const ABTZBaseCharacter* TargetChar = Cast<ABTZBaseCharacter>(Target);
		if (!TargetChar || TargetChar->IsDead())
		{
			continue;
		}

		if (UBTZFactionLibrary::QueryAttitudeBetweenCharacters(Bot, TargetChar) == EBTZAttitude::Hostile)
		{
			return true;
		}
	}

	return false;
}

bool UBTZBotSquadAwareness::SquadShouldEngageHostiles(const ABTZBotSquad* Squad)
{
	if (!Squad)
	{
		return false;
	}

	const FBTZSquadBlackboard& BB = Squad->GetBlackboard();
	if (!BB.SharedEnemy.IsValid())
	{
		return false;
	}

	const EBTZBotLongTermGoal Goal = Squad->GetSquadLongTermGoal();
	switch (Goal)
	{
	case EBTZBotLongTermGoal::KillTarget:
		return true;
	case EBTZBotLongTermGoal::Survive:
		return SquadAnyMemberInActiveCombat(Squad);
	case EBTZBotLongTermGoal::Money:
	case EBTZBotLongTermGoal::Trade:
	case EBTZBotLongTermGoal::RevealZone:
	case EBTZBotLongTermGoal::Migration:
		return SquadAnyMemberInActiveCombat(Squad);
	default:
		return SquadAnyMemberInActiveCombat(Squad);
	}
}

bool UBTZBotSquadAwareness::SquadAllowsOpportunisticLoot(const ABTZBotSquad* Squad)
{
	if (!Squad)
	{
		return false;
	}

	switch (Squad->GetSquadLongTermGoal())
	{
	case EBTZBotLongTermGoal::Money:
		return true;
	case EBTZBotLongTermGoal::Trade:
		return false;
	case EBTZBotLongTermGoal::RevealZone:
	case EBTZBotLongTermGoal::Migration:
	case EBTZBotLongTermGoal::Survive:
	case EBTZBotLongTermGoal::KillTarget:
	case EBTZBotLongTermGoal::None:
	default:
		return true;
	}
}

bool UBTZBotSquadAwareness::IsCoverOccupiedByAlly(
	const ABTZBotSquad* Squad,
	const ABTZBotCharacter* ExceptBot,
	const FVector& CoverLocation,
	const float MinSeparationCm)
{
	if (!Squad || CoverLocation.IsNearlyZero())
	{
		return false;
	}
	const float MinDistSq = FMath::Square(FMath::Max(50.f, MinSeparationCm));
	for (const FBTZSquadMemberSnapshot& Snap : Squad->GetBlackboard().Members)
	{
		if (Snap.bIsDead || !Snap.bInCover)
		{
			continue;
		}
		if (Snap.Member.Get() == ExceptBot)
		{
			continue;
		}
		if (FVector::DistSquared2D(Snap.CoverLocation, CoverLocation) < MinDistSq)
		{
			return true;
		}
	}
	return false;
}

float UBTZBotSquadAwareness::GetRoleFollowDistanceCm(const EBTZBotSquadRole Role)
{
	switch (Role)
	{
	case EBTZBotSquadRole::Sniper: return 480.f;
	case EBTZBotSquadRole::Medic: return 420.f;
	case EBTZBotSquadRole::Heavy: return 300.f;
	case EBTZBotSquadRole::Support: return 340.f;
	case EBTZBotSquadRole::Engineer: return 360.f;
	case EBTZBotSquadRole::Leader: return 0.f;
	default: return 280.f;
	}
}

bool UBTZBotSquadAwareness::ComputeFollowSlotGoal(
	const ABTZBotCharacter* Bot,
	const ABTZBotSquad* Squad,
	FVector& OutGoal)
{
	if (!Bot || !Squad)
	{
		return false;
	}

	const ABTZBotCharacter* Leader = Squad->GetLeader();
	if (!IsValid(Leader) || Leader == Bot)
	{
		return false;
	}

	const FVector LeaderLoc = Leader->GetActorLocation();
	FVector ToThreat = FVector::ZeroVector;
	if (AActor* Enemy = Squad->GetBlackboard().SharedEnemy.Get())
	{
		ToThreat = (Enemy->GetActorLocation() - LeaderLoc).GetSafeNormal2D();
	}
	if (ToThreat.IsNearlyZero())
	{
		ToThreat = Leader->GetActorForwardVector().GetSafeNormal2D();
	}

	const float FollowDist = GetRoleFollowDistanceCm(Bot->GetSquadRole());
	const int32 SlotHash = Bot->GetSquadMemberComponent() ? Bot->GetSquadMemberComponent()->GetSquadId() ^ static_cast<int32>(Bot->GetSquadRole()) : 0;
	const float SideSign = (SlotHash & 1) ? 1.f : -1.f;
	const FVector Right = FVector::CrossProduct(FVector::UpVector, ToThreat).GetSafeNormal();
	const float Lateral = 120.f * SideSign;

	OutGoal = LeaderLoc - ToThreat * FollowDist + Right * Lateral;
	return true;
}

float UBTZBotSquadAwareness::GetRoleCombatDistanceMul(const EBTZBotSquadRole Role)
{
	const UBTZBotSquadSettings* Settings = UBTZBotSquadSettings::Get();
	switch (Role)
	{
	case EBTZBotSquadRole::Assault:
		return Settings ? Settings->AssaultAdvanceDistanceMul : 0.82f;
	case EBTZBotSquadRole::Sniper:
		return Settings ? Settings->SniperAdvanceDistanceMul : 1.22f;
	case EBTZBotSquadRole::Medic:
		return 1.15f;
	case EBTZBotSquadRole::Heavy:
		return 1.08f;
	case EBTZBotSquadRole::Support:
		return 1.05f;
	default:
		return 1.f;
	}
}

bool UBTZBotSquadAwareness::ComputeFlankGoal(
	const ABTZBotCharacter* Bot,
	const ABTZBotSquad* Squad,
	const bool bFlankLeft,
	FVector& OutGoal)
{
	if (!Bot || !Squad)
	{
		return false;
	}

	const FBTZSquadBlackboard& BB = Squad->GetBlackboard();
	FVector Focus = BB.SharedEnemyLastKnown;
	if (AActor* Enemy = BB.SharedEnemy.Get())
	{
		Focus = Enemy->GetActorLocation();
	}
	if (Focus.IsNearlyZero())
	{
		if (const ABTZBotCharacter* Leader = Squad->GetLeader())
		{
			Focus = Leader->GetActorLocation() + Leader->GetActorForwardVector() * 400.f;
		}
		else
		{
			return false;
		}
	}

	FVector Anchor = Focus;
	if (const ABTZBotCharacter* Leader = Squad->GetLeader())
	{
		Anchor = (Leader->GetActorLocation() + Focus) * 0.5f;
	}

	const FVector ToEnemy = (Focus - Anchor).GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, ToEnemy).GetSafeNormal();
	const float Sign = bFlankLeft ? -1.f : 1.f;

	const UBTZBotSquadSettings* Settings = UBTZBotSquadSettings::Get();
	const float Lateral = Settings ? Settings->FlankLateralOffsetCm : 520.f;
	const float Forward = Settings ? Settings->FlankForwardOffsetCm : 280.f;

	OutGoal = Anchor + Right * Sign * Lateral + ToEnemy * Forward;
	return true;
}

bool UBTZBotSquadAwareness::IsFlankOrderTaken(
	const ABTZBotSquad* Squad,
	const EBTZSquadOrder FlankOrder,
	const ABTZBotCharacter* ExceptBot)
{
	if (!Squad)
	{
		return false;
	}
	for (const FBTZSquadMemberSnapshot& Snap : Squad->GetBlackboard().Members)
	{
		if (Snap.bIsDead || Snap.Member.Get() == ExceptBot)
		{
			continue;
		}
		if (Snap.SquadOrder == FlankOrder)
		{
			return true;
		}
	}
	return false;
}

ABTZBotCharacter* UBTZBotSquadAwareness::FindWoundedAllyNeedingAssist(
	const ABTZBotSquad* Squad,
	const float HealthRatioThreshold)
{
	if (!Squad)
	{
		return nullptr;
	}

	ABTZBotCharacter* Best = nullptr;
	float BestHealth = 2.f;
	for (const FBTZSquadMemberSnapshot& Snap : Squad->GetBlackboard().Members)
	{
		if (Snap.bIsDead || Snap.Role == EBTZBotSquadRole::Medic)
		{
			continue;
		}
		ABTZBotCharacter* Ally = Snap.Member.Get();
		if (!IsValid(Ally))
		{
			continue;
		}
		if (Snap.HealthRatio >= HealthRatioThreshold)
		{
			continue;
		}
		if (Snap.HealthRatio < BestHealth)
		{
			BestHealth = Snap.HealthRatio;
			Best = Ally;
		}
	}
	return Best;
}

ABTZBotCharacter* UBTZBotSquadAwareness::FindKnockedDownAllyNeedingRevive(const ABTZBotSquad* Squad)
{
	if (!Squad)
	{
		return nullptr;
	}

	for (const FBTZSquadMemberSnapshot& Snap : Squad->GetBlackboard().Members)
	{
		if (Snap.bIsDead || !Snap.bIsKnockedDown)
		{
			continue;
		}
		if (ABTZBotCharacter* Ally = Snap.Member.Get())
		{
			return Ally;
		}
	}
	return nullptr;
}

ABTZBaseCharacter* UBTZBotSquadAwareness::FindKnockedDownCharacterNearMedic(
	const ABTZBotCharacter* Medic,
	const float SearchRadiusCm)
{
	if (!IsValid(Medic))
	{
		return nullptr;
	}

	const float Radius = FMath::Max(SearchRadiusCm, 100.f);

	ABTZBaseCharacter* Best = nullptr;
	float BestDistSq = Radius * Radius;
	const FVector MedicLoc = Medic->GetActorLocation();

	for (TActorIterator<ABTZBaseCharacter> It(Medic->GetWorld()); It; ++It)
	{
		ABTZBaseCharacter* Ch = *It;
		if (!IsValid(Ch) || Ch == Medic || !Ch->IsKnockedDown())
		{
			continue;
		}
		if (!UBTZKnockdownSettings::CanMedicSearchKnockdownTarget(Medic, Ch, Radius))
		{
			continue;
		}
		const FVector TargetLoc = UBTZKnockdownSettings::GetKnockdownInteractPoint(Ch);
		const float DistSq = FVector::DistSquared(MedicLoc, TargetLoc);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Ch;
		}
	}
	return Best;
}
