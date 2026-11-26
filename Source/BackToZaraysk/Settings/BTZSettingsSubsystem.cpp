#include "BackToZaraysk/Settings/BTZSettingsSubsystem.h"

#include "BackToZaraysk/Audio/BTZAudioSubsystem.h"
#include "BackToZaraysk/Settings/BTZInputBindingCatalog.h"
#include "BackToZaraysk/Settings/BTZGraphicsQualityTypes.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/InputSettings.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* AudioConfigSection = TEXT("BTZAudio");

	float ReadAudioVolume(const TCHAR* Key, const float DefaultValue)
	{
		float Value = DefaultValue;
		if (GConfig)
		{
			GConfig->GetFloat(AudioConfigSection, Key, Value, GGameUserSettingsIni);
		}
		return FMath::Clamp(Value, 0.f, 1.f);
	}

	void WriteAudioVolume(const TCHAR* Key, const float Value)
	{
		if (GConfig)
		{
			GConfig->SetFloat(AudioConfigSection, Key, FMath::Clamp(Value, 0.f, 1.f), GGameUserSettingsIni);
		}
	}

	int32 ClampQuality(const int32 Level)
	{
		return FBTZGraphicsQualityLibrary::ClampQualityLevel(Level);
	}

	int32* GetMutableQualityField(FBTZPendingScalabilitySettings& Settings, const EBTZGraphicsQualityGroup Group)
	{
		switch (Group)
		{
		case EBTZGraphicsQualityGroup::ViewDistance: return &Settings.ViewDistance;
		case EBTZGraphicsQualityGroup::AntiAliasing: return &Settings.AntiAliasing;
		case EBTZGraphicsQualityGroup::Shadow: return &Settings.Shadow;
		case EBTZGraphicsQualityGroup::GlobalIllumination: return &Settings.GlobalIllumination;
		case EBTZGraphicsQualityGroup::Reflection: return &Settings.Reflection;
		case EBTZGraphicsQualityGroup::PostProcess: return &Settings.PostProcess;
		case EBTZGraphicsQualityGroup::Texture: return &Settings.Texture;
		case EBTZGraphicsQualityGroup::Effects: return &Settings.Effects;
		case EBTZGraphicsQualityGroup::Foliage: return &Settings.Foliage;
		case EBTZGraphicsQualityGroup::Shading: return &Settings.Shading;
		default: return nullptr;
		}
	}

	const int32* GetQualityField(const FBTZPendingScalabilitySettings& Settings, const EBTZGraphicsQualityGroup Group)
	{
		return GetMutableQualityField(const_cast<FBTZPendingScalabilitySettings&>(Settings), Group);
	}

	void ReadScalabilityFromUserSettings(FBTZPendingScalabilitySettings& Out, const UGameUserSettings& UserSettings)
	{
		Out.ViewDistance = ClampQuality(UserSettings.GetViewDistanceQuality());
		Out.AntiAliasing = ClampQuality(UserSettings.GetAntiAliasingQuality());
		Out.Shadow = ClampQuality(UserSettings.GetShadowQuality());
		Out.GlobalIllumination = ClampQuality(UserSettings.GetGlobalIlluminationQuality());
		Out.Reflection = ClampQuality(UserSettings.GetReflectionQuality());
		Out.PostProcess = ClampQuality(UserSettings.GetPostProcessingQuality());
		Out.Texture = ClampQuality(UserSettings.GetTextureQuality());
		Out.Effects = ClampQuality(UserSettings.GetVisualEffectQuality());
		Out.Foliage = ClampQuality(UserSettings.GetFoliageQuality());
		Out.Shading = ClampQuality(UserSettings.GetShadingQuality());
	}

	void ApplyScalabilityToUserSettings(UGameUserSettings& UserSettings, const FBTZPendingScalabilitySettings& In)
	{
		UserSettings.SetViewDistanceQuality(In.ViewDistance);
		UserSettings.SetAntiAliasingQuality(In.AntiAliasing);
		UserSettings.SetShadowQuality(In.Shadow);
		UserSettings.SetGlobalIlluminationQuality(In.GlobalIllumination);
		UserSettings.SetReflectionQuality(In.Reflection);
		UserSettings.SetPostProcessingQuality(In.PostProcess);
		UserSettings.SetTextureQuality(In.Texture);
		UserSettings.SetVisualEffectQuality(In.Effects);
		UserSettings.SetFoliageQuality(In.Foliage);
		UserSettings.SetShadingQuality(In.Shading);
	}

	void SetAllScalabilityFields(FBTZPendingScalabilitySettings& Settings, const int32 Level)
	{
		const int32 Clamped = ClampQuality(Level);
		Settings.ViewDistance = Clamped;
		Settings.AntiAliasing = Clamped;
		Settings.Shadow = Clamped;
		Settings.GlobalIllumination = Clamped;
		Settings.Reflection = Clamped;
		Settings.PostProcess = Clamped;
		Settings.Texture = Clamped;
		Settings.Effects = Clamped;
		Settings.Foliage = Clamped;
		Settings.Shading = Clamped;
	}

	bool MappingMatchesAction(const FInputActionKeyMapping& Mapping, const FName ActionName)
	{
		return Mapping.ActionName == ActionName;
	}

	bool MappingMatchesAxis(const FInputAxisKeyMapping& Mapping, const FName AxisName, const float PreferredScale)
	{
		if (Mapping.AxisName != AxisName)
		{
			return false;
		}
		if (FMath::IsNearlyZero(PreferredScale))
		{
			return true;
		}
		return FMath::IsNearlyEqual(Mapping.Scale, PreferredScale);
	}
}

void UBTZSettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	CaptureDefaultInputIfNeeded();
	DefaultActionMappings = FBTZInputBindingCatalog::BuildDefaultActionMappings();
	DefaultAxisMappings = FBTZInputBindingCatalog::BuildDefaultAxisMappings();
}

void UBTZSettingsSubsystem::CaptureDefaultInputIfNeeded()
{
	if (bDefaultsCaptured)
	{
		return;
	}
	bDefaultsCaptured = true;
}

void UBTZSettingsSubsystem::ApplyOnStartup()
{
	if (UGameUserSettings* UserSettings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		UserSettings->LoadSettings(false);
		SupportedResolutions.Reset();
		UKismetSystemLibrary::GetSupportedFullscreenResolutions(SupportedResolutions);
	}

	RefreshPendingFromApplied();
	ApplyGraphicsPending();
	ApplyInputPending();
	ApplyAudioPending();
}

void UBTZSettingsSubsystem::BeginEdit()
{
	RefreshPendingFromApplied();
}

void UBTZSettingsSubsystem::RevertPendingChanges()
{
	RefreshPendingFromApplied();
}

void UBTZSettingsSubsystem::RefreshPendingFromApplied()
{
	if (UGameUserSettings* UserSettings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		UserSettings->LoadSettings(false);
		if (SupportedResolutions.IsEmpty())
		{
			UKismetSystemLibrary::GetSupportedFullscreenResolutions(SupportedResolutions);
		}

		PendingGraphics.Resolution = UserSettings->GetScreenResolution();
		PendingGraphics.WindowMode = UserSettings->GetFullscreenMode();
		PendingGraphics.bVSync = UserSettings->IsVSyncEnabled();
		PendingGraphics.FrameRateLimit = UserSettings->GetFrameRateLimit();
		PendingGraphics.OverallQuality = ClampQuality(UserSettings->GetOverallScalabilityLevel());
		ReadScalabilityFromUserSettings(PendingGraphics.Scalability, *UserSettings);
		AppliedGraphics = PendingGraphics;
	}

	if (const UInputSettings* InputSettings = GetDefault<UInputSettings>())
	{
		PendingActionMappings = InputSettings->GetActionMappings();
		PendingAxisMappings = InputSettings->GetAxisMappings();
	}

	LoadAudioFromConfig();
	AppliedAudio = PendingAudio;
}

