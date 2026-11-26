// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor.h"

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphCompiler.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphEditorUtils.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphValidator.h"
#include "BackToZarayskEditor/Dialogue/Property/BTZDialogueNarrativePropertyCustomizations.h"
#include "BackToZarayskEditor/Quest/BTZQuestEditorUtils.h"
#include "BackToZarayskEditor/Quest/BTZQuestValidator.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"
#include "BackToZaraysk/Narrative/Quest/BTZQuestDefinition.h"

#include "Logging/MessageLog.h"
#include "Misc/OutputDevice.h"
#include "UObject/ObjectSaveContext.h"
#include "UObject/UObjectGlobals.h"

#define LOCTEXT_NAMESPACE "BackToZarayskEditor"

namespace
{
const FName DialogueCompilerLogName(TEXT("BTZDialogueCompiler"));
const FName QuestValidatorLogName(TEXT("BTZQuestValidator"));

UBTZDialogueAsset* FindDialogueAssetInPackage(const UPackage* Package)
{
	if (!Package)
	{
		return nullptr;
	}

	UBTZDialogueAsset* FoundAsset = nullptr;
	ForEachObjectWithPackage(Package, [&FoundAsset](UObject* Object)
	{
		if (UBTZDialogueAsset* DialogueAsset = Cast<UBTZDialogueAsset>(Object))
		{
			FoundAsset = DialogueAsset;
		}
		return true;
	});
	return FoundAsset;
}

UBTZQuestDefinition* FindQuestAssetInPackage(const UPackage* Package)
{
	if (!Package)
	{
		return nullptr;
	}

	UBTZQuestDefinition* FoundAsset = nullptr;
	ForEachObjectWithPackage(Package, [&FoundAsset](UObject* Object)
	{
		if (UBTZQuestDefinition* QuestAsset = Cast<UBTZQuestDefinition>(Object))
		{
			FoundAsset = QuestAsset;
		}
		return true;
	});
	return FoundAsset;
}

bool IsNarrativePackageOKToSave(UPackage* Package, const FString& Filename, FOutputDevice* ErrorOut)
{
	if (const UBTZDialogueAsset* DialogueAsset = FindDialogueAssetInPackage(Package))
	{
		if (DialogueAsset->EditorGraph)
		{
			FBTZDialogueGraphValidationResult Result;
			if (!BTZDialogueGraphEditorUtils::CanSaveDialogueAsset(DialogueAsset, Result))
			{
				const FString Message = FString::Printf(
					TEXT("Dialogue asset '%s' cannot be saved until graph errors are fixed. Press F7 to compile and review the Validation panel."),
					*DialogueAsset->GetName());

				if (ErrorOut)
				{
					ErrorOut->Logf(ELogVerbosity::Warning, TEXT("%s"), *Message);
					for (const FBTZDialogueGraphValidationIssue& Issue : Result.Issues)
					{
						if (Issue.Severity == EBTZDialogueGraphIssueSeverity::Error)
						{
							ErrorOut->Logf(ELogVerbosity::Warning, TEXT("  %s"), *Issue.Message);
						}
					}
				}

				BTZDialogueGraphEditorUtils::ShowValidationFeedback(
					LOCTEXT("DialogueSaveBlockedTitle", "Dialogue Save Blocked"),
					Result);
				return false;
			}
		}
	}

	if (const UBTZQuestDefinition* QuestAsset = FindQuestAssetInPackage(Package))
	{
		FBTZQuestValidationResult Result;
		if (!BTZQuestEditorUtils::CanSaveQuestAsset(QuestAsset, Result))
		{
			const FString Message = FString::Printf(
				TEXT("Quest asset '%s' cannot be saved until validation errors are fixed. Open the Validation panel and press F8."),
				*QuestAsset->GetName());

			if (ErrorOut)
			{
				ErrorOut->Logf(ELogVerbosity::Warning, TEXT("%s"), *Message);
				for (const FBTZQuestValidationIssue& Issue : Result.Issues)
				{
					if (Issue.Severity == EBTZQuestIssueSeverity::Error)
					{
						ErrorOut->Logf(ELogVerbosity::Warning, TEXT("  %s"), *Issue.Message);
					}
				}
			}

			BTZQuestEditorUtils::ShowValidationFeedback(
				LOCTEXT("QuestSaveBlockedTitle", "Quest Save Blocked"),
				Result);
			return false;
		}
	}

	return true;
}
}

void FBackToZarayskEditorModule::StartupModule()
{
	PreSaveHandle = FCoreUObjectDelegates::OnObjectPreSave.AddRaw(this, &FBackToZarayskEditorModule::OnObjectPreSave);
	FCoreUObjectDelegates::IsPackageOKToSaveDelegate.BindStatic(&IsNarrativePackageOKToSave);
	BTZDialogueNarrativePropertyCustomizations::Register();
}

void FBackToZarayskEditorModule::ShutdownModule()
{
	BTZDialogueNarrativePropertyCustomizations::Unregister();

	if (FCoreUObjectDelegates::IsPackageOKToSaveDelegate.IsBound())
	{
		FCoreUObjectDelegates::IsPackageOKToSaveDelegate.Unbind();
	}

	if (PreSaveHandle.IsValid())
	{
		FCoreUObjectDelegates::OnObjectPreSave.Remove(PreSaveHandle);
		PreSaveHandle.Reset();
	}
}

void FBackToZarayskEditorModule::OnObjectPreSave(UObject* Object, FObjectPreSaveContext SaveContext)
{
	if (SaveContext.IsProceduralSave())
	{
		return;
	}

	UBTZDialogueAsset* Asset = Cast<UBTZDialogueAsset>(Object);
	if (!Asset || !Asset->EditorGraph)
	{
		return;
	}

	FBTZDialogueGraphValidationResult Result;
	const bool bCompiled = BTZDialogueGraphCompiler::Compile(Asset, Result);
	if (!bCompiled)
	{
		FMessageLog DialogueLog(DialogueCompilerLogName);
		DialogueLog.Error(FText::Format(
			LOCTEXT("PreSaveCompileFailed", "Failed to compile dialogue asset '{0}' before save. Fix graph errors and press F7."),
			FText::FromString(Asset->GetName())));

		for (const FBTZDialogueGraphValidationIssue& Issue : Result.Issues)
		{
			if (Issue.Severity == EBTZDialogueGraphIssueSeverity::Error)
			{
				DialogueLog.Error(FText::FromString(Issue.Message));
			}
		}

		DialogueLog.Notify(LOCTEXT("PreSaveCompileNotify", "Dialogue Compile Failed"));
		BTZDialogueGraphEditorUtils::ShowValidationFeedback(
			LOCTEXT("PreSaveCompileTitle", "Dialogue Compile Failed During Save"),
			Result);
		return;
	}

	if (Result.HasWarnings())
	{
		BTZDialogueGraphEditorUtils::ShowValidationFeedback(
			LOCTEXT("PreSaveCompileWarningsTitle", "Dialogue Compiled With Warnings"),
			Result);
	}
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FBackToZarayskEditorModule, BackToZarayskEditor);
