#pragma once

#include "CoreMinimal.h"
#include "WeaponBase.h"
#include "MagicBase.generated.h"

/** Базовый класс магического оружия. */
UCLASS(Blueprintable)
class BACKTOZARAYSK_API AMagicBase : public AWeaponBase
{
	GENERATED_BODY()

public:
	AMagicBase();
};
