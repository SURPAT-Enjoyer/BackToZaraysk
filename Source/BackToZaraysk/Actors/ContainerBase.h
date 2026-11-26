#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UObject/ObjectPtr.h"
#include "Net/UnrealNetwork.h"
#include "BackToZaraysk/Save/BTZWorldStateTypes.h"
#include "ContainerBase.generated.h"

class UStaticMeshComponent;
class UEquipModBaseItemData;
class UInventoryItemData;
class UBTZContainerLootPreset;

UCLASS(Blueprintable)
class BACKTOZARAYSK_API AContainerBase : public AActor
{
    GENERATED_BODY()

public:
    AContainerBase();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual bool ReplicateSubobjects(class UActorChannel* Channel, class FOutBunch* Bunch, struct FReplicationFlags* RepFlags) override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Container")
    TObjectPtr<UStaticMeshComponent> Mesh = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Container|Storage", meta=(ClampMin="1", UIMin="1"))
    int32 StorageGridCount = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Container|Storage")
    TArray<FIntPoint> StorageGridSizes;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Container|Storage")
    TArray<FIntPoint> StorageGridOffsets;

    /** Реплицируется вместе с AddReplicatedSubObject на сервере. */
    UPROPERTY(ReplicatedUsing=OnRep_StorageData, VisibleAnywhere, BlueprintReadOnly, Category="Container|Storage")
    TObjectPtr<UEquipModBaseItemData> StorageData = nullptr;

    UFUNCTION(BlueprintCallable, Category="Container|Storage")
    UEquipModBaseItemData* GetStorageData() const { return StorageData; }

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Container|Loot")
    TObjectPtr<UBTZContainerLootPreset> LootPreset = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Container|Loot")
    bool bGenerateLootOnBeginPlay = true;

    /** 0 = детерминированный seed из пути актора. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Container|Loot", meta=(EditCondition="bGenerateLootOnBeginPlay"))
    int32 LootSeedOverride = 0;

    UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category="Container|Loot")
    bool bLootGenerated = false;

protected:
    virtual void BeginPlay() override;
    virtual void PostNetInit() override;
    virtual void OnConstruction(const FTransform& Transform) override;

#if WITH_EDITOR
    virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

private:
    UFUNCTION()
    void OnRep_StorageData();

    void EnsureStorageGrids();
    void EnsureStorageData();
    void ApplyStorageToData();
    /** Сервер: предметы в PersistentStorage должны быть реплицируемыми субобъектами контейнера. */
    void AuthorityEnsureStorageItemsReplicated();
    void AuthorityGenerateLootIfNeeded();
    void AuthorityRestoreFromWorldSave(const FBTZContainerSaveRecord& Record);

    UPROPERTY(Transient)
    TObjectPtr<UEquipModBaseItemData> RegisteredStorageData = nullptr;

    UPROPERTY(Transient)
    TSet<TObjectPtr<UInventoryItemData>> RegisteredStorageItems;
};

