// Fill out your copyright notice in the Description page of Project Settings.

#include "EquipmentBase.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "BackToZaraysk/Components/EquipmentComponent.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/EngineTypes.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "UObject/UObjectGlobals.h"

AEquipmentBase::AEquipmentBase()
{
	// Создаем скелетный меш компонент
	SkeletalMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SkeletalMesh"));
	SkeletalMesh->SetupAttachment(RootComponent);

	// Скелетный меш по умолчанию скрыт
	SkeletalMesh->SetVisibility(false);
	SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

UPrimitiveComponent* AEquipmentBase::GetPickupPhysicsSyncComponent() const
{
	// Позиция снимка должна совпадать с компонентом, на котором крутится физика на сервере.
	// Если скелет без Physics Asset, симуляция идёт на корневом StaticMesh — снимок должен быть с него.
	USkeletalMesh* SkelAsset = SkeletalMesh ? SkeletalMesh->GetSkeletalMeshAsset() : nullptr;
	const bool bSkelHasPhys = SkelAsset && SkelAsset->GetPhysicsAsset();
	if (bSkelHasPhys)
	{
		return SkeletalMesh;
	}
	if (Mesh && Mesh->GetStaticMesh())
	{
		return Mesh;
	}
	if (SkeletalMesh && SkelAsset)
	{
		return SkeletalMesh;
	}
	return Mesh;
}

void AEquipmentBase::ClearRootStaticMeshForSkeletalWorldVisual()
{
	if (!Mesh)
	{
		return;
	}
	Mesh->SetStaticMesh(nullptr);
	Mesh->SetVisibility(true, false);
	Mesh->SetHiddenInGame(false, false);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetSimulatePhysics(false);
}

void AEquipmentBase::ApplyRemotePhysicsReplicationPolicy()
{
	APickupBase::ApplyRemotePhysicsReplicationPolicy();
	if (HasAuthority())
	{
		return;
	}
	if (SkeletalMesh)
	{
		SkeletalMesh->SetSimulatePhysics(false);
		SkeletalMesh->SetEnableGravity(false);
	}
}

void AEquipmentBase::EnsureClientWorldPickupInteractCollision()
{
	if (HasAuthority() || !ShouldShowPickupVisuals())
	{
		return;
	}
	auto ConfigureForInteractTrace = [](UPrimitiveComponent* Prim, bool bActive)
	{
		if (!Prim)
		{
			return;
		}
		if (bActive)
		{
			Prim->SetCollisionProfileName(TEXT("BlockAllDynamic"));
			Prim->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Prim->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
			Prim->SetSimulatePhysics(false);
			Prim->SetEnableGravity(false);
		}
		else
		{
			Prim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	};
	const bool bSkelShown = SkeletalMesh && SkeletalMesh->IsVisible();
	const bool bStaticShown = Mesh && Mesh->IsVisible();
	ConfigureForInteractTrace(SkeletalMesh, bSkelShown);
	ConfigureForInteractTrace(Mesh, bStaticShown && !bSkelShown);
}

bool AEquipmentBase::ShouldShowPickupVisuals() const
{
	if (HasAuthority())
	{
		if (bPickupReadyForClients)
		{
			return true;
		}
		// До MarkServerPickupReadyForClients (след. тик после BeginPlay) PickupBase даёт false и вешает
		// SetActorHiddenInGame(true) — скрывается весь актор, в т.ч. скелет после ApplyResolvedMeshAssetForWorldPickup.
		// В редакторе до BeginPlay та же ситуация: OnConstruction уже выставил меш, но флаг ещё false.
		if (!bIsEquipped)
		{
			if (SkeletalMesh && SkeletalMesh->GetSkeletalMeshAsset())
			{
				return true;
			}
			if (Mesh && Mesh->GetStaticMesh())
			{
				return true;
			}
		}
		return APickupBase::ShouldShowPickupVisuals();
	}
	if (bClientWorldDropVisualReady)
	{
		return true;
	}
	// Дроп с персонажа: Owner/Instigator задаются при спавне; ItemInstance/флаги могут приехать позже.
	// Пикап уже может иметь меш (конструктор/CDO/серверный Apply), но PickupBase успел вызвать SetActorHiddenInGame(true).
	const APawn* FromPlayer = Cast<APawn>(GetOwner());
	if (!FromPlayer)
	{
		FromPlayer = Cast<APawn>(GetInstigator());
	}
	if (FromPlayer && !bIsEquipped)
	{
		if (SkeletalMesh && SkeletalMesh->GetSkeletalMeshAsset())
		{
			return true;
		}
		if (Mesh && Mesh->GetStaticMesh())
		{
			return true;
		}
	}
	return APickupBase::ShouldShowPickupVisuals();
}

void AEquipmentBase::ApplyPickupReadyVisibility()
{
	APickupBase::ApplyPickupReadyVisibility();
	const bool bShow = ShouldShowPickupVisuals();
	const USkeletalMesh* SkelAsset = SkeletalMesh ? SkeletalMesh->GetSkeletalMeshAsset() : nullptr;
	const bool bSkelHasPhysAsset = SkelAsset && SkelAsset->GetPhysicsAsset();
	// Оружие без PHAT: мир-пикап на StaticMesh — не очищаем корневой меш (иначе пропадает геометрия и физика).
	const bool bUseStaticMeshInsteadOfSkel =
		bShow && Mesh && Mesh->GetStaticMesh() && SkelAsset && !bSkelHasPhysAsset;
	// Корень — StaticMesh: при активном SkeletalMesh очищаем плейсхолдер без propagate. Для брони с модами физика на Mesh — не трогаем.
	if (bShow && Mesh && SkeletalMesh && SkelAsset)
	{
		const UEquippableItemData* EqData = Cast<UEquippableItemData>(ItemInstance);
		const bool bArmorWithMods =
			(EqData && EqData->EquipmentSlot == Armor && EqData->InstalledMods.Num() > 0);
		if (!bArmorWithMods && !bUseStaticMeshInsteadOfSkel)
		{
			ClearRootStaticMeshForSkeletalWorldVisual();
		}
	}
	if (SkeletalMesh)
	{
		const bool bSkeletalShown = bShow && !bUseStaticMeshInsteadOfSkel;
		SkeletalMesh->SetVisibility(bSkeletalShown, true);
		if (!bSkeletalShown)
		{
			SkeletalMesh->SetSimulatePhysics(false);
			SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		else
		{
			if (HasAuthority())
			{
				SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
				SkeletalMesh->SetSimulatePhysics(bEnablePhysics);
				SkeletalMesh->SetEnableGravity(true);
			}
			else
			{
				SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
				SkeletalMesh->SetSimulatePhysics(false);
				SkeletalMesh->SetEnableGravity(false);
			}
		}
	}
	ApplyPickupMassFromWeightKg();
	ApplyRemotePhysicsReplicationPolicy();
	EnsureClientWorldPickupInteractCollision();
}

void AEquipmentBase::BeginPlay()
{
	Super::BeginPlay();

	// Только на сервере симулируем физику в мире; на клиентах положение задаётся снимком AuthoritativeSnapshot.
	if (Mesh && HasAuthority())
	{
		Mesh->SetSimulatePhysics(bEnablePhysics);
		Mesh->SetEnableGravity(true);
	}

	ApplyRemotePhysicsReplicationPolicy();

	if (UWorld* W = GetWorld())
	{
		FTimerHandle DropDbgTimer;
		W->GetTimerManager().SetTimer(
			DropDbgTimer,
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				MaybeLogClientDropDebugOnce();
			}),
			1.0f,
			false);
	}

	// Сервер: world pickup'ы экипировки (рюкзаки/жилеты/пояса) могут иметь заранее заданное содержимое в BP.
	// Чтобы клиент мог перетаскивать эти предметы ИЗ хранилища, они должны быть реплицируемыми сабобъектами актёра,
	// а RepPersistentStorageRows должен быть заполнен.
	if (HasAuthority())
	{
		AuthorityEnsureStorageItemsReplicated();
		AuthorityEnsureRepPersistentRowsUpToDate();
		// На всякий случай повторим на следующий тик: ItemInstance/сабобъекты иногда присваиваются после BeginPlay.
		if (UWorld* W = GetWorld())
		{
			W->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				if (!HasAuthority() || !IsValid(this)) return;
				AuthorityEnsureStorageItemsReplicated();
				AuthorityEnsureRepPersistentRowsUpToDate();
			}));
		}
	}
}

