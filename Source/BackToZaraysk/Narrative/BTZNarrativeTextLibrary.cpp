#include "BackToZaraysk/Narrative/BTZNarrativeTextLibrary.h"

#include "BackToZaraysk/Narrative/BTZNarrativeSettings.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/TextKey.h"

FText UBTZNarrativeTextLibrary::ResolveTextKey(const FName TextKey, const FText& Fallback)
{
	if (TextKey.IsNone())
	{
		return Fallback;
	}

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	if (!Settings || Settings->DialogueStringTable.IsNull())
	{
		return Fallback;
	}

	const UStringTable* StringTable = Settings->DialogueStringTable.LoadSynchronous();
	if (!StringTable)
	{
		return Fallback;
	}

	const FText Localized = FText::FromStringTable(
		StringTable->GetStringTableId(),
		FTextKey(TextKey.ToString()));
	if (Localized.IsEmpty() || Localized.EqualTo(FText::GetEmpty()))
	{
		return Fallback;
	}
	return Localized;
}

FText UBTZNarrativeTextLibrary::ResolveNodeLineText(const FBTZDialogueNode& Node)
{
	const FName Key = Node.LineId.Value;
	return ResolveTextKey(Key, Node.LineText);
}

FText UBTZNarrativeTextLibrary::ResolveChoiceText(const FBTZDialogueChoice& Choice)
{
	return ResolveTextKey(Choice.ChoiceTextKey, Choice.ChoiceText);
}
