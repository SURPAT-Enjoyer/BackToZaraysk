#include "MedicalBase.h"

#include "BackToZaraysk/Inventory/InventoryItemData.h"

AMedicalBase::AMedicalBase()
{
	ItemClass = UMedicalItemData::StaticClass();
	InventorySizeX = 1;
	InventorySizeY = 1;
	WeightKg = 0.05f;
}

void AMedicalBase::BeginPlay()
{
	Super::BeginPlay();
	ApplyMedicalPropertiesToItemInstance();
}

void AMedicalBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyMedicalPropertiesToItemInstance();
}

#if WITH_EDITOR
void AMedicalBase::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	ApplyMedicalPropertiesToItemInstance();
}
#endif

void AMedicalBase::SyncActorDefaultsToItemInstance_Impl()
{
	Super::SyncActorDefaultsToItemInstance_Impl();
	ApplyMedicalPropertiesToItemInstance();
}

void AMedicalBase::SanitizeMedicalProperties()
{
	RegenBoostMultiplier = FMath::Max(0.f, RegenBoostMultiplier);
	RegenBoostDurationSeconds = FMath::Max(0.f, RegenBoostDurationSeconds);
	DestroyedPartStartHealthRatio = FMath::Clamp(DestroyedPartStartHealthRatio, 0.01f, 1.f);
}

void AMedicalBase::ApplyMedicalPropertiesToItemInstance()
{
	SanitizeMedicalProperties();

	UMedicalItemData* MedData = Cast<UMedicalItemData>(ItemInstance);
	if (!MedData)
	{
		return;
	}

	if (!ItemDisplayName.IsEmpty())
	{
		MedData->DisplayName = ItemDisplayName;
	}

	MedData->MedicalType = MedicalType;
	MedData->RegenBoostMultiplier = RegenBoostMultiplier;
	MedData->RegenBoostDurationSeconds = RegenBoostDurationSeconds;
	MedData->DestroyedPartStartHealthRatio = DestroyedPartStartHealthRatio;
	MedData->AuthoritativePickupActorClass = GetClass();
}