void AEquipmentBase::AuthorityEnsureStorageItemsReplicated()
{
	if (!HasAuthority())
	{
		return;
	}
	UEquippableItemData* Eq = Cast<UEquippableItemData>(ItemInstance);
	if (!Eq || !Eq->bHasAdditionalStorage)
	{
		return;
	}
	for (UInventoryItemData* It : Eq->PersistentStorage)
	{
		if (!It)
		{
			continue;
		}
		if (It->GetOuter() != this)
		{
			const FName UniqueName = MakeUniqueObjectName(this, It->GetClass(), TEXT("EquipWorldInvItem"));
			It->Rename(*UniqueName.ToString(), this, REN_DoNotDirty | REN_DontCreateRedirectors | REN_ForceNoResetLoaders);
		}
		AddReplicatedSubObject(It);
	}
	ForceNetUpdate();
}

void AEquipmentBase::AuthorityEnsureRepPersistentRowsUpToDate()
{
	if (!HasAuthority())
	{
		return;
	}
	UEquippableItemData* Eq = Cast<UEquippableItemData>(ItemInstance);
	if (!Eq || !Eq->bHasAdditionalStorage)
	{
		return;
	}

	auto Upsert = [&](UInventoryItemData* Item, int32 GridIdx, const FIntPoint& Cell, bool bRot)
	{
		if (!Item) return;
		for (FRepPersistentStorageRow& Row : Eq->RepPersistentStorageRows)
		{
			if (Row.Item == Item)
			{
				Row.GridIdx = GridIdx;
				Row.CellX = Cell.X;
				Row.CellY = Cell.Y;
				Row.bRot = bRot;
				return;
			}
		}
		FRepPersistentStorageRow NewRow;
		NewRow.Item = Item;
		NewRow.GridIdx = GridIdx;
		NewRow.CellX = Cell.X;
		NewRow.CellY = Cell.Y;
		NewRow.bRot = bRot;
		Eq->RepPersistentStorageRows.Add(NewRow);
	};

	// Если контент задан в BP, PersistentStorage может быть заполнен, а RepPersistentStorageRows — пуст.
	// Заполняем строки по текущим картам (Persistent*/Stored*), иначе координаты и сами ссылки могут не доехать до клиента.
	for (UInventoryItemData* It : Eq->PersistentStorage)
	{
		if (!It) continue;
		int32 GridIdx = 0;
		if (const int32* G = Eq->PersistentGridByItem.Find(It)) GridIdx = *G;
		else if (const int32* G2 = Eq->StoredGridByItem.Find(It)) GridIdx = *G2;

		FIntPoint Cell(0, 0);
		if (const FIntPoint* C = Eq->PersistentCellByItem.Find(It)) Cell = *C;
		else if (const FIntPoint* C2 = Eq->StoredCellByItem.Find(It)) Cell = *C2;

		bool bRot = false;
		if (const bool* R = Eq->PersistentRotByItem.Find(It)) bRot = *R;
		else if (const bool* R2 = Eq->StoredRotByItem.Find(It)) bRot = *R2;

		Upsert(It, GridIdx, Cell, bRot);
	}
	ForceNetUpdate();
}

