#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BackToZaraysk/AI/Behavior/BTZBotBehaviorTypes.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadTypes.h"
#include "BTZBotSquadRoleProfile.generated.h"

/**
 * Боевой тюнинг роли в скваде (мультипликаторы поверх архетипа).
 */
UCLASS(BlueprintType)
class BACKTOZARAYSK_API UBTZBotSquadRoleProfile : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Squad|Role")
	EBTZBotSquadRole Role = EBTZBotSquadRole::Assault;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Squad|Role")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Squad|Role|Combat")
	FBTZBotBehaviorCombatTuning CombatTuning;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	static void FillDefaultCombatTuningForRole(EBTZBotSquadRole Role, FBTZBotBehaviorCombatTuning& OutCombat, FText& OutName);
};
