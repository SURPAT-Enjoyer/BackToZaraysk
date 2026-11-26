#include "BackToZaraysk/Trade/BTZShopBuyClickProxy.h"

#include "BackToZaraysk/Trade/UI/BTZShopWidget.h"

void UBTZShopBuyClickProxy::OnBuyClicked()
{
	if (UBTZShopWidget* Widget = OwnerWidget.Get())
	{
		Widget->HandleBuyClicked(RowId);
	}
}
