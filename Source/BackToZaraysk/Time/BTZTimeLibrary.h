#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BackToZaraysk/Time/BTZTimeTypes.h"
#include "BTZTimeLibrary.generated.h"

class ABTZGameState;

UCLASS()
class BACKTOZARAYSK_API UBTZTimeLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "BTZ|Time", meta = (WorldContext = "WorldContextObject"))
	static ABTZGameState* GetBTZGameState(const UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category = "BTZ|Time", meta = (WorldContext = "WorldContextObject"))
	static float GetDayLengthSec(const UObject* WorldContextObject);

	/** Час суток 0..24 (с клиентской интерполяцией между репликациями). */
	UFUNCTION(BlueprintPure, Category = "BTZ|Time", meta = (WorldContext = "WorldContextObject"))
	static float GetHourOfDay(const UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category = "BTZ|Time", meta = (WorldContext = "WorldContextObject"))
	static float GetDayFraction(const UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category = "BTZ|Time", meta = (WorldContext = "WorldContextObject"))
	static int32 GetDayIndex(const UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category = "BTZ|Time", meta = (WorldContext = "WorldContextObject"))
	static EBTZDayPhase GetDayPhase(const UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category = "BTZ|Time", meta = (WorldContext = "WorldContextObject"))
	static bool IsNight(const UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category = "BTZ|Time")
	static EBTZDayPhase ResolveDayPhase(float HourOfDay);

	/** Authority only. Runtime множитель скорости (0 = стоп). */
	UFUNCTION(BlueprintCallable, Category = "BTZ|Time", meta = (WorldContext = "WorldContextObject"))
	static void AuthoritySetTimeScale(const UObject* WorldContextObject, float NewScale);

	/** Authority only. Установить час суток, сохранив DayIndex. */
	UFUNCTION(BlueprintCallable, Category = "BTZ|Time", meta = (WorldContext = "WorldContextObject"))
	static void AuthoritySetHourOfDay(const UObject* WorldContextObject, float Hour);

	/** Authority only. Перемотать к часу (как SetHourOfDay). */
	UFUNCTION(BlueprintCallable, Category = "BTZ|Time", meta = (WorldContext = "WorldContextObject"))
	static void AuthoritySkipToHour(const UObject* WorldContextObject, float Hour);

	/**
	 * Authority only. Сдвинуть внутриигровое время вперёд на N игровых минут
	 * (24*60 минут = один игровой день относительно DayLengthSec).
	 */
	UFUNCTION(BlueprintCallable, Category = "BTZ|Time", meta = (WorldContext = "WorldContextObject"))
	static void AuthorityAdvanceByGameMinutes(const UObject* WorldContextObject, float GameMinutes);
};
