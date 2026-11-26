#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BTZContinuumSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "BTZ Continuum"))
class BACKTOZARAYSK_API UBTZContinuumSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UBTZContinuumSettings();

	static const UBTZContinuumSettings* Get();

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Switch")
	bool bEnablePresenceSwitch = true;

	/** Дистанция до игрока для перехода в online (см). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Switch", meta = (ClampMin = "500"))
	float OnlineRadiusCm = 15000.f;

	/** Гистерезис: остаёмся online, пока дистанция < OnlineRadius + Hysteresis (см). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Switch", meta = (ClampMin = "0"))
	float OnlineHysteresisCm = 3000.f;

	/** Глобальный лимит online-агентов на уровне (0 = без лимита). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Switch", meta = (ClampMin = "0"))
	int32 MaxOnlineAgents = 32;

	/** Отдельный бюджет online на каждого игрока (co-op / split focus). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Switch")
	bool bUsePerPlayerOnlineBudget = true;

	/** Макс. online-агентов на одного игрока при bUsePerPlayerOnlineBudget. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Switch", meta = (ClampMin = "0", EditCondition = "bUsePerPlayerOnlineBudget"))
	int32 MaxOnlineAgentsPerPlayer = 16;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Switch", meta = (ClampMin = "0.1"))
	float SwitchEvaluationIntervalSec = 0.5f;

	/** Макс. suspend/wake за один проход switch (0 = без лимита). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Switch", meta = (ClampMin = "0"))
	int32 MaxPresenceTransitionsPerSwitch = 12;

	/**
	 * Online, если бот в радиусе хотя бы одного игрока (OR для всех подключённых).
	 * Offline — только когда далеко от каждого игрока. Оба клиента видят один и тот же online-набор.
	 */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Switch")
	bool bUnionOnlinePresenceAcrossPlayers = true;

	/**
	 * Offline: уничтожать pawn и воссоздавать при возврате в online.
	 * false — suspend (скрытый pawn, как в фазе 1).
	 */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Switch")
	bool bDespawnPawnWhenOffline = true;

	/** Fallback-класс бота при respawn, если в записи нет BotClass. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Switch")
	TSoftClassPtr<ABTZBotCharacter> DefaultRespawnBotClass;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Offline")
	bool bEnableOfflineSimulation = true;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Offline", meta = (ClampMin = "0.1"))
	float OfflineStepIntervalSec = 1.f;

	/** Скорость перемещения offline-записи (см/с). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Offline", meta = (ClampMin = "10"))
	float OfflineWalkSpeedCmPerSec = 280.f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Offline", meta = (ClampMin = "25"))
	float OfflineArrivalRadiusCm = 120.f;

	/** 0 = все offline-агенты за один шаг. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Offline", meta = (ClampMin = "0"))
	int32 MaxOfflineAgentsPerStep = 64;

	/** Макс. агентов для anchor-motivation за один тик (0 = все). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Performance", meta = (ClampMin = "0"))
	int32 MaxAnchorMotivationAgentsPerTick = 0;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|ZoneGraph")
	bool bEnableZoneGraph = true;

	/** Шанс за offline-шаг начать переход в соседнюю зону (RevealZone). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|ZoneGraph", meta = (ClampMin = "0", ClampMax = "1"))
	float OfflineZoneMigrationChance = 0.15f;

	/** Шанс за offline-шаг начать inter-map переход у off-map лидера. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|ZoneGraph", meta = (ClampMin = "0", ClampMax = "1"))
	float OffMapInterMapMigrationChance = 0.35f;

	/** Соседняя зона (random) вместо дальней по графу. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|ZoneGraph")
	bool bOfflineMigrationPreferRandomNeighbor = false;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|ZoneGraph|V2")
	bool bEnableZoneGraphThreatWeights = true;

	/** Доп. секунды на ребро за базовую угрозу целевой зоны (× ZoneThreatLevel). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|ZoneGraph|V2", meta = (ClampMin = "0"))
	float ZoneBaseThreatCostSec = 30.f;

	/** Доп. секунды за аномалию в зоне (× AnomalyLevel). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|ZoneGraph|V2", meta = (ClampMin = "0"))
	float ZoneAnomalyCostSec = 45.f;

	/** Доп. секунды за динамическую угрозу (offline-бой, враги в зоне). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|ZoneGraph|V2", meta = (ClampMin = "0"))
	float DynamicThreatCostSec = 25.f;

	/** Бонус к «интересу» зоны для RevealZone (сек). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|ZoneGraph|V2", meta = (ClampMin = "0"))
	float RevealZoneThreatBonusSec = 15.f;

	/** Штраф к выбору цели для Migration (сек × threat). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|ZoneGraph|V2", meta = (ClampMin = "0"))
	float MigrationThreatAvoidSec = 40.f;

	/** Не выбирать зоны с AnomalyLevel >= порога (кроме RevealZone). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|ZoneGraph|V2")
	bool bAvoidHighAnomalyZones = true;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|ZoneGraph|V2", meta = (ClampMin = "0", ClampMax = "1"))
	float HighAnomalyBlockThreshold = 0.85f;

	/** Динам. угроза за каждого offline hostile в зоне. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|ZoneGraph|V2", meta = (ClampMin = "0", ClampMax = "1"))
	float PerHostileOfflineAgentThreat = 0.08f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|ZoneGraph|V2", meta = (ClampMin = "0", ClampMax = "1"))
	float RecentZoneCombatThreatBoost = 0.2f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Combat")
	bool bEnableOfflineCombat = true;

	/** Шанс за offline-шаг начать стычку в зоне, где есть враждебные стороны. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Combat", meta = (ClampMin = "0", ClampMax = "1"))
	float OfflineCombatChancePerStep = 0.12f;

	/** Мин. доля HP, снимаемая с проигравшей стороны за одну стычку. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Combat", meta = (ClampMin = "0.01", ClampMax = "1"))
	float OfflineCombatLoserDamageMin = 0.18f;

	/** Макс. доля HP, снимаемая с проигравшей стороны за одну стычку. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Combat", meta = (ClampMin = "0.01", ClampMax = "1"))
	float OfflineCombatLoserDamageMax = 0.45f;

	/** Доля урона победителя от урона проигравшего (0.35 = победитель теряет ~35% от того же удара). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Combat", meta = (ClampMin = "0", ClampMax = "1"))
	float OfflineCombatWinnerDamageScale = 0.35f;

	/** Стычки только между агентами в одной зоне Zone Graph. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Combat")
	bool bOfflineCombatRequireSameZone = true;

	/** Доп. радиус близости внутри зоны (0 = только по ZoneId). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Combat", meta = (ClampMin = "0"))
	float OfflineCombatProximityCm = 0.f;

	/** Макс. стычек за один offline-шаг (0 = без лимита). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Combat", meta = (ClampMin = "0"))
	int32 MaxOfflineCombatsPerStep = 2;

	/** Не симулировать стычки с участием фракции Player. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Combat")
	bool bOfflineCombatSkipPlayerFaction = true;

	/** Нейтральная фракция не участвует в offline-бою. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Combat")
	bool bOfflineCombatSkipNeutralFaction = true;

	/** Спавнить трупы мёртвых агентов, когда игрок рядом с записью. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Corpse")
	bool bSpawnDeadAgentCorpses = true;

	/** Макс. видимых трупов одновременно (0 = без лимита). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Corpse", meta = (ClampMin = "0"))
	int32 MaxVisibleDeadCorpses = 16;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Economy")
	bool bEnableOfflineEconomy = true;

	/** Доля лута, снимаемая с мёртвых проигравших за offline-стычку. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Economy", meta = (ClampMin = "0", ClampMax = "1"))
	float OfflineCombatDeadLootStripMin = 0.35f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Economy", meta = (ClampMin = "0", ClampMax = "1"))
	float OfflineCombatDeadLootStripMax = 0.65f;

	/** Доля лута, снимаемая с выживших проигравших за offline-стычку. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Economy", meta = (ClampMin = "0", ClampMax = "1"))
	float OfflineCombatLivingLoserLootStripMin = 0.05f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Economy", meta = (ClampMin = "0", ClampMax = "1"))
	float OfflineCombatLivingLoserLootStripMax = 0.15f;

	/** Помечать агентов в зоне флагом bZoneCombatLooted после offline-боя. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Economy")
	bool bOfflineCombatMarkZoneLooted = true;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|BotTrade")
	bool bEnableBotTrade = true;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|BotTrade", meta = (ClampMin = "10"))
	float BotTradeArrivalRadiusCm = 280.f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|BotTrade", meta = (ClampMin = "5"))
	float BotTradeCooldownSec = 120.f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|BotTrade", meta = (ClampMin = "0.25"))
	float BotTradeEvaluationIntervalSec = 1.f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|BotTrade", meta = (ClampMin = "0"))
	int32 BotTradeMinAmmoUnitsPerCaliber = 15;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|BotTrade", meta = (ClampMin = "0"))
	int32 BotTradeTargetAmmoUnitsPerCaliber = 60;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|BotTrade", meta = (ClampMin = "0"))
	int32 BotTradeMinFoodStacks = 1;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|BotTrade", meta = (ClampMin = "0"))
	int32 BotTradeTargetFoodStacks = 2;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|BotTrade", meta = (ClampMin = "0"))
	int32 BotTradeMinMedicalStacks = 0;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|BotTrade", meta = (ClampMin = "0"))
	int32 BotTradeTargetMedicalStacks = 1;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|BotTrade", meta = (ClampMin = "0"))
	int32 BotTradeMinSellableItems = 2;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|BotTrade", meta = (ClampMin = "0"))
	int32 BotTradeOfflineJunkSellPerStack = 50;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|BotQuest")
	bool bEnableBotQuests = true;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|BotQuest", meta = (ClampMin = "0", ClampMax = "1"))
	float BotQuestOfferChanceAfterTrade = 0.35f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|BotQuest", meta = (ClampMin = "1"))
	int32 BotQuestMaxActivePerAgent = 2;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|BotQuest", meta = (ClampMin = "30"))
	float BotQuestOfferCooldownSec = 600.f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Respawn")
	bool bEnableAnchorRespawn = true;

	/** Интервал оценки респавна (сек реального времени). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Respawn", meta = (ClampMin = "0.5", EditCondition = "bEnableAnchorRespawn"))
	float AnchorRespawnEvaluationIntervalSec = 5.f;

	/** Макс. сквадов, создаваемых за один проход оценки (0 = без лимита). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Respawn", meta = (ClampMin = "0", EditCondition = "bEnableAnchorRespawn"))
	int32 MaxRespawnSquadsPerEvaluation = 2;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Anchor")
	bool bEnableAnchorMotivation = true;

	/** Применять SuggestedLongTermGoal с якоря (лидер сквада / solo). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Anchor")
	bool bApplyAnchorSuggestedLongTermGoal = true;

	/** Перепривязка AnchorId при входе в радиус другого лагеря. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Anchor")
	bool bEnableDynamicAnchorRebind = true;

	/**
	 * Дальний переход к более привлекательному якорю по long-term GoalValue
	 * (даже вне InfluenceRadius текущего лагеря). Лидер/solo; сквад едет вместе.
	 */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Anchor")
	bool bEnableDistantAnchorMigration = true;

	/** Шанс за тик motivation начать дальний переход к лучшему якорю (лидер/solo). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Anchor", meta = (ClampMin = "0", ClampMax = "1", EditCondition = "bEnableDistantAnchorMigration"))
	float DistantAnchorMigrationChance = 0.2f;

	/**
	 * Мин. выигрыш score (GoalValue + DistTerm) удалённого якоря над текущим,
	 * чтобы начать переход. При Goal=None дальняя миграция не стартует.
	 */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Anchor", meta = (ClampMin = "0", EditCondition = "bEnableDistantAnchorMigration"))
	float DistantAnchorMinScoreImprovement = 8.f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Anchor", meta = (ClampMin = "0.25"))
	float AnchorMotivationEvaluationIntervalSec = 2.f;

	/** Мин. выигрыш по дистанции до центра нового якоря для перепривязки (0 = сразу). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Anchor", meta = (ClampMin = "0"))
	float AnchorRebindMinDistanceImprovementCm = 150.f;

	/**
	 * Вклад дистанции в score выбора якоря: Score = GoalValue + Bias / (1 + DistCm).
	 * Больше Bias — сильнее тяга к ближнему лагерю при близких GoalValue.
	 */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Anchor", meta = (ClampMin = "0"))
	float AnchorGoalValueDistanceBias = 1000.f;

	/**
	 * Deprecated: длина суток берётся из Project Settings → BackToZaraysk → Time (DayLengthSec).
	 * Поле оставлено для совместимости конфигов; runtime его не использует.
	 */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Anchor", meta = (ClampMin = "60", DeprecatedProperty, DeprecationMessage = "Use UBTZTimeSettings::DayLengthSec"))
	float SimulatedDayLengthSec = 7200.f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Save")
	bool bRestoreContinuumOnLevelStart = false;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Save")
	bool bAutoSaveContinuumOnWorldTearDown = true;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Save")
	FString DefaultSaveSlotName = TEXT("BTZ_Campaign_Continuum");

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Continuum|Debug")
	bool bDrawContinuumDebug = false;
};
