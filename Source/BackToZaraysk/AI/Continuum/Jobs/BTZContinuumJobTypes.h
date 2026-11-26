#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/AI/Loadout/BTZBotRankTypes.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadTypes.h"
#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BTZContinuumJobTypes.generated.h"

/** Тип работы Continuum Job Point (smart-terrain work slot). */
UENUM(BlueprintType)
enum class EBTZContinuumJobWorkType : uint8
{
	Idle UMETA(DisplayName = "Idle"),
	Patrol UMETA(DisplayName = "Patrol"),
	Rest UMETA(DisplayName = "Rest"),
	Loot UMETA(DisplayName = "Loot"),
	Trade UMETA(DisplayName = "Trade"),
	Guard UMETA(DisplayName = "Guard"),
};

/** Режим обхода path-цепочки. */
UENUM(BlueprintType)
enum class EBTZContinuumJobPathTraversal : uint8
{
	Loop UMETA(DisplayName = "Loop"),
	PingPong UMETA(DisplayName = "PingPong"),
	Once UMETA(DisplayName = "Once"),
};

/** Слот собственного суточного расписания Job Point (часы 0–24). */
USTRUCT(BlueprintType)
struct FBTZContinuumJobScheduleSlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Schedule", meta = (ClampMin = "0", ClampMax = "24"))
	float StartHour = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Schedule", meta = (ClampMin = "0", ClampMax = "24"))
	float EndHour = 24.f;
};

/** Фильтры допуска к работе (в дополнение к фильтрам якоря). */
USTRUCT(BlueprintType)
struct FBTZContinuumJobOccupantFilter
{
	GENERATED_BODY()

	/** Neutral = любая фракция. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Filter")
	EBTZFactionId FactionFilter = EBTZFactionId::Neutral;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Filter")
	bool bExclusiveFaction = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Filter")
	bool AvailableForHumans = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Filter")
	bool AvailableForAnimals = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Filter")
	bool AvailableForMonsters = true;

	/** Если пусто — любой ранг. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Filter")
	TArray<EBTZBotRank> AllowedRanks;

	/** Если пусто — любая роль сквада / solo. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Continuum|Job|Filter")
	TArray<EBTZBotSquadRole> AllowedSquadRoles;
};

namespace BTZContinuumJobSchedule
{
	inline bool IsHourInsideSlot(const float Hour, const float StartHour, const float EndHour)
	{
		const float H = FMath::Fmod(FMath::Max(0.f, Hour), 24.f);
		const float S = FMath::Clamp(StartHour, 0.f, 24.f);
		const float E = FMath::Clamp(EndHour, 0.f, 24.f);
		if (FMath::IsNearlyEqual(S, E))
		{
			return true;
		}
		if (S < E)
		{
			return H >= S && H < E;
		}
		return H >= S || H < E;
	}
}
