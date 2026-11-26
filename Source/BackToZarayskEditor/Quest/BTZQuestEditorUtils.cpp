// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Quest/BTZQuestEditorUtils.h"

#include "BackToZaraysk/Narrative/BTZNarrativeSettings.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"
#include "BackToZaraysk/Narrative/Quest/BTZQuestDefinition.h"
#include "BackToZarayskEditor/Quest/BTZQuestValidator.h"

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Framework/Notifications/NotificationManager.h"
#include "Misc/MessageDialog.h"
#include "Modules/ModuleManager.h"
#include "Widgets/Notifications/SNotificationList.h"

#define LOCTEXT_NAMESPACE "BTZQuestEditorUtils"

bool BTZQuestEditorUtils::IsQuestRegisteredInSettings(const UBTZQuestDefinition* Quest)
{
	if (!Quest)
	{
		return false;
	}

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	if (!Settings)
	{
		return false;
	}

	const FSoftObjectPath SoftPath(Quest);
	for (const FSoftObjectPath& Path : Settings->QuestDefinitionAssets)
	{
		if (Path == SoftPath)
		{
			return true;
		}
	}
	return false;
}

bool BTZQuestEditorUtils::RegisterQuestInSettings(UBTZQuestDefinition* Quest, FString* OutError)
{
	if (!Quest)
	{
		if (OutError)
		{
			*OutError = TEXT("Quest is null.");
		}
		return false;
	}

	UBTZNarrativeSettings* Settings = GetMutableDefault<UBTZNarrativeSettings>();
	if (!Settings)
	{
		if (OutError)
		{
			*OutError = TEXT("Failed to get UBTZNarrativeSettings.");
		}
		return false;
	}

	const FSoftObjectPath SoftPath(Quest);
	if (IsQuestRegisteredInSettings(Quest))
	{
		return true;
	}

	Settings->Modify();
	Settings->QuestDefinitionAssets.Add(SoftPath);
	Settings->SaveConfig();
	Settings->TryUpdateDefaultConfigFile();

	FNotificationInfo Info(FText::Format(
		LOCTEXT("Registered", "Registered quest '{0}' in BTZ Narrative settings."),
		FText::FromString(Quest->GetName())));
	Info.ExpireDuration = 3.f;
	FSlateNotificationManager::Get().AddNotification(Info);
	return true;
}

bool BTZQuestEditorUtils::CanSaveQuestAsset(const UBTZQuestDefinition* Quest, FBTZQuestValidationResult& OutResult)
{
	BTZQuestValidator::Validate(Quest, OutResult);
	return OutResult.IsValid();
}

void BTZQuestEditorUtils::ShowValidationFeedback(const FText& Title, const FBTZQuestValidationResult& Result)
{
	FString Body = Title.ToString();
	Body += TEXT("\n\n");
	for (const FBTZQuestValidationIssue& Issue : Result.Issues)
	{
		const TCHAR* Sev = Issue.Severity == EBTZQuestIssueSeverity::Error ? TEXT("[Error] ") : TEXT("[Warn] ");
		Body += Sev;
		Body += Issue.Message;
		Body += TEXT("\n");
	}
	FMessageDialog::Open(EAppMsgType::Ok, FText::FromString(Body), Title);
}

