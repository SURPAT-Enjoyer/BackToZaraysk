#include "InventoryJournalQuestPinHandler.h"

#include "InventoryWidget.h"

void UInventoryJournalQuestPinHandler::OnCheckChanged(const bool bIsChecked)
{
	if (Owner)
	{
		Owner->ApplyJournalQuestPin(QuestId, bIsChecked);
	}
}
