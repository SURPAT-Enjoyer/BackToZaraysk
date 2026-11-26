#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BackToZaraysk/Inventory/EquipmentSlotType.h"
#include "InventoryItemData.h"
#include "InventoryItemWidget.generated.h"

class UTexture;

UCLASS()
class BACKTOZARAYSK_API UInventoryItemWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UPROPERTY()
    TObjectPtr<class UImage> Image = nullptr;

    UPROPERTY()
    TObjectPtr<class UTextBlock> StackText = nullptr;

	UPROPERTY()
	TObjectPtr<class UTextBlock> LootSearchQuestionText = nullptr;

	/** Magazine fill wheel (0..1), drawn over icon. */
	UPROPERTY()
	TObjectPtr<class URadialSlider> MagazineWheel = nullptr;

    UPROPERTY()
    TObjectPtr<class UInventoryItemData> ItemData = nullptr;

    UPROPERTY()
    int32 CellX = 0;

    UPROPERTY()
    int32 CellY = 0;

    UPROPERTY()
    int32 SizeX = 1;

    UPROPERTY()
    int32 SizeY = 1;

    UPROPERTY()
    bool bRotated = false;
    
    UPROPERTY()
    bool bIsStaticEquipmentSlot = false; // Флаг для виджетов в статических слотах экипировки

    /** Оружие + наслоенные иконки модов (см. Init). */
    bool bWeaponInventoryCompositeIcon = false;

	/** Для внешних хранилищ: индекс источника в owner storage, в том порядке, в котором UI его рисует. */
	UPROPERTY()
	int32 ExternalStorageSourceIndexInOwner = INDEX_NONE;

	/** Для внешних хранилищ: владелец storage (UEquipModBaseItemData / UEquippableItemData), относительно которого задан индекс. */
	UPROPERTY()
	TWeakObjectPtr<UInventoryItemData> ExternalStorageOwner;

    void Init(UInventoryItemData* InData, UTexture* InIcon, const FVector2D& CellSize);
    void UpdateVisualSize(const FVector2D& CellSize);
    void SetTint(const FLinearColor& Color);
    void SetStaticEquipmentSlot(bool bStatic) { bIsStaticEquipmentSlot = bStatic; }
    void SetLootSearchUnrevealed(bool bUnrevealed);

    bool IsLootSearchUnrevealed() const { return bLootSearchUnrevealed; }

	/** DesiredSize for active drag visual — keeps pivot glued to cursor. */
	static void SyncDragVisualLayout(UInventoryItemWidget* DragVisual, const FVector2D& LocalSize);

	/** Current on-screen footprint of this item widget (slot size or geometry). */
	FVector2D ComputeDragVisualLocalSize() const;

protected:
    bool bLootSearchUnrevealed = false;
    virtual void NativeConstruct() override;
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual void NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation) override;
    virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;

	UFUNCTION()
	void OnSplitStackClicked();

    UFUNCTION()
    void OnDropClicked();

    UFUNCTION()
    void OnOpenClicked();

	/** Труп: "Надеть на себя" (экипировать на игрока). */
	UFUNCTION()
	void OnEquipSelfClicked();

    UFUNCTION()
    void OnEquipClicked();
    
    UFUNCTION()
    void OnUnequipClicked();

    UFUNCTION()
    void OnModifyArmorClicked();

	UFUNCTION()
	void OnDetailsClicked();

	// Магазины
	UFUNCTION()
	void OnLoadMagazineClicked();

	UFUNCTION()
	void OnUnloadMagazineClicked();

	UFUNCTION()
	void OnUnloadFirearmClicked();

	UFUNCTION()
	void OnExtractFirearmMagazineClicked();

	UFUNCTION()
	void OnUseMedicalItemClicked();

    UFUNCTION()
    void OnEquipPrimaryWeaponClicked();
    UFUNCTION()
    void OnEquipWeaponBackClicked();
    UFUNCTION()
    void OnEquipHolsterClicked();
    UFUNCTION()
    void OnEquipMeleeWeaponClicked();

    void InternalEquipWeaponSlot(EEquipmentSlotType TargetSlot);

	UPROPERTY()
	TArray<TObjectPtr<class UBTZMedicalContextActionProxy>> MedicalActionProxies;
};


