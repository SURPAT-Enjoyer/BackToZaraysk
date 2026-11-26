#pragma once

#include "CoreMinimal.h"
#include "WeaponBase.h"
#include "ThrowableBase.generated.h"

/** Базовый класс метательного оружия. */
UCLASS(Blueprintable)
class BACKTOZARAYSK_API AThrowableBase : public AWeaponBase
{
	GENERATED_BODY()

public:
	AThrowableBase();
};
