#include "BackToZaraysk/Save/BTZSaveSubsystem.h"

#include "BackToZaraysk/AI/Continuum/BTZGlobalContinuumSubsystem.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumSubsystem.h"
#include "BackToZaraysk/Core/BTZGameInstance.h"
#include "BackToZaraysk/Inventory/BTZInventoryPersistence.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Inventory/LootSearch/BTZLootSearchSubsystem.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSubsystem.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BackToZaraysk/Save/BTZCampaignSlotSaveGame.h"
#include "BackToZaraysk/Save/BTZPlayerProgressSaveGame.h"
#include "BackToZaraysk/Save/BTZGuestRewardSaveGame.h"
#include "BackToZaraysk/Save/BTZWorldStateSaveGame.h"
#include "BackToZaraysk/Save/BTZWorldPersistence.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"

DEFINE_LOG_CATEGORY_STATIC(LogBTZSave, Log, All);

namespace
{
	static void AppendInventoryAsBackpackLoot(FBTZInventorySaveData& Target, const FBTZInventorySaveData& Source)
	{
		if (Source.Items.Num() <= 0)
		{
			return;
		}

		const int32 ItemIndexBase = Target.Items.Num();
		const int32 BackpackPosBase = Target.Backpack.Num();
		Target.Items.Append(Source.Items);

		auto AppendBackpackItem = [&Target, ItemIndexBase, BackpackPosBase](const int32 SourceItemIndex, const int32 Position)
		{
			if (SourceItemIndex == INDEX_NONE)
			{
				return;
			}

			FBTZSavedBackpackRow Row;
			Row.ItemIndex = ItemIndexBase + SourceItemIndex;
			Row.Position = FMath::Max(0, BackpackPosBase + Position);
			Target.Backpack.Add(Row);
		};

		int32 NextPosition = 0;
		for (const FBTZSavedEquipmentMirrorSlot& EquipRow : Source.Equipment)
		{
			AppendBackpackItem(EquipRow.EquippedItemIndex, NextPosition++);
		}
		for (const FBTZSavedBackpackRow& BackpackRow : Source.Backpack)
		{
			AppendBackpackItem(BackpackRow.ItemIndex, NextPosition++);
		}
		for (const int32 BeltIndex : Source.BeltItemIndices)
		{
			AppendBackpackItem(BeltIndex, NextPosition++);
		}
		for (const FBTZSavedPocketRow& PocketRow : Source.Pockets)
		{
			AppendBackpackItem(PocketRow.ItemIndex, NextPosition++);
		}
	}
}

UBTZSaveSubsystem* UBTZSaveSubsystem::Get(const UGameInstance* GameInstance)
{
	return GameInstance ? GameInstance->GetSubsystem<UBTZSaveSubsystem>() : nullptr;
}

bool UBTZSaveSubsystem::HasContinueData() const
{
	constexpr int32 UserIndex = 0;
	return UGameplayStatics::DoesSaveGameExist(BTZSave::CampaignMetaSlot, UserIndex)
		&& UGameplayStatics::DoesSaveGameExist(UBTZGameInstance::NarrativeSaveSlot, UserIndex)
		&& UGameplayStatics::DoesSaveGameExist(UBTZGameInstance::ContinuumSaveSlot, UserIndex)
		&& UGameplayStatics::DoesSaveGameExist(BTZSave::PlayerProgressSlot, UserIndex)
		&& UGameplayStatics::DoesSaveGameExist(BTZSave::WorldStateSlot, UserIndex);
}

FString UBTZSaveSubsystem::GetContinueMapAssetPath() const
{
	FBTZCampaignSlotMetadata Metadata;
	if (!LoadCampaignMetadata(Metadata) || Metadata.SavedMapAssetPath.IsEmpty())
	{
		return FString();
	}
	return Metadata.SavedMapAssetPath;
}

