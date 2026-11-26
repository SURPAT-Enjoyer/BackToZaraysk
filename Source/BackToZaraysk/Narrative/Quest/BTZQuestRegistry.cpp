#include "BackToZaraysk/Narrative/Quest/BTZQuestRegistry.h"

#include "BackToZaraysk/Narrative/BTZNarrativeSettings.h"
#include "BackToZaraysk/Narrative/Quest/BTZQuestDefinition.h"

const UBTZQuestDefinition* BTZQuestRegistry::FindDefinition(const FName QuestId)
{
	if (QuestId.IsNone())
	{
		return nullptr;
	}

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	if (!Settings)
	{
		return nullptr;
	}

	for (const FSoftObjectPath& Path : Settings->QuestDefinitionAssets)
	{
		if (Path.IsNull())
		{
			continue;
		}

		const UBTZQuestDefinition* Def = Cast<UBTZQuestDefinition>(Path.TryLoad());
		if (Def && Def->QuestId.Value == QuestId)
		{
			return Def;
		}
	}

	return nullptr;
}
