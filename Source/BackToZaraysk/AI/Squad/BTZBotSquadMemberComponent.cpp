#include "BTZBotSquadMemberComponent.h"

#include "BTZBotSquad.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/Characters/BTZBaseCharacter.h"

UBTZBotSquadMemberComponent::UBTZBotSquadMemberComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UBTZBotSquadMemberComponent::AuthorityBindSquad(ABTZBotSquad* InSquad, const EBTZBotSquadRole InRole)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !InSquad)
	{
		return;
	}
	Squad = InSquad;
	SquadId = InSquad->GetSquadId();
	SquadRole = InRole;
	if (ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetOwner()))
	{
		Bot->SetSquadRole(InRole);
	}
}

void UBTZBotSquadMemberComponent::AuthorityUnbindSquad()
{
	Squad = nullptr;
	SquadId = 0;
	SquadOrder = EBTZSquadOrder::None;
}

void UBTZBotSquadMemberComponent::AuthoritySetSquadRole(const EBTZBotSquadRole NewRole)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	SquadRole = NewRole;
	if (ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetOwner()))
	{
		Bot->SetSquadRole(NewRole);
	}
}

void UBTZBotSquadMemberComponent::AuthoritySetSquadOrder(const EBTZSquadOrder NewOrder)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	if (NewOrder == EBTZSquadOrder::HoldPosition && SquadOrder != EBTZSquadOrder::HoldPosition)
	{
		if (const AActor* Owner = GetOwner())
		{
			HoldAnchor = Owner->GetActorLocation();
			bHasHoldAnchor = true;
		}
	}

	SquadOrder = NewOrder;
}

void UBTZBotSquadMemberComponent::AuthorityReportCombatTarget(AActor* Target, const FVector& LastKnownLocation)
{
	ReportedCombatTarget = Target;
	ReportedLastKnownEnemy = LastKnownLocation;
}

void UBTZBotSquadMemberComponent::AuthoritySetAssistTarget(ABTZBaseCharacter* Ally)
{
	AssistTarget = Ally;
}

void UBTZBotSquadMemberComponent::ReportCoverState(const bool bInCover, const FVector& CoverLocation)
{
	bReportedInCover = bInCover;
	ReportedCoverLocation = CoverLocation;
}
