#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "BTZTimeSettings.generated.h"

/** Project Settings → BackToZaraysk → Time */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "BTZ Time"))
class BACKTOZARAYSK_API UBTZTimeSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UBTZTimeSettings();

	static const UBTZTimeSettings* Get();

	/** Включает игровые сутки (часы на GameState). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Clock")
	bool bEnableWorldClock = true;

	/** Длина одного игрового дня в реальных секундах (при TimeScale=1). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Clock", meta = (ClampMin = "1"))
	float DayLengthSec = 7200.f;

	/** Час (0..24) при старте новой сессии / первой инициализации GameState. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Clock", meta = (ClampMin = "0", ClampMax = "24"))
	float DefaultStartHour = 8.f;

	/** Множитель скорости времени по умолчанию (1 = норма, 0 = стоп). Runtime можно менять на GameState. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Clock", meta = (ClampMin = "0"))
	float DefaultTimeScale = 1.f;

	/** Не тикать время, пока игра на паузе. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Clock")
	bool bPauseWhenGamePaused = true;

	/** Как часто authority пушит WorldTimeSeconds клиентам (сек). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Replication", meta = (ClampMin = "0.05"))
	float ReplicateIntervalSec = 0.25f;

	/** Карты, где часы не тикают (по подстроке имени, как outdoor atmosphere). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Maps")
	TArray<FString> ExcludedMapNameSubstrings;

	/** Границы фаз суток (час 0..24). Night: [0..Dawn) U [NightStart..24). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Phases", meta = (ClampMin = "0", ClampMax = "24"))
	float DawnStartHour = 5.5f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Phases", meta = (ClampMin = "0", ClampMax = "24"))
	float DayStartHour = 7.5f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Phases", meta = (ClampMin = "0", ClampMax = "24"))
	float DuskStartHour = 18.5f;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Phases", meta = (ClampMin = "0", ClampMax = "24"))
	float NightStartHour = 21.f;
};
