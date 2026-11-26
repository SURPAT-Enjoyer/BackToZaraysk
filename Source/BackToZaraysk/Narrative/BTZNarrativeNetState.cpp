#include "BackToZaraysk/Narrative/BTZNarrativeNetState.h"

#include "Net/UnrealNetwork.h"

ABTZNarrativeNetState::ABTZNarrativeNetState()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicateMovement(false);
}

void ABTZNarrativeNetState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ABTZNarrativeNetState, NarrativeSnapshot);
}

void ABTZNarrativeNetState::AuthoritySetNarrativeSnapshot(const FBTZNarrativeReplicatedSnapshot& Snapshot)
{
	if (!HasAuthority())
	{
		return;
	}
	NarrativeSnapshot = Snapshot;
	ForceNetUpdate();
}

void ABTZNarrativeNetState::OnRep_NarrativeSnapshot()
{
}
