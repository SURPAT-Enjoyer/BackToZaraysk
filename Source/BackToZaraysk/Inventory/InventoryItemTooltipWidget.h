#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InventoryItemTooltipWidget.generated.h"

class UBorder;
class UTextBlock;
class UVerticalBox;
class UInventoryItemData;
class APickupBase;

/**
 * Tooltip/details widget that lists numeric UPROPERTY fields of an ItemData instance.
 * Used both for inventory hover tooltip and for "Подробно" on world pickups.
 */
UCLASS()
class BACKTOZARAYSK_API UInventoryItemTooltipWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetItemData(UInventoryItemData* InItemData, const APickupBase* SourcePickup = nullptr);

protected:
	virtual void NativeConstruct() override;

private:
	void EnsureBuilt();

	UPROPERTY()
	TObjectPtr<UBorder> RootBorder = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> TitleText = nullptr;

	UPROPERTY()
	TObjectPtr<UVerticalBox> RowsBox = nullptr;

	UPROPERTY()
	TObjectPtr<UInventoryItemData> ItemData = nullptr;
};

