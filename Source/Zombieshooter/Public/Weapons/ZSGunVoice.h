// Copyright Zombieshooter project.

#pragma once

#include "CoreMinimal.h"

class UObject;

/**
 * The voice of the player's own gun (the seven guns of 1947). Every shot is built from layers - the crack, the body, a low
 * thump, the action working and a tail - each gun with its own mix, never the same take or pitch twice running; and every
 * movement of the hands has its own sound per gun. zs.Gun.Voice 0 = as before.
 */
namespace ZSGunVoice
{
	enum class ECue : uint8 { MagOut, MagIn, BoltBack, BoltRelease, Draw, AimIn, AimOut, DryFire, ClipPing };

	/** One handling sound of this gun, in the player's ears. */
	void Cue(const UObject* WorldContext, FName ItemId, ECue Which, float Volume = 1.f);

	/** Loads every sound of these guns ahead of the first shot. */
	void Preload(const UObject* WorldContext);

	/** The player's own shot, all its layers. Returns false if nothing could be played. */
	bool OwnShot(const UObject* WorldContext, FName ItemId, int32 ShotInBurst, int32 RoundsLeft, bool bSuppressed, float Volume);
}
