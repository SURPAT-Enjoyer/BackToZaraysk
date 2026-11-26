#include "BackToZaraysk/Trade/BTZShopCategoryClickProxy.h"

#include "BackToZaraysk/Trade/UI/BTZShopWidget.h"

void UBTZShopCategoryClickProxy::OnCategoryClicked()
{
	if (UBTZShopWidget* Widget = OwnerWidget.Get())
	{
		Widget->HandleCategoryFilterClicked(Category);
	}
}