FText UBTZSaveSubsystem::GetContinueButtonLabel() const
{
	FBTZCampaignSlotMetadata Metadata;
	if (!LoadCampaignMetadata(Metadata))
	{
		return FText::FromString(TEXT("Продолжить"));
	}

	FString MapLabel = Metadata.SavedMapShortName;
	if (MapLabel.IsEmpty() && !Metadata.SavedMapAssetPath.IsEmpty())
	{
		MapLabel = FPackageName::GetShortName(Metadata.SavedMapAssetPath);
	}

	if (MapLabel.IsEmpty())
	{
		return FText::FromString(TEXT("Продолжить"));
	}

	return FText::FromString(FString::Printf(TEXT("Продолжить — %s"), *MapLabel));
}

bool UBTZSaveSubsystem::SaveCampaign(UWorld* World)
{
	if (!CanWriteCampaignSlots(World))
	{
		UE_LOG(LogBTZSave, Warning, TEXT("[BTZSave] SaveCampaign rejected (no authority / client guest)."));
		return false;
	}

	UBTZNarrativeSubsystem* Narrative = UBTZNarrativeSubsystem::Get(World);
	UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(World);
	if (!Narrative || !Continuum)
	{
		UE_LOG(LogBTZSave, Error, TEXT("[BTZSave] SaveCampaign aborted: missing narrative/continuum subsystem."));
		return false;
	}

	constexpr int32 UserIndex = 0;
	const bool bNarrativeOk = Narrative->AuthoritySaveNarrative(UBTZGameInstance::NarrativeSaveSlot, UserIndex);
	bool bContinuumOk = false;
	if (UGameInstance* GameInstance = World->GetGameInstance())
	{
		if (UBTZGlobalContinuumSubsystem* GlobalContinuum = GameInstance->GetSubsystem<UBTZGlobalContinuumSubsystem>())
		{
			if (GlobalContinuum->HasRuntimeSnapshot())
			{
				UBTZContinuumSaveGame* ContinuumSave = Cast<UBTZContinuumSaveGame>(
					UGameplayStatics::CreateSaveGameObject(UBTZContinuumSaveGame::StaticClass()));
				if (ContinuumSave)
				{
					GlobalContinuum->AuthorityExportToSaveGame(*ContinuumSave);
					ContinuumSave->SavedLevelName = World->GetMapName();
					if (UBTZLootSearchSubsystem* LootSearch = UBTZLootSearchSubsystem::Get(World))
					{
						LootSearch->AuthorityExportToSaveData(ContinuumSave->LootSearchRecords, 0);
					}
					bContinuumOk = UGameplayStatics::SaveGameToSlot(ContinuumSave, UBTZGameInstance::ContinuumSaveSlot, UserIndex);
				}
			}
		}
	}
	if (!bContinuumOk)
	{
		bContinuumOk = Continuum->AuthoritySaveContinuum(UBTZGameInstance::ContinuumSaveSlot, UserIndex);
	}
	if (!bNarrativeOk || !bContinuumOk)
	{
		UE_LOG(LogBTZSave, Warning, TEXT("[BTZSave] Partial save failure narrative=%d continuum=%d"), bNarrativeOk ? 1 : 0, bContinuumOk ? 1 : 0);
	}

	UBTZCampaignSlotSaveGame* MetaSave = Cast<UBTZCampaignSlotSaveGame>(
		UGameplayStatics::CreateSaveGameObject(UBTZCampaignSlotSaveGame::StaticClass()));
	UBTZPlayerProgressSaveGame* PlayerSave = Cast<UBTZPlayerProgressSaveGame>(
		UGameplayStatics::CreateSaveGameObject(UBTZPlayerProgressSaveGame::StaticClass()));
	if (!MetaSave || !PlayerSave)
	{
		return false;
	}

	MetaSave->Metadata.SaveVersion = BTZSave::CampaignSaveVersion;
	MetaSave->Metadata.SavedMapAssetPath = ResolveMapAssetPathForWorld(World);
	MetaSave->Metadata.SavedMapShortName = UGameplayStatics::GetCurrentLevelName(World, /*bRemovePrefixString*/ true);
	MetaSave->Metadata.SavedAt = FDateTime::Now();
	MetaSave->Metadata.Summary = BuildCampaignSummary(World);

	PlayerSave->bHasPlayerTransform = false;
	PlayerSave->bHasInventory = false;
	if (APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0))
	{
		PlayerSave->bHasPlayerTransform = true;
		PlayerSave->PlayerLocation = PlayerPawn->GetActorLocation();
		PlayerSave->PlayerRotation = PlayerPawn->GetActorRotation();

		if (UInventoryComponent* Inventory = PlayerPawn->FindComponentByClass<UInventoryComponent>())
		{
			PlayerSave->bHasInventory = BTZInventoryPersistence::AuthorityExport(Inventory, PlayerSave->Inventory);
		}
	}

	const bool bMetaOk = UGameplayStatics::SaveGameToSlot(MetaSave, BTZSave::CampaignMetaSlot, UserIndex);
	const bool bPlayerOk = UGameplayStatics::SaveGameToSlot(PlayerSave, BTZSave::PlayerProgressSlot, UserIndex);

	bool bWorldOk = true;
	UBTZWorldStateSaveGame* WorldSave = Cast<UBTZWorldStateSaveGame>(
		UGameplayStatics::CreateSaveGameObject(UBTZWorldStateSaveGame::StaticClass()));
	if (WorldSave)
	{
		FBTZWorldStateSaveData CurrentWorldState;
		BTZWorldPersistence::AuthorityExport(World, CurrentWorldState);
		WorldSave->WorldState = CurrentWorldState;
		CollectRuntimeWorldStates(WorldSave->WorldStates);
		if (!CurrentWorldState.SavedMapShortName.IsEmpty())
		{
			bool bReplacedCurrent = false;
			for (FBTZWorldStateSaveData& SavedState : WorldSave->WorldStates)
			{
				if (SavedState.SavedMapShortName.Equals(CurrentWorldState.SavedMapShortName, ESearchCase::IgnoreCase))
				{
					SavedState = CurrentWorldState;
					bReplacedCurrent = true;
					break;
				}
			}
			if (!bReplacedCurrent)
			{
				WorldSave->WorldStates.Add(CurrentWorldState);
			}
		}
		bWorldOk = UGameplayStatics::SaveGameToSlot(WorldSave, BTZSave::WorldStateSlot, UserIndex);
	}

	UE_LOG(LogBTZSave, Log, TEXT("[BTZSave] Saved campaign map='%s' narrative=%d continuum=%d meta=%d player=%d inventory=%d world=%d"),
		*MetaSave->Metadata.SavedMapAssetPath,
		bNarrativeOk ? 1 : 0,
		bContinuumOk ? 1 : 0,
		bMetaOk ? 1 : 0,
		bPlayerOk ? 1 : 0,
		PlayerSave->bHasInventory ? 1 : 0,
		bWorldOk ? 1 : 0);

	return bNarrativeOk && bContinuumOk && bMetaOk && bPlayerOk && bWorldOk;
}

