#pragma once

#include "CoreMinimal.h"
#include "Bunker/ZSStation.h"
#include "UI/ZSMenu.h"

class AZSPlayerController;
struct FZSCharacterLook;
struct FZSRolledStat;
struct FZSWeaponStats;

/** Builds the menu pages for each bunker station. */
namespace ZSBunkerMenus
{
	ZOMBIESHOOTER_API void Open(AZSPlayerController* PC, EZSStationType Type);

	// Individual stations (also callable from console / tests).
	ZOMBIESHOOTER_API void OpenMapTable(AZSPlayerController* PC);
	ZOMBIESHOOTER_API void OpenArmory(AZSPlayerController* PC);
	ZOMBIESHOOTER_API void OpenMarket(AZSPlayerController* PC);
	ZOMBIESHOOTER_API void OpenCharacter(AZSPlayerController* PC);
	ZOMBIESHOOTER_API void OpenMissions(AZSPlayerController* PC);

	/** Leave the bunker for a level (map URL from ZSLevelCatalog). */
	ZOMBIESHOOTER_API void Deploy(AZSPlayerController* PC, FName LevelId);

	/** The front-end: a camera on the survivor, the player hidden, and the main menu (PLAY, LOADOUT, GUNSMITH,
	 *  SURVIVOR, MARKET, STASH, CONTRACTS, OPTIONS, QUIT) that never closes. */
	ZOMBIESHOOTER_API void OpenFrontEnd(AZSPlayerController* PC);
	/** The military front end (zs.MilitaryFrontEnd, on by default): the SEAL game's menus over the desert staging
	 *  area, with the zombie game's operations, stash and contracts kept out of sight. 0 = the zombie game's menus. */
	ZOMBIESHOOTER_API bool IsMilitary();
	/** At base the SEAL game shows the operator in the team's issue (shown, never saved) until they pick OWN LOOK on
	 *  the OPERATOR page (the saved look's LookVersion 2). The mission's player still wears the saved look. */
	ZOMBIESHOOTER_API bool WearsTeamIssue(const FZSCharacterLook& Saved);
	/** What the operator wears: the team issue, or the saved look. */
	ZOMBIESHOOTER_API FZSCharacterLook WornLook(const FZSCharacterLook& Saved);
	/** Navy enlisted rank for a profile level (the operator card). */
	ZOMBIESHOOTER_API FString RankFor(int32 Level, bool bShort = false);
	ZOMBIESHOOTER_API void OpenGunsmith(AZSPlayerController* PC);
	ZOMBIESHOOTER_API void OpenOptions(AZSPlayerController* PC);
	/** Back to the front-end camera (in the front-end) or the player's own view. */
	ZOMBIESHOOTER_API void RestoreView(AZSPlayerController* PC);
	/** A catalog gun's handling as it leaves the works (no attachments or bonuses). */
	ZOMBIESHOOTER_API FZSWeaponStats FactoryStats(FName ItemId);
	/** The menus' bars for a gun (DAMAGE, FIRE RATE, RANGE, ACCURACY, HANDLING, CAPACITY, 0..1 across the catalog); with
	 *  Before, each bar also shows what was gained or lost against it (the 1947 gunsmith's perks). */
	ZOMBIESHOOTER_API TArray<FZSMenuItem::FStat> StatBars(const FZSWeaponStats& S, const FZSWeaponStats* Before = nullptr);
}
