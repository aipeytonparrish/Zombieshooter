#pragma once

#include "CoreMinimal.h"

/**
 * How a round flies in this mission. Off (the valley, the city): it goes where the sights point, out to the gun's range, at once.
 * On (the rooftop): it takes its time, falls, and the wind carries it; the guns are zeroed at ZeroMetres.
 */
struct FZSBallistics
{
	bool bFly = false;
	float Drop = 1.f;                            // times real gravity
	float ZeroMetres = 100.f;                    // where the round meets the reticle's middle
	FVector Wind = FVector::ZeroVector;          // metres a second, the way it blows
	float WindGrip = 1.6f;                       // how hard it takes the round: metres a second, each second, per metre a second of wind

	static FZSBallistics& Get();
	/** Seconds to a distance (metres) for a round that leaves at Speed (metres a second). */
	static float FlightTime(float Metres, float Speed) { return Metres / FMath::Max(Speed, 100.f); }
	/** How far under the reticle's middle it strikes at a distance, in milliradians (the zero taken off). */
	float DropMils(float Metres, float Speed) const;
	/** How far to the right of it, in milliradians, seen along Dir. */
	float DriftMils(float Metres, float Speed, const FVector& Dir) const;
};
