#pragma once

#include "CoreMinimal.h"
#include "War/ZSWar.h"

struct FZSWarState;
struct FZSRolledStat;
struct FZSWeaponStats;
class UObject;
class AZSWeaponBase;
class UZSMovementComponent;

/**
 * 1947, the 20 December round (Docs/War1947.md, "20 Dec round: one life, levels and unlocks"): the hero's own record.
 * - Experience from every mission (kills, objectives, orbs, a win; a little even from a loss) raises his level, 1..30.
 * - Each level past the first is a stat point: AGILITY, SPEED, AIM, HANDLING, STEADINESS, up to 10 points each.
 * - His level unlocks the gear (ZSWarGear::FItem::Level): guns, helmets, the chest rig. Nothing is bought any more.
 * - Each gun earns its own experience (kills with it, and a share of the mission's) and levels 1..10. A gun's level
 *   unlocks, in order, sight reticles, finishes (camo overlays) and small perks put on it when the mission starts.
 * Everything lives in FZSWarState (the profile), so a new war with the same soldier keeps it.
 */
namespace ZSWarProgress
{
	// ---- The soldier's level ----
	constexpr int32 MaxLevel = 30;
	/** Experience, all told, to stand at a level (level 1 = 0). */
	ZOMBIESHOOTER_API int32 XPForLevel(int32 Level);
	ZOMBIESHOOTER_API int32 LevelOf(int32 XP);
	ZOMBIESHOOTER_API int32 Level(const FZSWarState& War);
	/** Experience into the current level, and what the level takes (both 0 at the top). */
	ZOMBIESHOOTER_API void LevelProgress(const FZSWarState& War, int32& Into, int32& Need);
	/** "LEVEL 7   1,240 / 1,800 XP" (or "LEVEL 30   TOP"). */
	ZOMBIESHOOTER_API FString LevelLine(const FZSWarState& War);

	// ---- Stats: one point a level, 0..10 in each ----
	constexpr int32 MaxPoints = 10;
	struct FStat
	{
		FName Id;
		const TCHAR* Name;
		const TCHAR* Desc;
		/** A Bionic 47 picture (Content/ZS_Imported/Bionic47) for its menu row. */
		const TCHAR* Icon;
	};
	ZOMBIESHOOTER_API const TArray<FStat>& Stats();
	ZOMBIESHOOTER_API int32 Points(const FZSWarState& War, FName Stat);
	/** Points earned (one a level past the first), points not yet spent. */
	ZOMBIESHOOTER_API int32 PointsEarned(const FZSWarState& War);
	ZOMBIESHOOTER_API int32 PointsFree(const FZSWarState& War);
	/** One point into a stat (false: none free, or the stat is full). Does not save. */
	ZOMBIESHOOTER_API bool SpendPoint(FZSWarState& War, FName Stat);
	/** What this many points of a stat do, in words ("RELOADS 8% QUICKER"). */
	ZOMBIESHOOTER_API FString StatEffect(FName Stat, int32 Points);

	// ---- Guns: their own level, 1..10, and what it unlocks ----
	constexpr int32 MaxGunLevel = 10;
	ZOMBIESHOOTER_API int32 GunXPForLevel(int32 Level);
	ZOMBIESHOOTER_API int32 GunLevelOf(int32 XP);
	ZOMBIESHOOTER_API int32 GunLevel(const FZSWarState& War, FName GunId);
	ZOMBIESHOOTER_API void GunLevelProgress(const FZSWarState& War, FName GunId, int32& Into, int32& Need);

	enum class EUnlock : uint8 { Reticle, Finish, Perk };
	enum class EPerk : uint8 { None, FastReload, LongMagazine, RecoilBuffer, LightTrigger };
	/** One step of a gun's ladder (the same for every gun). Add a row to GunLadder() to give the guns more. */
	struct FGunUnlock
	{
		int32 Level;
		EUnlock Kind;
		/** Reticle: the style (0 ring and dot, 1 dot, 2 chevron, 3 crosshair ring). */
		int32 Reticle;
		/** Finish: a ZSWeaponCatalog camo id (NONE = as it left the factory). */
		FName Finish;
		EPerk Perk;
		const TCHAR* Name;
		const TCHAR* Desc;
	};
	ZOMBIESHOOTER_API const TArray<FGunUnlock>& GunLadder();
	ZOMBIESHOOTER_API bool IsUnlocked(const FZSWarState& War, FName GunId, const FGunUnlock& Step);

