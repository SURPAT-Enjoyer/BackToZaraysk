#pragma once

#include "CoreMinimal.h"

class UBTZNarrativeSubsystem;

namespace BTZNarrativePersistence
{
	bool AuthoritySaveToSlot(UBTZNarrativeSubsystem* Subsystem, const FString& SlotName, int32 UserIndex);
	bool AuthorityLoadFromSlot(UBTZNarrativeSubsystem* Subsystem, const FString& SlotName, int32 UserIndex);
}
