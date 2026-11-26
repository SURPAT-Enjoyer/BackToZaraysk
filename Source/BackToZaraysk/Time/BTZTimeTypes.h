#pragma once

#include "CoreMinimal.h"
#include "BTZTimeTypes.generated.h"

/** Грубые фазы суток для геймплея / аудио / AI. Час — из UBTZTimeLibrary. */
UENUM(BlueprintType)
enum class EBTZDayPhase : uint8
{
	Night UMETA(DisplayName = "Night"),
	Dawn UMETA(DisplayName = "Dawn"),
	Day UMETA(DisplayName = "Day"),
	Dusk UMETA(DisplayName = "Dusk"),
};
