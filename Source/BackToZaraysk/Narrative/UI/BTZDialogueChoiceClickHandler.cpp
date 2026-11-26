#include "BackToZaraysk/Narrative/UI/BTZDialogueChoiceClickHandler.h"
#include "BackToZaraysk/Narrative/UI/BTZDialogueWidget.h"

void UBTZDialogueChoiceClickHandler::OnClicked()
{
	if (Widget)
	{
		Widget->NotifyChoiceClicked(ChoiceIndex);
	}
}