void UBTZSaveSubsystem::SavePendingGuestRewardFromLocalPlayer(UWorld* World)
{
	if (!World || World->GetNetMode() != NM_Client)
	{
		return;
	}

	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0);
	if (!PlayerPawn || !PlayerPawn->IsLocallyControlled())
	{
		return;
	}

	UInventoryComponent* Inventory = PlayerPawn->FindComponentByClass<UInventoryComponent>();
	if (!Inventory)
	{
		return;
	}

	UBTZGuestRewardSaveGame* GuestSave = Cast<UBTZGuestRewardSaveGame>(
		UGameplayStatics::CreateSaveGameObject(UBTZGuestRewardSaveGame::StaticClass()));
	if (!GuestSave)
	{
		return;
	}

	GuestSave->bHasInventory = BTZInventoryPersistence::ExportLocalControlledSnapshot(Inventory, GuestSave->Inventory);
	GuestSave->SavedAt = FDateTime::Now();

	constexpr int32 UserIndex = 0;
	if (!GuestSave->bHasInventory)
	{
		if (UGameplayStatics::DoesSaveGameExist(BTZSave::GuestPendingRewardSlot, UserIndex))
		{
			UGameplayStatics::DeleteGameInSlot(BTZSave::GuestPendingRewardSlot, UserIndex);
		}
		UE_LOG(LogBTZSave, Log, TEXT("[BTZSave] Guest reward skipped (empty inventory)"));
		return;
	}

	const bool bOk = UGameplayStatics::SaveGameToSlot(GuestSave, BTZSave::GuestPendingRewardSlot, UserIndex);
	UE_LOG(LogBTZSave, Log, TEXT("[BTZSave] Guest reward saved items=%d ok=%d"),
		GuestSave->Inventory.Items.Num(),
		bOk ? 1 : 0);
}

