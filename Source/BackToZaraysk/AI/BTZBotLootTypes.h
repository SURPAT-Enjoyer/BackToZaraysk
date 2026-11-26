#pragma once

#include "CoreMinimal.h"
#include "BTZBotLootTypes.generated.h"

class AActor;

UENUM(BlueprintType)
enum class EBTZBotLootTargetKind : uint8
{
	None UMETA(DisplayName = "None"),
	WorldPickup UMETA(DisplayName = "World Pickup"),
	Corpse UMETA(DisplayName = "Corpse"),
	Container UMETA(DisplayName = "Container")
};

/** Цель лута для AI (blackboard-подобная запись). */
USTRUCT(BlueprintType)
struct FBTZBotLootTarget
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Loot")
	EBTZBotLootTargetKind Kind = EBTZBotLootTargetKind::None;

	UPROPERTY(BlueprintReadOnly, Category = "Loot")
	TWeakObjectPtr<AActor> Actor;

	bool IsValid() const { return Kind != EBTZBotLootTargetKind::None && Actor.IsValid(); }

	FVector GetLocation() const;
};
