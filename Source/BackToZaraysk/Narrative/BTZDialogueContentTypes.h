#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"
#include "BTZDialogueContentTypes.generated.h"

class UAnimMontage;
class UBTZDialogueAsset;
class USoundBase;

/** Строка таблицы VO: ключ = LineId (имя строки). */
USTRUCT(BlueprintType)
struct FBTZDialogueVORow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	TSoftObjectPtr<USoundBase> Voice;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue", meta = (ClampMin = "0"))
	float DurationSec = 0.f;
};

/** Строка таблицы жестов: ключ = GestureTag (имя строки). */
USTRUCT(BlueprintType)
struct FBTZDialogueGestureRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	TSoftObjectPtr<UAnimMontage> Montage;
};

/** Привязка диалога к NPC с условиями и приоритетом (квестовая ветка > флейвор). */
USTRUCT(BlueprintType)
struct FBTZDialogueBinding
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	TObjectPtr<UBTZDialogueAsset> DialogueAsset = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	int32 Priority = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	TArray<FBTZNarrativeCondition> StartConditions;

	/** Короткий bark вместо полной сцены (используется только как fallback). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
	bool bIsBark = false;
};
