#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "BTZKeyBindingRowProxy.generated.h"

class UBTZControlsSettingsPanel;

UCLASS()
class BACKTOZARAYSK_API UBTZKeyBindingRowProxy : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TObjectPtr<UBTZControlsSettingsPanel> OwnerPanel = nullptr;

	int32 RowIndex = INDEX_NONE;
	bool bResetRow = false;

	UFUNCTION()
	void HandleClicked();
};