void AEquipmentBase::MaybeLogClientDropDebugOnce()
{
	if (bClientDropDebugLogged || !GetWorld() || !IsValid(this))
	{
		return;
	}
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (!OwnerPawn)
	{
		OwnerPawn = Cast<APawn>(GetInstigator());
	}
	if (!OwnerPawn || !OwnerPawn->IsLocallyControlled())
	{
		return;
	}
	if (bIsEquipped)
	{
		return;
	}

	auto FlagIfNull = [](const TCHAR* Label, bool bBad) -> FString
	{
		return bBad ? FString::Printf(TEXT(" [%s:!!]"), Label) : FString();
	};

	const FVector ActorLoc = GetActorLocation();
	const FVector ActorScale = GetActorScale3D();

	FVector MeshCompScale = FVector::ZeroVector;
	FString MeshAssetLabel = TEXT("MESH_ASSET");
	bool bMeshMissing = true;
	bool bScaleSuspicious = false;

	if (SkeletalMesh && SkeletalMesh->IsVisible() && SkeletalMesh->GetSkeletalMeshAsset())
	{
		MeshCompScale = SkeletalMesh->GetComponentScale();
		MeshAssetLabel = SkeletalMesh->GetSkeletalMeshAsset()->GetName();
		bMeshMissing = false;
	}
	else if (Mesh && Mesh->IsVisible() && Mesh->GetStaticMesh())
	{
		MeshCompScale = Mesh->GetComponentScale();
		MeshAssetLabel = Mesh->GetStaticMesh()->GetName();
		bMeshMissing = false;
	}
	else if (SkeletalMesh && SkeletalMesh->GetSkeletalMeshAsset())
	{
		MeshCompScale = SkeletalMesh->GetComponentScale();
		MeshAssetLabel = SkeletalMesh->GetSkeletalMeshAsset()->GetName();
		bMeshMissing = false;
	}
	else if (Mesh && Mesh->GetStaticMesh())
	{
		MeshCompScale = Mesh->GetComponentScale();
		MeshAssetLabel = Mesh->GetStaticMesh()->GetName();
		bMeshMissing = false;
	}

	if (MeshCompScale.IsNearlyZero(KINDA_SMALL_NUMBER))
	{
		bScaleSuspicious = true;
	}
	if (ActorScale.IsNearlyZero(KINDA_SMALL_NUMBER))
	{
		bScaleSuspicious = true;
	}

	const UInventoryItemData* Inst = ItemInstance.Get();
	FString InstLine = Inst ? Inst->GetName() : TEXT("NULL");
	if (!Inst)
	{
		InstLine += TEXT(" [ItemInstance:!!]");
	}

	FString ItemClassLine = ItemClass ? ItemClass->GetName() : TEXT("NULL");
	if (!ItemClass)
	{
		ItemClassLine += TEXT(" [ItemClass:!!]");
	}

	const bool bAnyIssue = bMeshMissing || bScaleSuspicious || !Inst || !ItemClass;
	FString Issues;
	Issues += FlagIfNull(TEXT("mesh"), bMeshMissing);
	Issues += FlagIfNull(TEXT("scale~0"), bScaleSuspicious);
	if (!Inst)
	{
		Issues += TEXT(" [inst:!!]");
	}
	if (!ItemClass)
	{
		Issues += TEXT(" [class:!!]");
	}

	const FString Msg = FString::Printf(
		TEXT("[DropEquipDbg] Actor=%s | Loc=%s | ActorScale=%s | MeshCompScale=%s | MeshAsset=%s | Inst=%s | ItemClass=%s%s"),
		*GetName(),
		*ActorLoc.ToString(),
		*ActorScale.ToString(),
		bMeshMissing ? TEXT("N/A [mesh:!!]") : *MeshCompScale.ToString(),
		bMeshMissing ? TEXT("NULL [mesh:!!]") : *MeshAssetLabel,
		*InstLine,
		*ItemClassLine,
		*Issues);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			12.f,
			bAnyIssue ? FColor::Orange : FColor::Cyan,
			Msg);
	}
	UE_LOG(LogTemp, Log, TEXT("%s"), *Msg);
	bClientDropDebugLogged = true;
}

