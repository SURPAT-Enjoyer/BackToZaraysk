#include "BackToZaraysk/UI/Menu/BTZGraphicsQualityComboProxy.h"

#include "BackToZaraysk/UI/Menu/BTZGraphicsSettingsPanel.h"

void UBTZGraphicsQualityComboProxy::HandleSelectionChanged(FString SelectedItem, ESelectInfo::Type SelectionType)
{
	if (OwnerPanel)
	{
		OwnerPanel->HandleQualityGroupChanged(QualityGroup, SelectedItem, SelectionType);
	}
}
