#include "BTZItemIconCaptureStudio.h"

#include "BackToZaraysk/Components/EquipmentComponent.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "TimerManager.h"

ABTZItemIconCaptureStudio::ABTZItemIconCaptureStudio()
{
	PrimaryActorTick.bCanEverTick = false;
	// Не скрываем актор: HiddenInGame убивает SceneProxy меша → чёрный RT.
	// Студия живёт далеко от геймплея (см. spawn location в subsystem).
	SetActorHiddenInGame(false);
	SetActorEnableCollision(false);

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	MeshHolder = CreateDefaultSubobject<USceneComponent>(TEXT("MeshHolder"));
	MeshHolder->SetupAttachment(Root);

	SkeletalMeshComponent = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SkeletalMesh"));
	SkeletalMeshComponent->SetupAttachment(MeshHolder);
	SkeletalMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SkeletalMeshComponent->SetCastShadow(true);
	SkeletalMeshComponent->SetVisibility(true);
	SkeletalMeshComponent->SetHiddenInGame(false);

	StaticMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StaticMesh"));
	StaticMeshComponent->SetupAttachment(MeshHolder);
	StaticMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StaticMeshComponent->SetCastShadow(true);
	StaticMeshComponent->SetVisibility(true);
	StaticMeshComponent->SetHiddenInGame(false);

	KeyLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("KeyLight"));
	KeyLight->SetupAttachment(Root);
	KeyLight->SetMobility(EComponentMobility::Movable);
	KeyLight->SetRelativeRotation(FRotator(-35.f, 140.f, 0.f));
	KeyLight->Intensity = 8.f;
	KeyLight->LightColor = FColor::White;
	KeyLight->CastShadows = false;

	FillLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("FillLight"));
	FillLight->SetupAttachment(Root);
	FillLight->SetMobility(EComponentMobility::Movable);
	FillLight->SetRelativeRotation(FRotator(-20.f, -50.f, 0.f));
	FillLight->Intensity = 3.f;
	FillLight->LightColor = FColor(210, 220, 255);
	FillLight->CastShadows = false;

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(Root);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->Intensity = 1.2f;
	SkyLight->bRealTimeCapture = false;
	SkyLight->SourceType = ESkyLightSourceType::SLS_SpecifiedCubemap;

	RimLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("RimLight"));
	RimLight->SetupAttachment(Root);
	RimLight->SetMobility(EComponentMobility::Movable);
	RimLight->SetRelativeLocation(FVector(180.f, -120.f, 80.f));
	RimLight->Intensity = 2500.f;
	RimLight->AttenuationRadius = 1200.f;
	RimLight->CastShadows = false;

	CaptureComponent = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("SceneCapture"));
	CaptureComponent->SetupAttachment(Root);
	CaptureComponent->bCaptureEveryFrame = false;
	CaptureComponent->bCaptureOnMovement = false;
	CaptureComponent->bAlwaysPersistRenderingState = true;
	CaptureComponent->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	CaptureComponent->FOVAngle = 40.f;
	CaptureComponent->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	CaptureComponent->SetRelativeLocation(FVector(220.f, 0.f, 40.f));
	CaptureComponent->SetRelativeRotation(FRotator(-8.f, 180.f, 0.f));

	{
		FEngineShowFlags SF = CaptureComponent->ShowFlags;
		SF.Atmosphere = false;
		SF.Fog = false;
		SF.Cloud = false;
		SF.SkyLighting = true;
		SF.AmbientCubemap = false;
		SF.TemporalAA = false;
		SF.MotionBlur = false;
		SF.DynamicShadows = false;
		SF.Lighting = true;
		CaptureComponent->ShowFlags = SF;
	}

	CaptureComponent->PostProcessSettings.bOverride_AutoExposureMethod = true;
	CaptureComponent->PostProcessSettings.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	CaptureComponent->PostProcessSettings.bOverride_AutoExposureBias = true;
	CaptureComponent->PostProcessSettings.AutoExposureBias = 1.0f;
	CaptureComponent->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	CaptureComponent->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
	CaptureComponent->PostProcessSettings.bOverride_MotionBlurAmount = true;
	CaptureComponent->PostProcessSettings.MotionBlurAmount = 0.f;
	CaptureComponent->PostProcessSettings.bOverride_FilmGrainIntensity = true;
	CaptureComponent->PostProcessSettings.FilmGrainIntensity = 0.f;
}

void ABTZItemIconCaptureStudio::ConfigureRenderTarget(UTextureRenderTarget2D* RT)
{
	if (CaptureComponent)
	{
		CaptureComponent->TextureTarget = RT;
	}
}

void ABTZItemIconCaptureStudio::ClearVisual()
{
	auto DestroyModChildren = [](USceneComponent* Parent)
	{
		if (!Parent)
		{
			return;
		}
		TArray<USceneComponent*> Attached = Parent->GetAttachChildren();
		for (USceneComponent* Child : Attached)
		{
			if (!Child)
			{
				continue;
			}
			const FString Name = Child->GetName();
			if (Name.StartsWith(TEXT("WeaponMod_")) || Name.StartsWith(TEXT("ArmorMod_")))
			{
				Child->DestroyComponent();
			}
		}
	};

	DestroyModChildren(SkeletalMeshComponent);
	DestroyModChildren(StaticMeshComponent);
	ApplyMeshObject(nullptr);
}

