#pragma once

#include "CoreMinimal.h"
#include "BTZLifeStateTypes.generated.h"

UENUM(BlueprintType)
enum class EBTZLifeState : uint8
{
	Alive UMETA(DisplayName = "Alive"),
	Knockdown UMETA(DisplayName = "Knockdown"),
	Dead UMETA(DisplayName = "Dead"),
};