void AEquipmentBase::RebuildModSideGrids()
{
	ModSideGrids.Reset();

	if (!bIsModdable)
	{
		return;
	}

	// Выбираем основной компонент для вычисления габаритов (SkeletalMesh приоритетнее, иначе StaticMesh)
	UPrimitiveComponent* VisualComp = nullptr;
	if (SkeletalMesh && SkeletalMesh->GetSkeletalMeshAsset())
	{
		VisualComp = SkeletalMesh;
	}
	else if (Mesh && Mesh->GetStaticMesh())
	{
		VisualComp = Mesh;
	}

	if (!VisualComp)
	{
		return;
	}

	const FBoxSphereBounds Bounds = VisualComp->GetLocalBounds();
	const FVector LocalMin = Bounds.Origin - Bounds.BoxExtent;
	const FVector LocalMax = Bounds.Origin + Bounds.BoxExtent;

	// Эмпирический размер клетки в мире (см)
	const float CellWorldSize = 5.0f;

	// Перед = грань с максимальным X (грудь в типичной ориентации меша), зад = грань с минимальным X
	auto BuildFrontBack = [&](bool bFront, bool bEnabled, const FIntPoint& MaxGridSize, const FVector& OriginParam, const FRotator& RotationParam, const TCHAR* SideLabel)
	{
		if (!bEnabled) return;

		const float WidthY = LocalMax.Y - LocalMin.Y;
		const float HeightZ = LocalMax.Z - LocalMin.Z;

		// UE57 migration note: допускаем "неполный" ряд/колонку как присутствующий,
		// чтобы моды могли устанавливаться даже если геометрия физически не покрывает
		// всю ячейку (лишние части "висят" в воздухе).
		int32 AutoX = FMath::Max(1, FMath::CeilToInt(WidthY / CellWorldSize));
		int32 AutoY = FMath::Max(1, FMath::CeilToInt(HeightZ / CellWorldSize));

		FArmorModSideGrid G;
		G.SideName = FName(SideLabel);
		G.bAttachOnGrid = bFront ? bModsFrontAttachOnGrid : bModsBackAttachOnGrid;
		G.CellsX = FMath::Clamp(AutoX, 1, MaxGridSize.X);
		G.CellsY = FMath::Clamp(AutoY, 1, MaxGridSize.Y);

		const float XPlane = bFront ? LocalMax.X : LocalMin.X;
		const float OriginY = bFront ? LocalMin.Y : LocalMax.Y;
		const float OriginZ = LocalMin.Z;
		FVector ComputedOrigin(XPlane, OriginY, OriginZ);
		G.Origin = OriginParam.IsNearlyZero() ? ComputedOrigin : OriginParam;

		FVector DefRight = bFront ? FVector(0.f, 1.f, 0.f) : FVector(0.f, -1.f, 0.f);
		FVector DefUp = FVector(0.f, 0.f, 1.f);
		const FMatrix RotMat = FRotationMatrix(RotationParam);
		G.AxisRight = RotMat.TransformVector(DefRight).GetSafeNormal();
		G.AxisUp = RotMat.TransformVector(DefUp).GetSafeNormal();

		ModSideGrids.Add(G);
	};

	// Лево = грань с минимальным Y, право = грань с максимальным Y
	auto BuildLeftRight = [&](bool bLeft, bool bEnabled, const FIntPoint& MaxGridSize, const FVector& OriginParam, const FRotator& RotationParam, const TCHAR* SideLabel)
	{
		if (!bEnabled) return;

		const float WidthX = LocalMax.X - LocalMin.X;
		const float HeightZ = LocalMax.Z - LocalMin.Z;

		// UE57 migration note: аналогично фронт/бэк — считаем частично покрытые ячейки доступными.
		int32 AutoX = FMath::Max(1, FMath::CeilToInt(WidthX / CellWorldSize));
		int32 AutoY = FMath::Max(1, FMath::CeilToInt(HeightZ / CellWorldSize));

		FArmorModSideGrid G;
		G.SideName = FName(SideLabel);
		G.bAttachOnGrid = bLeft ? bModsLeftAttachOnGrid : bModsRightAttachOnGrid;
		G.CellsX = FMath::Clamp(AutoX, 1, MaxGridSize.X);
		G.CellsY = FMath::Clamp(AutoY, 1, MaxGridSize.Y);

		const float YPlane = bLeft ? LocalMin.Y : LocalMax.Y;
		const float OriginX = bLeft ? LocalMin.X : LocalMax.X;
		const float OriginZ = LocalMin.Z;
		FVector ComputedOrigin(OriginX, YPlane, OriginZ);
		G.Origin = OriginParam.IsNearlyZero() ? ComputedOrigin : OriginParam;

		FVector DefRight = bLeft ? FVector(1.f, 0.f, 0.f) : FVector(-1.f, 0.f, 0.f);
		FVector DefUp = FVector(0.f, 0.f, 1.f);
		const FMatrix RotMat = FRotationMatrix(RotationParam);
		G.AxisRight = RotMat.TransformVector(DefRight).GetSafeNormal();
		G.AxisUp = RotMat.TransformVector(DefUp).GetSafeNormal();

		ModSideGrids.Add(G);
	};

	// Строим сетки для включённых сторон (Origin и Rotation из параметров Mods* в пространстве модели)
	BuildFrontBack(true,  bModsFront, ModsFrontMaxGridSize, ModsFrontOrigin, ModsFrontRotation, TEXT("Front"));
	BuildFrontBack(false, bModsBack,  ModsBackMaxGridSize,  ModsBackOrigin,  ModsBackRotation,  TEXT("Back"));
	BuildLeftRight(true,  bModsLeft,  ModsLeftMaxGridSize,  ModsLeftOrigin,  ModsLeftRotation,  TEXT("Left"));
	BuildLeftRight(false, bModsRight, ModsRightMaxGridSize, ModsRightOrigin, ModsRightRotation, TEXT("Right"));
}

