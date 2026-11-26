#include "BTZBotCombatVisibility.h"

#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Faction/BTZFactionLibrary.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"

namespace BTZBotCombatVisibilityPrivate
{
	static FVector GetObserverLookDirection2D(const AActor* Observer)
	{
		if (!Observer)
		{
			return FVector::ForwardVector;
		}
		if (const APawn* ObserverPawn = Cast<APawn>(Observer))
		{
			if (const AController* Controller = ObserverPawn->GetController())
			{
				return Controller->GetControlRotation().Vector().GetSafeNormal2D();
			}
		}
		return Observer->GetActorForwardVector().GetSafeNormal2D();
	}
}

FVector UBTZBotCombatVisibility::GetCombatEyeLocation(const AActor* Actor, const float EyeHeightCm)
{
	if (!Actor)
	{
		return FVector::ZeroVector;
	}
	return Actor->GetActorLocation() + FVector(0.f, 0.f, EyeHeightCm);
}

bool UBTZBotCombatVisibility::HasClearVisibilityTrace(
	const UObject* WorldContextObject,
	const FVector& From,
	const FVector& To,
	const AActor* IgnoreA,
	const AActor* IgnoreB)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BTZBotCombatVis), false);
	if (IgnoreA)
	{
		Params.AddIgnoredActor(IgnoreA);
	}
	if (IgnoreB)
	{
		Params.AddIgnoredActor(IgnoreB);
	}

	const bool bHit = World->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params);
	return !bHit;
}

bool UBTZBotCombatVisibility::BotHasLineOfSightToTarget(
	const AActor* Bot,
	const AActor* Target,
	const float EyeHeightCm)
{
	if (!IsValid(Bot) || !IsValid(Target))
	{
		return false;
	}
	const FVector From = GetCombatEyeLocation(Bot, EyeHeightCm);
	const FVector To = GetCombatEyeLocation(Target, EyeHeightCm);
	// В упор трассировка часто бьёт в капсулу/оружие — считаем цель видимой.
	const float Dist = FVector::Dist(From, To);
	if (Dist <= 120.f)
	{
		return true;
	}
	return HasClearVisibilityTrace(Bot, From, To, Bot, Target);
}

bool UBTZBotCombatVisibility::ObserverSeesSubject(
	const AActor* Observer,
	const AActor* Subject,
	const float PeripheralHalfAngleDegrees,
	const float EyeHeightCm,
	const bool bRequireFacingCone)
{
	if (!IsValid(Observer) || !IsValid(Subject))
	{
		return false;
	}

	const FVector ObserverLoc = GetCombatEyeLocation(Observer, EyeHeightCm);
	const FVector SubjectLoc = GetCombatEyeLocation(Subject, EyeHeightCm);
	if (!HasClearVisibilityTrace(Observer, ObserverLoc, SubjectLoc, Observer, Subject))
	{
		return false;
	}

	if (!bRequireFacingCone)
	{
		return true;
	}

	// AI с фокусом на цели считаем «смотрящим» на неё (тело может отставать от ControlRotation).
	if (const APawn* ObserverPawn = Cast<APawn>(Observer))
	{
		if (const AAIController* AIC = Cast<AAIController>(ObserverPawn->GetController()))
		{
			if (AIC->GetFocusActor() == Subject)
			{
				return true;
			}
		}
	}

	const FVector ToSubject = (SubjectLoc - ObserverLoc).GetSafeNormal2D();
	if (ToSubject.IsNearlyZero())
	{
		return true;
	}

	const FVector Forward = BTZBotCombatVisibilityPrivate::GetObserverLookDirection2D(Observer);
	if (Forward.IsNearlyZero())
	{
		return true;
	}
	const float Dot = FVector::DotProduct(Forward, ToSubject);
	const float CosThreshold = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(PeripheralHalfAngleDegrees, 5.f, 179.f)));
	return Dot >= CosThreshold;
}

bool UBTZBotCombatVisibility::ThreatSeesBot(
	const AActor* Bot,
	const AActor* Threat,
	const float ThreatPeripheralHalfAngleDegrees,
	const float EyeHeightCm)
{
	return ObserverSeesSubject(Threat, Bot, ThreatPeripheralHalfAngleDegrees, EyeHeightCm, true);
}

bool UBTZBotCombatVisibility::ThreatHasLineOfSightToLocation(
	const AActor* Threat,
	const FVector& WorldLocation,
	const AActor* BotToIgnore,
	const float EyeHeightCm)
{
	if (!IsValid(Threat))
	{
		return false;
	}
	const FVector From = GetCombatEyeLocation(Threat, EyeHeightCm);
	const FVector To = WorldLocation + FVector(0.f, 0.f, EyeHeightCm);
	return HasClearVisibilityTrace(Threat, From, To, Threat, BotToIgnore);
}

