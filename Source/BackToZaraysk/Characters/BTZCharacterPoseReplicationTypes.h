#pragma once

#include "CoreMinimal.h"
#include "BTZCharacterPoseReplicationTypes.generated.h"

/** Квантованный поворот кости в компонентном пространстве меша (0.01°). */
USTRUCT()
struct FBoneRotationCSNet
{
	GENERATED_BODY()

	UPROPERTY()
	int16 Pitch = 0;

	UPROPERTY()
	int16 Yaw = 0;

	UPROPERTY()
	int16 Roll = 0;

	static FBoneRotationCSNet FromRotator(FRotator R)
	{
		FBoneRotationCSNet O;
		O.Pitch = (int16)FMath::Clamp(FMath::RoundToInt(R.Pitch * 100.f), -32000, 32000);
		O.Yaw = (int16)FMath::Clamp(FMath::RoundToInt(R.Yaw * 100.f), -32000, 32000);
		O.Roll = (int16)FMath::Clamp(FMath::RoundToInt(R.Roll * 100.f), -32000, 32000);
		return O;
	}

	FRotator ToRotator() const
	{
		return FRotator(Pitch * 0.01f, Yaw * 0.01f, Roll * 0.01f);
	}
};

/** Снимок вращений костей (порядок совпадает с APlayerCharacter::NetReplicatedBoneNames). */
USTRUCT()
struct FRepCharacterBonePose
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FBoneRotationCSNet> BoneRots;

	UPROPERTY()
	uint32 Seq = 0;
};
