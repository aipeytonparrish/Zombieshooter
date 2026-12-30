#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Profile/ZSProfileTypes.h"
#include "ZSSaveGame.generated.h"

/**
 * The player profile on disk (Saved/SaveGames/Profile0.sav; Steam Cloud later). Written after every run and every
 * purchase. Fields for later milestones (loadouts, character, missions, market, unlocked levels, prestige) are
 * reserved here so old saves keep loading as features arrive.
 */
UCLASS()
class ZOMBIESHOOTER_API UZSSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentVersion = 2;

	UPROPERTY(SaveGame) int32 Version = CurrentVersion;

	// ---- Progression ----
	UPROPERTY(SaveGame) int32 Level = 1;
	/** XP into the current level. */
	UPROPERTY(SaveGame) int32 LevelXP = 0;
	UPROPERTY(SaveGame) int64 TotalXP = 0;
	UPROPERTY(SaveGame) int32 Prestige = 0;
	UPROPERTY(SaveGame) int64 Cash = 0;

	// ---- Inventory / loadout ----
	UPROPERTY(SaveGame) TArray<FZSInventoryWeapon> Weapons;
	/** Version 1 single loadout (migrated into Loadouts[0]). */
	UPROPERTY(SaveGame) FGuid PrimaryWeapon;
	UPROPERTY(SaveGame) FGuid SecondaryWeapon;
	/** 5 loadout presets; the active one is deployed. */
	UPROPERTY(SaveGame) TArray<FZSLoadout> Loadouts;
	UPROPERTY(SaveGame) int32 ActiveLoadout = 0;

	// ---- Character (never lost) ----
	UPROPERTY(SaveGame) FZSCharacterLook Look;
	/** Gear bought in the locker (ZSGearCatalog ids). Never lost. */
	UPROPERTY(SaveGame) TArray<FName> OwnedGear;

	// ---- Force-quit guard: set at deploy, cleared at the end of a run ----
	UPROPERTY(SaveGame) bool bRunActive = false;
	/** The active run is an expedition (a force quit then also costs the bought gear worn in). */
	UPROPERTY(SaveGame) bool bRunExpedition = false;
	UPROPERTY(SaveGame) TArray<FGuid> DeployedWeapons;

	// ---- Stats ----
	UPROPERTY(SaveGame) FZSLifetimeStats Stats;

	// ---- Reserved for later milestones ----
	UPROPERTY(SaveGame) TArray<FName> UnlockedLevels;
	UPROPERTY(SaveGame) TMap<FName, int32> MissionProgress;

	// Weapon progression (per gun type, kept even when a gun is lost): total XP and the camo picked for it.
	UPROPERTY(SaveGame) TMap<FName, int32> WeaponXP;
	UPROPERTY(SaveGame) TMap<FName, FName> WeaponCamo;
	/** Premium camos bought with cash (worn on any gun). Never lost. */
	UPROPERTY(SaveGame) TArray<FName> OwnedCamos;
	/** Charms: the one hung on each gun type, and the ones bought (hung on any gun). Never lost. */
	UPROPERTY(SaveGame) TMap<FName, FName> WeaponCharm;
	UPROPERTY(SaveGame) TArray<FName> OwnedCharms;
	/** Valuables brought home from expeditions and not yet sold to the camp. */
	UPROPERTY(SaveGame) TArray<FZSValuable> Stash;

	// ---- 1947: the war (ZSWar) ----
	UPROPERTY(SaveGame) FZSWarState War;

	// ---- The SEAL raid (ZSSealMenus) ----
	UPROPERTY(SaveGame) FZSSealState Seal;
};
