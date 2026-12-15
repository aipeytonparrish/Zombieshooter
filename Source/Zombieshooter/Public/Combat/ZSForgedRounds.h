#pragma once

#include "CoreMinimal.h"
#include "GameFramework/DamageType.h"
#include "ZSForgedRounds.generated.h"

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

/** Damage from a forged round's burn or arc: kills and cash count, but it isn't a bullet (no hit cash, no wound). */
UCLASS()
class ZOMBIESHOOTER_API UZSForgedDamageType : public UDamageType
{
	GENERATED_BODY()
};

namespace ZSForgedRounds
{
	/** Display name for prompts and the weapon card. */
	FText Name(EZSForgedRound Round);

	/** Called for every bullet a forged gun lands on a living zombie. Rolls the proc and applies it. */
	void OnHit(AZSWeaponBase* Weapon, AActor* Victim, const FVector& Point, float Damage, AController* By);

	/** Incendiary ammo (an attachment, any gun): a hit can set the zombie alight - the Cinder burn, rolled less often. */
	void OnIncendiaryHit(AZSWeaponBase* Weapon, AActor* Victim, const FVector& Point, AController* By);
}
