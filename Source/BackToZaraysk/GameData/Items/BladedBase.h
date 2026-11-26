#pragma once

#include "CoreMinimal.h"
#include "WeaponBase.h"
#include "BladedBase.generated.h"

/** Базовый класс холодного оружия. */
UCLASS(Blueprintable)
class BACKTOZARAYSK_API ABladedBase : public AWeaponBase
{
	GENERATED_BODY()

public:
	ABladedBase();
};
