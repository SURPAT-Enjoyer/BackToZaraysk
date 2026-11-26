#include "BTZContainerLootPreset.h"

FPrimaryAssetId UBTZContainerLootPreset::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("BTZContainerLoot"), GetFName());
}
