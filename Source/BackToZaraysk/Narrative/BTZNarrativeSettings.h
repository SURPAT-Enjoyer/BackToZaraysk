#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "BTZNarrativeSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "BTZ Narrative"))
class BACKTOZARAYSK_API UBTZNarrativeSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	static const UBTZNarrativeSettings* Get();

	UPROPERTY(EditAnywhere, Config, Category = "Dialogue")
	float TalkInteractDistanceCm = 200.f;

	/** Радиус показа подсказки «Говорить» от игрока до NPC (см). По умолчанию 2 м. */
	UPROPERTY(EditAnywhere, Config, Category = "Dialogue")
	float TalkPromptDistanceCm = 200.f;

	UPROPERTY(EditAnywhere, Config, Category = "Dialogue")
	float TalkScreenRadiusPx = 480.f;

	UPROPERTY(EditAnywhere, Config, Category = "Dialogue")
	float DialoguePartyRadiusCm = 1500.f;

	/** Радиус от NPC для сюжетного кооп-диалога: все остальные игроки должны быть внутри (см). По умолчанию 10 м. */
	UPROPERTY(EditAnywhere, Config, Category = "Dialogue|Coop", meta = (ClampMin = "100", UIMin = "100"))
	float StoryDialoguePartyRadiusCm = 1000.f;

	UPROPERTY(EditAnywhere, Config, Category = "Dialogue")
	bool bUseBuiltinGymDialogueWhenNoAsset = true;

	/** Включить подсказку «Говорить» (показывается только в TalkPromptDistanceCm от NPC). */
	UPROPERTY(EditAnywhere, Config, Category = "Dialogue")
	bool bAlwaysShowTalkPrompt = true;

	/** Таймаут голосования в коопе (сек). По истечении — подсчёт имеющихся голосов. */
	UPROPERTY(EditAnywhere, Config, Category = "Dialogue|Coop", meta = (ClampMin = "5", UIMin = "5"))
	float DialogueVoteTimeoutSec = 30.f;

	/** String Table для ключей LineId / ChoiceTextKey (Content → Localization). */
	UPROPERTY(EditAnywhere, Config, Category = "Dialogue|Content")
	TSoftObjectPtr<class UStringTable> DialogueStringTable;

	/** DT_DialogueVO: RowName = LineId, колонки Voice + DurationSec. */
	UPROPERTY(EditAnywhere, Config, Category = "Dialogue|Content", meta = (AllowedClasses = "/Script/Engine.DataTable"))
	FSoftObjectPath DialogueVODataTable;

	/** DT_DialogueGestures: RowName = GestureTag, колонка Montage. */
	UPROPERTY(EditAnywhere, Config, Category = "Dialogue|Content", meta = (AllowedClasses = "/Script/Engine.DataTable"))
	FSoftObjectPath DialogueGestureDataTable;

	/** Data Asset квестов для журнала и отображаемых имён. */
	UPROPERTY(EditAnywhere, Config, Category = "Quest")
	TArray<FSoftObjectPath> QuestDefinitionAssets;

	/** Показывать активные квесты в HUD (левый верхний угол). */
	UPROPERTY(EditAnywhere, Config, Category = "Quest")
	bool bShowQuestJournalOnHud = true;

	/** Имя слота USaveGame для фактов/квестов/репутации. */
	UPROPERTY(EditAnywhere, Config, Category = "Save")
	FString DefaultSaveSlotName = TEXT("BTZ_Campaign_Narrative");

	/** Загружать нарратив из DefaultSaveSlotName при StartPlay (server). */
	UPROPERTY(EditAnywhere, Config, Category = "Save")
	bool bRestoreNarrativeOnLevelStart = false;

	/** Автосохранение при выгрузке мира (EndPlay / PIE stop). */
	UPROPERTY(EditAnywhere, Config, Category = "Save")
	bool bAutoSaveNarrativeOnWorldTearDown = true;

	/** Не загружать слот, если SavedLevelName не совпадает с текущей картой. */
	UPROPERTY(EditAnywhere, Config, Category = "Save")
	bool bValidateSavedLevelNameOnLoad = false;
};
