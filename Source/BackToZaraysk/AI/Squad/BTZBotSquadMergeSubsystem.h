#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Tickable.h"
#include "BTZBotSquadMergeSubsystem.generated.h"

class ABTZBotSquad;

UCLASS()
class BACKTOZARAYSK_API UBTZBotSquadMergeSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

	void RegisterSquad(ABTZBotSquad* Squad);
	void UnregisterSquad(ABTZBotSquad* Squad);

private:
	TArray<TWeakObjectPtr<ABTZBotSquad>> ActiveSquads;
	float EvaluationAccum = 0.f;

	void EvaluateMergeCandidates();
	void CheckActiveMergeMeetings();
	bool TryBeginMerge(ABTZBotSquad* Host, ABTZBotSquad* Guest);
	ABTZBotSquad* FindBestMergePartner(const ABTZBotSquad* Host) const;
};
