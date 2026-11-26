#pragma once

#include "CoreMinimal.h"
#include "FirearmCaliber.generated.h"

/** Калибр ствола. Значения будут дополняться по мере необходимости. */
UENUM(BlueprintType)
enum class EFirearmCaliber : uint8
{
	None UMETA(DisplayName = "—"),
	Cal45ACP UMETA(DisplayName = ".45 ACP")
};