void UBTZSaveSubsystem::AuthorityPreparePlayerTransformFromSlot()
{
	bPendingApplyPlayerTransform = false;
	bPendingApplyInventory = false;
	bPendingApplyWorldState = false;
	PendingInventory = FBTZInventorySaveData();
	PendingWorldState = FBTZWorldStateSaveData();
	RuntimeWorldStateByMap.Reset();

	constexpr int32 UserIndex = 0;
	if (!UGameplayStatics::DoesSaveGameExist(BTZSave::PlayerProgressSlot, UserIndex))
	{
		return;
	}

	const UBTZPlayerProgressSaveGame* PlayerSave = Cast<UBTZPlayerProgressSaveGame>(
		UGameplayStatics::LoadGameFromSlot(BTZSave::PlayerProgressSlot, UserIndex));
	if (!PlayerSave)
	{
		return;
	}

	if (PlayerSave->bHasPlayerTransform)
	{
		bPendingApplyPlayerTransform = true;
		PendingPlayerLocation = PlayerSave->PlayerLocation;
		PendingPlayerRotation = PlayerSave->PlayerRotation;
	}

	if (PlayerSave->bHasInventory)
	{
		bPendingApplyInventory = true;
		PendingInventory = PlayerSave->Inventory;
	}

	if (UGameplayStatics::DoesSaveGameExist(BTZSave::WorldStateSlot, UserIndex))
	{
		if (const UBTZWorldStateSaveGame* WorldSave = Cast<UBTZWorldStateSaveGame>(
			UGameplayStatics::LoadGameFromSlot(BTZSave::WorldStateSlot, UserIndex)))
		{
			for (const FBTZWorldStateSaveData& SavedState : WorldSave->WorldStates)
			{
				if (!SavedState.SavedMapShortName.IsEmpty())
				{
					RuntimeWorldStateByMap.Add(SavedState.SavedMapShortName, SavedState);
				}
			}

			const FBTZWorldStateSaveData& PrimaryWorldState =
				!WorldSave->WorldState.SavedMapShortName.IsEmpty() ? WorldSave->WorldState
				: (WorldSave->WorldStates.Num() > 0 ? WorldSave->WorldStates[0] : WorldSave->WorldState);
			if (!PrimaryWorldState.SavedMapShortName.IsEmpty())
			{
				bPendingApplyWorldState = true;
				PendingWorldState = PrimaryWorldState;
				RuntimeWorldStateByMap.Add(PendingWorldState.SavedMapShortName, PendingWorldState);
			}
		}
	}

	TryMergeGuestPendingReward();
}

