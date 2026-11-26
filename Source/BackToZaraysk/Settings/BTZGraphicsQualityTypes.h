#pragma once

#include "CoreMinimal.h"
#include "BTZGraphicsQualityTypes.generated.h"

UENUM(BlueprintType)
enum class EBTZGraphicsQualityGroup : uint8
{
	ViewDistance,
	AntiAliasing,
	Shadow,
	GlobalIllumination,
	Reflection,
	PostProcess,
	Texture,
	Effects,
	Foliage,
	Shading,
};

struct FBTZGraphicsQualityGroupDescriptor
{
	EBTZGraphicsQualityGroup Group = EBTZGraphicsQualityGroup::ViewDistance;
	const TCHAR* DisplayName = TEXT("");
};

class BACKTOZARAYSK_API FBTZGraphicsQualityLibrary
{
public:
	static constexpr int32 MinQualityLevel = 0;
	static constexpr int32 MaxQualityLevel = 3;

	static const TArray<FBTZGraphicsQualityGroupDescriptor>& GetGroupDescriptors();
	static const TArray<FString>& GetQualityLevelLabels();
	static int32 ClampQualityLevel(int32 Level);
	static int32 QualityLevelFromLabel(const FString& Label);
	static FString QualityLevelToLabel(int32 Level);
};
