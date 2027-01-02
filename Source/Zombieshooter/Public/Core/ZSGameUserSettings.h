#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "ZSGameUserSettings.generated.h"

/**
 * Player-facing settings, saved to GameUserSettings.ini.
 * Registered in Config/DefaultEngine.ini via GameUserSettingsClassName.
 * The settings menu (Milestone 14) edits these; gameplay code reads them live every frame,
 * so changes apply immediately without restarting.
 */
UCLASS(config = GameUserSettings, configdonotcheckdefaults)
class ZOMBIESHOOTER_API UZSGameUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	UZSGameUserSettings();

	/** Returns the active settings object (never null; falls back to the class default). */
	static UZSGameUserSettings* Get();

	virtual void SetToDefaults() override;
	/** After loading: full-screen modes always render at the monitor's native resolution, at 100% screen percentage
	 *  (a window size saved by a windowed run must never make full screen blurry). */
	virtual void LoadSettings(bool bForceReload = false) override;
	/** Test launches (-ZSNoSave) never write the player's settings file. */
	virtual void SaveSettings() override;

	// ---- Camera ----------------------------------------------------------------------------

	static constexpr float MinFieldOfView = 70.f;
	static constexpr float MaxFieldOfView = 110.f;

	/** Horizontal field of view in degrees (70-110). */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Camera")
	float FieldOfView;

	/** Settings migrations already applied (2 = first-person default FOV 90). */
	UPROPERTY(Config)
	int32 SettingsVersion = 0;

	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Camera")
	bool bHeadBob;

	/** Photosensitivity: the blackout's power flicker becomes a smooth dim. */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Camera")
	bool bReduceFlashes;

	/** Scales all camera tilt / dip / FOV-kick effects (0 = off, 1 = full). */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Camera")
	float CameraEffectsScale;

	// ---- Controller ------------------------------------------------------------------------

	/** Multiplier on the base look rate of the right stick. */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Controller")
	float GamepadLookSensitivity;

	/** Multiplier while aiming down sights (used from Milestone 3). */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Controller")
	float GamepadADSSensitivity;

	/** Radial inner dead zone of the right stick (0-0.5). */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Controller")
	float GamepadLookDeadZone;

	/** Radial inner dead zone of the left stick (0-0.5). */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Controller")
	float GamepadMoveDeadZone;

	/** Stick magnitude treated as full deflection (0.7-1). */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Controller")
	float GamepadOuterDeadZone;

	/** Look response curve exponent. 1 = linear, 2 = classic, 3 = very precise near centre. */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Controller")
	float GamepadResponseExponent;

	/** Extra turn speed after holding the stick at full deflection (console-style look acceleration). */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Controller")
	bool bGamepadLookAcceleration;

	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Controller")
	bool bInvertGamepadY;

	/** Tap L3 to sprint until you stop (true) or hold L3 (false). */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Controller")
	bool bToggleSprintGamepad;

	// ---- Mouse & keyboard ------------------------------------------------------------------

	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Mouse")
	float MouseSensitivity;

	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Mouse")
	float MouseADSSensitivity;

	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Mouse")
	bool bInvertMouseY;

	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Mouse")
	bool bToggleSprintKeyboard;

	// ---- Shared ----------------------------------------------------------------------------

	/** Crouch button toggles crouch (true) or must be held (false). Slide is always a tap while sprinting. */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Input")
	bool bToggleCrouch;

	/** Controller aim assist (slowdown near targets, ADS snap, light tracking). Never applies to the mouse. */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Controller")
	bool bAimAssist;

	/** 0 = off .. 1 = default .. 1.5 = strong. */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Controller")
	float AimAssistStrength;

	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|HUD")
	bool bShowDamageNumbers;

	/** 0 = off (no blood), 1 = reduced (blood, no dismemberment), 2 = full. */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Gore")
	int32 GoreLevel;

	// ---- Sound and rules (the SEAL game's settings pages) -----------------------------------

	/** Everything you hear, 0-1. */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Sound")
	float MasterVolume = 1.f;

	/** How big the spoken words stand on the screen: 1, 1.25 or 1.5. */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Sound")
	float SubtitleSize = 1.f;

	/** What people say, near and on the radio, 0-1. */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Sound")
	float VoiceVolume = 1.f;

	/** Guns, feet, engines and everything else that is not a voice, 0-1. */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Sound")
	float EffectsVolume = 1.f;

	/** The menu's music, 0-1. */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Sound")
	float MusicVolume = 0.7f;

	/** The place itself: wind, birds, the street, 0-1. */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Sound")
	float AmbienceVolume = 1.f;

	/** The raid: only the magazines he carries (false: they never run out). */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Rules")
	bool bCombatLoad = false;
	/** The same as it was when this raid began: changed half way through, it waits for the next one (and so does its pay). */
	static inline bool bCombatLoadNow = false;

	/** The raid: false = men who aim slower and hit softer; true = as it was built. */
	UPROPERTY(config, BlueprintReadOnly, Category = "ZS|Rules")
	bool bHardcoreRaid = true;

	/** The keyboard as he wants it: only what he has moved (UZSInputSet::Binds), by the key's own name. */
	UPROPERTY(config)
	TMap<FString, FString> OwnKeys;

	/** Puts the volume and the picture quality into effect (the renderer's scale always stays at 100%). */
	void ApplySound(const UObject* WorldContext) const;
	void SetPictureQuality(int32 Level);

	// ---- Setters (clamped) -----------------------------------------------------------------

	UFUNCTION(BlueprintCallable, Category = "ZS|Settings")
	void SetFieldOfView(float InFOV);

	UFUNCTION(BlueprintCallable, Category = "ZS|Settings")
	void SetGamepadLookSensitivity(float InValue);

	UFUNCTION(BlueprintCallable, Category = "ZS|Settings")
	void SetMouseSensitivity(float InValue);

	UFUNCTION(BlueprintCallable, Category = "ZS|Settings")
	void SetGamepadDeadZones(float InLookDeadZone, float InMoveDeadZone, float InOuterDeadZone);

	UFUNCTION(BlueprintCallable, Category = "ZS|Settings")
	void SetGamepadResponseExponent(float InExponent);
};