void AEquipmentBase::ApplyItemInstanceVisuals()
{
    // Настраиваем вид из ItemInstance: если это UEquippableItemData с SkeletalMesh/StaticMesh
    if (!ItemInstance)
    {
        return;
    }
    UEquippableItemData* EqData = Cast<UEquippableItemData>(ItemInstance);
    if (!EqData)
    {
        return;
    }

    UInventoryItemData* InvData = EqData;
    UObject* MeshToApply = nullptr;
    if (EqData->EquippedMesh && EqData->EquippedMesh->IsValidLowLevel())
    {
        MeshToApply = EqData->EquippedMesh;
    }
    else if (InvData->WorldMesh && InvData->WorldMesh->IsValidLowLevel())
    {
        // Часто доезжает раньше EquippedMesh (выброс в мир).
        MeshToApply = InvData->WorldMesh;
    }

    // EquippedMesh ещё не готов: сервер — пишем в ItemData; клиент — только локальный UObject для компонентов (не трогаем реплицируемые поля).
    if (!MeshToApply || !MeshToApply->IsValidLowLevel())
    {
        const bool bVestLike =
            (EqData->EquipmentSlot == Vest)
            || EqData->IsA(UVestBaseItemData::StaticClass())
            || EqData->IsA(UTacticalVestItemData::StaticClass());
        const bool bBackpackLike =
            (EqData->EquipmentSlot == Backpack)
            || EqData->IsA(UBackpackBaseItemData::StaticClass())
            || EqData->IsA(UBackpackItemData::StaticClass());

        if (HasAuthority())
        {
            if (bVestLike)
            {
                static const TCHAR* VestMeshPaths[] = {
                    TEXT("/Game/Insurgent_2/Mesh/Separate_Parts/SK_ChestRigSmall.SK_ChestRigSmall"),
                    TEXT("/Game/insurgent_2/Characters/SK_ChestRigSmall.SK_ChestRigSmall"),
                    TEXT("/Game/BackToZaraysk/Core/Items/Meshes/SK_ChestRigSmall.SK_ChestRigSmall")
                };
                for (const TCHAR* Path : VestMeshPaths)
                {
                    if (USkeletalMesh* Sk = LoadObject<USkeletalMesh>(nullptr, Path))
                    {
                        EqData->EquippedMesh = Sk;
                        MeshToApply = EqData->EquippedMesh;
                        break;
                    }
                }
            }
            else if (bBackpackLike)
            {
                EqData->EquippedMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
                MeshToApply = EqData->EquippedMesh;
            }
        }
        else
        {
            if (bVestLike)
            {
                static const TCHAR* VestMeshPaths[] = {
                    TEXT("/Game/Insurgent_2/Mesh/Separate_Parts/SK_ChestRigSmall.SK_ChestRigSmall"),
                    TEXT("/Game/insurgent_2/Characters/SK_ChestRigSmall.SK_ChestRigSmall"),
                    TEXT("/Game/BackToZaraysk/Core/Items/Meshes/SK_ChestRigSmall.SK_ChestRigSmall")
                };
                for (const TCHAR* Path : VestMeshPaths)
                {
                    if (USkeletalMesh* Sk = LoadObject<USkeletalMesh>(nullptr, Path))
                    {
                        MeshToApply = Sk;
                        break;
                    }
                }
            }
            else if (bBackpackLike)
            {
                MeshToApply = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/BackToZaraysk/Core/Items/Equipment/SK_BackpackSmall.SK_BackpackSmall"));
                if (!MeshToApply)
                {
                    MeshToApply = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
                }
            }
        }
    }

    // Клиент: визуал из CDO класса предмета и из реплицируемого ItemClass пикапа — не ждём EquippedMesh/WorldMesh с субобъекта.
    if ((!MeshToApply || !MeshToApply->IsValidLowLevel()) && !HasAuthority())
    {
        if (const UEquippableItemData* EqCDO = GetDefault<UEquippableItemData>(EqData->GetClass()))
        {
            if (EqCDO->EquippedMesh && EqCDO->EquippedMesh->IsValidLowLevel())
            {
                MeshToApply = EqCDO->EquippedMesh;
            }
        }
        if ((!MeshToApply || !MeshToApply->IsValidLowLevel()))
        {
            if (const UInventoryItemData* InvCDO = GetDefault<UInventoryItemData>(InvData->GetClass()))
            {
                if (InvCDO->WorldMesh && InvCDO->WorldMesh->IsValidLowLevel())
                {
                    MeshToApply = InvCDO->WorldMesh;
                }
            }
        }
        if ((!MeshToApply || !MeshToApply->IsValidLowLevel()) && ItemClass)
        {
            if (const UInventoryItemData* ClCDO = GetDefault<UInventoryItemData>(ItemClass))
            {
                if (const UEquippableItemData* EqCl = Cast<const UEquippableItemData>(ClCDO))
                {
                    if (EqCl->EquippedMesh && EqCl->EquippedMesh->IsValidLowLevel())
                    {
                        MeshToApply = EqCl->EquippedMesh;
                    }
                }
                if ((!MeshToApply || !MeshToApply->IsValidLowLevel()) && ClCDO->WorldMesh && ClCDO->WorldMesh->IsValidLowLevel())
                {
                    MeshToApply = ClCDO->WorldMesh;
                }
            }
        }
    }

    if (!MeshToApply || !MeshToApply->IsValidLowLevel())
    {
        return;
    }

    ApplyResolvedMeshAssetForWorldPickup(MeshToApply);

    // Клиент: моды могли приехать после первого ApplyItemInstanceVisuals (или были не прикреплены вообще).
    // Поэтому повторно навешиваем визуалы модов на "мир-дропе" после того, как меш уже назначен.
    if (!HasAuthority() && !bIsEquipped && EqData && EqData->bIsModdable &&
        EqData->InstalledMods.Num() > 0 && EqData->ModSideGrids.Num() > 0)
    {
        USceneComponent* MeshToAttach =
            (SkeletalMesh && SkeletalMesh->GetSkeletalMeshAsset()) ? (USceneComponent*)SkeletalMesh : (USceneComponent*)Mesh;

        if (MeshToAttach)
        {
            UEquipmentComponent::AttachArmorModsToMesh(this, MeshToAttach, EqData);
        }
    }
    if (!bIsEquipped && EqData)
    {
        if (UWeaponBaseItemData* WData = Cast<UWeaponBaseItemData>(EqData))
        {
            if (WData->InstalledWeaponMods.Num() > 0)
            {
                USceneComponent* MeshToAttach =
                    (SkeletalMesh && SkeletalMesh->GetSkeletalMeshAsset()) ? (USceneComponent*)SkeletalMesh : (USceneComponent*)Mesh;
                if (MeshToAttach)
                {
                    UEquipmentComponent::AttachWeaponModsToMesh(this, MeshToAttach, WData);
                }
            }
        }
    }
}

