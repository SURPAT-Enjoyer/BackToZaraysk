#include "BackToZaraysk/UI/Menu/BTZKeyBindingRowProxy.h"

#include "BackToZaraysk/UI/Menu/BTZControlsSettingsPanel.h"

void UBTZKeyBindingRowProxy::HandleClicked()
{
	if (!OwnerPanel)
	{
		return;
	}

	if (bResetRow)
	{
		OwnerPanel->HandleResetRow(RowIndex);
	}
	else
	{
		OwnerPanel->HandleBindingRowClicked(RowIndex);
	}
}
