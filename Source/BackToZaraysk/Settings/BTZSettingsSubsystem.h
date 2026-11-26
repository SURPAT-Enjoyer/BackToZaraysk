#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerInput.h"
#include "BackToZaraysk/Audio/BTZAudioTypes.h"
#include "BackToZaraysk/Settings/BTZGraphicsQualityTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BTZSettingsSubsystem.generated.h"

USTRUCT()
struct FBTZPendingScalabilitySettings
{
	GENERATED_BODY()

	int32 ViewDistance = 3;
	int32 AntiAliasing = 3;
	int32 Shadow = 3;
	int32 GlobalIllumination = 3;
	int32 Reflection = 3;
	int32 PostProcess = 3;
	int32 Texture = 3;
	int32 Effects = 3;
	int32 Foliage = 3;
	int32 Shading = 3;
};

USTRUCT()
struct FBTZPendingGraphicsSettings
{
	GENERATED_BODY()

	UPROPERTY()
	FIntPoint Resolution = FIntPoint(1920, 1080);

	UPROPERTY()
	TEnumAsByte<EWindowMode::Type> WindowMode = EWindowMode::WindowedFullscreen;

	UPROPERTY()
	bool bVSync = false;

	UPROPERTY()
	float FrameRateLimit = 0.f;

	int32 OverallQuality = 3;

	FBTZPendingScalabilitySettings Scalability;
};

UCLASS()
class BACKTOZARAYSK_API UBTZSettingsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	void ApplyOnStartup();
	void BeginEdit();
	void RevertPendingChanges();
	void ApplyAndSave();
	void ResetGraphicsToDefaults();
	void ResetInputToDefaults();
	void ResetAudioToDefaults();

	const FBTZPendingGraphicsSettings& GetPendingGraphics() const { return PendingGraphics; }
	const FBTZAudioVolumeSettings& GetPendingAudio() const { return PendingAudio; }
	const TArray<FInputActionKeyMapping>& GetPendingActionMappings() const { return PendingActionMappings; }
	const TArray<FInputAxisKeyMapping>& GetPendingAxisMappings() const { return PendingAxisMappings; }

	TArray<FString> GetSupportedResolutionStrings() const;
	int32 GetResolutionIndex(const FIntPoint& Resolution) const;
	void SetPendingResolutionByIndex(int32 Index);
	void SetPendingResolution(FIntPoint Resolution);
	void SetPendingWindowMode(EWindowMode::Type Mode);
	void SetPendingVSync(bool bEnabled);
	void SetPendingFrameRateLimit(float Limit);
	void SetPendingOverallQuality(int32 Level);
	int32 GetPendingQualityLevel(EBTZGraphicsQualityGroup Group) const;
	void SetPendingQualityLevel(EBTZGraphicsQualityGroup Group, int32 Level);
	void SetAllPendingQualityLevels(int32 Level);

	float GetPendingAudioVolume(EBTZAudioBus Bus) const;
	void SetPendingAudioVolume(EBTZAudioBus Bus, float Volume01);

	bool SetPendingPrimaryActionMapping(FName ActionName, const FInputActionKeyMapping& NewMapping);
	bool SetPendingPrimaryAxisMapping(FName AxisName, float PreferredScale, const FInputAxisKeyMapping& NewMapping);
	void ResetPendingActionToDefault(FName ActionName);
	void ResetPendingAxisToDefault(FName AxisName, float PreferredScale);

	FString GetPrimaryActionMappingLabel(FName ActionName) const;
	FString GetPrimaryAxisMappingLabel(FName AxisName, float PreferredScale) const;
	TArray<FString> FindActionMappingConflicts(const FInputActionKeyMapping& Candidate) const;
	TArray<FString> GetRowConflictLabels(FName Name, bool bIsAxis, float AxisScale) const;
	bool HasPendingInputConflicts() const;
	int32 GetPendingInputConflictCount() const;

private:
	void RefreshPendingFromApplied();
	void ApplyGraphicsPending();
	void ApplyInputPending();
	void ApplyAudioPending();
	void LoadAudioFromConfig();
	void SaveAudioToConfig() const;
	void CaptureDefaultInputIfNeeded();

	UPROPERTY()
	FBTZPendingGraphicsSettings PendingGraphics;

	UPROPERTY()
	FBTZPendingGraphicsSettings AppliedGraphics;

	FBTZAudioVolumeSettings PendingAudio;
	FBTZAudioVolumeSettings AppliedAudio;

	TArray<FInputActionKeyMapping> PendingActionMappings;
	TArray<FInputAxisKeyMapping> PendingAxisMappings;
	TArray<FInputActionKeyMapping> DefaultActionMappings;
	TArray<FInputAxisKeyMapping> DefaultAxisMappings;

	TArray<FIntPoint> SupportedResolutions;
	bool bDefaultsCaptured = false;
};