void UBTZSettingsSubsystem::ApplyAndSave()
{
	ApplyGraphicsPending();
	ApplyInputPending();
	ApplyAudioPending();
	AppliedGraphics = PendingGraphics;
	AppliedAudio = PendingAudio;
	SaveAudioToConfig();
}

void UBTZSettingsSubsystem::ApplyGraphicsPending()
{
	UGameUserSettings* UserSettings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (!UserSettings)
	{
		return;
	}

	UserSettings->SetScreenResolution(PendingGraphics.Resolution);
	UserSettings->SetFullscreenMode(PendingGraphics.WindowMode);
	UserSettings->SetVSyncEnabled(PendingGraphics.bVSync);
	UserSettings->SetFrameRateLimit(PendingGraphics.FrameRateLimit);
	UserSettings->SetOverallScalabilityLevel(PendingGraphics.OverallQuality);
	ApplyScalabilityToUserSettings(*UserSettings, PendingGraphics.Scalability);
	UserSettings->ApplySettings(false);
	UserSettings->SaveSettings();
}

void UBTZSettingsSubsystem::ApplyInputPending()
{
	UInputSettings* InputSettings = GetMutableDefault<UInputSettings>();
	if (!InputSettings)
	{
		return;
	}

	const TArray<FInputActionKeyMapping> OldActions = InputSettings->GetActionMappings();
	for (const FInputActionKeyMapping& Mapping : OldActions)
	{
		InputSettings->RemoveActionMapping(Mapping, false);
	}

	const TArray<FInputAxisKeyMapping> OldAxes = InputSettings->GetAxisMappings();
	for (const FInputAxisKeyMapping& Mapping : OldAxes)
	{
		InputSettings->RemoveAxisMapping(Mapping, false);
	}

	for (const FInputActionKeyMapping& Mapping : PendingActionMappings)
	{
		InputSettings->AddActionMapping(Mapping, false);
	}

	for (const FInputAxisKeyMapping& Mapping : PendingAxisMappings)
	{
		InputSettings->AddAxisMapping(Mapping, false);
	}

	InputSettings->SaveKeyMappings();
	InputSettings->ForceRebuildKeymaps();
}

void UBTZSettingsSubsystem::LoadAudioFromConfig()
{
	PendingAudio.Master = ReadAudioVolume(TEXT("MasterVolume"), 1.f);
	PendingAudio.Music = ReadAudioVolume(TEXT("MusicVolume"), 1.f);
	PendingAudio.SFX = ReadAudioVolume(TEXT("SFXVolume"), 1.f);
	PendingAudio.UI = ReadAudioVolume(TEXT("UIVolume"), 1.f);
	PendingAudio.Dialogue = ReadAudioVolume(TEXT("DialogueVolume"), 1.f);
}

