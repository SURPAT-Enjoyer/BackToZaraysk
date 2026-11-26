#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BTZBotTradeComponent.generated.h"

class ABTZBotCharacter;
class ABTZContinuumAnchor;
class UBTZShopDefinition;

UCLASS(ClassGroup = (AI), meta = (BlueprintSpawnableComponent))
class BACKTOZARAYSK_API UBTZBotTradeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBTZBotTradeComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	bool WantsToVisitTrader() const;
	bool IsStoryCriticalBot() const;

	bool AuthorityTryExecuteTradeAtVendor(AActor* Vendor, UBTZShopDefinition* ShopDefinition);

private:
	float TradeEvalAccum = 0.f;
	double LastLocalTradeTimeSeconds = 0.0;

	bool CanTradeNow() const;
	bool IsAtTradeLocation(const ABTZBotCharacter* Bot, AActor* Vendor, const ABTZContinuumAnchor* Anchor) const;
	void AuthorityMarkTradeCompleted(ABTZBotCharacter* Bot);
};
