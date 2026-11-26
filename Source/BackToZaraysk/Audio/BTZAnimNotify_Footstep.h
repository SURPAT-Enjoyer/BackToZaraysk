#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "BTZAnimNotify_Footstep.generated.h"

UENUM(BlueprintType)
enum class EBTZFootstepGait : uint8
{
	Walk,
	Run,
	Crouch,
};

UCLASS(meta = (DisplayName = "BTZ Footstep"))
class BACKTOZARAYSK_API UBTZAnimNotify_Footstep : public UAnimNotify
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footstep")
	bool bLeftFoot = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footstep")
	EBTZFootstepGait Gait = EBTZFootstepGait::Walk;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footstep", meta = (ClampMin = "0", ClampMax = "2"))
	float VolumeMultiplier = 1.f;

	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;

	virtual FString GetNotifyName_Implementation() const override;
};
