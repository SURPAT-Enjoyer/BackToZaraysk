#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "BTZMenuPlayerController.generated.h"

UCLASS()
class BACKTOZARAYSK_API ABTZMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ABTZMenuPlayerController();

	/** Клиент вызывает RPC, сервер/standalone — travel напрямую. */
	void RequestStartNewGame();

	void RequestStartTestLevel();

	void RequestStartDemoLevel();

	void RequestContinueCampaign();

	UFUNCTION(Server, Reliable)
	void Server_RequestStartNewGame();

	UFUNCTION(Server, Reliable)
	void Server_RequestStartTestLevel();

	UFUNCTION(Server, Reliable)
	void Server_RequestStartDemoLevel();

	UFUNCTION(Server, Reliable)
	void Server_RequestContinueCampaign();

protected:
	virtual void ReceivedPlayer() override;

private:
	void AuthorityTravelToNewGame();

	void AuthorityTravelToTestLevel();

	void AuthorityTravelToDemoLevel();

	void AuthorityTravelToContinueCampaign();
};
