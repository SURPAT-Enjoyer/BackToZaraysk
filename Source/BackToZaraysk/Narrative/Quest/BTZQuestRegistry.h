#pragma once

#include "CoreMinimal.h"

class UBTZQuestDefinition;

class BACKTOZARAYSK_API BTZQuestRegistry
{
public:
	static const UBTZQuestDefinition* FindDefinition(FName QuestId);
};
