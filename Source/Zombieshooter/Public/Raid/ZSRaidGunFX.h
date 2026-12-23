#pragma once

#include "CoreMinimal.h"
#include "Weapons/ZSWeaponTypes.h"

class USceneComponent;
class USoundBase;
struct FHitResult;

/**
 * The mission's gun effects and sounds, from the owner's packs:
 *  - Realistic Gun VFX (/Game/GunFX): muzzle flashes per class of gun, brass out of the ejection port, and the strike
 *    on whatever a round hits (sand, the compound's mud brick, metal, wood, glass, a man);
 *  - Gun Sounds Pack (/Game/Gun_Sounds_Collection_SFX): the shot, its tail (short close by, long far off across the
 *    sand), bullet strikes per surface and brass falling on the ground.
 * Only in the raid, and only while zs.Raid.GunFX / zs.Raid.GunPack are on: anything missing falls back to the game's
 * own effects and sounds. Loaded assets are kept for the session (rooted) so a firefight never loads from disk.
 */
namespace ZSRaidGunFX
{
	/** The raid is running and the pack effects are on (zs.Raid.GunFX). */
	bool FXOn(const UObject* WorldContext);
	/** The raid is running (whatever the effect switches say). */
	bool InRaid(const UObject* WorldContext);
	/** The raid is running and the pack sounds are on (zs.Raid.GunPack). */
	bool SoundsOn(const UObject* WorldContext);

	/** A muzzle flash at the muzzle along Dir; attached to Gun (kept where it is in the world) so it rides with the
	 *  barrel for its few frames. False if the pack's flash could not be loaded.
	 *  Tint (alpha above 0, 1947): a charged flash in the gun's own colour instead of the pack's orange flame - blue for a
	 *  United States gun, red for a Reich one, whoever holds it (zs.War.ColourFlash). */
	bool Muzzle(const UObject* WorldContext, EZSWeaponClass Class, const FVector& At, const FVector& Dir, USceneComponent* Gun = nullptr, float Scale = 1.f,
		const FLinearColor& Tint = FLinearColor::Transparent);
	/** Brass out of the ejection port (to the gun's right), and close to you the tinkle of it landing. */
	void Eject(const UObject* WorldContext, EZSWeaponClass Class, const FVector& Port, const FRotator& GunRotation, bool bNearListener);
	/** The strike on whatever was hit: dust, chips, sparks or splinters by surface; Power 1 for a rifle round. False if none. */
	bool Impact(const UObject* WorldContext, const FHitResult& Hit, const FVector& Dir, float Power = 1.f);
	/** A round into a man: the spray out of the wound. */
	bool FleshHit(const UObject* WorldContext, const FVector& At, const FVector& Dir, float Power = 1.f);

	/** One of the pack's recordings of this class of gun firing (a different one each time). */
	USoundBase* Shot(EZSWeaponClass Class);
	/** The shot's tail - what the open ground gives back - for a listener Distance (cm) away. */
	USoundBase* Tail(EZSWeaponClass Class, float Distance);
	/** A round striking at Hit (sand, gravel, metal, wood or a man). */
	USoundBase* HitSound(const FHitResult& Hit, bool bFlesh);
	/**
	 * One shot from the owner's WeaponVerse pack (zs.Raid.Recorded): every gun recorded close up and at 25, 100 and 300 m,
	 * each with the ground's own echo, so a far rifle is a far rifle and not a near one turned down. Your own gun is the
	 * close recording, in your head; anyone else's is the recording nearest his distance, panned to where he is, arriving
	 * late at the speed of sound when he is far. Seed picks between a fighter's guns (an AK and an AKS-74U sound apart).
	 * False without the pack: the caller plays the older sounds.
	 */
	/** Loads, before the shooting starts, everything the first firefight would otherwise load mid-fight: the mission's
	 *  recorded shots at every distance, the strikes on its surfaces, the muzzle flashes. */
	void Warm(const UObject* WorldContext);
	/** The strikes', flashes' and shells' effects loaded and their compiles begun (Warm waits for them). */
	void StartEffects(const UObject* WorldContext);

	bool PlayRecordedShot(const UObject* WorldContext, EZSWeaponClass Class, FName ItemId, const FVector& Muzzle, bool bSuppressed, bool bOwnGun,
		float Volume, int32 Seed = 0);
}