namespace
{
void CollectFromConditions(
	const TArray<FBTZNarrativeCondition>& Conditions,
	const FName QuestId,
	const FSoftObjectPath& AssetPath,
	const FString& Prefix,
	TArray<FBTZQuestReferenceHit>& OutHits)
{
	for (int32 i = 0; i < Conditions.Num(); ++i)
	{
		const FBTZNarrativeCondition& C = Conditions[i];
		const bool bQuestCond =
			C.Type == EBTZNarrativeConditionType::QuestStateEquals
			|| C.Type == EBTZNarrativeConditionType::QuestCounterAtLeast;
		if (bQuestCond && C.ParamA == QuestId)
		{
			FBTZQuestReferenceHit Hit;
			Hit.AssetPath = AssetPath;
			Hit.Context = FString::Printf(TEXT("%s Conditions[%d]"), *Prefix, i);
			OutHits.Add(Hit);
		}
	}
}

void CollectFromEffects(
	const TArray<FBTZNarrativeEffect>& Effects,
	const FName QuestId,
	const FSoftObjectPath& AssetPath,
	const FString& Prefix,
	TArray<FBTZQuestReferenceHit>& OutHits)
{
	for (int32 i = 0; i < Effects.Num(); ++i)
	{
		const FBTZNarrativeEffect& E = Effects[i];
		const bool bQuestFx =
			E.Type == EBTZNarrativeEffectType::StartQuest
			|| E.Type == EBTZNarrativeEffectType::AdvanceQuest
			|| E.Type == EBTZNarrativeEffectType::CompleteQuest
			|| E.Type == EBTZNarrativeEffectType::FailQuest;
		if (bQuestFx && E.ParamA == QuestId)
		{
			FBTZQuestReferenceHit Hit;
			Hit.AssetPath = AssetPath;
			Hit.Context = FString::Printf(TEXT("%s Effects[%d]"), *Prefix, i);
			OutHits.Add(Hit);
		}
	}
}
}

void BTZQuestEditorUtils::CollectDialogueReferences(const UBTZQuestDefinition* Quest, TArray<FBTZQuestReferenceHit>& OutHits)
{
	OutHits.Reset();
	if (!Quest || Quest->QuestId.Value.IsNone())
	{
		return;
	}

	const FName QuestId = Quest->QuestId.Value;
	const FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
	const IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();

	TArray<FAssetData> DialogueAssets;
	AssetRegistry.GetAssetsByClass(UBTZDialogueAsset::StaticClass()->GetClassPathName(), DialogueAssets, true);

	for (const FAssetData& AssetData : DialogueAssets)
	{
		const UBTZDialogueAsset* Dialogue = Cast<UBTZDialogueAsset>(AssetData.GetAsset());
		if (!Dialogue)
		{
			continue;
		}

		const FSoftObjectPath SoftPath(Dialogue);
		for (int32 NodeIdx = 0; NodeIdx < Dialogue->Nodes.Num(); ++NodeIdx)
		{
			const FBTZDialogueNode& Node = Dialogue->Nodes[NodeIdx];
			const FString Prefix = FString::Printf(TEXT("Node '%s'"), *Node.NodeId.Value.ToString());
			CollectFromConditions(Node.EnterConditions, QuestId, SoftPath, Prefix, OutHits);
			CollectFromEffects(Node.OnEnterEffects, QuestId, SoftPath, Prefix, OutHits);
			for (int32 ChoiceIdx = 0; ChoiceIdx < Node.Choices.Num(); ++ChoiceIdx)
			{
				const FBTZDialogueChoice& Choice = Node.Choices[ChoiceIdx];
				const FString ChoicePrefix = FString::Printf(TEXT("%s Choice[%d]"), *Prefix, ChoiceIdx);
				CollectFromConditions(Choice.ShowConditions, QuestId, SoftPath, ChoicePrefix, OutHits);
				CollectFromEffects(Choice.OnPickEffects, QuestId, SoftPath, ChoicePrefix, OutHits);
			}
		}

		for (int32 StartIdx = 0; StartIdx < Dialogue->StartNodeCandidates.Num(); ++StartIdx)
		{
			const FBTZDialogueStartCandidate& Start = Dialogue->StartNodeCandidates[StartIdx];
			const FString Prefix = FString::Printf(TEXT("StartCandidate[%d]"), StartIdx);
			CollectFromConditions(Start.Conditions, QuestId, SoftPath, Prefix, OutHits);
		}
	}
}

#undef LOCTEXT_NAMESPACE
