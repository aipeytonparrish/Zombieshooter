#pragma once

#include "CoreMinimal.h"

class AZSPlayerController;
struct FZSMenuPage;

/**
 * 1947's front end (when zs.War is on): the main menu's rows, choosing a side, the war map of Western Europe (which
 * territory to attack next), the soldier (his level and stat points), the unlocks (gear given out by level), the
 * outfitter, each gun's record (its level, reticle and finish), the squad (orbs into stronger soldiers) and the Reich's
 * armoury. Drawn by AZSHUD like every menu.
 */
namespace ZSWarMenus
{
	/** The main menu's rows (the front end's root page calls this from its Refresh). */
	ZOMBIESHOOTER_API void FillRoot(FZSMenuPage& Page, TWeakObjectPtr<AZSPlayerController> PC);

	ZOMBIESHOOTER_API void OpenSides(AZSPlayerController* PC);
	ZOMBIESHOOTER_API void OpenWarMap(AZSPlayerController* PC);
	ZOMBIESHOOTER_API void OpenSquad(AZSPlayerController* PC);
	ZOMBIESHOOTER_API void OpenArmoury(AZSPlayerController* PC);
	/** The soldier: his level and experience, and his stat points to spend (one a level). */
	ZOMBIESHOOTER_API void OpenSoldier(AZSPlayerController* PC);
	/** The campaign's gear, unlocked by level (it was the market until 21 December): every piece, what unlocks it, fit it. */
	ZOMBIESHOOTER_API void OpenUnlocks(AZSPlayerController* PC);
	/** The old name of the unlocks page (kept for callers): opens OpenUnlocks. */
	ZOMBIESHOOTER_API void OpenMarket(AZSPlayerController* PC);
	ZOMBIESHOOTER_API void OpenOutfitter(AZSPlayerController* PC);
	/** A gun's record: its level and experience, its ladder, and the reticle and finish picked for it. */
	ZOMBIESHOOTER_API void OpenGun(AZSPlayerController* PC, FName GunId);
	/** Every gun the hero has, with its level (each opens its record). */
	ZOMBIESHOOTER_API void OpenGunRecords(AZSPlayerController* PC);
	/** GUNSMITH: every gun as a picture, four to a row; each opens on the bench (OpenGunBench). */
	ZOMBIESHOOTER_API void OpenGunsmith(AZSPlayerController* PC);
	/** A gun on the bench in the studio, big in the middle, turned by the right stick or the mouse, its optic, finish and
	 *  perks called out round it with lines to the parts. */
	ZOMBIESHOOTER_API void OpenGunBench(AZSPlayerController* PC, FName GunId);
	ZOMBIESHOOTER_API void OpenWarOver(AZSPlayerController* PC);

	/** Into a territory: the mission (L_Raid?game=War) against it, with the title card while it loads. */
	ZOMBIESHOOTER_API void Attack(AZSPlayerController* PC, FName Territory);
}
