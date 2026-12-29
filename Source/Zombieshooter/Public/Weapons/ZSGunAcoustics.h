// Copyright Zombieshooter project.

#pragma once

#include "CoreMinimal.h"

class UWorld;
class AActor;

/**
 * What a shot does to the place it is fired in. The gun's own report is the same everywhere; this adds the place: a
 * late, rolling return on open ground, a flutter of slap-backs in a street between buildings, one tight boom indoors.
 * The space is read with nine rays around the shooter (cached for half a second), and a burst gets one echo every
 * few shots, not one per round.
 */
namespace ZSGunAcoustics
{
	enum class ESpace : uint8 { Open, Street, Room };

	/** The kind of space around At (eight rays round the compass and one up). */
	ESpace Classify(const UWorld* World, const FVector& At, const AActor* Ignore);

	/** The echo of a shot fired at Muzzle. Weight ~0.6 (pistol) .. 1.6 (shotgun, heavy rifle). */
	void PlayShotEcho(UWorld* World, const FVector& Muzzle, const AActor* Shooter, float Weight, bool bSuppressed);

	/** The blast itself: a heavy gun fired low kicks dust off the ground ahead of the muzzle, and any gun fired under a
	 *  low ceiling shakes dust down from it. Call with PlayShotEcho (it reads the same picture of the space). */
	void ShotConcussion(UWorld* World, const FVector& Muzzle, const FVector& Forward, const AActor* Shooter, float Weight);

	/** The space the last echo was read in (open ground before any shot). */
	ESpace LastSpace();

	/** Loads the echo set now (begin play), not on the first shot. */
	void Preload();
}
