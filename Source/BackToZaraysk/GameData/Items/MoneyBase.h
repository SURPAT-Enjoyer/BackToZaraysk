#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/GameData/Items/ItemBase.h"
#include "MoneyBase.generated.h"

/** Пикап физической валюты (стакается в инвентаре). */
UCLASS(Blueprintable)
class BACKTOZARAYSK_API AMoneyBase : public AItemBase
{
	GENERATED_BODY()

public:
	AMoneyBase();

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	virtual void SyncActorDefaultsToItemInstance_Impl() override;

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Money")
	FName CurrencyId = TEXT("Rubles");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Money|Stack", meta = (ClampMin = "1", UIMin = "1"))
	int32 MaxStack = 5000;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Money|Stack", meta = (ClampMin = "0", UIMin = "0"))
	int32 CurrentStack = 1;

private:
	void SanitizeMoneyProperties();
	void ApplyMoneyPropertiesToItemInstance();
};