bool UBTZBotCombatVisibility::ThreatHasLineOfSightToBodyAtLocation(
	const AActor* Threat,
	const AActor* Bot,
	const FVector& BotWorldLocation,
	const float EyeHeightCm)
{
	if (!IsValid(Threat) || !IsValid(Bot))
	{
		return false;
	}

	float Radius = 34.f;
	float HalfHeight = 88.f;
	if (const UCapsuleComponent* Capsule = Bot->FindComponentByClass<UCapsuleComponent>())
	{
		Radius = FMath::Max(10.f, Capsule->GetScaledCapsuleRadius());
		HalfHeight = FMath::Max(40.f, Capsule->GetScaledCapsuleHalfHeight());
	}

	const FVector From = GetCombatEyeLocation(Threat, EyeHeightCm);
	const FVector ToCenter = BotWorldLocation + FVector(0.f, 0.f, EyeHeightCm);
	const FVector ThreatToBot2D = (BotWorldLocation - Threat->GetActorLocation()).GetSafeNormal2D();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, ThreatToBot2D).GetSafeNormal();
	const FVector Samples[] = {
		ToCenter,
		BotWorldLocation + FVector(0.f, 0.f, FMath::Min(HalfHeight * 1.45f, EyeHeightCm + 45.f)),
		BotWorldLocation + FVector(0.f, 0.f, FMath::Max(30.f, EyeHeightCm * 0.55f)),
		ToCenter + Side * Radius,
		ToCenter - Side * Radius
	};

	for (const FVector& To : Samples)
	{
		if (HasClearVisibilityTrace(Threat, From, To, Threat, Bot))
		{
			return true;
		}
	}
	return false;
}

bool UBTZBotCombatVisibility::IsLocationOnThreatFireLine(
	const AActor* Threat,
	const AActor* Bot,
	const FVector& BotWorldLocation,
	const float FireLineWidthCm,
	const float EyeHeightCm)
{
	if (!IsValid(Threat) || !IsValid(Bot))
	{
		return false;
	}

	const FVector ThreatLoc = Threat->GetActorLocation();
	const FVector CurrentBotLoc = Bot->GetActorLocation();
	const FVector FireLine = (CurrentBotLoc - ThreatLoc);
	const float LineLen2D = FireLine.Size2D();
	if (LineLen2D <= KINDA_SMALL_NUMBER)
	{
		return true;
	}

	const FVector FireDir = FireLine.GetSafeNormal2D();
	const FVector ToCandidate = BotWorldLocation - ThreatLoc;
	const float Along = FVector::DotProduct(ToCandidate, FireDir);
	if (Along < 0.f || Along > LineLen2D + FireLineWidthCm)
	{
		return false;
	}

	const FVector Closest = ThreatLoc + FireDir * Along;
	const float LateralDist = FVector::Dist2D(Closest, BotWorldLocation);
	if (LateralDist > FMath::Max(10.f, FireLineWidthCm))
	{
		return false;
	}

	return ThreatHasLineOfSightToLocation(Threat, BotWorldLocation, Bot, EyeHeightCm);
}

bool UBTZBotCombatVisibility::IsCoverLocationFromThreat(
	const AActor* Bot,
	const AActor* Threat,
	const FVector& BotWorldLocation,
	const float FireLineWidthCm,
	const float EyeHeightCm)
{
	if (!IsValid(Bot) || !IsValid(Threat))
	{
		return false;
	}
	return !ThreatHasLineOfSightToBodyAtLocation(Threat, Bot, BotWorldLocation, EyeHeightCm)
		&& !IsLocationOnThreatFireLine(Threat, Bot, BotWorldLocation, FireLineWidthCm, EyeHeightCm);
}

bool UBTZBotCombatVisibility::IsWithinCloseEngagementRange(
	const AActor* A,
	const AActor* B,
	const float MinDistanceCm,
	const float MaxDistanceCm)
{
	if (!IsValid(A) || !IsValid(B))
	{
		return false;
	}
	const float Dist = FVector::Dist(A->GetActorLocation(), B->GetActorLocation());
	return Dist >= MinDistanceCm && Dist <= MaxDistanceCm;
}

bool UBTZBotCombatVisibility::CanBotFireAtCombatTarget(
	const AActor* Bot,
	const AActor* Target,
	const float MaxFireDistanceCm,
	const float CloseEngageMinDistanceCm,
	const float CloseEngageMaxDistanceCm,
	const float ThreatPeripheralHalfAngleDegrees)
{
	if (!IsValid(Bot) || !IsValid(Target))
	{
		return false;
	}

	const float Dist = FVector::Dist(Bot->GetActorLocation(), Target->GetActorLocation());
	if (Dist > MaxFireDistanceCm)
	{
		return false;
	}

	// Достаточно геометрической видимости бота на цель (360°, в т.ч. в упор и в спину).
	(void)CloseEngageMinDistanceCm;
	(void)CloseEngageMaxDistanceCm;
	(void)ThreatPeripheralHalfAngleDegrees;
	return BotHasLineOfSightToTarget(Bot, Target);
}

bool UBTZBotCombatVisibility::IsVisibleCombatThreat(
	const AActor* Bot,
	const AActor* Threat,
	const float ThreatPeripheralHalfAngleDegrees)
{
	if (!IsValid(Bot) || !IsValid(Threat))
	{
		return false;
	}
	if (!UBTZFactionLibrary::ShouldTreatAsCombatTarget(Bot, Threat))
	{
		return false;
	}
	if (const ABTZBaseCharacter* ThreatChar = Cast<ABTZBaseCharacter>(Threat))
	{
		if (ThreatChar->IsDead())
		{
			return false;
		}
	}
	if (ThreatSeesBot(Bot, Threat, ThreatPeripheralHalfAngleDegrees))
	{
		return true;
	}
	return BotHasLineOfSightToTarget(Bot, Threat);
}
