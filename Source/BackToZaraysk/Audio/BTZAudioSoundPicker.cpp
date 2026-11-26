#include "BackToZaraysk/Audio/BTZAudioSoundPicker.h"

#include "Sound/SoundBase.h"

namespace
{
	template <typename TSoundRef, typename TLoadFn>
	USoundBase* PickRandomFromRefs(const TArray<TSoundRef>& Sounds, TLoadFn&& LoadFn)
	{
		TArray<USoundBase*> Candidates;
		Candidates.Reserve(Sounds.Num());

		for (const TSoundRef& SoundRef : Sounds)
		{
			if (USoundBase* Sound = LoadFn(SoundRef))
			{
				Candidates.Add(Sound);
			}
		}

		if (Candidates.IsEmpty())
		{
			return nullptr;
		}

		return Candidates[FMath::RandRange(0, Candidates.Num() - 1)];
	}
}

USoundBase* BTZAudioSoundPicker::PickRandom(const TArray<TObjectPtr<USoundBase>>& Sounds)
{
	return PickRandomFromRefs(Sounds, [](const TObjectPtr<USoundBase>& SoundRef)
	{
		return SoundRef.Get();
	});
}

USoundBase* BTZAudioSoundPicker::PickRandomLoad(const TArray<TSoftObjectPtr<USoundBase>>& Sounds)
{
	return PickRandomFromRefs(Sounds, [](const TSoftObjectPtr<USoundBase>& SoundRef)
	{
		return SoundRef.IsNull() ? nullptr : SoundRef.LoadSynchronous();
	});
}

USoundBase* BTZAudioSoundPicker::PickRandomLoad(
	const TArray<TSoftObjectPtr<USoundBase>>& Sounds,
	const TSoftObjectPtr<USoundBase>& LegacyFallback)
{
	if (USoundBase* Picked = PickRandomLoad(Sounds))
	{
		return Picked;
	}

	return LegacyFallback.IsNull() ? nullptr : LegacyFallback.LoadSynchronous();
}
