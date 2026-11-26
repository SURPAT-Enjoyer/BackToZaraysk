#include "WeaponModPreviewActor.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "Components/LineBatchComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Kismet/KismetMathLibrary.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/SkeletalMeshComponent.h"

namespace
{
	static constexpr float MarkerSphereUniformScale = 0.045f / 2.5f;
	static constexpr float BaseHitRadius = 5.5f / 2.5f;
	static constexpr float HoverScaleMul = 1.22f;
	static constexpr float SocketLabelDistFromSocket = 22.f;
	static constexpr float SocketLabelWorldSize = 2.f;
	static constexpr float SocketLinkLineThickness = 0.35f;

	/** Материалы с отключённым depth test (просвечивают через непрозрачную геометрию). Порядок: спец. X-Ray VR, debug, виджетный pass-through. */
	static UMaterialInterface* LoadSocketMarkerParentMaterial()
	{
		static const TCHAR* const CandidatePaths[] = {
			TEXT("/Game/BackToZaraysk/Materials/M_WeaponSocketXRay.M_WeaponSocketXRay"),
			TEXT("/Engine/VREditor/TransformGizmo/Xray.Xray"),
			TEXT("/Engine/EngineDebugMaterials/DebugMeshMaterialFakeLight.DebugMeshMaterialFakeLight"),
			TEXT("/Engine/EngineDebugMaterials/DebugMeshMaterial.DebugMeshMaterial"),
			TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Translucent.Widget3DPassThrough_Translucent"),
		};
		for (const TCHAR* Path : CandidatePaths)
		{
			if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, Path))
			{
				return M;
			}
		}
		return LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}

	static UObject* ResolveWpnModWorldMesh(UInventoryItemData* ModItemData)
	{
		if (!ModItemData)
		{
			return nullptr;
		}
		UObject* M = ModItemData->WorldMesh;
		if (M && M->IsValidLowLevel())
		{
			return M;
		}
		if (const UInventoryItemData* CDO = GetDefault<UInventoryItemData>(ModItemData->GetClass()))
		{
			if (CDO->WorldMesh && CDO->WorldMesh->IsValidLowLevel())
			{
				return CDO->WorldMesh;
			}
		}
		return nullptr;
	}

	static void FreezeSkeletalMeshPreviewPose(USkeletalMeshComponent* SkComp)
	{
		if (!SkComp)
		{
			return;
		}
		SkComp->ClearAnimScriptInstance();
		SkComp->SetAnimationMode(EAnimationMode::AnimationSingleNode, true);
		SkComp->RefreshBoneTransforms();
	}

	static void ApplySocketMarkerVisual(UStaticMeshComponent* Sphere, UMaterialInstanceDynamic* MID, const FLinearColor& BaseColor, bool bHovered)
	{
		if (!Sphere)
		{
			return;
		}
		const FLinearColor C = bHovered ? FLinearColor(1.f, 1.f, 1.f, 1.f) : BaseColor;
		if (MID)
		{
			// Разные родительские материалы используют разные имена параметров — задаём несколько типовых.
			MID->SetVectorParameterValue(TEXT("BaseColor"), C);
			MID->SetVectorParameterValue(TEXT("Color"), C);
			MID->SetVectorParameterValue(TEXT("EmissiveColor"), C);
			MID->SetVectorParameterValue(TEXT("TintColorAndOpacity"), FLinearColor(C.R, C.G, C.B, 1.f));
			MID->SetScalarParameterValue(TEXT("Opacity"), 1.f);
		}
	}
}

AWeaponModPreviewActor::AWeaponModPreviewActor()
{
	SocketLinkLineBatch = CreateDefaultSubobject<ULineBatchComponent>(TEXT("SocketLinkLineBatch"));
	if (SocketLinkLineBatch)
	{
		SocketLinkLineBatch->SetupAttachment(RootComponent);
		SocketLinkLineBatch->SetHiddenInGame(false);
	}
}

void AWeaponModPreviewActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UpdateSocketMarkerVisuals();
}

