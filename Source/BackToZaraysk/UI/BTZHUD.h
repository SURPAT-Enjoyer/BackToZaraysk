#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "BTZHUD.generated.h"

UCLASS()
class BACKTOZARAYSK_API ABTZHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;
};

