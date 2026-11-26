#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/GameData/Items/ItemBase.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "MedicalBase.generated.h"

/**
 * Медпредмет в мире (пикап). Параметры задаются в Details Blueprint/актора;
 * при спавне и в редакторе синхронизируются с UMedicalItemData (инвентарь/сеть).
 * Размещайте на карте как актор (или Blueprint-наследник), а не через Data Asset.
 */
UCLASS(Blueprintable)
class BACKTOZARAYSK_API AMedicalBase : public AItemBase
{
	GENERATED_BODY()

public:
	AMedicalBase();

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	virtual void SyncActorDefaultsToItemInstance_Impl() override;

	void SanitizeMedicalProperties();
	void ApplyMedicalPropertiesToItemInstance();

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Medical")
	FText ItemDisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Medical")
	EBTZMedicalItemType MedicalType = EBTZMedicalItemType::Bandage;

	/** For RegenSyringe. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Medical|Regen", meta = (ClampMin = "0.0", UIMin = "0.0", EditCondition = "MedicalType == EBTZMedicalItemType::RegenSyringe", EditConditionHides))
	float RegenBoostMultiplier = 2.0f;

	/** For RegenSyringe. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Medical|Regen", meta = (ClampMin = "0.0", UIMin = "0.0", EditCondition = "MedicalType == EBTZMedicalItemType::RegenSyringe", EditConditionHides))
	float RegenBoostDurationSeconds = 45.0f;

	/** For DestroyedPartRestoreKit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Medical|Regen", meta = (ClampMin = "0.01", ClampMax = "1.0", UIMin = "0.01", UIMax = "1.0", EditCondition = "MedicalType == EBTZMedicalItemType::DestroyedPartRestoreKit", EditConditionHides))
	float DestroyedPartStartHealthRatio = 0.10f;
};