void AWeaponModPreviewActor::UpdateSocketMarkerVisuals()
{
	if (!SocketLinkLineBatch)
	{
		return;
	}
	SocketLinkLineBatch->Flush();
	if (SocketMarkers.Num() == 0)
	{
		return;
	}
	USceneCaptureComponent2D* Cap = CaptureComponent.Get();
	if (!Cap)
	{
		return;
	}
	const FVector CamLoc = Cap->GetComponentLocation();
	const FVector CamUp = Cap->GetUpVector();

	TArray<FBatchedLine> Lines;
	Lines.Reserve(SocketMarkers.Num());

	for (int32 i = 0; i < SocketMarkers.Num(); ++i)
	{
		FWeaponSocketMarkerEntry& E = SocketMarkers[i];
		if (!E.Sphere || !E.Label)
		{
			continue;
		}
		const FVector SocketWorld = E.Sphere->GetComponentLocation();
		FVector ToCam = CamLoc - SocketWorld;
		const float Dist = ToCam.Size();
		if (Dist < KINDA_SMALL_NUMBER)
		{
			continue;
		}
		ToCam /= Dist;
		const FVector LabelPos = SocketWorld + ToCam * SocketLabelDistFromSocket + CamUp * 4.f;
		E.Label->SetWorldLocation(LabelPos);
		const FRotator FaceCam = UKismetMathLibrary::FindLookAtRotation(LabelPos, CamLoc);
		E.Label->SetWorldRotation(FaceCam);

		const bool bDragTarget = DragFeedbackMod.IsValid() && DragFeedbackSocketIndex == i;
		const bool bHoverOnly = !bDragTarget && HoveredSocketIndex == i;
		FLinearColor LineColor = FLinearColor::White;
		if (bDragTarget && DragFeedbackWeapon.IsValid() && DragFeedbackMod.IsValid())
		{
			const bool bOk = DragFeedbackWeapon->CanInstallWeaponMod(E.SocketName, DragFeedbackMod.Get());
			LineColor = bOk ? FLinearColor(0.15f, 1.f, 0.2f, 1.f) : FLinearColor(1.f, 0.2f, 0.15f, 1.f);
			E.Label->SetTextRenderColor(bOk ? FColor(0, 220, 60) : FColor(220, 40, 40));
			if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(E.Sphere->GetMaterial(0)))
			{
				ApplySocketMarkerVisual(E.Sphere, MID, LineColor, false);
			}
		}
		else
		{
			E.Label->SetTextRenderColor(FColor::White);
			const FLinearColor SphereCol = bHoverOnly ? FLinearColor::White : FLinearColor(0.95f, 0.95f, 0.95f, 1.f);
			if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(E.Sphere->GetMaterial(0)))
			{
				ApplySocketMarkerVisual(E.Sphere, MID, SphereCol, bHoverOnly);
			}
		}

		FBatchedLine& L = Lines.AddDefaulted_GetRef();
		L.Start = LabelPos;
		L.End = SocketWorld;
		L.Color = LineColor;
		L.Thickness = SocketLinkLineThickness;
		L.DepthPriority = SDPG_Foreground;
	}
	if (Lines.Num() > 0)
	{
		SocketLinkLineBatch->DrawLines(Lines);
	}
}

bool AWeaponModPreviewActor::RayIntersectSphere(
	FVector RayOrigin,
	FVector RayDir,
	FVector Center,
	float Radius,
	float& OutT)
{
	RayDir = RayDir.GetSafeNormal();
	if (RayDir.IsNearlyZero())
	{
		return false;
	}
	const FVector OC = RayOrigin - Center;
	const float b = FVector::DotProduct(OC, RayDir);
	const float c = FVector::DotProduct(OC, OC) - Radius * Radius;
	const float Disc = b * b - c;
	if (Disc < 0.f)
	{
		return false;
	}
	const float SqrtD = FMath::Sqrt(Disc);
	float T0 = -b - SqrtD;
	float T1 = -b + SqrtD;
	float T = (T0 >= 0.f) ? T0 : T1;
	if (T < 0.f)
	{
		return false;
	}
	OutT = T;
	return true;
}

