#pragma once

#include "CoreMinimal.h"
#include "BTZBotRankTypes.generated.h"

/** Ранг бота — влияет на лод и шанс нокдауна. */
UENUM(BlueprintType)
enum class EBTZBotRank : uint8
{
	Recruit UMETA(DisplayName = "Recruit"),
	Regular UMETA(DisplayName = "Regular"),
	Veteran UMETA(DisplayName = "Veteran"),
	Elite UMETA(DisplayName = "Elite"),
};