void UBTZSaveSubsystem::TryMergeGuestPendingReward()
{
	constexpr int32 UserIndex = 0;
	if (!UGameplayStatics::DoesSaveGameExist(BTZSave::GuestPendingRewardSlot, UserIndex))
	{
		return;
	}

	UBTZGuestRewardSaveGame* GuestSave = Cast<UBTZGuestRewardSaveGame>(
		UGameplayStatics::LoadGameFromSlot(BTZSave::GuestPendingRewardSlot, UserIndex));
	UGameplayStatics::DeleteGameInSlot(BTZSave::GuestPendingRewardSlot, UserIndex);

	if (!GuestSave || !GuestSave->bHasInventory)
	{
		return;
	}

	if (bPendingApplyInventory)
	{
		AppendInventoryAsBackpackLoot(PendingInventory, GuestSave->Inventory);
	}
	else
	{
		bPendingApplyInventory = true;
		PendingInventory = GuestSave->Inventory;
	}
	UE_LOG(LogBTZSave, Log, TEXT("[BTZSave] Merged guest pending reward items=%d"), PendingInventory.Items.Num());
}

bool UBTZSaveSubsystem::AuthorityConsumePendingWorldState(const UWorld* World, FBTZWorldStateSaveData& OutData)
{
	if (!World || !bPendingApplyWorldState)
	{
		return false;
	}

	const FString CurrentMap = UGameplayStatics::GetCurrentLevelName(World, /*bRemovePrefixString*/ true);
	if (!PendingWorldState.SavedMapShortName.IsEmpty()
		&& !CurrentMap.Equals(PendingWorldState.SavedMapShortName, ESearchCase::IgnoreCase))
	{
		return false;
	}

	OutData = PendingWorldState;
	bPendingApplyWorldState = false;
	PendingWorldState = FBTZWorldStateSaveData();
	return true;
}

bool UBTZSaveSubsystem::AuthorityConsumeRuntimeWorldState(const UWorld* World, FBTZWorldStateSaveData& OutData)
{
	if (!World)
	{
		return false;
	}

	const FString CurrentMap = UGameplayStatics::GetCurrentLevelName(World, /*bRemovePrefixString*/ true);
	FBTZWorldStateSaveData* Found = RuntimeWorldStateByMap.Find(CurrentMap);
	if (!Found)
	{
		return false;
	}

	OutData = *Found;
	return true;
}

bool UBTZSaveSubsystem::CaptureRuntimeWorldState(UWorld* World)
{
	if (!World || !World->GetAuthGameMode())
	{
		return false;
	}

	FBTZWorldStateSaveData Captured;
	if (!BTZWorldPersistence::AuthorityExport(World, Captured) || Captured.SavedMapShortName.IsEmpty())
	{
		return false;
	}

	RuntimeWorldStateByMap.Add(Captured.SavedMapShortName, Captured);
	return true;
}

void UBTZSaveSubsystem::ClearRuntimeWorldStateCache()
{
	RuntimeWorldStateByMap.Reset();
}

void UBTZSaveSubsystem::CollectRuntimeWorldStates(TArray<FBTZWorldStateSaveData>& OutStates) const
{
	OutStates.Reset();
	for (const TPair<FString, FBTZWorldStateSaveData>& Pair : RuntimeWorldStateByMap)
	{
		if (!Pair.Key.IsEmpty())
		{
			OutStates.Add(Pair.Value);
		}
	}
}

void UBTZSaveSubsystem::AuthorityApplyPendingPlayerTransform(UWorld* World)
{
	if (!World || !World->GetAuthGameMode())
	{
		return;
	}

	if (!bPendingApplyPlayerTransform && !bPendingApplyInventory)
	{
		return;
	}

	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0);
	if (!PlayerPawn)
	{
		return;
	}

	if (bPendingApplyPlayerTransform)
	{
		PlayerPawn->SetActorLocationAndRotation(PendingPlayerLocation, PendingPlayerRotation, false, nullptr, ETeleportType::TeleportPhysics);
		bPendingApplyPlayerTransform = false;
		UE_LOG(LogBTZSave, Log, TEXT("[BTZSave] Applied player transform loc=%s"), *PendingPlayerLocation.ToString());
	}

	if (bPendingApplyInventory)
	{
		if (UInventoryComponent* Inventory = PlayerPawn->FindComponentByClass<UInventoryComponent>())
		{
			if (BTZInventoryPersistence::AuthorityImport(Inventory, PendingInventory))
			{
				UE_LOG(LogBTZSave, Log, TEXT("[BTZSave] Applied player inventory items=%d"), PendingInventory.Items.Num());
			}
		}
		bPendingApplyInventory = false;
		PendingInventory = FBTZInventorySaveData();
	}
}