void AWeaponModPreviewActor::ClearSocketMarkers()
{
	for (FWeaponSocketMarkerEntry& E : SocketMarkers)
	{
		if (E.Sphere)
		{
			E.Sphere->DestroyComponent();
			E.Sphere = nullptr;
		}
		if (E.Label)
		{
			E.Label->DestroyComponent();
			E.Label = nullptr;
		}
	}
	SocketMarkers.Empty();
	HoveredSocketIndex = INDEX_NONE;
	ClearWeaponSocketDragFeedback();
	if (SocketLinkLineBatch)
	{
		SocketLinkLineBatch->Flush();
	}
}

void AWeaponModPreviewActor::SetWeaponSocketDragFeedback(
	UWeaponBaseItemData* WeaponItem,
	UWpnModBaseItemData* DraggedMod,
	int32 SocketMarkerIndex)
{
	DragFeedbackWeapon = WeaponItem;
	DragFeedbackMod = DraggedMod;
	DragFeedbackSocketIndex = SocketMarkerIndex;
}

void AWeaponModPreviewActor::ClearWeaponSocketDragFeedback()
{
	DragFeedbackWeapon = nullptr;
	DragFeedbackMod = nullptr;
	DragFeedbackSocketIndex = INDEX_NONE;
}

void AWeaponModPreviewActor::SetModSocketsHiddenFromWeaponModWindow(const TArray<FName>& HiddenSocketNames)
{
	ModSocketsHiddenFromModWindow = HiddenSocketNames;
}

