#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BTZTravelSpawnZone.generated.h"

class UArrowComponent;
class UBillboardComponent;
class UBoxComponent;
class USceneComponent;

UCLASS(Blueprintable)
class BACKTOZARAYSK_API ABTZTravelSpawnZone : public AActor
{
	GENERATED_BODY()

public:
	ABTZTravelSpawnZone();

	UFUNCTION(BlueprintPure, Category = "Travel")
	int32 GetTravelSpawnZoneId() const { return TravelSpawnZoneId; }

	UFUNCTION(BlueprintPure, Category = "Travel")
	float GetSpawnRadiusCm() const { return SpawnRadiusCm; }

	UFUNCTION(BlueprintPure, Category = "Travel")
	FTransform GetSpawnTransform() const;

	/** Exact id match, or nullptr. */
	static ABTZTravelSpawnZone* FindById(const UWorld* World, int32 TravelSpawnZoneId);

	/** First placed TravelSpawnZone on the map (editor order not guaranteed). */
	static ABTZTravelSpawnZone* FindAny(const UWorld* World);

	/** Prefer zone by id; if missing/invalid id, fall back to any zone on the map. */
	static ABTZTravelSpawnZone* ResolveZone(const UWorld* World, int32 PreferredTravelSpawnZoneId);

	/**
	 * Prefer zone by id; if missing/invalid id, fall back to any zone on the map.
	 * Used for inter-map travel so PlayerStart never wins when a TravelSpawnZone exists.
	 */
	static bool TryResolveSpawnTransform(const UWorld* World, int32 PreferredTravelSpawnZoneId, FTransform& OutTransform);

protected:
	UPROPERTY(VisibleAnywhere, Category = "Travel")
	TObjectPtr<USceneComponent> SceneRoot = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Travel")
	TObjectPtr<UBoxComponent> PreviewBounds = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Travel")
	TObjectPtr<UArrowComponent> FacingArrow = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Travel")
	TObjectPtr<UBillboardComponent> EditorIcon = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel")
	int32 TravelSpawnZoneId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel", meta = (ClampMin = "50.0"))
	float SpawnRadiusCm = 120.f;
};
