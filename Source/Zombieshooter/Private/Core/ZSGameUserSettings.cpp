#include "Core/ZSGameUserSettings.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "AudioDevice.h"
#include "HAL/IConsoleManager.h"

UZSGameUserSettings::UZSGameUserSettings()
{
	FieldOfView = 90.f;
	bHeadBob = true;
	bReduceFlashes = false;
	CameraEffectsScale = 1.f;

	GamepadLookSensitivity = 1.f;
	GamepadADSSensitivity = 0.8f;
	GamepadLookDeadZone = 0.10f;
	GamepadMoveDeadZone = 0.12f;
	GamepadOuterDeadZone = 0.96f;
	GamepadResponseExponent = 2.f;
	bGamepadLookAcceleration = true;
	bInvertGamepadY = false;
	bToggleSprintGamepad = true;

	MouseSensitivity = 1.f;
	MouseADSSensitivity = 0.85f;
	bInvertMouseY = false;
	bToggleSprintKeyboard = false;

	bToggleCrouch = true;
	bAimAssist = true;
	AimAssistStrength = 1.f;
	bShowDamageNumbers = true;
	GoreLevel = 2;
}

UZSGameUserSettings* UZSGameUserSettings::Get()
{
	if (GEngine)
	{
		if (UZSGameUserSettings* Settings = Cast<UZSGameUserSettings>(GEngine->GetGameUserSettings()))
		{
			return Settings;
		}
	}
	return GetMutableDefault<UZSGameUserSettings>();
}

void UZSGameUserSettings::SetToDefaults()
{
	Super::SetToDefaults();

	const UZSGameUserSettings* Defaults = GetDefault<UZSGameUserSettings>();
	FieldOfView = Defaults->FieldOfView;
	bHeadBob = Defaults->bHeadBob;
	bReduceFlashes = Defaults->bReduceFlashes;
	CameraEffectsScale = Defaults->CameraEffectsScale;
	GamepadLookSensitivity = Defaults->GamepadLookSensitivity;
	GamepadADSSensitivity = Defaults->GamepadADSSensitivity;
	GamepadLookDeadZone = Defaults->GamepadLookDeadZone;
	GamepadMoveDeadZone = Defaults->GamepadMoveDeadZone;
	GamepadOuterDeadZone = Defaults->GamepadOuterDeadZone;
	GamepadResponseExponent = Defaults->GamepadResponseExponent;
	bGamepadLookAcceleration = Defaults->bGamepadLookAcceleration;
	bInvertGamepadY = Defaults->bInvertGamepadY;
	bToggleSprintGamepad = Defaults->bToggleSprintGamepad;
	MouseSensitivity = Defaults->MouseSensitivity;
	MouseADSSensitivity = Defaults->MouseADSSensitivity;
	bInvertMouseY = Defaults->bInvertMouseY;
	bToggleSprintKeyboard = Defaults->bToggleSprintKeyboard;
	bAimAssist = Defaults->bAimAssist;
	AimAssistStrength = Defaults->AimAssistStrength;
	bShowDamageNumbers = Defaults->bShowDamageNumbers;
	GoreLevel = Defaults->GoreLevel;
	bToggleCrouch = Defaults->bToggleCrouch;
	MasterVolume = Defaults->MasterVolume;
	VoiceVolume = Defaults->VoiceVolume;
	SubtitleSize = Defaults->SubtitleSize;
	EffectsVolume = Defaults->EffectsVolume;
	AmbienceVolume = Defaults->AmbienceVolume;
	MusicVolume = Defaults->MusicVolume;
	bCombatLoad = Defaults->bCombatLoad;
	bHardcoreRaid = Defaults->bHardcoreRaid;
	OwnKeys.Empty();
}

void UZSGameUserSettings::LoadSettings(bool bForceReload)
{
	Super::LoadSettings(bForceReload);
	if (SettingsVersion < 2)
	{
		// First person again, at 90 (the old 80 default moves up; a value someone picked themselves stays).
		if (FMath::IsNearlyEqual(FieldOfView, 80.f))
		{
			FieldOfView = 90.f;
		}
		SettingsVersion = 2;
	}
	if (SettingsVersion < 3)
	{
		// The missions are first person again, at 90 (the owner, 22 Dec: "like Call of Duty, 90 field of view"). Once: a
		// value picked in OPTIONS after this stays.
		FieldOfView = 90.f;
		SettingsVersion = 3;
	}
	if (ScalabilityQuality.ResolutionQuality <= 0.f)
	{
		ScalabilityQuality.ResolutionQuality = 100.f;   // 0 = "engine default", which upscales from ~60% on desktop
	}
	if (GetFullscreenMode() != EWindowMode::Windowed)
	{
		const FIntPoint Desktop = GetDesktopResolution();
		if (Desktop.X > 0 && Desktop.Y > 0 && GetScreenResolution() != Desktop)
		{
			SetScreenResolution(Desktop);
		}
	}
}

void UZSGameUserSettings::ApplySound(const UObject* WorldContext) const
{
	const UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (FAudioDevice* Device = W ? W->GetAudioDeviceRaw() : nullptr) { Device->SetTransientPrimaryVolume(FMath::Clamp(MasterVolume, 0.f, 1.f)); }
}

void UZSGameUserSettings::SetPictureQuality(int32 Level)
{
	SetOverallScalabilityLevel(FMath::Clamp(Level, 0, 3));
	ScalabilityQuality.ResolutionQuality = 100.f;
	ApplyNonResolutionSettings();
	// (Whatever a quality level says: these two have hung this game's graphics card before.)
	for (const TCHAR* Off : { TEXT("r.Shadow.Virtual.Enable"), TEXT("r.Lumen.AsyncCompute") })
	{
		if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Off); V && V->GetInt() != 0) { V->Set(0, ECVF_SetByCode); }
	}
}

void UZSGameUserSettings::SaveSettings()
{
	if (FParse::Param(FCommandLine::Get(), TEXT("ZSNoSave")))
	{
		return;
	}
	Super::SaveSettings();
}

void UZSGameUserSettings::SetFieldOfView(float InFOV)
{
	FieldOfView = FMath::Clamp(InFOV, MinFieldOfView, MaxFieldOfView);
}

void UZSGameUserSettings::SetGamepadLookSensitivity(float InValue)
{
	GamepadLookSensitivity = FMath::Clamp(InValue, 0.1f, 5.f);
}

void UZSGameUserSettings::SetMouseSensitivity(float InValue)
{
	MouseSensitivity = FMath::Clamp(InValue, 0.05f, 10.f);
}

void UZSGameUserSettings::SetGamepadDeadZones(float InLookDeadZone, float InMoveDeadZone, float InOuterDeadZone)
{
	GamepadLookDeadZone = FMath::Clamp(InLookDeadZone, 0.f, 0.5f);
	GamepadMoveDeadZone = FMath::Clamp(InMoveDeadZone, 0.f, 0.5f);
	GamepadOuterDeadZone = FMath::Clamp(InOuterDeadZone, 0.7f, 1.f);
}

void UZSGameUserSettings::SetGamepadResponseExponent(float InExponent)
{
	GamepadResponseExponent = FMath::Clamp(InExponent, 1.f, 4.f);
}
