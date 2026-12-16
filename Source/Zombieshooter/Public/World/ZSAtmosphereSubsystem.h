// Copyright Zombieshooter project.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ZSAtmosphereSubsystem.generated.h"

class UDirectionalLightComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class APostProcessVolume;

/**
 * Per-map mood, applied when a level begins play: volumetric fog the lamps cut beams through, deeper contrast and a
 * colour grade. Runtime only, so the map assets stay as the build scripts made them; zs.Mood 0 turns it off.
 *   Bunker (L_ColdWar, L_Bunker): dusty interior air, lamp cones, warm pools of light against cold shadow.
 *   Streets (L_NYC): denser low haze, sun/sky scattering, cool, contrasty grade.
 *   Hub (L_Rooftop): golden-hour shafts and a warmer, punchier grade.
 * Each mood also starts a looping ambience bed (and, in the hub, a quiet music bed): zs.Ambience / zs.Music scale them.
 */
UCLASS()
class ZOMBIESHOOTER_API UZSAtmosphereSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** The open world's blackout: Target 1 puts the sun and sky almost out under a cold, dark grade (the eye adapts
	 *  only slowly), 0 brings them back; it eases over a couple of seconds. bFlicker: the power stutters (the warning). */
	void SetBlackout(float Target, bool bFlicker);
	float GetBlackout() const { return BlackoutAlpha; }

	/** The air thickens for a while (a surge rolling in): fog density rises to Mult x its mood value over ~3 s, holds,
	 *  and settles back over the last third of Seconds. A second pulse restarts the envelope. */
	void PulseFog(float Mult, float Seconds);

private:
	void TickBlackout();
	float BlackoutAlpha = 0.f;
	float BlackoutTarget = 0.f;
	bool bBlackoutFlicker = false;
	float FlickerUntil = 0.f;
	float FlickerStart = 0.f;
	float FlickerDepth = 0.f;
	float FlickerLevel = 0.f;
	FTimerHandle BlackoutTimer;
	void TickFogPulse();
	FTimerHandle FogPulseTimer;
	float FogPulseStart = 0.f;
	float FogPulseLen = 0.f;
	float FogPulseMult = 1.f;
	float FogBaseDensity = -1.f;
	TWeakObjectPtr<class UExponentialHeightFogComponent> PulseFogComp;
	struct FSunBase { TWeakObjectPtr<class UDirectionalLightComponent> Light; float Intensity = 0.f; };
	struct FSkyBase { TWeakObjectPtr<class USkyLightComponent> Light; float Intensity = 0.f; };
	TArray<FSunBase> BlackoutSuns;
	TArray<FSkyBase> BlackoutSkies;
	/** The night city's lamps: the blackout there is the power failing, not the sun going in. */
	struct FLocalBase { TWeakObjectPtr<class ULocalLightComponent> Light; float Intensity = 0.f; };
	TArray<FLocalBase> BlackoutLocals;
	float LampApplied = 1.f;
	TWeakObjectPtr<class UExponentialHeightFogComponent> BlackoutFog;
	FLinearColor FogBase = FLinearColor::Black;
	FLinearColor FogDirBase = FLinearColor::Black;
	UPROPERTY(Transient)
	TObjectPtr<class APostProcessVolume> BlackoutPPV;

	enum class EMood : uint8 { None, Bunker, Streets, Hub, DeadCity, NightCity };
	EMood MoodFor(const UWorld& World) const;
	void ApplyFog(UWorld& World, EMood Mood);
	void ApplyLights(UWorld& World, EMood Mood);
	void ApplyGrade(UWorld& World, EMood Mood);
	void ApplyAmbience(UWorld& World, EMood Mood);
	void WeatherSkyline(UWorld& World, EMood Mood);

	/** The map's looping air bed (bunker ventilation, street wind, rooftop wind) and, in the hub, the music bed. */
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> AmbienceComp;

	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> MusicComp;
};
