#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BTZItemIconCaptureStudio.generated.h"

class USceneCaptureComponent2D;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UDirectionalLightComponent;
class USkyLightComponent;
class UPointLightComponent;
class UTextureRenderTarget2D;
class UInventoryItemData;
class UWeaponBaseItemData;

/**
 * Hidden “photo studio” used by UBTZItemIconCaptureSubsystem to bake inventory icons from item meshes.
 */
UCLASS()
class BACKTOZARAYSK_API ABTZItemIconCaptureStudio : public AActor
{
	GENERATED_BODY()

public:
	ABTZItemIconCaptureStudio();

	void ConfigureRenderTarget(UTextureRenderTarget2D* RT);
	void SetItemVisual(UInventoryItemData* Item);
	void ClearVisual();
	void CaptureOnce();

	/**
	 * Повторные захваты на следующих тиках (первый кадр SceneCapture часто пустой).
	 * Каждый тик заново ставит Item на студию и пишет в тот же RT — критично при очереди иконок.
	 */
	void CaptureDeferredFollowUp(UInventoryItemData* Item, UTextureRenderTarget2D* RT, int32 ExtraFrames = 2);

protected:
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USceneComponent> MeshHolder = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USkeletalMeshComponent> SkeletalMeshComponent = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> StaticMeshComponent = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USceneCaptureComponent2D> CaptureComponent = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UDirectionalLightComponent> KeyLight = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UDirectionalLightComponent> FillLight = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USkyLightComponent> SkyLight = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UPointLightComponent> RimLight = nullptr;

	void ApplyMeshObject(UObject* MeshObj);
	void CenterActiveMesh();
	void FrameCameraToActiveMesh();
	UPrimitiveComponent* GetActiveMeshComponent() const;
	void RefreshShowOnlyList();
};
