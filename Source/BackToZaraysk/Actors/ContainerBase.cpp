#include "ContainerBase.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "BackToZaraysk/Inventory/ContainerLoot/BTZContainerLootGenerator.h"
#include "BackToZaraysk/Inventory/ContainerLoot/BTZContainerLootPreset.h"
#include "BackToZaraysk/Save/BTZWorldPersistence.h"
#include "BackToZaraysk/Save/BTZWorldStateSubsystem.h"
#include "UObject/UObjectGlobals.h"
#include "Net/UnrealNetwork.h"
#include "Engine/ActorChannel.h"
#include "Engine/NetConnection.h"

AContainerBase::AContainerBase()
{
    bReplicates = true;
    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    SetRootComponent(Mesh);

    if (Mesh)
    {
        if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
        {
            Mesh->SetStaticMesh(Cube);
        }
        Mesh->SetWorldScale3D(FVector(1.0f, 1.0f, 1.0f));
        Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        Mesh->SetCollisionProfileName(TEXT("BlockAll"));
        Mesh->SetSimulatePhysics(false);
        Mesh->SetEnableGravity(false);
        Mesh->SetMobility(EComponentMobility::Static);
    }

    StorageGridSizes = { FIntPoint(4, 3) };
    StorageGridOffsets = { FIntPoint(0, 0) };
    StorageGridCount = 1;

    StorageData = CreateDefaultSubobject<UEquipModBaseItemData>(TEXT("ContainerStorageData"));
    if (StorageData)
    {
        StorageData->DisplayName = FText::FromString(TEXT("Контейнер"));
        StorageData->bHasAdditionalStorage = true;
        StorageData->AdditionalGrids = StorageGridSizes;
        StorageData->AdditionalGridOffsets = StorageGridOffsets;
        StorageData->AdditionalGridSize = FIntPoint(4, 3);
    }
}

void AContainerBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AContainerBase, StorageData);
    DOREPLIFETIME(AContainerBase, bLootGenerated);
}

void AContainerBase::OnRep_StorageData()
{
	// On clients, StorageData may replicate after BeginPlay/PostNetInit.
	// We need local grid info inside StorageData for UI/interaction checks (ResolveOpenStorageItem).
	EnsureStorageGrids();
	ApplyStorageToData();
}

bool AContainerBase::ReplicateSubobjects(UActorChannel* Channel, FOutBunch* Bunch, FReplicationFlags* RepFlags)
{
	bool bWrote = Super::ReplicateSubobjects(Channel, Bunch, RepFlags);

	// Ensure we never replicate template/default-subobject item datas (BP CDO InvItem_*).
	// This runs after Blueprint construction/BeginPlay modifications too (important for containers).
	if (HasAuthority())
	{
		EnsureStorageData();
		ApplyStorageToData();
		AuthorityEnsureStorageItemsReplicated();
	}

	if (StorageData)
	{
		bWrote |= Channel->ReplicateSubobject(StorageData, *Bunch, *RepFlags);
		// Replicate any registered storage items as subobjects too (may be needed if AddReplicatedSubObject is not enough).
		for (UInventoryItemData* It : RegisteredStorageItems)
		{
			if (It)
			{
				bWrote |= Channel->ReplicateSubobject(It, *Bunch, *RepFlags);
			}
		}
	}

	return bWrote;
}

void AContainerBase::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    EnsureStorageGrids();
    EnsureStorageData();
    ApplyStorageToData();
}

void AContainerBase::BeginPlay()
{
    Super::BeginPlay();
    EnsureStorageGrids();
    EnsureStorageData();
    ApplyStorageToData();
    if (HasAuthority())
    {
        bool bRestoredFromSave = false;
        if (UBTZWorldStateSubsystem* WorldState = GetWorld() ? GetWorld()->GetSubsystem<UBTZWorldStateSubsystem>() : nullptr)
        {
            FBTZContainerSaveRecord Record;
            if (WorldState->TryTakeContainerRestore(BTZWorldPersistence::MakeStableActorPath(this), Record))
            {
                AuthorityRestoreFromWorldSave(Record);
                bRestoredFromSave = true;
            }
        }
        if (!bRestoredFromSave)
        {
            AuthorityGenerateLootIfNeeded();
        }
    }
    AuthorityEnsureStorageItemsReplicated();
}

