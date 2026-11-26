#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "BTZUIButtonSoundProxy.generated.h"

UCLASS()
class BACKTOZARAYSK_API UBTZUIButtonSoundProxy : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TObjectPtr<UObject> WorldContext = nullptr;

	UFUNCTION()
	void HandleButtonClicked();
};