void AWeaponModPreviewActor::SetInstalledWeaponMods(UWeaponBaseItemData* WeaponItemData)
{
	USceneComponent* ParentMesh = nullptr;
	if (SkeletalMeshComponent && SkeletalMeshComponent->GetSkeletalMeshAsset() && SkeletalMeshComponent->IsVisible())
	{
		ParentMesh = SkeletalMeshComponent;
	}
	else if (StaticMeshComponent && StaticMeshComponent->GetStaticMesh() && StaticMeshComponent->IsVisible())
	{
		ParentMesh = StaticMeshComponent;
	}
	if (!ParentMesh)
	{
		return;
	}
	TArray<USceneComponent*> ToRemove;
	for (USceneComponent* Child : ParentMesh->GetAttachChildren())
	{
		if (Child && Child->GetName().StartsWith(TEXT("PreviewWeaponMod_")))
		{
			ToRemove.Add(Child);
		}
	}
	for (USceneComponent* C : ToRemove)
	{
		C->DestroyComponent();
	}
	if (!WeaponItemData)
	{
		return;
	}
	for (int32 i = 0; i < WeaponItemData->InstalledWeaponMods.Num(); ++i)
	{
		const FInstalledWeaponMod& Iw = WeaponItemData->InstalledWeaponMods[i];
		if (!Iw.ModItemData || Iw.SocketName.IsNone())
		{
			continue;
		}
		const UWpnModBaseItemData* WM = Cast<UWpnModBaseItemData>(Iw.ModItemData);
		UObject* ModMeshObj = ResolveWpnModWorldMesh(Iw.ModItemData);
		if (!ModMeshObj || !ModMeshObj->IsValidLowLevel())
		{
			continue;
		}
		USceneComponent* ModComp = nullptr;
		if (USkeletalMesh* Sk = Cast<USkeletalMesh>(ModMeshObj))
		{
			if (USkeletalMeshComponent* SkComp =
					NewObject<USkeletalMeshComponent>(this, FName(*FString::Printf(TEXT("PreviewWeaponMod_%d"), i))))
			{
				SkComp->SetSkeletalMesh(Sk);
				FreezeSkeletalMeshPreviewPose(SkComp);
				ModComp = SkComp;
			}
		}
		else if (UStaticMesh* St = Cast<UStaticMesh>(ModMeshObj))
		{
			if (UStaticMeshComponent* StComp =
					NewObject<UStaticMeshComponent>(this, FName(*FString::Printf(TEXT("PreviewWeaponMod_%d"), i))))
			{
				StComp->SetStaticMesh(St);
				ModComp = StComp;
			}
		}
		if (!ModComp)
		{
			continue;
		}
		ModComp->RegisterComponent();
		const FVector Off = WM ? WM->ModSocketVisualOffset : FVector::ZeroVector;
		ModComp->AttachToComponent(ParentMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Iw.SocketName);
		ModComp->SetRelativeLocation(Off);
		if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(ModComp))
		{
			Prim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
}

void AWeaponModPreviewActor::AddMarkerForSocketName(USceneComponent* AttachParent, FName SocketName)
{
	if (!AttachParent || SocketName.IsNone())
	{
		return;
	}

	UStaticMesh* SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (!SphereMesh)
	{
		return;
	}

	FWeaponSocketMarkerEntry Entry;
	Entry.SocketName = SocketName;

	UStaticMeshComponent* Sphere = NewObject<UStaticMeshComponent>(this);
	Sphere->SetStaticMesh(SphereMesh);
	Sphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	Sphere->SetGenerateOverlapEvents(false);
	Sphere->SetCastShadow(false);
	Sphere->SetRelativeScale3D(FVector(MarkerSphereUniformScale));
	Sphere->SetDepthPriorityGroup(SDPG_Foreground);
	Sphere->SetTranslucentSortPriority(10024);
	// Прозрачный проход + (у выбранных родителей) отключённый depth test — иначе маркер закрывается мешом оружия.

	UMaterialInterface* ParentMat = LoadSocketMarkerParentMaterial();
	if (ParentMat)
	{
		if (UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(ParentMat, Sphere))
		{
			ApplySocketMarkerVisual(Sphere, MID, FLinearColor(0.95f, 0.95f, 0.95f, 1.f), false);
			Sphere->SetMaterial(0, MID);
		}
		else
		{
			Sphere->SetMaterial(0, ParentMat);
		}
	}

	Sphere->SetupAttachment(AttachParent, SocketName);
	Sphere->RegisterComponent();
	AddInstanceComponent(Sphere);
	Entry.Sphere = Sphere;

	UTextRenderComponent* Txt = NewObject<UTextRenderComponent>(this);
	Txt->SetText(FText::FromName(SocketName));
	Txt->SetHorizontalAlignment(EHTA_Center);
	Txt->SetVerticalAlignment(EVRTA_TextCenter);
	Txt->SetWorldSize(SocketLabelWorldSize);
	Txt->SetTextRenderColor(FColor::White);
	Txt->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (USceneComponent* R = GetRootComponent())
	{
		Txt->AttachToComponent(R, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	}
	Txt->SetDepthPriorityGroup(SDPG_Foreground);
	Txt->RegisterComponent();
	AddInstanceComponent(Txt);
	Entry.Label = Txt;

	Sphere->UpdateBounds();
	const float R = Sphere->Bounds.SphereRadius;
	Entry.HitRadius = FMath::Max(BaseHitRadius, R * 0.85f);

	SocketMarkers.Add(Entry);
}

void AWeaponModPreviewActor::RebuildSocketMarkers()
{
	ClearSocketMarkers();

	USceneComponent* ParentMesh = nullptr;
	if (SkeletalMeshComponent && SkeletalMeshComponent->GetSkeletalMeshAsset() && SkeletalMeshComponent->IsVisible())
	{
		ParentMesh = SkeletalMeshComponent;
	}
	else if (StaticMeshComponent && StaticMeshComponent->GetStaticMesh() && StaticMeshComponent->IsVisible())
	{
		ParentMesh = StaticMeshComponent;
	}
	if (!ParentMesh)
	{
		return;
	}

	if (SkeletalMeshComponent && SkeletalMeshComponent->GetSkeletalMeshAsset() && SkeletalMeshComponent->IsVisible())
	{
		if (USkeletalMesh* Sk = SkeletalMeshComponent->GetSkeletalMeshAsset())
		{
			for (USkeletalMeshSocket* Soc : Sk->GetActiveSocketList())
			{
				if (!Soc)
				{
					continue;
				}
				if (ModSocketsHiddenFromModWindow.Contains(Soc->SocketName))
				{
					continue;
				}
				AddMarkerForSocketName(ParentMesh, Soc->SocketName);
			}
		}
	}
	else if (UStaticMesh* St = StaticMeshComponent->GetStaticMesh())
	{
		for (UStaticMeshSocket* Soc : St->Sockets)
		{
			if (!Soc)
			{
				continue;
			}
			if (ModSocketsHiddenFromModWindow.Contains(Soc->SocketName))
			{
				continue;
			}
			AddMarkerForSocketName(ParentMesh, Soc->SocketName);
		}
	}
	UpdateSocketMarkerVisuals();
}

void AWeaponModPreviewActor::SetHoveredSocketIndex(int32 Index)
{
	if (HoveredSocketIndex == Index)
	{
		return;
	}
	auto ApplyScale = [&](int32 I, float Mul)
	{
		if (!SocketMarkers.IsValidIndex(I) || !SocketMarkers[I].Sphere)
		{
			return;
		}
		const float S = MarkerSphereUniformScale * Mul;
		SocketMarkers[I].Sphere->SetRelativeScale3D(FVector(S));
	};
	if (SocketMarkers.IsValidIndex(HoveredSocketIndex))
	{
		ApplyScale(HoveredSocketIndex, 1.f);
	}
	HoveredSocketIndex = Index;
	if (SocketMarkers.IsValidIndex(HoveredSocketIndex))
	{
		ApplyScale(HoveredSocketIndex, HoverScaleMul);
	}
}

FName AWeaponModPreviewActor::GetSocketNameByIndex(int32 Index) const
{
	if (SocketMarkers.IsValidIndex(Index))
	{
		return SocketMarkers[Index].SocketName;
	}
	return NAME_None;
}

bool AWeaponModPreviewActor::HitTestSocketFromWidgetPosition(
	FVector2D LocalPosInWidget,
	FVector2D WidgetSize,
	int32& OutSocketIndex) const
{
	OutSocketIndex = INDEX_NONE;
	USceneCaptureComponent2D* Cap = CaptureComponent.Get();
	if (!Cap || WidgetSize.X < 1.f || WidgetSize.Y < 1.f || SocketMarkers.Num() == 0)
	{
		return false;
	}

	const float nx = (LocalPosInWidget.X / WidgetSize.X) * 2.f - 1.f;
	const float ny = 1.f - (LocalPosInWidget.Y / WidgetSize.Y) * 2.f;
	const float FOVRad = FMath::DegreesToRadians(Cap->FOVAngle * 0.5f);
	const float tanVert = FMath::Tan(FOVRad);
	const float aspect = WidgetSize.X / WidgetSize.Y;
	const float tanHoriz = tanVert * aspect;

	const FVector WorldRayOrigin = Cap->GetComponentLocation();
	const FVector WorldRayDir = (
		Cap->GetForwardVector()
		+ (nx * tanHoriz) * Cap->GetRightVector()
		+ (ny * tanVert) * Cap->GetUpVector())
		.GetSafeNormal();

	float BestT = 1e30f;
	int32 BestIdx = INDEX_NONE;
	for (int32 i = 0; i < SocketMarkers.Num(); ++i)
	{
		const FWeaponSocketMarkerEntry& E = SocketMarkers[i];
		if (!E.Sphere)
		{
			continue;
		}
		const FVector Cen = E.Sphere->GetComponentLocation();
		float T = 0.f;
		if (RayIntersectSphere(WorldRayOrigin, WorldRayDir, Cen, E.HitRadius, T) && T < BestT)
		{
			BestT = T;
			BestIdx = i;
		}
	}
	if (BestIdx == INDEX_NONE)
	{
		return false;
	}
	OutSocketIndex = BestIdx;
	return true;
}
