#include "ThrowableBase.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"

AThrowableBase::AThrowableBase()
{
	ItemClass = UThrowableBaseItemData::StaticClass();
}
