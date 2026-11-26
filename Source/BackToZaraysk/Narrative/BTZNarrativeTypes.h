#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"
#include "BTZNarrativeTypes.generated.h"

USTRUCT(BlueprintType)
struct FBTZQuestId
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	FName Value;

	bool IsValid() const { return !Value.IsNone(); }

	bool operator==(const FBTZQuestId& Other) const { return Value == Other.Value; }
	friend uint32 GetTypeHash(const FBTZQuestId& Id) { return GetTypeHash(Id.Value); }
};

USTRUCT(BlueprintType)
struct FBTZDialogueNodeId
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	FName Value;

	bool IsValid() const { return !Value.IsNone(); }

	bool operator==(const FBTZDialogueNodeId& Other) const { return Value == Other.Value; }
	friend uint32 GetTypeHash(const FBTZDialogueNodeId& Id) { return GetTypeHash(Id.Value); }
};

USTRUCT(BlueprintType)
struct FBTZFactId
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	FName Value;

	bool IsValid() const { return !Value.IsNone(); }

	bool operator==(const FBTZFactId& Other) const { return Value == Other.Value; }
	friend uint32 GetTypeHash(const FBTZFactId& Id) { return GetTypeHash(Id.Value); }
};

USTRUCT(BlueprintType)
struct FBTZDialogueLineId
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	FName Value;
};

UENUM(BlueprintType)
enum class EBTZQuestState : uint8
{
	Inactive UMETA(DisplayName = "Inactive"),
	Active UMETA(DisplayName = "Active"),
	Completed UMETA(DisplayName = "Completed"),
	Failed UMETA(DisplayName = "Failed"),
};

USTRUCT(BlueprintType)
struct FBTZQuestRuntimeState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	FBTZQuestId QuestId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	EBTZQuestState State = EBTZQuestState::Inactive;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	int32 StageIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	TMap<FName, int32> Counters;
};

USTRUCT(BlueprintType)
struct FBTZFactRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	FBTZFactId FactId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	bool bValue = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	int32 IntValue = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	float TimeSet = 0.f;
};

UENUM(BlueprintType)
enum class EBTZNarrativeConditionType : uint8
{
	Always UMETA(DisplayName = "Always"),
	HasFact UMETA(DisplayName = "Has Fact"),
	QuestStateEquals UMETA(DisplayName = "Quest State Equals"),
	QuestCounterAtLeast UMETA(DisplayName = "Quest Counter At Least"),
	ReputationAtLeast UMETA(DisplayName = "Reputation At Least"),
	FactionAttitude UMETA(DisplayName = "Faction Attitude"),
	WorldActorDead UMETA(DisplayName = "World Actor Dead"),
	CustomTag UMETA(DisplayName = "Custom Tag"),
};

USTRUCT(BlueprintType)
struct FBTZNarrativeCondition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	EBTZNarrativeConditionType Type = EBTZNarrativeConditionType::Always;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	FName ParamA;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	FName ParamB;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	int32 IntParam = 0;

	/** If true, the condition result is inverted (e.g. Has Fact + Invert = «пока факта нет»). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative", meta = (DisplayName = "Invert"))
	bool bInvert = false;
};

UENUM(BlueprintType)
enum class EBTZNarrativeEffectType : uint8
{
	SetFact UMETA(DisplayName = "Set Fact"),
	ClearFact UMETA(DisplayName = "Clear Fact"),
	StartQuest UMETA(DisplayName = "Start Quest"),
	AdvanceQuest UMETA(DisplayName = "Advance Quest"),
	CompleteQuest UMETA(DisplayName = "Complete Quest"),
	FailQuest UMETA(DisplayName = "Fail Quest"),
	AddReputation UMETA(DisplayName = "Add Reputation"),
	EndDialogue UMETA(DisplayName = "End Dialogue"),
	OpenShop UMETA(DisplayName = "Open Shop"),
	GiveReward UMETA(DisplayName = "Выдать награду"),
};

/** Одна позиция награды: blueprint pickup-а и количество. */
USTRUCT(BlueprintType)
struct FBTZQuestRewardItem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative", meta = (DisplayName = "Item Pickup"))
	TSubclassOf<class APickupBase> PickupBlueprintClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative", meta = (ClampMin = "1", UIMin = "1"))
	int32 Quantity = 1;
};

