#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumAnchorTypes.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumPatrolPoint.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumRespawnTypes.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BTZContinuumAnchor.generated.h"

class UArrowComponent;
class UBillboardComponent;
class USphereComponent;
class USplineComponent;
class USceneComponent;
class UTextRenderComponent;

/**
 * Якорь Continuum — зона «умного ландшафта»: задаёт домашнюю точку, радиус и подсказку job.
 * Размещается на уровне; боты привязываются при регистрации или по дистанции.
 */
UCLASS(Blueprintable)
class BACKTOZARAYSK_API ABTZContinuumAnchor : public AActor
{
	GENERATED_BODY()

public:
	ABTZContinuumAnchor();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditMove(bool bFinished) override;
#endif

	UFUNCTION(BlueprintPure, Category = "Continuum|Anchor")
	int32 GetAnchorId() const { return AnchorId; }

	UFUNCTION(BlueprintPure, Category = "Continuum|Anchor")
	FVector GetAnchorCenter() const;

	/** FactionFilter + AvailableFor* species gates. Mixed factions allowed unless bExclusiveFaction. */
	bool AcceptsFaction(EBTZFactionId FactionId) const;
	bool AcceptsSpecies(EBTZSpeciesId SpeciesId) const;
	bool AcceptsOccupant(EBTZFactionId FactionId, EBTZSpeciesId SpeciesId) const;

	/** Случайная точка патруля: явные PatrolPoints или радиус вокруг центра. */
	FVector PickPatrolDestination(const int32 Seed) const;

	UFUNCTION(BlueprintPure, Category = "Continuum|Anchor")
	bool ContainsLocation2D(const FVector& WorldLocation) const;

	UFUNCTION(BlueprintPure, Category = "Continuum|Patrol")
	FVector GetPatrolPointWorldLocation(const FBTZContinuumPatrolPoint& Point) const;

	/** JobHint с учётом суточного расписания (SimulatedHour 0–24). */
	UFUNCTION(BlueprintPure, Category = "Continuum|Schedule")
	EBTZContinuumAnchorJobHint GetEffectiveJobHint(const float SimulatedHourOfDay) const;

	UFUNCTION(BlueprintPure, Category = "Continuum|GoalValue")
	float GetGoalValue(EBTZBotLongTermGoal Goal) const;

	/** Authority: перебросить current GoalValue в пределах Min..Max для каждой цели. */
	void AuthorityRerollGoalValues();

	/** Authority: тик таймера в игровых минутах; по истечении — reroll. */
	void AuthorityTickGoalValueRefresh(float GameMinutesDelta);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Anchor")
	int32 AnchorId = 0;

