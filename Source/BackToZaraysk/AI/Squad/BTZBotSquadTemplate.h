#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadTypes.h"
#include "BTZBotSquadTemplate.generated.h"

USTRUCT(BlueprintType)
struct FBTZSquadRoleWeight
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Squad")
	EBTZBotSquadRole Role = EBTZBotSquadRole::Assault;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Squad", meta = (ClampMin = "0.01"))
	float Weight = 1.f;
};

/**
 * Шаблон состава сквада (1–5): веса ролей кроме Leader.
 */
UCLASS(BlueprintType)
class BACKTOZARAYSK_API UBTZBotSquadTemplate : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Squad")
	int32 MemberCountMin = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Squad")
	int32 MemberCountMax = 4;

	/** Роли для не-лидеров (Leader назначается отдельно). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Squad")
	TArray<FBTZSquadRoleWeight> NonLeaderRoleWeights;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	EBTZBotSquadRole PickNonLeaderRole(FRandomStream& Rng) const;
};
