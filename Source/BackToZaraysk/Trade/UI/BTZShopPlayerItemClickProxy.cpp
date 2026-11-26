#include "BackToZaraysk/Trade/UI/BTZShopPlayerItemClickProxy.h"

#include "BackToZaraysk/Trade/UI/BTZShopWidget.h"

void UBTZShopPlayerItemClickProxy::OnClicked()
{
	if (UBTZShopWidget* Widget = OwnerWidget.Get())
	{
		Widget->HandlePlayerItemClicked(Item.Get());
	}
}
