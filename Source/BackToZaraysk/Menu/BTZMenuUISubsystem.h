#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "BTZMenuUISubsystem.generated.h"

UCLASS()
class BACKTOZARAYSK_API UBTZMenuUISubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

private:
	bool bMenuShown = false;

	static bool ShouldShowMenuInWorld(const UWorld& InWorld);
	void ShowMainMenuDeferred();
	void ShowMainMenu(UWorld& InWorld);
};