void AContainerBase::PostNetInit()
{
    Super::PostNetInit();
    EnsureStorageGrids();
    ApplyStorageToData();
}

#if WITH_EDITOR
void AContainerBase::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
    Super::PostEditChangeProperty(PropertyChangedEvent);
    EnsureStorageGrids();
    EnsureStorageData();
    ApplyStorageToData();
}
#endif

void AContainerBase::EnsureStorageGrids()
{
    StorageGridCount = FMath::Max(1, StorageGridCount);

    if (StorageGridSizes.Num() == 0 && StorageGridOffsets.Num() == 0)
    {
        StorageGridSizes = { FIntPoint(4, 3) };
        StorageGridOffsets = { FIntPoint(0, 0) };
        StorageGridCount = 1;
    }

    if (StorageGridSizes.Num() != StorageGridCount)
    {
        StorageGridSizes.SetNum(StorageGridCount);
    }
    if (StorageGridOffsets.Num() != StorageGridCount)
    {
        StorageGridOffsets.SetNum(StorageGridCount);
    }

    for (FIntPoint& P : StorageGridSizes)
    {
        P.X = FMath::Max(1, P.X);
        P.Y = FMath::Max(1, P.Y);
    }
}

void AContainerBase::EnsureStorageData()
{
	if (!HasAuthority())
	{
		return;
	}

	auto IsInvalidRuntimeStorageObj = [this](const UObject* Obj) -> bool
	{
		if (!Obj) return true;
		if (Obj->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
		{
			return true;
		}
		const UObject* Outer = Obj->GetOuter();
		if (Outer && Outer->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
		{
			return true;
		}
		return Outer != this;
	};

	// If BP assigned a template/external StorageData, replace it with a runtime-owned instance.
	// Constructor-created default subobjects are valid here: their stable NetGUID lets clients resolve StorageData.
	if (IsInvalidRuntimeStorageObj(StorageData))
	{
		UEquipModBaseItemData* NewStorage = nullptr;
		if (StorageData)
		{
			// Preserve BP-edited defaults (including initial PersistentStorage content) but make it runtime-owned.
			NewStorage = DuplicateObject<UEquipModBaseItemData>(StorageData, this);
		}
		else
		{
			NewStorage = NewObject<UEquipModBaseItemData>(this, UEquipModBaseItemData::StaticClass());
		}

		if (NewStorage)
		{
			const FName UniqueName = MakeUniqueObjectName(this, NewStorage->GetClass(), TEXT("ContainerStorageData"));
			NewStorage->Rename(*UniqueName.ToString(), this, REN_DoNotDirty | REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
			StorageData = NewStorage;
			RegisteredStorageData = nullptr;

			// Reset registered cache so items re-register against the new owner.
			RegisteredStorageItems.Reset();
		}
	}

	if (StorageData && RegisteredStorageData.Get() != StorageData)
	{
		if (RegisteredStorageData)
		{
			RemoveReplicatedSubObject(RegisteredStorageData);
		}
		AddReplicatedSubObject(StorageData);
		RegisteredStorageData = StorageData;
		ForceNetUpdate();
	}
}

void AContainerBase::ApplyStorageToData()
{
    if (!StorageData)
    {
        return;
    }

    StorageData->DisplayName = FText::FromString(TEXT("Контейнер"));
    StorageData->bHasAdditionalStorage = true;
    StorageData->AdditionalGrids = StorageGridSizes;
    StorageData->AdditionalGridOffsets = StorageGridOffsets;

    int32 MaxX = 0;
    int32 MaxY = 0;
    for (int32 i = 0; i < StorageData->AdditionalGrids.Num(); ++i)
    {
        const FIntPoint Sz = StorageData->AdditionalGrids[i];
        const FIntPoint Off = StorageData->AdditionalGridOffsets.IsValidIndex(i)
            ? StorageData->AdditionalGridOffsets[i]
            : FIntPoint(0, 0);
        MaxX = FMath::Max(MaxX, FMath::Max(0, Off.X) + FMath::Max(1, Sz.X));
        MaxY = FMath::Max(MaxY, FMath::Max(0, Off.Y) + FMath::Max(1, Sz.Y));
    }
    StorageData->AdditionalGridSize = FIntPoint(FMath::Max(1, MaxX), FMath::Max(1, MaxY));
}

void AContainerBase::AuthorityEnsureStorageItemsReplicated()
{
    if (!HasAuthority() || !StorageData)
    {
        return;
    }
	auto IsTemplateItem = [](UInventoryItemData* Item) -> bool
	{
		if (!Item) return false;
		// Default objects / blueprint default subobjects must never be replicated directly.
		if (Item->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject | RF_DefaultSubObject))
		{
			return true;
		}
		if (UObject* Outer = Item->GetOuter())
		{
			if (Outer->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
			{
				return true;
			}
		}
		return false;
	};

	auto ReplaceKey_Cell = [](TMap<TObjectPtr<UInventoryItemData>, FIntPoint>& Map, UInventoryItemData* OldItem, UInventoryItemData* NewItem)
	{
		if (!OldItem || !NewItem) return;
		if (const FIntPoint* V = Map.Find(OldItem))
		{
			const FIntPoint Tmp = *V;
			Map.Remove(OldItem);
			Map.Add(NewItem, Tmp);
		}
	};
	auto ReplaceKey_Int = [](TMap<TObjectPtr<UInventoryItemData>, int32>& Map, UInventoryItemData* OldItem, UInventoryItemData* NewItem)
	{
		if (!OldItem || !NewItem) return;
		if (const int32* V = Map.Find(OldItem))
		{
			const int32 Tmp = *V;
			Map.Remove(OldItem);
			Map.Add(NewItem, Tmp);
		}
	};
	auto ReplaceKey_Bool = [](TMap<TObjectPtr<UInventoryItemData>, bool>& Map, UInventoryItemData* OldItem, UInventoryItemData* NewItem)
	{
		if (!OldItem || !NewItem) return;
		if (const bool* V = Map.Find(OldItem))
		{
			const bool Tmp = *V;
			Map.Remove(OldItem);
			Map.Add(NewItem, Tmp);
		}
	};

	auto UpsertRepRow = [](UEquipModBaseItemData* StorageOwner, UInventoryItemData* Item)
	{
		if (!StorageOwner || !Item)
		{
			return;
		}
		const FIntPoint Cell = StorageOwner->PersistentCellByItem.Contains(Item)
			? StorageOwner->PersistentCellByItem[Item]
			: (StorageOwner->StoredCellByItem.Contains(Item) ? StorageOwner->StoredCellByItem[Item] : FIntPoint(0, 0));
		const int32 GridIdx = StorageOwner->PersistentGridByItem.Contains(Item)
			? StorageOwner->PersistentGridByItem[Item]
			: (StorageOwner->StoredGridByItem.Contains(Item) ? StorageOwner->StoredGridByItem[Item] : 0);
		const bool bRot = StorageOwner->PersistentRotByItem.Contains(Item)
			? StorageOwner->PersistentRotByItem[Item]
			: (StorageOwner->StoredRotByItem.Contains(Item) ? StorageOwner->StoredRotByItem[Item] : false);

		for (FRepPersistentStorageRow& Row : StorageOwner->RepPersistentStorageRows)
		{
			if (Row.Item != Item)
			{
				continue;
			}
			Row.GridIdx = GridIdx;
			Row.CellX = Cell.X;
			Row.CellY = Cell.Y;
			Row.bRot = bRot;
			return;
		}

		FRepPersistentStorageRow NewRow;
		NewRow.Item = Item;
		NewRow.GridIdx = GridIdx;
		NewRow.CellX = Cell.X;
		NewRow.CellY = Cell.Y;
		NewRow.bRot = bRot;
		StorageOwner->RepPersistentStorageRows.Add(NewRow);
	};

	for (int32 Idx = 0; Idx < StorageData->PersistentStorage.Num(); ++Idx)
    {
		UInventoryItemData* It = StorageData->PersistentStorage[Idx];
        if (!It)
		{
			continue;
		}

		// If blueprint put default subobjects into PersistentStorage, clone them into runtime instances.
		if (IsTemplateItem(It))
		{
			UInventoryItemData* NewIt = DuplicateObject<UInventoryItemData>(It, this);
			if (NewIt)
			{
				const FName UniqueName = MakeUniqueObjectName(this, NewIt->GetClass(), TEXT("ContainerInvItem"));
				NewIt->Rename(*UniqueName.ToString(), this, REN_DoNotDirty | REN_DontCreateRedirectors | REN_ForceNoResetLoaders);

				StorageData->PersistentStorage[Idx] = NewIt;

				// Replace keys in placement maps.
				ReplaceKey_Int(StorageData->StoredGridByItem, It, NewIt);
				ReplaceKey_Int(StorageData->PersistentGridByItem, It, NewIt);
				ReplaceKey_Cell(StorageData->StoredCellByItem, It, NewIt);
				ReplaceKey_Cell(StorageData->PersistentCellByItem, It, NewIt);
				ReplaceKey_Bool(StorageData->StoredRotByItem, It, NewIt);
				ReplaceKey_Bool(StorageData->PersistentRotByItem, It, NewIt);

				// Replace in replicated placement rows too.
				for (FRepPersistentStorageRow& Row : StorageData->RepPersistentStorageRows)
				{
					if (Row.Item == It)
					{
						Row.Item = NewIt;
					}
				}

				It = NewIt;
			}
		}

		UpsertRepRow(StorageData, It);

        if (RegisteredStorageItems.Contains(It))
        {
            continue;
        }
        if (It->GetOuter() != this)
        {
            const FName UniqueName = MakeUniqueObjectName(this, It->GetClass(), TEXT("ContainerInvItem"));
            It->Rename(*UniqueName.ToString(), this, REN_DoNotDirty | REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
        }
        AddReplicatedSubObject(It);
        RegisteredStorageItems.Add(It);
    }
    ForceNetUpdate();
}

void AContainerBase::AuthorityGenerateLootIfNeeded()
{
    if (!HasAuthority() || bLootGenerated || !bGenerateLootOnBeginPlay || !LootPreset)
    {
        return;
    }

    UBTZContainerLootGenerator::GenerateIntoStorage(this, LootPreset, LootSeedOverride);
    bLootGenerated = true;
}

void AContainerBase::AuthorityRestoreFromWorldSave(const FBTZContainerSaveRecord& Record)
{
    if (!HasAuthority())
    {
        return;
    }

    EnsureStorageData();
    ApplyStorageToData();

    if (StorageData)
    {
        BTZStoragePersistence::AuthorityImport(
            this,
            StorageData,
            Record.Storage,
            [this](UInventoryItemData* Item)
            {
                if (!Item)
                {
                    return;
                }
                if (Item->GetOuter() != this)
                {
                    const FName UniqueName = MakeUniqueObjectName(this, Item->GetClass(), TEXT("ContainerInvItem"));
                    Item->Rename(*UniqueName.ToString(), this, REN_DoNotDirty | REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
                }
                if (!RegisteredStorageItems.Contains(Item))
                {
                    AddReplicatedSubObject(Item);
                    RegisteredStorageItems.Add(Item);
                }
            });
    }

    bLootGenerated = Record.bLootGenerated || (StorageData && StorageData->PersistentStorage.Num() > 0);
    AuthorityEnsureStorageItemsReplicated();
    ForceNetUpdate();
}