void UBTZSaveSubsystem::DeleteCampaignSlots()
{
	constexpr int32 UserIndex = 0;

	auto DeleteSlot = [UserIndex](const FString& SlotName)
	{
		if (UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex))
		{
			UGameplayStatics::DeleteGameInSlot(SlotName, UserIndex);
		}
	};

	DeleteSlot(UBTZGameInstance::NarrativeSaveSlot);
	DeleteSlot(UBTZGameInstance::ContinuumSaveSlot);
	DeleteSlot(BTZSave::CampaignMetaSlot);
	DeleteSlot(BTZSave::PlayerProgressSlot);
	DeleteSlot(BTZSave::WorldStateSlot);

	bPendingApplyPlayerTransform = false;
	bPendingApplyInventory = false;
	bPendingApplyWorldState = false;
	PendingInventory = FBTZInventorySaveData();
	PendingWorldState = FBTZWorldStateSaveData();
	RuntimeWorldStateByMap.Reset();
}

bool UBTZSaveSubsystem::CanWriteCampaignSlots(const UWorld* World) const
{
	if (!World || !World->GetAuthGameMode() || World->GetNetMode() == NM_Client)
	{
		return false;
	}

	if (const UBTZGameInstance* GI = Cast<UBTZGameInstance>(GetGameInstance()))
	{
		return GI->CanPersistCampaignProgress();
	}

	return true;
}

bool UBTZSaveSubsystem::LoadCampaignMetadata(FBTZCampaignSlotMetadata& OutMetadata) const
{
	constexpr int32 UserIndex = 0;
	if (!UGameplayStatics::DoesSaveGameExist(BTZSave::CampaignMetaSlot, UserIndex))
	{
		return false;
	}

	const UBTZCampaignSlotSaveGame* MetaSave = Cast<UBTZCampaignSlotSaveGame>(
		UGameplayStatics::LoadGameFromSlot(BTZSave::CampaignMetaSlot, UserIndex));
	if (!MetaSave)
	{
		return false;
	}

	OutMetadata = MetaSave->Metadata;
	return !OutMetadata.SavedMapAssetPath.IsEmpty();
}

FString UBTZSaveSubsystem::ResolveMapAssetPathForWorld(const UWorld* World) const
{
	if (!World)
	{
		return FString();
	}

	const FString ShortName = UGameplayStatics::GetCurrentLevelName(World, /*bRemovePrefixString*/ true);
	if (const UBTZGameInstance* GI = Cast<UBTZGameInstance>(GetGameInstance()))
	{
		const FString TestPath = GI->GetTestLevelMapPath();
		if (!TestPath.IsEmpty()
			&& ShortName.Equals(FPackageName::GetShortName(TestPath), ESearchCase::IgnoreCase))
		{
			return TestPath;
		}
		const FString DemoPath = GI->GetDemoMapPath();
		if (!DemoPath.IsEmpty()
			&& ShortName.Equals(FPackageName::GetShortName(DemoPath), ESearchCase::IgnoreCase))
		{
			return DemoPath;
		}
	}

	return FString::Printf(TEXT("/Game/BackToZaraysk/Maps/%s"), *ShortName);
}

FString UBTZSaveSubsystem::BuildCampaignSummary(const UWorld* World) const
{
	if (const UBTZNarrativeSubsystem* Narrative = UBTZNarrativeSubsystem::Get(World))
	{
		const FBTZNarrativeReplicatedSnapshot& Journal = Narrative->GetJournalSnapshotForUI();
		if (Journal.JournalEntries.Num() > 0)
		{
			return Journal.JournalEntries[0].DisplayName.ToString();
		}
	}

	return FString();
}