void ABTZItemIconCaptureStudio::ApplyMeshObject(UObject* MeshObj)
{
	if (!SkeletalMeshComponent || !StaticMeshComponent)
	{
		return;
	}

	if (USkeletalMesh* Sk = Cast<USkeletalMesh>(MeshObj))
	{
		StaticMeshComponent->SetStaticMesh(nullptr);
		StaticMeshComponent->SetVisibility(false);
		StaticMeshComponent->SetHiddenInGame(true);

		SkeletalMeshComponent->SetSkeletalMesh(Sk);
		SkeletalMeshComponent->ClearAnimScriptInstance();
		SkeletalMeshComponent->SetAnimationMode(EAnimationMode::AnimationSingleNode, true);
		SkeletalMeshComponent->SetVisibility(true);
		SkeletalMeshComponent->SetHiddenInGame(false);
		SkeletalMeshComponent->SetRelativeRotation(FRotator::ZeroRotator);
		SkeletalMeshComponent->SetRelativeScale3D(FVector::OneVector);
		SkeletalMeshComponent->SetRelativeLocation(FVector::ZeroVector);
		SkeletalMeshComponent->RefreshBoneTransforms();
		SkeletalMeshComponent->UpdateBounds();
		SkeletalMeshComponent->MarkRenderStateDirty();
		CenterActiveMesh();
		return;
	}

	if (UStaticMesh* Sm = Cast<UStaticMesh>(MeshObj))
	{
		SkeletalMeshComponent->SetSkeletalMesh(nullptr);
		SkeletalMeshComponent->SetVisibility(false);
		SkeletalMeshComponent->SetHiddenInGame(true);

		StaticMeshComponent->SetStaticMesh(Sm);
		StaticMeshComponent->SetVisibility(true);
		StaticMeshComponent->SetHiddenInGame(false);
		StaticMeshComponent->SetRelativeRotation(FRotator::ZeroRotator);
		StaticMeshComponent->SetRelativeScale3D(FVector::OneVector);
		StaticMeshComponent->SetRelativeLocation(FVector::ZeroVector);
		StaticMeshComponent->UpdateBounds();
		StaticMeshComponent->MarkRenderStateDirty();
		CenterActiveMesh();
		return;
	}

	SkeletalMeshComponent->SetSkeletalMesh(nullptr);
	SkeletalMeshComponent->SetVisibility(false);
	SkeletalMeshComponent->SetHiddenInGame(true);
	StaticMeshComponent->SetStaticMesh(nullptr);
	StaticMeshComponent->SetVisibility(false);
	StaticMeshComponent->SetHiddenInGame(true);
}

void ABTZItemIconCaptureStudio::CenterActiveMesh()
{
	UPrimitiveComponent* ActiveMesh = GetActiveMeshComponent();
	if (!ActiveMesh)
	{
		return;
	}

	ActiveMesh->UpdateBounds();
	const FBoxSphereBounds WorldBounds = ActiveMesh->CalcBounds(ActiveMesh->GetComponentTransform());
	const FVector LocalCenter = ActiveMesh->GetComponentTransform().Inverse().TransformPosition(WorldBounds.Origin);
	const bool bCenterFinite = FMath::IsFinite(LocalCenter.X) && FMath::IsFinite(LocalCenter.Y) && FMath::IsFinite(LocalCenter.Z);
	const bool bCenterReasonable = LocalCenter.SizeSquared() < FMath::Square(10000.0f);
	if (bCenterFinite && bCenterReasonable)
	{
		ActiveMesh->SetRelativeLocation(-LocalCenter);
		ActiveMesh->UpdateBounds();
		ActiveMesh->MarkRenderStateDirty();
	}
}

void ABTZItemIconCaptureStudio::SetItemVisual(UInventoryItemData* Item)
{
	ClearVisual();
	if (!Item)
	{
		return;
	}

	UObject* MeshObj = nullptr;
	if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
	{
		MeshObj = Eq->EquippedMesh;
	}
	if (!MeshObj)
	{
		MeshObj = Item->WorldMesh;
	}
	ApplyMeshObject(MeshObj);

	if (MeshHolder)
	{
		MeshHolder->SetRelativeRotation(FRotator(-12.f, 35.f, 0.f));
	}

	USceneComponent* ParentMesh = GetActiveMeshComponent();
	if (ParentMesh)
	{
		if (UWeaponBaseItemData* Weapon = Cast<UWeaponBaseItemData>(Item))
		{
			if (Weapon->InstalledWeaponMods.Num() > 0)
			{
				UEquipmentComponent::AttachWeaponModsToMesh(this, ParentMesh, Weapon);
			}
		}
		else if (UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
		{
			if (Eq->bIsModdable && Eq->InstalledMods.Num() > 0 && Eq->ModSideGrids.Num() > 0)
			{
				// Для attach-by-surface трассам нужен Query у корпуса.
				if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(ParentMesh))
				{
					Prim->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
				}
				UEquipmentComponent::AttachArmorModsToMesh(this, ParentMesh, Eq);
			}
		}
	}

	FrameCameraToActiveMesh();
	RefreshShowOnlyList();
}

