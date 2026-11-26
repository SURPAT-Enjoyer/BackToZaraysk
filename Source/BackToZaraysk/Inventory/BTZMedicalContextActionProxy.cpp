#include "BackToZaraysk/Inventory/BTZMedicalContextActionProxy.h"

#include "BackToZaraysk/Characters/Controllers/BTZPlayerController.h"
#include "BackToZaraysk/Inventory/InventoryItemWidget.h"
#include "BackToZaraysk/Inventory/InventoryWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"

void UBTZMedicalContextActionProxy::Init(UInventoryItemWidget* InOwnerWidget, UInventoryItemData* InItem, const EBTZBodyPart InPart)
{
	OwnerWidget = InOwnerWidget;
	Item = InItem;
	Part = InPart;
}

void UBTZMedicalContextActionProxy::HandleClicked()
{
	if (!OwnerWidget || !Item)
	{
		return;
	}

	UInventoryWidget* Parent = OwnerWidget->GetTypedOuter<UInventoryWidget>();
	if (!Parent)
	{
		return;
	}

	APlayerController* PC = Parent->GetOwningPlayer();
	ABTZPlayerController* BTZ = PC ? Cast<ABTZPlayerController>(PC) : nullptr;
	if (!BTZ)
	{
		return;
	}

	BTZ->Server_UseMedicalItemOnPart(Item, Part);

	// Close context menu.
	if (UCanvasPanel* Root = Cast<UCanvasPanel>(Parent->WidgetTree->RootWidget))
	{
		TArray<UWidget*> Children = Root->GetAllChildren();
		for (UWidget* W : Children)
		{
			if (W && W->GetFName() == TEXT("ContextMenu"))
			{
				Root->RemoveChild(W);
				break;
			}
		}
	}

	Parent->RefreshInventoryUI();
	Parent->RefreshOpenedEquipModStorage();
}