	constexpr int32 NumReticles = 4;
	ZOMBIESHOOTER_API FString ReticleName(int32 Style);
	/** The reticle's picture (a texture object path: Bionic 47's T_B47_XH_...), for a menu row or the HUD. */
	ZOMBIESHOOTER_API FString ReticleTexture(int32 Style);
	/** The gun level that unlocks a reticle / a finish (0: not on the ladder). */
	ZOMBIESHOOTER_API int32 ReticleLevel(int32 Style);
	ZOMBIESHOOTER_API int32 FinishLevel(FName Finish);
	/** The reticle picked for a gun's sight view (0 ring and dot, 1 dot, 2 chevron, 3 crosshair ring): the HUD draws it. */
	ZOMBIESHOOTER_API int32 Reticle(const FZSWarState& War, FName GunId);
	ZOMBIESHOOTER_API int32 ReticleFor(const UObject* WorldContext, FName GunId);
	/** The finish picked for a gun (a camo id; none = factory). */
	ZOMBIESHOOTER_API FName Finish(const FZSWarState& War, FName GunId);
	ZOMBIESHOOTER_API FName FinishFor(const UObject* WorldContext, FName GunId);
	/** Picks (false: not unlocked on that gun yet). Do not save. */
	ZOMBIESHOOTER_API bool SetReticle(FZSWarState& War, FName GunId, int32 Style);
	ZOMBIESHOOTER_API bool SetFinish(FZSWarState& War, FName GunId, FName Finish);
	ZOMBIESHOOTER_API bool HasPerk(const FZSWarState& War, FName GunId, EPerk Perk);
	/** One perk's effect on a gun's handling, as TuneWeapon gives it in a mission (the gunsmith's bars). */
	ZOMBIESHOOTER_API void ApplyPerk(EPerk Perk, FZSWeaponStats& S);

	// ---- In the mission ----
	/** The carried gun's spawn bonuses: the long magazine, so the first magazine is already the long one. */
	ZOMBIESHOOTER_API void LoadoutBonuses(const FZSWarState& War, FName GunId, TArray<FZSRolledStat>& Bonuses);
	/** A gun in the hero's hands (once per gun): his AIM, HANDLING, STEADINESS and AGILITY, the gun's own perks, and its
	 *  finish. The long magazine is skipped if LoadoutBonuses already gave it. */
	ZOMBIESHOOTER_API void TuneWeapon(const FZSWarState& War, AZSWeaponBase* Weapon);
	/** The hero's legs (once per body): SPEED on his speeds, AGILITY on the dodge's cooldown. */
	ZOMBIESHOOTER_API void TuneMovement(const FZSWarState& War, UZSMovementComponent* Move);

	// ---- After the mission ----
	/** The experience a mission is worth (ZSWar::ApplyResult has filled in the kind and the numbers). */
	ZOMBIESHOOTER_API int32 MissionXP(const ZSWar::FResult& Result);
	/** Puts it on the soldier and his guns, and fills the result's XP, level and gun-level fields. Does not save. */
	ZOMBIESHOOTER_API void Award(FZSWarState& War, ZSWar::FResult& Result);

	// ---- The save ----
	/** A profile from before this round: its record (kills, missions won and lost) turned into experience, once. */
	ZOMBIESHOOTER_API void Migrate(FZSWarState& War);
	/** Tests: -ZSWarLevel=N, only with -ZSNoSave, stands the soldier at level N in memory (never saved). */
	ZOMBIESHOOTER_API void TestLevel(FZSWarState& War);
}
