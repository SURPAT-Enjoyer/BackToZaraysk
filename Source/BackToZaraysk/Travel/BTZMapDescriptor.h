#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "BTZMapDescriptor.generated.h"

class UBillboardComponent;
class USceneComponent;
class UTextRenderComponent;

UCLASS(Blueprintable)
class BACKTOZARAYSK_API ABTZMapDescriptor : public AActor
{
	GENERATED_BODY()

public:
	ABTZMapDescriptor();

	UFUNCTION(BlueprintPure, Category = "Travel")
	FName GetMapId() const { return MapId; }

	/** Package path of the selected map asset (empty if unset). */
	UFUNCTION(BlueprintPure, Category = "Travel")
	FString GetMapAssetPath() const;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Travel")
	TObjectPtr<USceneComponent> SceneRoot = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Travel")
	TObjectPtr<UBillboardComponent> EditorIcon = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Travel")
	TObjectPtr<UTextRenderComponent> Label = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel")
	FName MapId = NAME_None;

	/** This map's .umap — pick from Content Browser. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel", meta = (AllowedClasses = "/Script/Engine.World"))
	TSoftObjectPtr<UWorld> MapAsset;
};

namespace BTZMapDescriptorUtils
{
	BACKTOZARAYSK_API FName ResolveActiveMapId(const UWorld* World);
	BACKTOZARAYSK_API FString ResolveActiveMapAssetPath(const UWorld* World);
}
