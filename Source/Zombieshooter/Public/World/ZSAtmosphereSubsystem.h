// Copyright Zombieshooter project.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ZSAtmosphereSubsystem.generated.h"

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

private:
	enum class EMood : uint8 { None, Bunker, Streets, Hub, DeadCity };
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