UPrimitiveComponent* ABTZItemIconCaptureStudio::GetActiveMeshComponent() const
{
	if (SkeletalMeshComponent && SkeletalMeshComponent->GetSkeletalMeshAsset() && SkeletalMeshComponent->IsVisible())
	{
		return SkeletalMeshComponent;
	}
	if (StaticMeshComponent && StaticMeshComponent->GetStaticMesh() && StaticMeshComponent->IsVisible())
	{
		return StaticMeshComponent;
	}
	return nullptr;
}

void ABTZItemIconCaptureStudio::FrameCameraToActiveMesh()
{
	if (!CaptureComponent)
	{
		return;
	}

	UPrimitiveComponent* ActiveMesh = GetActiveMeshComponent();
	if (!ActiveMesh)
	{
		return;
	}

	ActiveMesh->UpdateBounds();
	FBoxSphereBounds Bounds = ActiveMesh->CalcBounds(ActiveMesh->GetComponentTransform());
	for (USceneComponent* Child : ActiveMesh->GetAttachChildren())
	{
		if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(Child))
		{
			Prim->UpdateBounds();
			Bounds = Bounds + Prim->CalcBounds(Prim->GetComponentTransform());
		}
	}

	const float Radius = FMath::Max(8.f, Bounds.SphereRadius);
	const float FOVHalfRad = FMath::DegreesToRadians(CaptureComponent->FOVAngle * 0.5f);
	const float TanHalfFov = FMath::Max(0.001f, FMath::Tan(FOVHalfRad));
	const float Distance = FMath::Clamp((Radius / TanHalfFov) * 1.35f, 40.f, 1200.f);

	const FVector CamLoc = Bounds.Origin + FVector(Distance, Distance * 0.35f, Distance * 0.28f);
	CaptureComponent->SetWorldLocation(CamLoc);
	CaptureComponent->SetWorldRotation((Bounds.Origin - CamLoc).Rotation());
}

void ABTZItemIconCaptureStudio::RefreshShowOnlyList()
{
	if (!CaptureComponent)
	{
		return;
	}

	CaptureComponent->ShowOnlyComponents.Empty();
	CaptureComponent->ShowOnlyActors.Reset();
	CaptureComponent->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	CaptureComponent->ShowOnlyActors.Add(this);

	// Явно добавляем меш и дочерние моды — динамически созданные компоненты иногда не попадают в ShowOnlyActors.
	TArray<UPrimitiveComponent*> Prims;
	GetComponents<UPrimitiveComponent>(Prims);
	for (UPrimitiveComponent* Prim : Prims)
	{
		if (Prim && Prim->IsVisible() && !Prim->bHiddenInGame)
		{
			CaptureComponent->ShowOnlyComponents.AddUnique(Prim);
		}
	}
}

void ABTZItemIconCaptureStudio::CaptureOnce()
{
	if (!CaptureComponent || !CaptureComponent->TextureTarget)
	{
		return;
	}

	if (!CaptureComponent->IsRegistered())
	{
		CaptureComponent->RegisterComponent();
	}

	RefreshShowOnlyList();
	FrameCameraToActiveMesh();

	if (UTextureRenderTarget2D* RT = CaptureComponent->TextureTarget)
	{
		RT->UpdateResourceImmediate(true);
	}

	CaptureComponent->CaptureScene();
}

void ABTZItemIconCaptureStudio::CaptureDeferredFollowUp(UInventoryItemData* Item, UTextureRenderTarget2D* RT, int32 ExtraFrames)
{
	UWorld* World = GetWorld();
	if (!World || ExtraFrames <= 0 || !Item || !RT)
	{
		return;
	}

	TWeakObjectPtr<ABTZItemIconCaptureStudio> WeakThis(this);
	TWeakObjectPtr<UInventoryItemData> WeakItem(Item);
	TWeakObjectPtr<UTextureRenderTarget2D> WeakRT(RT);
	World->GetTimerManager().SetTimerForNextTick([WeakThis, WeakItem, WeakRT, ExtraFrames]()
	{
		ABTZItemIconCaptureStudio* Self = WeakThis.Get();
		UInventoryItemData* CapturedItem = WeakItem.Get();
		UTextureRenderTarget2D* CapturedRT = WeakRT.Get();
		if (!Self || !CapturedItem || !CapturedRT)
		{
			return;
		}
		Self->ConfigureRenderTarget(CapturedRT);
		Self->SetItemVisual(CapturedItem);
		Self->CaptureOnce();
		Self->CaptureDeferredFollowUp(CapturedItem, CapturedRT, ExtraFrames - 1);
	});
}
