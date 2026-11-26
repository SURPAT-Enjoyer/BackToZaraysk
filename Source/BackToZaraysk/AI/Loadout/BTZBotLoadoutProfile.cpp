#include "BTZBotLoadoutProfile.h"

FPrimaryAssetId UBTZBotLoadoutProfile::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("BTZBotLoadout"), GetFName());
}