	/** Зона Zone Graph (0 = определить по позиции при регистрации агента). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Zone")
	int32 ZoneId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Anchor")
	FString DisplayName;

	/** Радиус привязки агента и влияния job (см). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Anchor", meta = (ClampMin = "100"))
	float InfluenceRadiusCm = 2500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Anchor", meta = (ClampMin = "50"))
	float PatrolRadiusCm = 800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Anchor")
	EBTZContinuumAnchorJobHint JobHint = EBTZContinuumAnchorJobHint::Patrol;

	/** Суточное расписание job (патруль днём, отдых ночью). Пусто — всегда JobHint. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Schedule")
	bool bUseDailySchedule = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Schedule", meta = (EditCondition = "bUseDailySchedule"))
	TArray<FBTZContinuumAnchorScheduleSlot> DailySchedule;

	/** Neutral = любая фракция. Применяется только если bExclusiveFaction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Anchor")
	EBTZFactionId FactionFilter = EBTZFactionId::Neutral;

	/**
	 * false (default): якорь могут занимать разные фракции (для боёв у лагеря).
	 * true: только FactionFilter (или любая, если Neutral).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Anchor")
	bool bExclusiveFaction = false;

	/** Кто по виду может занимать якорь. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Anchor")
	bool AvailableForAnimals = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Anchor")
	bool AvailableForHumans = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Anchor")
	bool AvailableForMonsters = true;

	/** 0 = без лимита. Общий пул на все фракции/виды (спорный якорь). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Anchor", meta = (ClampMin = "0"))
	int32 MaxOccupants = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Anchor")
	EBTZBotLongTermGoal SuggestedLongTermGoal = EBTZBotLongTermGoal::None;

	/** Диапазоны рандома ценности якоря под каждую long-term goal. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|GoalValue")
	FBTZContinuumAnchorGoalValueRange MoneyGoalValueRange;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|GoalValue")
	FBTZContinuumAnchorGoalValueRange RevealZoneGoalValueRange;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|GoalValue")
	FBTZContinuumAnchorGoalValueRange MigrationGoalValueRange;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|GoalValue")
	FBTZContinuumAnchorGoalValueRange TradeGoalValueRange;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|GoalValue")
	FBTZContinuumAnchorGoalValueRange KillTargetGoalValueRange;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|GoalValue")
	FBTZContinuumAnchorGoalValueRange SurviveGoalValueRange;

	/** Текущая ценность (после reroll). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "Continuum|GoalValue")
	float MoneyGoalValue = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "Continuum|GoalValue")
	float RevealZoneGoalValue = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "Continuum|GoalValue")
	float MigrationGoalValue = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "Continuum|GoalValue")
	float TradeGoalValue = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "Continuum|GoalValue")
	float KillTargetGoalValue = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "Continuum|GoalValue")
	float SurviveGoalValue = 0.f;

	/** Период реролла в игровых минутах (0 = не рероллить после старта). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|GoalValue", meta = (ClampMin = "0"))
	float GoalValueRefreshIntervalGameMinutes = 60.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "Continuum|GoalValue")
	float GoalValueRefreshRemainingGameMinutes = 0.f;

	/** NPC-торговец на якоре (для bot trade). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Trade")
	TSoftObjectPtr<AActor> VendorActor;

	/** Переопределение DA магазина (если на NPC нет ShopDefinition). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Trade")
	TObjectPtr<class UBTZShopDefinition> ShopDefinitionOverride = nullptr;

	UFUNCTION(BlueprintPure, Category = "Continuum|Trade")
	bool HasTradeVendor() const;

	UFUNCTION(BlueprintPure, Category = "Continuum|Trade")
	AActor* ResolveVendorActor() const;

	bool ResolveTradeVendor(AActor*& OutVendor, class UBTZShopDefinition*& OutShop) const;

	/** Разрешить респавн сквадов на этом якоре (по умолчанию выкл). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Respawn")
	bool bEnableRespawn = false;

	/**
	 * Варианты респавна: вероятность, таймер (игровые минуты), условия, Data Asset сквада.
	 * Спавн только сквадов контролирующей фракции или вида.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Respawn", meta = (EditCondition = "bEnableRespawn"))
	TArray<FBTZContinuumRespawnSquadEntry> RespawnSquads;

	/**
	 * Стартовый хозяин якоря (до появления ботов).
	 * None — никто; Random — один ролл при создании respawn-runtime (согласован с видом).
	 * В игре перезаписывается правилами контроля по живым агентам.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Respawn", meta = (EditCondition = "bEnableRespawn"))
	EBTZAnchorInitialFactionChoice InitialControllingFaction = EBTZAnchorInitialFactionChoice::None;

	/**
	 * Стартовый контролирующий вид.
	 * None / Random — как у фракции; Random согласуется с фракцией (Human / Wildlife / Mutants).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Respawn", meta = (EditCondition = "bEnableRespawn"))
	EBTZAnchorInitialSpeciesChoice InitialControllingSpecies = EBTZAnchorInitialSpeciesChoice::None;

	/**
	 * Постоянный хозяин базы (None + None = обычный динамический контроль).
	 * Если задано (хотя бы одно поле не None) — контроль с начала игры и навсегда:
	 * не меняется от живых агентов и не уходит в contested.
	 * Имеет приоритет над InitialControlling*.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Respawn", meta = (EditCondition = "bEnableRespawn"))
	EBTZAnchorInitialFactionChoice PermanentControllingFaction = EBTZAnchorInitialFactionChoice::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Respawn", meta = (EditCondition = "bEnableRespawn"))
	EBTZAnchorInitialSpeciesChoice PermanentControllingSpecies = EBTZAnchorInitialSpeciesChoice::None;

	/**
	 * Фракция, контролирующая якорь сейчас (runtime).
	 * Среди невраждебных фракций на якоре — у кого больше ботов.
	 * При враждебных сторонах якорь contested, респавн блокируется.
	 * При PermanentControlling* — всегда владелец базы.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "Continuum|Respawn")
	EBTZFactionId ControllingFaction = EBTZFactionId::None;

	/** Вид с наибольшим числом ботов на якоре (для фильтра Wildlife/Mutants и т.п.). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "Continuum|Respawn")
	EBTZSpeciesId ControllingSpecies = EBTZSpeciesId::None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "Continuum|Respawn")
	bool bRespawnContested = false;

	/** Явные точки патруля (относительно якоря). Пусто — случайные точки в PatrolRadiusCm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Patrol")
	TArray<FBTZContinuumPatrolPoint> PatrolPoints;

	/** Замыкать линию маршрута в редакторе (последняя → первая). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Patrol")
	bool bClosePatrolRoute = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Debug")
	bool bDrawDebug = true;

	/** Сферы радиуса и маркеры в viewport редактора (в игре скрыты). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Editor")
	bool bShowEditorVisualization = true;

	/** Если PatrolPoints пуст — показать кольцо примерных точек на PatrolRadius (только редактор). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Editor", meta = (ClampMin = "0", ClampMax = "32"))
	int32 EditorPatrolPreviewSamples = 8;

private:
	UPROPERTY(VisibleAnywhere, Category = "Continuum|Editor")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category = "Continuum|Editor")
	TObjectPtr<UBillboardComponent> EditorIcon;

	/** InfluenceRadiusCm — зона привязки агентов. */
	UPROPERTY(VisibleAnywhere, Category = "Continuum|Editor")
	TObjectPtr<USphereComponent> InfluenceRadiusVisual;

	/** PatrolRadiusCm — зона случайного патруля. */
	UPROPERTY(VisibleAnywhere, Category = "Continuum|Editor")
	TObjectPtr<USphereComponent> PatrolRadiusVisual;

	UPROPERTY(VisibleAnywhere, Category = "Continuum|Editor")
	TObjectPtr<USplineComponent> PatrolRouteSpline;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USphereComponent>> PatrolPointVisuals;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UArrowComponent>> PatrolPointArrows;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextRenderComponent>> PatrolPointLabels;

	void RegisterWithContinuum();
	void UnregisterFromContinuum();
	void UpdateEditorVisualization();
	void ConfigureEditorOnlySphere(USphereComponent* Sphere, const FColor& Color, float RadiusCm) const;
	void ClearPatrolPointEditorComponents();
	void RebuildPatrolRouteSpline(const TArray<FVector>& WorldPoints) const;
};
