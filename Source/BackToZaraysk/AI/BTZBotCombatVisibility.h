#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BTZBotCombatVisibility.generated.h"

/** Серверные проверки LOS для ботов: «видит ли противник бота», укрытия, ближний бой. */
UCLASS()
class BACKTOZARAYSK_API UBTZBotCombatVisibility : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	static constexpr float DefaultCombatEyeHeightCm = 60.f;

	UFUNCTION(BlueprintPure, Category = "BTZ|AI|Visibility")
	static FVector GetCombatEyeLocation(const AActor* Actor, float EyeHeightCm = 60.f);

	/** Геометрическая видимость (без учёта угла обзора). */
	UFUNCTION(BlueprintPure, Category = "BTZ|AI|Visibility")
	static bool HasClearVisibilityTrace(
		const UObject* WorldContextObject,
		const FVector& From,
		const FVector& To,
		const AActor* IgnoreA,
		const AActor* IgnoreB);

	/** Бот видит цель (360°, только трассировка). */
	UFUNCTION(BlueprintPure, Category = "BTZ|AI|Visibility")
	static bool BotHasLineOfSightToTarget(
		const AActor* Bot,
		const AActor* Target,
		float EyeHeightCm = 60.f);

	/** Observer видит Subject: трассировка + конус по forward Observer (периферия в градусах). */
	UFUNCTION(BlueprintPure, Category = "BTZ|AI|Visibility")
	static bool ObserverSeesSubject(
		const AActor* Observer,
		const AActor* Subject,
		float PeripheralHalfAngleDegrees,
		float EyeHeightCm = 60.f,
		bool bRequireFacingCone = true);

	/** Противник (Threat) видит бота — трассировка + конус взгляда Threat. */
	UFUNCTION(BlueprintPure, Category = "BTZ|AI|Visibility")
	static bool ThreatSeesBot(
		const AActor* Bot,
		const AActor* Threat,
		float ThreatPeripheralHalfAngleDegrees = 70.f,
		float EyeHeightCm = 60.f);

	/** Threat видит точку в мире (для укрытий, без конуса). */
	UFUNCTION(BlueprintPure, Category = "BTZ|AI|Visibility")
	static bool ThreatHasLineOfSightToLocation(
		const AActor* Threat,
		const FVector& WorldLocation,
		const AActor* BotToIgnore,
		float EyeHeightCm = 60.f);

	/** Threat имеет прямую геометрическую видимость хотя бы к одной точке капсулы бота в указанной позиции. */
	UFUNCTION(BlueprintPure, Category = "BTZ|AI|Visibility")
	static bool ThreatHasLineOfSightToBodyAtLocation(
		const AActor* Threat,
		const AActor* Bot,
		const FVector& BotWorldLocation,
		float EyeHeightCm = 60.f);

	/** Позиция лежит на линии огня Threat -> BotWorldLocation с заданной шириной коридора. */
	UFUNCTION(BlueprintPure, Category = "BTZ|AI|Visibility")
	static bool IsLocationOnThreatFireLine(
		const AActor* Threat,
		const AActor* Bot,
		const FVector& BotWorldLocation,
		float FireLineWidthCm = 90.f,
		float EyeHeightCm = 60.f);

	/** Укрытие: нет визуального контакта Threat с телом бота и позиция не лежит на линии огня. */
	UFUNCTION(BlueprintPure, Category = "BTZ|AI|Visibility")
	static bool IsCoverLocationFromThreat(
		const AActor* Bot,
		const AActor* Threat,
		const FVector& BotWorldLocation,
		float FireLineWidthCm = 90.f,
		float EyeHeightCm = 60.f);

	UFUNCTION(BlueprintPure, Category = "BTZ|AI|Visibility")
	static bool IsWithinCloseEngagementRange(
		const AActor* A,
		const AActor* B,
		float MinDistanceCm = 300.f,
		float MaxDistanceCm = 500.f);

	/**
	 * Бот может стрелять по цели:
	 * - всегда: бот видит цель (360° trace);
	 * - в ближней зоне [CloseMin..CloseMax]: дополнительно противник должен видеть бота (взаимный контакт).
	 */
	UFUNCTION(BlueprintPure, Category = "BTZ|AI|Visibility")
	static bool CanBotFireAtCombatTarget(
		const AActor* Bot,
		const AActor* Target,
		float MaxFireDistanceCm,
		float CloseEngageMinDistanceCm = 300.f,
		float CloseEngageMaxDistanceCm = 500.f,
		float ThreatPeripheralHalfAngleDegrees = 70.f);

	/** Угроза для mind/job: враждебен и (противник видит бота ИЛИ бот видит цель 360°). */
	UFUNCTION(BlueprintPure, Category = "BTZ|AI|Visibility")
	static bool IsVisibleCombatThreat(
		const AActor* Bot,
		const AActor* Threat,
		float ThreatPeripheralHalfAngleDegrees = 70.f);
};
