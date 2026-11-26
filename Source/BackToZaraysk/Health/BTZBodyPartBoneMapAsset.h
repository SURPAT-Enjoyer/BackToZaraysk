#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BackToZaraysk/Health/BTZHealthComponent.h"
#include "BTZBodyPartBoneMapAsset.generated.h"

USTRUCT(BlueprintType)
struct FBTZBoneMatchRule
{
	GENERATED_BODY()

	/** Substring/prefix to match against BoneName (case-insensitive). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rule")
	FString Match = TEXT("");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rule")
	EBTZBodyPart Part = EBTZBodyPart::Thorax;

	/** If true: Match as prefix; otherwise: substring. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rule")
	bool bPrefix = false;
};

/**
 * Data-driven mapping from skeletal bone names to body parts.
 * Use Exact map for precise control; Rules for broader matching.
 */
UCLASS(BlueprintType)
class BACKTOZARAYSK_API UBTZBodyPartBoneMapAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Exact bone name -> body part. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mapping")
	TMap<FName, EBTZBodyPart> Exact;

	/** Optional rules (checked after Exact). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mapping")
	TArray<FBTZBoneMatchRule> Rules;

	bool TryResolve(const FName BoneName, EBTZBodyPart& OutPart) const;
};

