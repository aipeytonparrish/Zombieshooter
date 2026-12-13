#pragma once

#include "CoreMinimal.h"

class AActor;
class AController;
class AZSWeaponBase;

/** The special round a gun gets at the Forge (our take on upgraded-gun ammo effects). */
enum class EZSForgedRound : uint8
{
	None,
	Cinder,   // sets the zombie alight: a burn over 2 s that licks the ones pressed against it
	Arc,      // jumps to up to three zombies close by
};

namespace ZSForgedRounds
{
	/** Display name for prompts and the weapon card. */
	FText Name(EZSForgedRound Round);

	/** Called for every bullet a forged gun lands on a living zombie. Rolls the proc and applies it. */
	void OnHit(AZSWeaponBase* Weapon, AActor* Victim, const FVector& Point, float Damage, AController* By);
}
