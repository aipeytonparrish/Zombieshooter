#pragma once

#include "CoreMinimal.h"

/**
 * Where things are in the raid's desert (cm; +X is north, +Y is east). One place, so the terrain, the mission,
 * the compound and the tests all agree. The compound sits at the origin on a flat pad.
 */
namespace ZSRaidLayout
{
	/** Half size of the compound's outer wall (70 m north-south, 60 m east-west). */
	inline constexpr float CompoundHalfX = 3500.f;
	inline constexpr float CompoundHalfY = 3000.f;

	/** The truck's way in: from the foot of the southern hills, round a shallow bend, straight north to the gate. */
	inline const FVector2D TrackStart(-52000.f, -2600.f);
	inline const FVector2D TrackBend(-31000.f, 0.f);
	/** Where the team gets out: 125 m south of the gate (160 m from the compound's middle), on the back of the low
	 *  ridge, 25 m short of its crest. (It was 240 m out, behind the ridge's foot.) */
	inline const FVector2D DropOff(-16000.f, 0.f);
	/** The main gate, in the middle of the south wall. */
	inline const FVector2D Gate(-CompoundHalfX, 0.f);
	/** Where the truck comes back for the team: 200 m east of the compound. */
	inline const FVector2D Extraction(-6000.f, 20000.f);

	/** The village outside the compound's south-west corner: five houses round a yard and a fire, a few families
	 *  (civilians: see AZSRaidCivilian). The team walks past it, 50 m off their left, on the way to the gate. */
	inline const FVector2D Hamlet(-7600.f, -5200.f);
	/** Its yard's level (the ground is flattened to it). */
	inline constexpr float HamletZ = -60.f;

	/** The terrain is a square round this point. */
	inline const FVector2D MapCentre(-10000.f, 5000.f);
	inline constexpr float MapHalfSize = 66000.f;
}
