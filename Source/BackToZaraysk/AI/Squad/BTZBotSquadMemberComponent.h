#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadTypes.h"
#include "BTZBotSquadMemberComponent.generated.h"

class ABTZBotSquad;
class ABTZBotCharacter;
class ABTZBaseCharacter;

UCLASS(ClassGroup = (AI), meta = (BlueprintSpawnableComponent))
class BACKTOZARAYSK_API UBTZBotSquadMemberComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBTZBotSquadMemberComponent();

	UFUNCTION(BlueprintPure, Category = "Squad")
	int32 GetSquadId() const { return SquadId; }

	UFUNCTION(BlueprintPure, Category = "Squad")
	EBTZBotSquadRole GetSquadRole() const { return SquadRole; }

	UFUNCTION(BlueprintPure, Category = "Squad")
	EBTZSquadOrder GetSquadOrder() const { return SquadOrder; }

	UFUNCTION(BlueprintPure, Category = "Squad")
	ABTZBotSquad* GetSquad() const { return Squad.Get(); }

	UFUNCTION(BlueprintPure, Category = "Squad")
	bool IsSquadLeader() const { return SquadRole == EBTZBotSquadRole::Leader; }

	FVector GetReportedCoverLocation() const { return ReportedCoverLocation; }
	bool GetReportedInCover() const { return bReportedInCover; }

	void AuthorityBindSquad(ABTZBotSquad* InSquad, EBTZBotSquadRole InRole);
	void AuthorityUnbindSquad();
	void AuthoritySetSquadRole(EBTZBotSquadRole NewRole);
	void AuthoritySetSquadOrder(EBTZSquadOrder NewOrder);

	void AuthoritySetAssistTarget(ABTZBaseCharacter* Ally);
	ABTZBaseCharacter* GetAssistTarget() const { return AssistTarget.Get(); }

	void ReportCoverState(bool bInCover, const FVector& CoverLocation);

	void AuthorityReportCombatTarget(AActor* Target, const FVector& LastKnownLocation);

	AActor* GetReportedCombatTarget() const { return ReportedCombatTarget.Get(); }
	FVector GetReportedLastKnownEnemy() const { return ReportedLastKnownEnemy; }

	UFUNCTION(BlueprintPure, Category = "Squad")
	FVector GetHoldAnchor() const { return HoldAnchor; }

	UFUNCTION(BlueprintPure, Category = "Squad")
	bool HasHoldAnchor() const { return bHasHoldAnchor; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Squad")
	int32 SquadId = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Squad")
	EBTZBotSquadRole SquadRole = EBTZBotSquadRole::Assault;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Squad")
	EBTZSquadOrder SquadOrder = EBTZSquadOrder::FollowLeader;

	UPROPERTY(Transient)
	TWeakObjectPtr<ABTZBotSquad> Squad;

	FVector ReportedCoverLocation = FVector::ZeroVector;
	bool bReportedInCover = false;

	FVector HoldAnchor = FVector::ZeroVector;
	bool bHasHoldAnchor = false;

	TWeakObjectPtr<AActor> ReportedCombatTarget;
	FVector ReportedLastKnownEnemy = FVector::ZeroVector;

	UPROPERTY(Transient)
	TWeakObjectPtr<ABTZBaseCharacter> AssistTarget;
};
