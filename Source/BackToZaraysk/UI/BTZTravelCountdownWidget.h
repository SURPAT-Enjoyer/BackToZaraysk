#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BTZTravelCountdownWidget.generated.h"

class UBorder;
class UTextBlock;

UCLASS()
class BACKTOZARAYSK_API UBTZTravelCountdownWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UBTZTravelCountdownWidget(const FObjectInitializer& ObjectInitializer);

	void SetSecondsRemaining(float RemainingSec);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;

private:
	void EnsureBuilt();

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Background = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CountdownText = nullptr;

	bool bBuilt = false;
};
