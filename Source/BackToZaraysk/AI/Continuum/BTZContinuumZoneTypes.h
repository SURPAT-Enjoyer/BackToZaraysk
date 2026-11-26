#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BTZContinuumZoneTypes.generated.h"

/** Идентификатор узла Zone Graph. */
USTRUCT(BlueprintType)
struct FBTZContinuumZoneId
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum|Zone")
	int32 Value = 0;

	bool IsValid() const { return Value != 0; }

	bool operator==(const FBTZContinuumZoneId& Other) const { return Value == Other.Value; }
	bool operator!=(const FBTZContinuumZoneId& Other) const { return Value != Other.Value; }

	friend uint32 GetTypeHash(const FBTZContinuumZoneId& Id) { return ::GetTypeHash(Id.Value); }
};

/** Тип перехода между зонами. */
UENUM(BlueprintType)
enum class EBTZContinuumZoneEdgeType : uint8
{
	Normal UMETA(DisplayName = "Normal"),
	Portal UMETA(DisplayName = "Portal"),
	Blocked UMETA(DisplayName = "Blocked"),
};

/** Ребро графа: переход в соседнюю зону. */
USTRUCT(BlueprintType)
struct FBTZContinuumZoneEdge
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Zone")
	int32 TargetZoneId = 0;

	/** Время перехода offline (сек) — базовая стоимость ребра. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Zone", meta = (ClampMin = "1"))
	float TravelCostSec = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Zone")
	bool bBidirectional = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Zone")
	EBTZContinuumZoneEdgeType EdgeType = EBTZContinuumZoneEdgeType::Normal;

	/** Доп. стоимость пути (сек) — опасный проход, КПП, аномалия на маршруте. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Zone", meta = (ClampMin = "0"))
	float ThreatCostAddSec = 0.f;

	/** Множитель стоимости для порталов (подземелья, переходы). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Zone", meta = (ClampMin = "0.1"))
	float PortalCostMultiplier = 1.25f;
};

/** Выдача квеста игроку при первом входе в Continuum-зону (настраивается на ABTZContinuumZoneNode). */
USTRUCT(BlueprintType)
struct FBTZZoneQuestGrant
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative|Quest")
	bool bEnabled = true;

	/** QuestId из UBTZQuestDefinition (должен быть в Quest Definition Assets). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative|Quest")
	FName QuestId;

	/**
	 * Условия выдачи (пустой список = Always).
	 * Квест не выдаётся повторно, если его State уже не Inactive.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative|Quest")
	TArray<FBTZNarrativeCondition> GrantConditions;

	/** Дополнительные эффекты после StartQuest (SetFact, GiveReward и т.д.). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative|Quest")
	TArray<FBTZNarrativeEffect> OnGrantEffects;
};
