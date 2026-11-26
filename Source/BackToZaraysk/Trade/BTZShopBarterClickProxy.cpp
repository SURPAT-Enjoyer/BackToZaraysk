#include "BackToZaraysk/Trade/BTZShopBarterClickProxy.h"

#include "BackToZaraysk/Trade/UI/BTZShopWidget.h"

void UBTZShopBarterClickProxy::OnBarterClicked()
{
	if (UBTZShopWidget* Widget = OwnerWidget.Get())
	{
		Widget->HandleBarterClicked(RowId);
	}
}
