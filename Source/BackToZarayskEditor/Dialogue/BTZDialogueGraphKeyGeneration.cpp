// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphKeyGeneration.h"

#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraph.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Choice.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Line.h"

#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"

namespace
{
void CollectReservedKeys(const UBTZDialogueGraph* Graph, TSet<FName>& OutKeys)
{
	if (!Graph)
	{
		return;
	}

	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (const UBTZDialogueGraphNode_Line* LineNode = Cast<UBTZDialogueGraphNode_Line>(Node))
		{
			if (!LineNode->LineId.IsNone())
			{
				OutKeys.Add(LineNode->LineId);
			}
		}
		else if (const UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(Node))
		{
			for (const FBTZDialogueChoice& Choice : ChoiceNode->Choices)
			{
				if (!Choice.ChoiceTextKey.IsNone())
				{
					OutKeys.Add(Choice.ChoiceTextKey);
				}
			}
		}
	}
}

FName MakeUniqueKey(const FString& BaseKey, TSet<FName>& ReservedKeys)
{
	FString Candidate = BaseKey;
	int32 Suffix = 2;
	while (ReservedKeys.Contains(FName(*Candidate)))
	{
		Candidate = FString::Printf(TEXT("%s_%d"), *BaseKey, Suffix++);
	}
	const FName Result(*Candidate);
	ReservedKeys.Add(Result);
	return Result;
}
}

FString BTZDialogueGraphKeyGeneration::SanitizeKeyToken(FString Token)
{
	Token.TrimStartAndEnd().ToUpperInline();
	Token.ReplaceCharInline(TEXT(' '), TEXT('_'));
	Token.ReplaceCharInline(TEXT('-'), TEXT('_'));

	FString Sanitized;
	Sanitized.Reserve(Token.Len());
	for (const TCHAR Character : Token)
	{
		if (FChar::IsAlnum(Character) || Character == TEXT('_'))
		{
			Sanitized.AppendChar(Character);
		}
	}

	return Sanitized.IsEmpty() ? TEXT("X") : Sanitized;
}

FString BTZDialogueGraphKeyGeneration::ResolveDialogueKeyPrefix(const UBTZDialogueAsset* Asset)
{
	if (Asset && !Asset->DialogueId.IsNone())
	{
		return SanitizeKeyToken(Asset->DialogueId.ToString());
	}

	if (Asset)
	{
		return FString::Printf(TEXT("DLG_%s"), *SanitizeKeyToken(Asset->GetName()));
	}

	return TEXT("DLG_UNNAMED");
}

FName BTZDialogueGraphKeyGeneration::MakeUniqueGraphNodeId(const UBTZDialogueGraph* Graph, const FString& BaseId)
{
	TSet<FName> UsedIds;
	if (Graph)
	{
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			if (const UBTZDialogueGraphNode* DialogueNode = Cast<UBTZDialogueGraphNode>(Node))
			{
				UsedIds.Add(DialogueNode->NodeId);
			}
		}
	}

	const FString SanitizedBase = SanitizeKeyToken(BaseId).ToLower();
	FString Candidate = SanitizedBase;
	int32 Suffix = 2;
	while (UsedIds.Contains(FName(*Candidate)))
	{
		Candidate = FString::Printf(TEXT("%s_%d"), *SanitizedBase, Suffix++);
	}
	return FName(*Candidate);
}

FName BTZDialogueGraphKeyGeneration::ProposeLineKey(
	const UBTZDialogueAsset* Asset,
	const FName NodeId,
	const TSet<FName>& ReservedKeys)
{
	TSet<FName> MutableReserved = ReservedKeys;
	const FString Prefix = ResolveDialogueKeyPrefix(Asset);
	const FString BaseKey = FString::Printf(TEXT("%s_LINE_%s"), *Prefix, *SanitizeKeyToken(NodeId.ToString()));
	return MakeUniqueKey(BaseKey, MutableReserved);
}

FName BTZDialogueGraphKeyGeneration::ProposeChoiceKey(
	const UBTZDialogueAsset* Asset,
	const FName ChoiceNodeId,
	const int32 ChoiceIndex,
	const TSet<FName>& ReservedKeys)
{
	TSet<FName> MutableReserved = ReservedKeys;
	const FString Prefix = ResolveDialogueKeyPrefix(Asset);
	const FString BaseKey = FString::Printf(
		TEXT("%s_CHOICE_%s_%d"),
		*Prefix,
		*SanitizeKeyToken(ChoiceNodeId.ToString()),
		ChoiceIndex);
	return MakeUniqueKey(BaseKey, MutableReserved);
}

bool BTZDialogueGraphKeyGeneration::AssignMissingLocalizationKeys(
	UBTZDialogueAsset* Asset,
	UBTZDialogueGraph* Graph,
	FBTZDialogueKeyAssignResult& OutResult)
{
	OutResult = FBTZDialogueKeyAssignResult();
	if (!Asset || !Graph)
	{
		return false;
	}

	Graph->Modify();
	Asset->Modify();

	if (Asset->DialogueId.IsNone())
	{
		Asset->DialogueId = FName(*ResolveDialogueKeyPrefix(Asset));
		OutResult.DialogueIdAssigned = 1;
	}

	TSet<FName> ReservedKeys;
	CollectReservedKeys(Graph, ReservedKeys);

	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (UBTZDialogueGraphNode_Line* LineNode = Cast<UBTZDialogueGraphNode_Line>(Node))
		{
			if (!LineNode->LineId.IsNone() || LineNode->LineText.IsEmpty())
			{
				continue;
			}

			LineNode->Modify();
			LineNode->LineId = ProposeLineKey(Asset, LineNode->NodeId, ReservedKeys);
			++OutResult.LineKeysAssigned;
		}
		else if (UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(Node))
		{
			for (int32 ChoiceIndex = 0; ChoiceIndex < ChoiceNode->Choices.Num(); ++ChoiceIndex)
			{
				FBTZDialogueChoice& Choice = ChoiceNode->Choices[ChoiceIndex];
				if (!Choice.ChoiceTextKey.IsNone() || Choice.ChoiceText.IsEmpty())
				{
					continue;
				}

				ChoiceNode->Modify();
				Choice.ChoiceTextKey = ProposeChoiceKey(Asset, ChoiceNode->NodeId, ChoiceIndex, ReservedKeys);
				++OutResult.ChoiceKeysAssigned;
			}
		}
	}

	if (OutResult.LineKeysAssigned > 0 || OutResult.ChoiceKeysAssigned > 0 || OutResult.DialogueIdAssigned > 0)
	{
		Asset->MarkPackageDirty();
		Graph->NotifyGraphChanged();
		return true;
	}

	return false;
}
