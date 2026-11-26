#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadTypes.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BTZBotSquad.generated.h"

class ABTZBotCharacter;
class UBTZBotSquadMemberComponent;

UCLASS(NotBlueprintable)
class BACKTOZARAYSK_API ABTZBotSquad : public AActor
{
	GENERATED_BODY()

public:
	ABTZBotSquad();

	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintPure, Category = "Squad")
	int32 GetSquadId() const { return SquadId; }

	UFUNCTION(BlueprintPure, Category = "Squad")
	int32 GetSquadSeed() const { return SquadSeed; }

	UFUNCTION(BlueprintPure, Category = "Squad")
	int32 GetAliveMemberCount() const;

	UFUNCTION(BlueprintPure, Category = "Squad")
	ABTZBotCharacter* GetLeader() const;

	UFUNCTION(BlueprintPure, Category = "Squad")
	const FBTZSquadBlackboard& GetBlackboard() const { return Blackboard; }

	UFUNCTION(BlueprintPure, Category = "Squad")
	EBTZBotLongTermGoal GetSquadLongTermGoal() const { return SquadLongTermGoal; }

	/** Сервер: задать цель сквада (Continuum anchor, внешний драйвер). */
	void AuthoritySetSquadLongTermGoal(EBTZBotLongTermGoal NewGoal);

	UFUNCTION(BlueprintPure, Category = "Squad")
	int32 GetInitialMemberCount() const { return InitialMemberCount; }

	UFUNCTION(BlueprintPure, Category = "Squad")
	EBTZFactionId GetFactionId() const { return FactionId; }

	UFUNCTION(BlueprintPure, Category = "Squad")
	bool IsIncomplete() const;

	UFUNCTION(BlueprintPure, Category = "Squad")
	bool IsMergeInProgress() const { return bMergeInProgress; }

	UFUNCTION(BlueprintPure, Category = "Squad")
	ABTZBotSquad* GetMergePartner() const { return MergePartner.Get(); }

	UFUNCTION(BlueprintPure, Category = "Squad")
	bool CanParticipateInMerge() const;

	void InitializeSquad(
		int32 InSquadId,
		int32 InSquadSeed,
		const FVector& InRallyPoint,
		int32 InInitialMemberCount,
		EBTZFactionId InFactionId);

	void AuthorityRegisterMember(ABTZBotCharacter* Bot, EBTZBotSquadRole InitialRole);

	/** После спавна всех ботов: назначить лидера (если нет) и роли, обновить модификаторы. */
	void AuthorityFinalizeSquad();

	void AuthorityOnMemberDied(ABTZBotCharacter* Bot);

	/** Continuum offline (despawn): член уходит из Members без смерти сквада. */
	void AuthorityContinuumDetachMember(ABTZBotCharacter* Bot);

	/** Continuum online (respawn): вернуть бота в сквад. */
	void AuthorityContinuumReattachMember(ABTZBotCharacter* Bot, EBTZBotSquadRole InRole);

	/** Continuum offline combat: член сквада погиб без pawn (despawn-режим). */
	void AuthorityOnContinuumOfflineMemberDied();

	UFUNCTION(BlueprintPure, Category = "Squad")
	int32 GetContinuumOfflineMemberCount() const { return ContinuumOfflineMemberCount; }

	UFUNCTION(BlueprintCallable, Category = "Squad")
	void AuthorityRefreshAllMemberModifiers();

	/** Начать объединение с партнёрским сквадом (сервер). */
	void AuthorityBeginMergeWith(ABTZBotSquad* Partner);

	/** Завершить объединение: Host поглощает Guest (сервер). */
	void AuthorityCompleteMergeWith(ABTZBotSquad* Guest);

	/** Отменить попытку объединения (сервер). */
	void AuthorityCancelMerge();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Squad")
	int32 SquadId = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Squad")
	int32 SquadSeed = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Squad")
	FVector RallyPoint = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Squad")
	TWeakObjectPtr<ABTZBotCharacter> Leader;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Squad")
	FBTZSquadBlackboard Blackboard;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Squad")
	EBTZBotLongTermGoal SquadLongTermGoal = EBTZBotLongTermGoal::None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Squad")
	int32 InitialMemberCount = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Squad")
	EBTZFactionId FactionId = EBTZFactionId::Neutral;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Squad")
	TWeakObjectPtr<ABTZBotSquad> MergePartner;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Squad")
	bool bMergeInProgress = false;

	UPROPERTY(EditAnywhere, Category = "Squad", meta = (ClampMin = "0.05"))
	float BlackboardUpdateInterval = 0.25f;

	float BlackboardAccum = 0.f;
	float LeaderChangedUntilTime = 0.f;
	float MergeCooldownUntilTime = 0.f;

	TArray<TWeakObjectPtr<ABTZBotCharacter>> Members;

	int32 ContinuumOfflineMemberCount = 0;

	void AuthorityOnLeaderEliminated();
	void AuthorityPromoteRandomMemberToLeader();
	void AuthoritySyncLongTermGoalFromLeader(ABTZBotCharacter* LeaderBot);
	void AuthorityAbsorbSquad(ABTZBotSquad* Guest, ABTZBotCharacter* WinningLeader, ABTZBotCharacter* LosingLeader);
	void AuthorityDetachMember(ABTZBotCharacter* Bot);
	void AuthorityApplyPostMergeState();
	void AuthorityStartMergeCooldown();
	void UpdateDoctrineFromGoalAndThreat();
	static EBTZBotSquadRole PickRandomNonLeaderRole(const int32 Seed);
	void UpdateBlackboard();
	void AssignSquadOrders();
	void DrawSquadDebug() const;
	void CollectMemberSnapshot(ABTZBotCharacter* Bot, UBTZBotSquadMemberComponent* MemberComp, FBTZSquadMemberSnapshot& OutSnap) const;

	static bool IsValidLivingMember(const ABTZBotCharacter* Bot);
};