void AEquipmentBase::ApplyResolvedMeshAssetForWorldPickup(UObject* MeshAsset)
{
    const auto FinishPickupVisual = [this](bool bAppliedRenderableMesh)
    {
        if (!HasAuthority() && bAppliedRenderableMesh)
        {
            bClientWorldDropVisualReady = true;
        }
        MaybeLogClientDropDebugOnce();
        ApplyPickupReadyVisibility();
    };

    if (!MeshAsset || !MeshAsset->IsValidLowLevel())
    {
        EnsureClientWorldPickupInteractCollision();
        FinishPickupVisual(false);
        return;
    }

    USkeletalMesh* AsSkeletal = Cast<USkeletalMesh>(MeshAsset);
    UStaticMesh* AsStatic = Cast<UStaticMesh>(MeshAsset);
    if (AsSkeletal && SkeletalMesh)
    {
        SkeletalMesh->SetSkeletalMesh(AsSkeletal);
        SkeletalMesh->SetVisibility(true, true);
        SkeletalMesh->SetHiddenInGame(false, true);
        ClearRootStaticMeshForSkeletalWorldVisual();
        EnsureClientWorldPickupInteractCollision();
        FinishPickupVisual(true);
        return;
    }
    if (AsStatic && Mesh)
    {
        Mesh->SetStaticMesh(AsStatic);
        Mesh->SetVisibility(true, true);
        Mesh->SetHiddenInGame(false, true);
        if (SkeletalMesh)
        {
            SkeletalMesh->SetVisibility(false, true);
            SkeletalMesh->SetHiddenInGame(true, true);
            SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            SkeletalMesh->SetSimulatePhysics(false);
        }
        EnsureClientWorldPickupInteractCollision();
        FinishPickupVisual(true);
        return;
    }
    EnsureClientWorldPickupInteractCollision();
    FinishPickupVisual(false);
}

