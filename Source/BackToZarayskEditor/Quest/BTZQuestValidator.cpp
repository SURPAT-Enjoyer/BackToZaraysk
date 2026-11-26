// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Quest/BTZQuestValidator.h"

#include "BackToZaraysk/Narrative/BTZNarrativeSettings.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BackToZaraysk/Narrative/Quest/BTZQuestDefinition.h"
#include "BackToZaraysk/Narrative/Quest/BTZQuestObjectiveTypes.h"
#include "BackToZaraysk/Narrative/Quest/BTZQuestRegistry.h"

void FBTZQuestValidationResult::AddIssue(
	const EBTZQuestIssueSeverity Severity,
	const EBTZQuestIssueCategory Category,
	const FString& Message)
{
	FBTZQuestValidationIssue& Issue = Issues.AddDefaulted_GetRef();
	Issue.Severity = Severity;
	Issue.Category = Category;
	Issue.Message = Message;
}

bool FBTZQuestValidationResult::HasErrors() const
{
	for (const FBTZQuestValidationIssue& Issue : Issues)
	{
		if (Issue.Severity == EBTZQuestIssueSeverity::Error)
		{
			return true;
		}
	}
	return false;
}

bool FBTZQuestValidationResult::HasWarnings() const
{
	for (const FBTZQuestValidationIssue& Issue : Issues)
	{
		if (Issue.Severity == EBTZQuestIssueSeverity::Warning)
		{
			return true;
		}
	}
	return false;
}

int32 FBTZQuestValidationResult::GetErrorCount() const
{
	int32 Count = 0;
	for (const FBTZQuestValidationIssue& Issue : Issues)
	{
		if (Issue.Severity == EBTZQuestIssueSeverity::Error)
		{
			++Count;
		}
	}
	return Count;
}

int32 FBTZQuestValidationResult::GetWarningCount() const
{
	int32 Count = 0;
	for (const FBTZQuestValidationIssue& Issue : Issues)
	{
		if (Issue.Severity == EBTZQuestIssueSeverity::Warning)
		{
			++Count;
		}
	}
	return Count;
}

namespace
{
bool IsQuestRegisteredInSettings(const UBTZQuestDefinition* Quest)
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
}

void BTZQuestValidator::Validate(const UBTZQuestDefinition* Quest, FBTZQuestValidationResult& OutResult)
{
	OutResult.Reset();
	if (!Quest)
	{
		OutResult.AddIssue(EBTZQuestIssueSeverity::Error, EBTZQuestIssueCategory::Identity, TEXT("Quest asset is null."));
		return;
	}

	if (Quest->QuestId.Value.IsNone())
	{
		OutResult.AddIssue(
			EBTZQuestIssueSeverity::Error,
			EBTZQuestIssueCategory::Identity,
			TEXT("QuestId is required."));
	}
	else
	{
		const UBTZQuestDefinition* Existing = BTZQuestRegistry::FindDefinition(Quest->QuestId.Value);
		if (Existing && Existing != Quest)
		{
			OutResult.AddIssue(
				EBTZQuestIssueSeverity::Error,
				EBTZQuestIssueCategory::Identity,
				FString::Printf(
					TEXT("QuestId '%s' is already used by '%s'."),
					*Quest->QuestId.Value.ToString(),
					*Existing->GetPathName()));
		}
	}

	if (Quest->DisplayName.IsEmpty())
	{
		OutResult.AddIssue(
			EBTZQuestIssueSeverity::Warning,
			EBTZQuestIssueCategory::Identity,
			TEXT("DisplayName is empty (journal will fall back to QuestId)."));
	}

	if (!IsQuestRegisteredInSettings(Quest))
	{
		OutResult.AddIssue(
			EBTZQuestIssueSeverity::Warning,
			EBTZQuestIssueCategory::Registration,
			TEXT("Asset is not listed in Project Settings → BTZ Narrative → Quest Definition Assets. Registry and dialogue validation will not see it."));
	}

	if (Quest->Objectives.Num() == 0)
	{
		OutResult.AddIssue(
			Quest->bAvailableToBots ? EBTZQuestIssueSeverity::Error : EBTZQuestIssueSeverity::Warning,
			EBTZQuestIssueCategory::Objectives,
			TEXT("Objectives list is empty."));
	}

	TSet<FName> SeenObjectiveIds;
	for (int32 i = 0; i < Quest->Objectives.Num(); ++i)
	{
		const FBTZQuestObjectiveDef& Obj = Quest->Objectives[i];
		if (Obj.ObjectiveId.IsNone())
		{
			OutResult.AddIssue(
				EBTZQuestIssueSeverity::Error,
				EBTZQuestIssueCategory::Objectives,
				FString::Printf(TEXT("Objectives[%d]: ObjectiveId is required."), i));
		}
		else if (SeenObjectiveIds.Contains(Obj.ObjectiveId))
		{
			OutResult.AddIssue(
				EBTZQuestIssueSeverity::Error,
				EBTZQuestIssueCategory::Objectives,
				FString::Printf(TEXT("Objectives[%d]: duplicate ObjectiveId '%s'."), i, *Obj.ObjectiveId.ToString()));
		}
		else
		{
			SeenObjectiveIds.Add(Obj.ObjectiveId);
		}

		if (Obj.Type == EBTZQuestObjectiveType::None)
		{
			OutResult.AddIssue(
				EBTZQuestIssueSeverity::Error,
				EBTZQuestIssueCategory::Objectives,
				FString::Printf(TEXT("Objectives[%d] '%s': Type is None."), i, *Obj.ObjectiveId.ToString()));
		}

		if (Obj.RequiredCount < 1)
		{
			OutResult.AddIssue(
				EBTZQuestIssueSeverity::Error,
				EBTZQuestIssueCategory::Objectives,
				FString::Printf(TEXT("Objectives[%d] '%s': RequiredCount must be >= 1."), i, *Obj.ObjectiveId.ToString()));
		}

		switch (Obj.Type)
		{
		case EBTZQuestObjectiveType::ReachLocation:
		case EBTZQuestObjectiveType::KillCount:
		case EBTZQuestObjectiveType::CollectItem:
		case EBTZQuestObjectiveType::TalkToNpc:
			if (Obj.ParamA.IsNone())
			{
				OutResult.AddIssue(
					EBTZQuestIssueSeverity::Warning,
					EBTZQuestIssueCategory::Objectives,
					FString::Printf(
						TEXT("Objectives[%d] '%s': ParamA is empty (zone / Faction_* / item / NPC id)."),
						i,
						*Obj.ObjectiveId.ToString()));
			}
			break;
		default:
			break;
		}
	}

	if (Quest->bAvailableToBots && Quest->StartConditions.Num() == 0)
	{
		OutResult.AddIssue(
			EBTZQuestIssueSeverity::Warning,
			EBTZQuestIssueCategory::Conditions,
			TEXT("Bot quest has no StartConditions (will always be offerable)."));
	}
}
