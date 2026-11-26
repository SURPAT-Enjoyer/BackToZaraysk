#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumTradeTypes.h"
#include "BackToZaraysk/AI/Economy/BTZBotQuestTypes.h"
#include "BackToZaraysk/AI/Economy/BTZBotTradeTypes.h"
#include "BackToZaraysk/AI/Loadout/BTZBotRankTypes.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadTypes.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BTZContinuumTypes.h"
#include "BTZContinuumAgentRecord.generated.h"

class ABTZBotCharacter;
class ABTZBotSquad;
class ABTZContinuumAnchor;
class UBTZBotBehaviorArchetype;

/**
 * Каноническое состояние агента в Continuum (аналог server-side записи в persistent sim).
 * Online pawn — лишь представление; запись живёт при offline/despawn.
 */
USTRUCT(BlueprintType)
struct FBTZContinuumAgentRecord
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	FBTZContinuumAgentId AgentId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	EBTZContinuumPresence Presence = EBTZContinuumPresence::Online;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	FVector WorldLocation = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	FName CurrentMapId = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	int32 PendingTravelSpawnZoneId = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	float InterMapTravelRemainingSec = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	float InterMapTravelTotalSec = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	FName InterMapTravelOriginMapId = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	FName InterMapTravelDestinationMapId = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	float SpawnYawDegrees = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	TSubclassOf<ABTZBotCharacter> BotClass;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	bool bApplyLoadoutOnSpawn = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	TObjectPtr<UBTZBotBehaviorArchetype> BehaviorArchetypeOverride;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	EBTZFactionId FactionId = EBTZFactionId::Neutral;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	EBTZSpeciesId SpeciesId = EBTZSpeciesId::Human;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	EBTZBotRank BotRank = EBTZBotRank::Regular;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	int32 LoadoutRandomSeed = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	EBTZBotLongTermGoal SpawnLongTermGoal = EBTZBotLongTermGoal::None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	EBTZBotLongTermGoal ActiveLongTermGoal = EBTZBotLongTermGoal::None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	int32 SquadId = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	EBTZBotSquadRole SquadRole = EBTZBotSquadRole::Assault;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	float HealthRatio = 1.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	bool bFollowsSquadLongTermGoal = false;

	/** Якорь Continuum (smart terrain), 0 = не привязан. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	int32 AnchorId = 0;

	/**
	 * Целевой якорь дальнего перехода (по GoalValue).
	 * 0 = нет; бот/сквад идёт к центру якоря, затем rebind.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Anchor")
	int32 PendingAnchorTravelId = 0;

	/** Назначенная Continuum Job Point (NAME_None = нет). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Job")
	FName AssignedJobId = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Job")
	float JobTimeAccumGameMinutes = 0.f;

	/** Текущий path-узел (NodeId) при pathMode. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Job")
	FName JobPathNodeId = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Job")
	int32 JobPathLookIndex = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Job")
	float JobPathDwellRemainingSec = 0.f;

	/** +1 / -1 для PingPong. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Job")
	int32 JobPathDirection = 1;

	/** После combat/assist — попытка вернуться на AssignedJobId. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Job")
	bool bJobInterrupted = false;

	/**
	 * Бот дошёл до центра Job Point и может выполнять работу (montage / path).
	 * false = сначала идём к центру Job Point.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Job")
	bool bJobEnteredWork = false;

	/**
	 * Bootstrap: WorldLocation пока хранит RelativeLocation от SpawnAnchor.
	 * Сбрасывается после ResolveLocationFromAnchor.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	bool bResolveLocationFromAnchor = false;

	/** Прямая ссылка на якорь (не сериализуется; устойчива к порядку BeginPlay). */
	UPROPERTY(Transient)
	TWeakObjectPtr<ABTZContinuumAnchor> BoundAnchor;

	/** Offline: текущая цель движения (мировые координаты). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Offline")
	FVector OfflineMoveGoal = FVector::ZeroVector;

	/** Offline: индекс точки патруля для циклического обхода. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Offline")
	int32 OfflinePatrolPointIndex = 0;

	/** Текущая зона Zone Graph (0 = неизвестна). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Zone")
	int32 CurrentZoneId = 0;

	/** Offline: целевая зона перехода по графу. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Zone")
	int32 TargetZoneId = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Zone")
	float OfflineZoneTravelRemainingSec = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Zone")
	float OfflineZoneTravelTotalSec = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Zone")
	FVector OfflineZoneTravelOrigin = FVector::ZeroVector;

	/** Точка прибытия (портал); Zero = центр целевой зоны. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Zone")
	FVector OfflineZoneTravelArrivalLocation = FVector::ZeroVector;

	UPROPERTY(Transient)
	TWeakObjectPtr<ABTZBotCharacter> OnlinePawn;

	/** Сквад для rebind после despawn (не сериализуется). */
	UPROPERTY(Transient)
	TWeakObjectPtr<ABTZBotSquad> BoundSquad;

	/** Доля лута, оставшаяся в записи (1 = полный loadout, 0 = пусто). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Economy")
	float LootRemainingRatio = 1.f;

	/** Базовое число предметов после первого снимка/loadout (для пересчёта ratio). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Economy")
	int32 LootBaselineItemCount = 0;

	/** Труп полностью облутаен (offline или игроком). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Economy")
	bool bCorpseFullyLooted = false;

	/** Зона недавно затронута offline-боем (облегчённый флаг «облутаено»). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Economy")
	bool bZoneCombatLooted = false;

	/** Сюжетный NPC — не участвует в abstract offline combat. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Narrative")
	bool bStoryCritical = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Economy")
	double LastTradeTimeSeconds = 0.0;

	/** Abstract-снимок экономики (offline trade). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Trade")
	int32 AbstractCurrency = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Trade")
	int32 AbstractFoodStacks = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Trade")
	int32 AbstractMedicalStacks = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Trade")
	int32 AbstractSellableJunkStacks = 0;

	UPROPERTY()
	TArray<uint8> AbstractEquippedCalibers;

	UPROPERTY()
	TArray<FBTZContinuumAmmoStockEntry> AbstractAmmoStacks;

	/** Выдаётся при следующем spawn online pawn (результат offline-торговли). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Trade")
	int32 PendingTradeCurrencyGrant = 0;

	UPROPERTY()
	TArray<FBTZBotTradeBuyRequest> PendingTradeItemGrants;

	UPROPERTY()
	TArray<FBTZBotActiveQuest> ActiveBotQuests;

	UPROPERTY()
	double NextQuestOfferTimeSeconds = 0.0;
};