bool AEquipmentBase::Equip(ACharacter* Character)
{
	if (!Character)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, 
				TEXT("EquipmentBase: Cannot equip - Character is nullptr"));
		}
		return false;
	}

	if (bIsEquipped)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Orange, 
				TEXT("EquipmentBase: Already equipped"));
		}
		return false;
	}

	// Получаем скелетный меш персонажа
	USkeletalMeshComponent* CharacterMesh = Character->GetMesh();
	if (!CharacterMesh)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, 
				TEXT("EquipmentBase: Character has no mesh"));
		}
		return false;
	}

	const FName SocketForEquip = GetEffectiveEquipSocketName();

	// Проверяем существование сокета
	if (!SocketForEquip.IsNone() && SocketForEquip != FName(TEXT("None")) && !CharacterMesh->DoesSocketExist(SocketForEquip))
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Red, 
				FString::Printf(TEXT("EquipmentBase: Socket '%s' not found on character mesh"), 
					*SocketForEquip.ToString()));
		}
		return false;
	}

	// Отключаем физику
	SetPhysicsEnabled(false);

	// Прикрепляем к персонажу
	FAttachmentTransformRules AttachRules(EAttachmentRule::SnapToTarget, true);
	
	if (!SocketForEquip.IsNone() && SocketForEquip != FName(TEXT("None")))
	{
		AttachToComponent(CharacterMesh, AttachRules, SocketForEquip);
	}
	else
	{
		AttachToComponent(CharacterMesh, AttachRules);
	}

	// Применяем смещение и ротацию
	SetActorRelativeLocation(AttachOffset);
	SetActorRelativeRotation(AttachRotation);
	SetActorRelativeScale3D(AttachScale);

	// Обновляем состояние
	bIsEquipped = true;
	OwnerCharacter = Character;

	// Вызываем событие
	OnEquipped();

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Green, 
			FString::Printf(TEXT("✅ Equipment equipped on %s (socket: %s)"), 
				*Character->GetName(), *SocketForEquip.ToString()));
	}

	return true;
}

