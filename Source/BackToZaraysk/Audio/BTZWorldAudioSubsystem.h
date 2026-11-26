#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "BTZWorldAudioSubsystem.generated.h"

UCLASS()
class BACKTOZARAYSK_API UBTZWorldAudioSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

private:
	static bool ShouldHandleAudioInWorld(const UWorld& InWorld);
	static bool IsMenuWorld(const UWorld& InWorld);

	void ApplyWorldAudio(UWorld& InWorld);
};
