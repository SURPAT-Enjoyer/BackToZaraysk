#pragma once

#include "CoreMinimal.h"
#include "FirearmBase.h"
#include "PistolBase.generated.h"

/**
 * Пистолет: огнестрельное оружие, экипируется только в кобуру.
 */
UCLASS(Blueprintable)
class BACKTOZARAYSK_API APistolBase : public AFirearmBase
{
	GENERATED_BODY()

public:
	APistolBase();

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

private:
	void EnsureHolsterOnItemInstance();
};
