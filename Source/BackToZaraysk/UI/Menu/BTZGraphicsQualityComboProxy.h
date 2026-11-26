#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Settings/BTZGraphicsQualityTypes.h"
#include "UObject/Object.h"
#include "BTZGraphicsQualityComboProxy.generated.h"

class UBTZGraphicsSettingsPanel;

UCLASS()
class BACKTOZARAYSK_API UBTZGraphicsQualityComboProxy : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TObjectPtr<UBTZGraphicsSettingsPanel> OwnerPanel = nullptr;

	EBTZGraphicsQualityGroup QualityGroup = EBTZGraphicsQualityGroup::ViewDistance;

	UFUNCTION()
	void HandleSelectionChanged(FString SelectedItem, ESelectInfo::Type SelectionType);
};
