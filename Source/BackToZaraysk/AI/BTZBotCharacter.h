#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Characters/PlayerCharacter.h"
#include "BackToZaraysk/AI/Loadout/BTZBotRankTypes.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumTypes.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadTypes.h"
#include "BTZBotCharacter.generated.h"

class UBTZBotLoadoutProfile;
class UBTZBotLootComponent;
class UBTZBotBehaviorArchetype;
class UBTZBotSquadMemberComponent;
class UBTZNarrativeParticipantComponent;
class UBTZBotTradeComponent;

/**
 * Minimal bot character with the same movement abilities as player (inherits PlayerCharacter).
 * Controlled by ABTZAIController, replicated like any other character.
 */
UCLASS(Blueprintable)
class BACKTOZARAYSK_API ABTZBotCharacter : public APlayerCharacter
{
	GENERATED_BODY()

public:
	ABTZBotCharacter(const FObjectInitializer& ObjectInitializer);

	/** Align AI sight "view direction" with +Y axis of the bot mesh. */
	virtual void GetActorEyesViewPoint(FVector& OutLocation, FRotator& OutRotation) const override;

	virtual void BeginPlay() override;

	virtual void AuthorityDie(AActor* DamageCauser) override;

	virtual void AuthorityEnterKnockdown(AActor* DamageCauser) override;

	virtual void AuthorityReviveFromKnockdown(AActor* Rescuer) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Squad")
	UBTZBotSquadMemberComponent* GetSquadMemberComponent() const { return SquadMemberComponent; }

	UFUNCTION(BlueprintPure, Category = "Squad")
	EBTZBotSquadRole GetSquadRole() const;

	void SetSquadRole(EBTZBotSquadRole NewRole);

	UFUNCTION(BlueprintPure, Category = "Continuum")
	FBTZContinuumAgentId GetContinuumAgentId() const { return ContinuumAgentId; }

	void AuthoritySetContinuumAgentId(FBTZContinuumAgentId NewId);

	UFUNCTION(BlueprintPure, Category = "Continuum")
	bool IsContinuumSuspended() const { return bContinuumSuspended; }

	void AuthoritySetContinuumSuspended(bool bSuspended);

	/** Сервер: остановить ИИ и повернуться к игроку на время диалога. */
	void AuthorityEnterDialogue(AActor* Interlocutor);

	/** Сервер: вернуть обычное поведение после диалога. */
	void AuthorityLeaveDialogue();

	/** Ранг для выбора профиля лода (пока заглушка — Regular). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Loadout")
	EBTZBotRank BotRank = EBTZBotRank::Regular;

	/** Если задан — используется вместо записи в Project Settings → BTZ Bot Loadout. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loadout")
	TObjectPtr<UBTZBotLoadoutProfile> LoadoutProfileOverride = nullptr;

	/** Принудительный архетип поведения (приоритет над loadout и реестром). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behavior")
	TObjectPtr<UBTZBotBehaviorArchetype> BehaviorArchetypeOverride = nullptr;

	/** Выдать лод при спавне на сервере. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loadout")
	bool bApplyLoadoutOnSpawn = true;

	/** Ненулевой seed для воспроизводимого лута; 0 = случайный. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loadout")
	int32 LoadoutRandomSeed = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Loot")
	TObjectPtr<UBTZBotLootComponent> BotLootComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Squad")
	TObjectPtr<UBTZBotSquadMemberComponent> SquadMemberComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Narrative")
	TObjectPtr<UBTZNarrativeParticipantComponent> NarrativeParticipantComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Economy")
	TObjectPtr<UBTZBotTradeComponent> BotTradeComponent = nullptr;

	UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category = "Squad")
	EBTZBotSquadRole SquadRole = EBTZBotSquadRole::Assault;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	FBTZContinuumAgentId ContinuumAgentId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	bool bContinuumSuspended = false;
};

