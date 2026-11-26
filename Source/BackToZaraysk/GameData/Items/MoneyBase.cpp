#include "BackToZaraysk/GameData/Items/MoneyBase.h"

#include "BackToZaraysk/Inventory/InventoryItemData.h"

AMoneyBase::AMoneyBase()
{
	ItemClass = UMoneyItemData::StaticClass();
	InventorySizeX = 1;
	InventorySizeY = 1;
	WeightKg = 0.01f;
}

void AMoneyBase::BeginPlay()
{
	Super::BeginPlay();
	ApplyMoneyPropertiesToItemInstance();
}

void AMoneyBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyMoneyPropertiesToItemInstance();
}

#if WITH_EDITOR
void AMoneyBase::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	ApplyMoneyPropertiesToItemInstance();
}
#endif

void AMoneyBase::SyncActorDefaultsToItemInstance_Impl()
{
	Super::SyncActorDefaultsToItemInstance_Impl();
	ApplyMoneyPropertiesToItemInstance();
}

void AMoneyBase::SanitizeMoneyProperties()
{
	MaxStack = FMath::Max(1, MaxStack);
	CurrentStack = FMath::Clamp(CurrentStack, 0, MaxStack);
}

void AMoneyBase::ApplyMoneyPropertiesToItemInstance()
{
	SanitizeMoneyProperties();

	UMoneyItemData* MoneyData = Cast<UMoneyItemData>(ItemInstance);
	if (!MoneyData)
	{
		return;
	}

	MoneyData->CurrencyId = CurrencyId;
	MoneyData->MaxStack = MaxStack;
	MoneyData->CurrentStack = CurrentStack;
}
