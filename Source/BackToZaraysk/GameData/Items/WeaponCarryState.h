#pragma once

#include "CoreMinimal.h"
#include "WeaponCarryState.generated.h"

/** Визуальное состояние оружия (кобура / в руках) для слотов вроде Holster. */
UENUM(BlueprintType)
enum class EWeaponCarryState : uint8
{
	Holstered UMETA(DisplayName = "В кобуре / не в руках"),
	InHands UMETA(DisplayName = "В руках"),
};
