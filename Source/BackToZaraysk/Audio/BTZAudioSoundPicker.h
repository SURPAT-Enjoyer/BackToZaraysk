#pragma once

#include "CoreMinimal.h"

class USoundBase;

namespace BTZAudioSoundPicker
{
	/** Picks a random loaded sound from a hard reference list. */
	BACKTOZARAYSK_API USoundBase* PickRandom(const TArray<TObjectPtr<USoundBase>>& Sounds);

	/** Loads candidates and picks one at random. Skips null/invalid entries. */
	BACKTOZARAYSK_API USoundBase* PickRandomLoad(const TArray<TSoftObjectPtr<USoundBase>>& Sounds);

	/** Uses the list when non-empty, otherwise falls back to a single legacy soft reference. */
	BACKTOZARAYSK_API USoundBase* PickRandomLoad(
		const TArray<TSoftObjectPtr<USoundBase>>& Sounds,
		const TSoftObjectPtr<USoundBase>& LegacyFallback);
}
