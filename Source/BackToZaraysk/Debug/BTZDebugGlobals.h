#pragma once

#include "CoreMinimal.h"

/**
 * Simple global debug toggle shared across systems.
 * Controlled by ABTZPlayerController "ToggleDebug" ("/").
 */
namespace BTZDebug
{
	BACKTOZARAYSK_API bool IsEnabled();
	BACKTOZARAYSK_API void SetEnabled(bool bEnabled);
}