bool AEquipmentBase::Unequip(bool bDropToWorld)
{
	if (!bIsEquipped)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Orange, 
				TEXT("EquipmentBase: Not equipped"));
		}
		return false;
	}

	// Отсоединяем от персонажа
	FDetachmentTransformRules DetachRules(EDetachmentRule::KeepWorld, true);
	DetachFromActor(DetachRules);

	if (bDropToWorld)
	{
		// Включаем физику для падения в мир
		SetPhysicsEnabled(true);

		// Убираем сильный импульс вперёд, даём лёгкий подъём, чтобы не проваливался/не улетал
		if (OwnerCharacter && Mesh)
		{
			Mesh->AddImpulse(FVector(0.f, 0.f, 150.0f), NAME_None, true);
		}
	}
	else
	{
		// Просто отключаем физику
		SetPhysicsEnabled(false);
	}

	// Обновляем состояние
	bIsEquipped = false;
	OwnerCharacter = nullptr;

	// Вызываем событие
	OnUnequipped();

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow, 
			TEXT("Equipment unequipped"));
	}

	return true;
}

void AEquipmentBase::SetPhysicsEnabled(bool bEnabled)
{
	// Настраиваем физику для активного меша
	if (SkeletalMesh && SkeletalMesh->IsVisible())
	{
		SkeletalMesh->SetSimulatePhysics(bEnabled);
		SkeletalMesh->SetEnableGravity(bEnabled);

		if (bEnabled)
		{
			SkeletalMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		}
		else
		{
			SkeletalMesh->SetCollisionProfileName(TEXT("NoCollision"));
		}
	}
	else if (Mesh)
	{
		Mesh->SetSimulatePhysics(bEnabled);
		Mesh->SetEnableGravity(bEnabled);

		if (bEnabled)
		{
			Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		}
		else
		{
			Mesh->SetCollisionProfileName(TEXT("NoCollision"));
		}
	}

	if (bEnabled && HasAuthority())
	{
		ApplyPickupMassFromWeightKg();
	}
}

void AEquipmentBase::OnEquipped_Implementation()
{
	// Базовая реализация - можно переопределить в Blueprint
	// Здесь можно добавить звуки, эффекты и т.д.
}

void AEquipmentBase::OnUnequipped_Implementation()
{
	// Базовая реализация - можно переопределить в Blueprint
	// Здесь можно добавить звуки, эффекты и т.д.
}

