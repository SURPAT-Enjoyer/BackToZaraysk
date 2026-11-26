#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadTypes.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BackToZaraysk/AI/Loadout/BTZBotRankTypes.h"
#include "BTZBotSquadSpawner.generated.h"

class ABTZBotCharacter;
class ABTZBotSquad;
class ABTZContinuumAnchor;
class UBTZBotSquadTemplate;
class UArrowComponent;
class UBillboardComponent;
class USceneComponent;
class USphereComponent;
class UTextRenderComponent;

UCLASS(Blueprintable)
class BACKTOZARAYSK_API ABTZBotSquadSpawner : public AActor
{
	GENERATED_BODY()

public:
	ABTZBotSquadSpawner();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditMove(bool bFinished) override;
#endif

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Squad|Spawn")
	EBTZSquadSpawnMode SpawnMode = EBTZSquadSpawnMode::RandomSize1To5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Squad|Spawn")
	TSubclassOf<ABTZBotCharacter> BotClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Squad|Spawn")
	EBTZFactionId FactionOverride = EBTZFactionId::Bandits;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Squad|Spawn")
	EBTZBotRank BotRank = EBTZBotRank::Regular;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Squad|Spawn")
	int32 SquadRandomSeed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Squad|Spawn", meta = (ClampMin = "1", ClampMax = "5"))
	int32 RandomMemberCountMin = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Squad|Spawn", meta = (ClampMin = "1", ClampMax = "5"))
	int32 RandomMemberCountMax = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Squad|Spawn")
	TObjectPtr<UBTZBotSquadTemplate> SquadTemplate;

	/** Ручной состав (>5 допустимо). Если не пуст — SpawnMode фактически ManualEntries. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Squad|Spawn")
	TArray<FBTZSquadManualSpawnEntry> ManualEntries;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Squad|Formation", meta = (ClampMin = "50"))
	float MemberSpacingCm = 180.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Squad|Formation")
	bool bApplyLoadoutOnSpawn = true;

	/** Явная привязка сквада к якорю Continuum (иначе — авто по радиусу при регистрации). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum")
	TObjectPtr<ABTZContinuumAnchor> ContinuumHomeAnchor;

	UFUNCTION(BlueprintCallable, Category = "Squad")
	void AuthoritySpawnSquad();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Squad|Editor")
	bool bShowEditorVisualization = true;

protected:
	UPROPERTY(Transient)
	TWeakObjectPtr<ABTZBotSquad> SpawnedSquad;

	UPROPERTY(VisibleAnywhere, Category = "Squad|Editor")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category = "Squad|Editor")
	TObjectPtr<UBillboardComponent> EditorIcon;

	UPROPERTY(VisibleAnywhere, Category = "Squad|Editor")
	TObjectPtr<UArrowComponent> SpawnFacingArrow;

	UPROPERTY(VisibleAnywhere, Category = "Squad|Editor")
	TObjectPtr<USphereComponent> FormationRadiusVisual;

	UPROPERTY(VisibleAnywhere, Category = "Squad|Editor")
	TObjectPtr<UTextRenderComponent> EditorLabel;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USphereComponent>> MemberPreviewMarkers;

	int32 ResolveMemberCount(FRandomStream& Rng) const;
	int32 GetEditorPreviewMemberCount() const;
	FVector GetEditorPreviewOffset(int32 MemberIndex, int32 TotalCount) const;
	void AssignRolesAfterSpawn(ABTZBotSquad* Squad, const TArray<ABTZBotCharacter*>& Bots, FRandomStream& Rng) const;
	FVector ComputeSpawnOffset(int32 MemberIndex, int32 TotalCount) const;
	void UpdateEditorVisualization();
	void ClearMemberPreviewMarkers();
	void RebuildMemberPreviewMarkers();
};
