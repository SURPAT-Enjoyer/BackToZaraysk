#pragma once

#include "CoreMinimal.h"
#include "BTZContinuumTypes.generated.h"

/** Стабильный идентификатор агента в симуляции Continuum (сервер). */
USTRUCT(BlueprintType)
struct FBTZContinuumAgentId
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Continuum")
	int32 Value = 0;

	bool IsValid() const { return Value != 0; }

	bool operator==(const FBTZContinuumAgentId& Other) const { return Value == Other.Value; }
	bool operator!=(const FBTZContinuumAgentId& Other) const { return Value != Other.Value; }

	friend uint32 GetTypeHash(const FBTZContinuumAgentId& Id) { return ::GetTypeHash(Id.Value); }
};

/**
 * Режим присутствия агента в мире.
 * Online — полный pawn и AI; Offline/Dead — только запись (фазы 1+).
 */
UENUM(BlueprintType)
enum class EBTZContinuumPresence : uint8
{
	Online UMETA(DisplayName = "Online"),
	Offline UMETA(DisplayName = "Offline"),
	Dead UMETA(DisplayName = "Dead"),
};
