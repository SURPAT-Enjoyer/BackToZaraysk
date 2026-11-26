#pragma once

#include "CoreMinimal.h"
#include "BTZContinuumAgentRecord.h"
#include "BTZContinuumSaveGame.h"

class UBTZContinuumSubsystem;

namespace BTZContinuumPersistence
{
	void RecordToSaveData(const FBTZContinuumAgentRecord& Record, FBTZContinuumAgentSaveData& OutSave);
	void SaveDataToRecord(const FBTZContinuumAgentSaveData& Save, FBTZContinuumAgentRecord& OutRecord);

	bool AuthoritySaveToSlot(UBTZContinuumSubsystem* Subsystem, const FString& SlotName, int32 UserIndex, int32& OutNextAgentId);
	bool AuthorityLoadFromSlot(UBTZContinuumSubsystem* Subsystem, const FString& SlotName, int32 UserIndex, int32& OutNextAgentId);
}