USTRUCT(BlueprintType)
struct FBTZNarrativeEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	EBTZNarrativeEffectType Type = EBTZNarrativeEffectType::SetFact;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	FName ParamA;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	FName ParamB;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	int32 IntParam = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative")
	bool bBoolParam = true;

	/** Для Type=GiveReward: список предметов и количеств. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Narrative", meta = (EditCondition = "Type==EBTZNarrativeEffectType::GiveReward", EditConditionHides))
	TArray<FBTZQuestRewardItem> RewardItems;
};

UENUM(BlueprintType)
enum class EBTZDialoguePhase : uint8
{
	None UMETA(DisplayName = "None"),
	Line UMETA(DisplayName = "Line"),
	Choice UMETA(DisplayName = "Choice"),
	Voting UMETA(DisplayName = "Voting"),
	Ended UMETA(DisplayName = "Ended"),
};

/** Реплицируемый снимок голосования (кооп) — хранится на GameState. */
USTRUCT(BlueprintType)
struct FBTZDialogueVoteSnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	FGuid SessionId;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	TArray<int32> VotesPerChoice;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	int32 TotalEligibleVoters = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	int32 VotesReceived = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	bool bVotingActive = false;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	bool bResolved = false;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	int32 WinningChoiceIndex = -1;
};

USTRUCT(BlueprintType)
struct FBTZNarrativeContext
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Narrative")
	TObjectPtr<UWorld> World = nullptr;

	UPROPERTY(BlueprintReadWrite, Category = "Narrative")
	TObjectPtr<class ABTZBaseCharacter> InstigatorPlayer = nullptr;

	UPROPERTY(BlueprintReadWrite, Category = "Narrative")
	TArray<TObjectPtr<class ABTZBaseCharacter>> Participants;

	UPROPERTY(BlueprintReadWrite, Category = "Narrative")
	TObjectPtr<AActor> DialogueTarget = nullptr;

	UPROPERTY(BlueprintReadWrite, Category = "Narrative")
	TObjectPtr<class UBTZNarrativeSubsystem> Narrative = nullptr;
};

USTRUCT(BlueprintType)
struct FBTZDialogueClientView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	FGuid SessionId;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	FText SpeakerName;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	TObjectPtr<class UTexture2D> PlayerCharacterIcon = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	TObjectPtr<class UTexture2D> NpcCharacterIcon = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	FText LineText;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	bool bIsChoiceNode = false;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	TArray<FText> ChoiceTexts;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	bool bCanAdvance = false;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	bool bSessionActive = false;

	/** Кооп: идёт голосование за вариант ответа. */
	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	bool bIsVoting = false;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	int32 LocalPlayerVoteIndex = -1;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	TArray<int32> VotesPerChoice;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	int32 VotesReceived = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	int32 TotalEligibleVoters = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	float VoteTimeRemainingSec = 0.f;

	/** Ключ локализации / VO текущей реплики. */
	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	FName CurrentLineId;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	float MinDisplayDurationSec = 0.f;
};

/** Запись журнала квестов для HUD (реплицируется клиентам). */
USTRUCT(BlueprintType)
struct FBTZQuestJournalEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	FName QuestId;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	FText DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	int32 StageIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	EBTZQuestState State = EBTZQuestState::Inactive;
};

USTRUCT(BlueprintType)
struct FBTZNarrativeReplicatedSnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Narrative")
	TArray<FBTZQuestJournalEntry> JournalEntries;
};

/** Сохранённый stock торговца (narrative save). */
USTRUCT()
struct FBTZShopVendorStockSaveEntry
{
	GENERATED_BODY()

	UPROPERTY()
	FName VendorKey;

	UPROPERTY()
	FName ShopId;

	UPROPERTY()
	TMap<FName, int32> RemainingSaleStockByRow;

	UPROPERTY()
	double LastRefreshTimeSeconds = 0.0;

	/** RowId позиций SaleStock с bNeverRestock, исчерпанных навсегда. */
	UPROPERTY()
	TArray<FName> NeverRestockExhaustedRows;
};

USTRUCT()
struct FBTZShopLifetimePurchaseSaveEntry
{
	GENERATED_BODY()

	UPROPERTY()
	FString PlayerNetId;

	UPROPERTY()
	FName ShopId;

	UPROPERTY()
	FName RowId;

	UPROPERTY()
	int32 Count = 0;
};

USTRUCT()
struct FBTZNarrativeSaveData
{
	GENERATED_BODY()

	UPROPERTY()
	TMap<FName, FBTZFactRecord> Facts;

	UPROPERTY()
	TMap<FName, FBTZQuestRuntimeState> Quests;

	UPROPERTY()
	TMap<EBTZFactionId, int32> FactionReputation;

	UPROPERTY()
	TArray<FBTZShopVendorStockSaveEntry> ShopVendorStocks;

	UPROPERTY()
	TArray<FBTZShopLifetimePurchaseSaveEntry> ShopLifetimePurchases;
};