void UBTZSettingsSubsystem::SaveAudioToConfig() const
{
	WriteAudioVolume(TEXT("MasterVolume"), AppliedAudio.Master);
	WriteAudioVolume(TEXT("MusicVolume"), AppliedAudio.Music);
	WriteAudioVolume(TEXT("SFXVolume"), AppliedAudio.SFX);
	WriteAudioVolume(TEXT("UIVolume"), AppliedAudio.UI);
	WriteAudioVolume(TEXT("DialogueVolume"), AppliedAudio.Dialogue);

	if (GConfig)
	{
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

void UBTZSettingsSubsystem::ApplyAudioPending()
{
	if (UBTZAudioSubsystem* Audio = GetGameInstance()->GetSubsystem<UBTZAudioSubsystem>())
	{
		Audio->ApplyVolumes(PendingAudio);
	}
}

void UBTZSettingsSubsystem::ResetAudioToDefaults()
{
	PendingAudio.ResetToDefaults();
}

void UBTZSettingsSubsystem::ResetGraphicsToDefaults()
{
	if (UGameUserSettings* UserSettings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		UserSettings->SetToDefaults();
		UserSettings->LoadSettings(false);
	}

	PendingGraphics.Resolution = FIntPoint(1920, 1080);
	PendingGraphics.WindowMode = EWindowMode::WindowedFullscreen;
	PendingGraphics.bVSync = false;
	PendingGraphics.FrameRateLimit = 0.f;
	PendingGraphics.OverallQuality = 3;
	SetAllScalabilityFields(PendingGraphics.Scalability, 3);
}

void UBTZSettingsSubsystem::ResetInputToDefaults()
{
	PendingActionMappings = DefaultActionMappings;
	PendingAxisMappings = DefaultAxisMappings;
}

TArray<FString> UBTZSettingsSubsystem::GetSupportedResolutionStrings() const
{
	TArray<FString> Result;
	for (const FIntPoint& Resolution : SupportedResolutions)
	{
		Result.Add(FString::Printf(TEXT("%d x %d"), Resolution.X, Resolution.Y));
	}
	if (Result.IsEmpty())
	{
		Result.Add(FString::Printf(TEXT("%d x %d"), PendingGraphics.Resolution.X, PendingGraphics.Resolution.Y));
	}
	return Result;
}

int32 UBTZSettingsSubsystem::GetResolutionIndex(const FIntPoint& Resolution) const
{
	return SupportedResolutions.IndexOfByKey(Resolution);
}

void UBTZSettingsSubsystem::SetPendingResolutionByIndex(const int32 Index)
{
	if (SupportedResolutions.IsValidIndex(Index))
	{
		PendingGraphics.Resolution = SupportedResolutions[Index];
	}
}

void UBTZSettingsSubsystem::SetPendingResolution(const FIntPoint Resolution)
{
	PendingGraphics.Resolution = Resolution;
}

void UBTZSettingsSubsystem::SetPendingWindowMode(const EWindowMode::Type Mode)
{
	PendingGraphics.WindowMode = Mode;
}

void UBTZSettingsSubsystem::SetPendingVSync(const bool bEnabled)
{
	PendingGraphics.bVSync = bEnabled;
}

void UBTZSettingsSubsystem::SetPendingFrameRateLimit(const float Limit)
{
	PendingGraphics.FrameRateLimit = Limit;
}

void UBTZSettingsSubsystem::SetPendingOverallQuality(const int32 Level)
{
	const int32 Clamped = ClampQuality(Level);
	PendingGraphics.OverallQuality = Clamped;
	SetAllPendingQualityLevels(Clamped);
}

int32 UBTZSettingsSubsystem::GetPendingQualityLevel(const EBTZGraphicsQualityGroup Group) const
{
	if (const int32* Value = GetQualityField(PendingGraphics.Scalability, Group))
	{
		return *Value;
	}
	return 2;
}

void UBTZSettingsSubsystem::SetPendingQualityLevel(const EBTZGraphicsQualityGroup Group, const int32 Level)
{
	if (int32* Value = GetMutableQualityField(PendingGraphics.Scalability, Group))
	{
		*Value = ClampQuality(Level);
	}
}

void UBTZSettingsSubsystem::SetAllPendingQualityLevels(const int32 Level)
{
	SetAllScalabilityFields(PendingGraphics.Scalability, Level);
}

float UBTZSettingsSubsystem::GetPendingAudioVolume(const EBTZAudioBus Bus) const
{
	return PendingAudio.GetBusVolume(Bus);
}

void UBTZSettingsSubsystem::SetPendingAudioVolume(const EBTZAudioBus Bus, const float Volume01)
{
	PendingAudio.SetBusVolume(Bus, Volume01);
}

bool UBTZSettingsSubsystem::SetPendingPrimaryActionMapping(const FName ActionName, const FInputActionKeyMapping& NewMapping)
{
	int32 FirstIndex = INDEX_NONE;
	for (int32 Index = 0; Index < PendingActionMappings.Num(); ++Index)
	{
		if (PendingActionMappings[Index].ActionName == ActionName)
		{
			FirstIndex = Index;
			break;
		}
	}

	FInputActionKeyMapping Mapping = NewMapping;
	Mapping.ActionName = ActionName;

	if (FirstIndex != INDEX_NONE)
	{
		PendingActionMappings[FirstIndex] = Mapping;
	}
	else
	{
		PendingActionMappings.Add(Mapping);
	}
	return true;
}

bool UBTZSettingsSubsystem::SetPendingPrimaryAxisMapping(
	const FName AxisName,
	const float PreferredScale,
	const FInputAxisKeyMapping& NewMapping)
{
	PendingAxisMappings.RemoveAll([&](const FInputAxisKeyMapping& Mapping)
	{
		return MappingMatchesAxis(Mapping, AxisName, PreferredScale);
	});

	FInputAxisKeyMapping Mapping = NewMapping;
	Mapping.AxisName = AxisName;
	Mapping.Scale = PreferredScale != 0.f ? PreferredScale : Mapping.Scale;
	PendingAxisMappings.Add(Mapping);
	return true;
}

void UBTZSettingsSubsystem::ResetPendingActionToDefault(const FName ActionName)
{
	PendingActionMappings.RemoveAll([&](const FInputActionKeyMapping& Mapping)
	{
		return MappingMatchesAction(Mapping, ActionName);
	});

	for (const FInputActionKeyMapping& Mapping : DefaultActionMappings)
	{
		if (Mapping.ActionName == ActionName)
		{
			PendingActionMappings.Add(Mapping);
		}
	}
}

void UBTZSettingsSubsystem::ResetPendingAxisToDefault(const FName AxisName, const float PreferredScale)
{
	PendingAxisMappings.RemoveAll([&](const FInputAxisKeyMapping& Mapping)
	{
		return MappingMatchesAxis(Mapping, AxisName, PreferredScale);
	});

	for (const FInputAxisKeyMapping& Mapping : DefaultAxisMappings)
	{
		if (MappingMatchesAxis(Mapping, AxisName, PreferredScale))
		{
			PendingAxisMappings.Add(Mapping);
		}
	}
}

FString UBTZSettingsSubsystem::GetPrimaryActionMappingLabel(const FName ActionName) const
{
	FString Result;
	for (const FInputActionKeyMapping& Mapping : PendingActionMappings)
	{
		if (Mapping.ActionName == ActionName)
		{
			if (!Result.IsEmpty())
			{
				Result += TEXT(" / ");
			}
			Result += FBTZInputBindingCatalog::FormatActionMapping(Mapping);
		}
	}
	return Result.IsEmpty() ? FString(TEXT("—")) : Result;
}

FString UBTZSettingsSubsystem::GetPrimaryAxisMappingLabel(const FName AxisName, const float PreferredScale) const
{
	for (const FInputAxisKeyMapping& Mapping : PendingAxisMappings)
	{
		if (MappingMatchesAxis(Mapping, AxisName, PreferredScale))
		{
			return FBTZInputBindingCatalog::FormatAxisMapping(Mapping);
		}
	}
	return TEXT("—");
}

TArray<FString> UBTZSettingsSubsystem::FindActionMappingConflicts(const FInputActionKeyMapping& Candidate) const
{
	TArray<FString> Conflicts;
	for (const FInputActionKeyMapping& Mapping : PendingActionMappings)
	{
		if (Mapping.ActionName == Candidate.ActionName)
		{
			continue;
		}

		if (Mapping.Key == Candidate.Key
			&& Mapping.bShift == Candidate.bShift
			&& Mapping.bCtrl == Candidate.bCtrl
			&& Mapping.bAlt == Candidate.bAlt)
		{
			if (const FBTZInputBindingDescriptor* Desc = FBTZInputBindingCatalog::FindDescriptor(Mapping.ActionName, false))
			{
				if (Desc->bPlayerVisible)
				{
					Conflicts.Add(Desc->DisplayName.ToString());
				}
			}
		}
	}
	return Conflicts;
}

namespace
{
	bool IsKeyboardBindableKey(const FKey& Key)
	{
		return Key.IsValid() && !Key.IsMouseButton() && Key != EKeys::MouseX && Key != EKeys::MouseY && Key != EKeys::Mouse2D;
	}
}

TArray<FString> UBTZSettingsSubsystem::GetRowConflictLabels(const FName Name, const bool bIsAxis, const float AxisScale) const
{
	TArray<FString> Conflicts;

	if (bIsAxis)
	{
		const FInputAxisKeyMapping* PrimaryAxis = nullptr;
		for (const FInputAxisKeyMapping& Mapping : PendingAxisMappings)
		{
			if (MappingMatchesAxis(Mapping, Name, AxisScale))
			{
				PrimaryAxis = &Mapping;
				break;
			}
		}

		if (!PrimaryAxis || !IsKeyboardBindableKey(PrimaryAxis->Key))
		{
			return Conflicts;
		}

		for (const FInputActionKeyMapping& Mapping : PendingActionMappings)
		{
			if (Mapping.Key != PrimaryAxis->Key)
			{
				continue;
			}

			if (const FBTZInputBindingDescriptor* Desc = FBTZInputBindingCatalog::FindDescriptor(Mapping.ActionName, false))
			{
				if (Desc->bPlayerVisible)
				{
					Conflicts.AddUnique(Desc->DisplayName.ToString());
				}
			}
		}

		for (const FInputAxisKeyMapping& Mapping : PendingAxisMappings)
		{
			if (Mapping.Key != PrimaryAxis->Key)
			{
				continue;
			}

			if (Mapping.AxisName == Name && FMath::IsNearlyEqual(Mapping.Scale, AxisScale))
			{
				continue;
			}

			Conflicts.AddUnique(GetPrimaryAxisMappingLabel(Mapping.AxisName, Mapping.Scale));
		}
	}
	else
	{
		const FInputActionKeyMapping* PrimaryAction = nullptr;
		for (const FInputActionKeyMapping& Mapping : PendingActionMappings)
		{
			if (Mapping.ActionName == Name)
			{
				PrimaryAction = &Mapping;
				break;
			}
		}

		if (!PrimaryAction)
		{
			return Conflicts;
		}

		Conflicts = FindActionMappingConflicts(*PrimaryAction);

		if (!IsKeyboardBindableKey(PrimaryAction->Key))
		{
			return Conflicts;
		}

		for (const FInputAxisKeyMapping& Mapping : PendingAxisMappings)
		{
			if (Mapping.Key != PrimaryAction->Key)
			{
				continue;
			}

			if (const FBTZInputBindingDescriptor* Desc = FBTZInputBindingCatalog::FindDescriptor(Mapping.AxisName, true))
			{
				if (Desc->bPlayerVisible)
				{
					Conflicts.AddUnique(Desc->DisplayName.ToString());
				}
			}
		}
	}

	return Conflicts;
}

bool UBTZSettingsSubsystem::HasPendingInputConflicts() const
{
	return GetPendingInputConflictCount() > 0;
}

int32 UBTZSettingsSubsystem::GetPendingInputConflictCount() const
{
	int32 ConflictRows = 0;
	for (const FBTZInputBindingDescriptor& Desc : FBTZInputBindingCatalog::GetDescriptors())
	{
		if (!Desc.bPlayerVisible)
		{
			continue;
		}

		if (!GetRowConflictLabels(Desc.Name, Desc.bIsAxis, Desc.AxisScale).IsEmpty())
		{
			++ConflictRows;
		}
	}
	return ConflictRows;
}
