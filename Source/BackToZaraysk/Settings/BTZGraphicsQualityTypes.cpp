#include "BackToZaraysk/Settings/BTZGraphicsQualityTypes.h"

namespace
{
	TArray<FBTZGraphicsQualityGroupDescriptor> BuildDescriptors()
	{
		auto Row = [](const EBTZGraphicsQualityGroup Group, const TCHAR* Label)
		{
			FBTZGraphicsQualityGroupDescriptor Desc;
			Desc.Group = Group;
			Desc.DisplayName = Label;
			return Desc;
		};

		return {
			Row(EBTZGraphicsQualityGroup::ViewDistance, TEXT("Дальность прорисовки")),
			Row(EBTZGraphicsQualityGroup::AntiAliasing, TEXT("Сглаживание")),
			Row(EBTZGraphicsQualityGroup::Shadow, TEXT("Тени")),
			Row(EBTZGraphicsQualityGroup::GlobalIllumination, TEXT("Глобальное освещение")),
			Row(EBTZGraphicsQualityGroup::Reflection, TEXT("Отражения")),
			Row(EBTZGraphicsQualityGroup::PostProcess, TEXT("Постобработка")),
			Row(EBTZGraphicsQualityGroup::Texture, TEXT("Текстуры")),
			Row(EBTZGraphicsQualityGroup::Effects, TEXT("Эффекты")),
			Row(EBTZGraphicsQualityGroup::Foliage, TEXT("Растительность")),
			Row(EBTZGraphicsQualityGroup::Shading, TEXT("Шейдинг")),
		};
	}
}

const TArray<FBTZGraphicsQualityGroupDescriptor>& FBTZGraphicsQualityLibrary::GetGroupDescriptors()
{
	static const TArray<FBTZGraphicsQualityGroupDescriptor> Descriptors = BuildDescriptors();
	return Descriptors;
}

const TArray<FString>& FBTZGraphicsQualityLibrary::GetQualityLevelLabels()
{
	static const TArray<FString> Labels = {
		TEXT("Низкое"),
		TEXT("Среднее"),
		TEXT("Высокое"),
		TEXT("Эпик"),
	};
	return Labels;
}

int32 FBTZGraphicsQualityLibrary::ClampQualityLevel(const int32 Level)
{
	return FMath::Clamp(Level, MinQualityLevel, MaxQualityLevel);
}

int32 FBTZGraphicsQualityLibrary::QualityLevelFromLabel(const FString& Label)
{
	const TArray<FString>& Labels = GetQualityLevelLabels();
	const int32 Index = Labels.IndexOfByKey(Label);
	return Index == INDEX_NONE ? 2 : ClampQualityLevel(Index);
}

FString FBTZGraphicsQualityLibrary::QualityLevelToLabel(const int32 Level)
{
	const TArray<FString>& Labels = GetQualityLevelLabels();
	return Labels[ClampQualityLevel(Level)];
}
