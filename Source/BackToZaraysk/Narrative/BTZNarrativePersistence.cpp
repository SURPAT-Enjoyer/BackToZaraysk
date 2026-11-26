#include "BackToZaraysk/Narrative/BTZNarrativePersistence.h"

#include "BackToZaraysk/Narrative/BTZNarrativeSaveGame.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSettings.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSubsystem.h"
#include "Kismet/GameplayStatics.h"

namespace BTZNarrativePersistence
{
	bool AuthoritySaveToSlot(UBTZNarrativeSubsystem* Subsystem, const FString& SlotName, const int32 UserIndex)
	{
		if (!Subsystem || SlotName.IsEmpty())
		{
			return false;
		}

		UWorld* World = Subsystem->GetWorld();
		if (!World || !World->GetAuthGameMode())
		{
			return false;
		}

		if (World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Narrative] Skip save '%s': client cannot persist host campaign (DL2 model)."), *SlotName);
			return false;
		}

		UBTZNarrativeSaveGame* SaveGame = Cast<UBTZNarrativeSaveGame>(
			UGameplayStatics::CreateSaveGameObject(UBTZNarrativeSaveGame::StaticClass()));
		if (!SaveGame)
		{
			return false;
		}

		Subsystem->AuthorityExportSaveData(SaveGame->SaveData);
		SaveGame->SavedLevelName = World->GetMapName();
		return UGameplayStatics::SaveGameToSlot(SaveGame, SlotName, UserIndex);
	}

	bool AuthorityLoadFromSlot(UBTZNarrativeSubsystem* Subsystem, const FString& SlotName, const int32 UserIndex)
	{
		if (!Subsystem || SlotName.IsEmpty())
		{
			return false;
		}

		UWorld* World = Subsystem->GetWorld();
		if (!World || !World->GetAuthGameMode())
		{
			return false;
		}

		if (!UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex))
		{
			return false;
		}

		USaveGame* Loaded = UGameplayStatics::LoadGameFromSlot(SlotName, UserIndex);
		const UBTZNarrativeSaveGame* SaveGame = Cast<UBTZNarrativeSaveGame>(Loaded);
		if (!SaveGame)
		{
			return false;
		}

		const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
		if (Settings && Settings->bValidateSavedLevelNameOnLoad && !SaveGame->SavedLevelName.IsEmpty())
		{
			if (!World->GetMapName().Equals(SaveGame->SavedLevelName, ESearchCase::IgnoreCase))
			{
				UE_LOG(LogTemp, Warning,
					TEXT("[Narrative] Save slot '%s' is for map '%s', current map is '%s' — skip load."),
					*SlotName,
					*SaveGame->SavedLevelName,
					*World->GetMapName());
				return false;
			}
		}

		Subsystem->AuthorityImportSaveData(SaveGame->SaveData);
		return true;
	}
}
