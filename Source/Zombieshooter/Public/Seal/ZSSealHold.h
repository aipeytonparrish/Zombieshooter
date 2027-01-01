// How a man carries each of the raid's guns when he is not aiming it: every gun has its own row, standing and running.
#pragma once

#include "CoreMinimal.h"

class AZSWeaponBase;
class USkeletalMeshComponent;

namespace ZSSealHold
{
	/** The other ways of carrying each gun, kept for the owner to choose between (the one the game uses is the owner's pick, ZSSealHold.cpp). */
	inline constexpr int32 Options = 3;

	/** Has this gun a hold of its own? */
	ZOMBIESHOOTER_API bool Has(const AZSWeaponBase* W);

	/** The gun carried across his chest (the heavy ones at the waist), placed by its pistol grip from between his collarbones and
	 *  going with his chest as he breathes and runs. Out: the gun's cheek point from the head in the body's facing, then its
	 *  pitch, yaw and roll - what zs.Hold.LowReady and zs.Hold.Sprint give - standing (LR) and running (SP). */
	ZOMBIESHOOTER_API bool Carry(const AZSWeaponBase* W, const USkeletalMeshComponent* Body, float BodyYawDeg, float Crouch, float (&LR)[6], float (&SP)[6]);

	/** What the body does with it (the firing elbow drawn back for a gun at the waist), left on the gun for its hand IK. */
	ZOMBIESHOOTER_API bool Stance(const AZSWeaponBase* W, float Aim, float Sprint);

	/** The gun placed for a man standing in a scene (the front end). */
	ZOMBIESHOOTER_API bool Place(const AZSWeaponBase* W, const USkeletalMeshComponent* Body, float BodyYawDeg, FTransform& OutWeaponToWorld);

	/** Dev: rows read again from Saved/HoldTune.txt ("SF_M4 A stand 20 9 -37 42 -58 0"), so a hold can be tried without a build. */
	void ReadTuning();
}
