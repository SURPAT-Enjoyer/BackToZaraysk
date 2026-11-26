#include "BTZBotLootTypes.h"

#include "GameFramework/Actor.h"

FVector FBTZBotLootTarget::GetLocation() const
{
	if (AActor* A = Actor.Get())
	{
		return A->GetActorLocation();
	}
	return FVector::ZeroVector;
}
