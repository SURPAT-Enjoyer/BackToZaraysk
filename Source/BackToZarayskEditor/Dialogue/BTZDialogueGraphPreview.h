// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"

class UBTZDialogueAsset;

struct FBTZDialoguePreviewNarrativeState
{
	TSet<FName> ActiveFacts;
	TMap<FName, EBTZQuestState> QuestStates;
	TMap<uint64, int32> QuestCounters;
	TMap<int32, int32> Reputation;

	bool bAssumeWorldConditionsPass = true;

	void Reset();
};

class FBTZDialoguePreviewSimulator
{
public:
	void ResetSession();
	void ResetNarrativeState();

	bool StartFromResolvedStart(UBTZDialogueAsset* InAsset);
	bool StartFromNode(UBTZDialogueAsset* InAsset, const FBTZDialogueNodeId& StartNodeId);
	bool AdvanceLine();
	bool SubmitChoice(int32 ChoiceIndex);
	void Stop();

	bool IsActive() const;
	bool IsCompiledAssetReady(const UBTZDialogueAsset* InAsset, FString& OutReason) const;

	const FBTZDialogueClientView& GetView() const { return CachedView; }
	FBTZDialogueNodeId GetCurrentNodeId() const { return CurrentNodeId; }
	EBTZDialoguePhase GetPhase() const { return Phase; }
	const FString& GetStatusMessage() const { return StatusMessage; }
	const TArray<FString>& GetEffectLog() const { return EffectLog; }
	FBTZDialoguePreviewNarrativeState& GetMutableNarrativeState() { return NarrativeState; }
	const FBTZDialoguePreviewNarrativeState& GetNarrativeState() const { return NarrativeState; }

private:
	bool EnterNode(const FBTZDialogueNodeId& NodeId);
	void EndSession(const FString& Reason);
	void RebuildView();
	bool EvaluateConditions(const TArray<FBTZNarrativeCondition>& Conditions) const;
	TArray<FBTZDialogueChoice> FilterChoices(const FBTZDialogueNode& Node) const;
	void ApplyEffects(const TArray<FBTZNarrativeEffect>& Effects, const TCHAR* SourceLabel);
	static uint64 MakeQuestCounterKey(FName QuestId, FName CounterId);

	TObjectPtr<UBTZDialogueAsset> DialogueAsset = nullptr;
	FGuid SessionId;
	FBTZDialogueNodeId CurrentNodeId;
	EBTZDialoguePhase Phase = EBTZDialoguePhase::None;
	TArray<FBTZDialogueChoice> ActiveChoices;
	FBTZDialogueClientView CachedView;
	FBTZDialoguePreviewNarrativeState NarrativeState;
	TArray<FString> EffectLog;
	FString StatusMessage;
};
