#pragma once

#include "CoreMinimal.h"
#include "BTZContinuumTradeTypes.generated.h"

/** Сериализуемый стак патронов в abstract trade state. */
USTRUCT()
struct FBTZContinuumAmmoStockEntry
{
	GENERATED_BODY()

	UPROPERTY()
	uint8 Caliber = 0;

	UPROPERTY()
	int32 Count = 0;
};
