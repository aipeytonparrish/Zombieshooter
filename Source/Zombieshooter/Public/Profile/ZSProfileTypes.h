#pragma once

#include "CoreMinimal.h"
#include "ZSProfileTypes.generated.h"

/** Loot rarity (build 3): colour-coded tiers; higher tiers roll more and bigger bonus stats. */
UENUM(BlueprintType)
enum class EZSRarity : uint8
{
	Common,
	Uncommon,
	Rare,
	Epic,
	Exotic
};

UENUM(BlueprintType)
enum class EZSBonusStat : uint8
{
	None,
	Damage,        // +% damage
	FireRate,      // +% rounds per minute
	MagSize,       // +% magazine
	ReloadSpeed,   // -% reload time
	Handling,      // -% aim / swap time
	Headshot       // +% headshot multiplier
};

/** One rolled bonus on a looted gun: Value is a percentage (e.g. 8 = +8%). */
USTRUCT(BlueprintType)
struct FZSRolledStat
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Inventory") EZSBonusStat Stat = EZSBonusStat::None;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Inventory") float Value = 0.f;
};

/** One owned weapon. Each instance carries its own attachments, and (looted / bought guns) a rarity, gear score and
 *  rolled bonuses. Old saves load as Common with no bonuses. */
USTRUCT(BlueprintType)
struct FZSInventoryWeapon
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Inventory") FGuid InstanceId;
	/** Catalog id, e.g. "AR_M4" (see UZSWeaponCatalog). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Inventory") FName ItemId;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Inventory") TArray<FName> Attachments;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Inventory") EZSRarity Rarity = EZSRarity::Common;
	/** 0 = not rolled yet (old saves): ZSLoot::GearScore computes it. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Inventory") int32 GearScore = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Inventory") TArray<FZSRolledStat> Bonuses;
};

/** One of the 5 loadout presets: a primary and a sidearm (instance ids into the inventory). */
USTRUCT(BlueprintType)
struct FZSLoadout
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Loadout") FString Name;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Loadout") FGuid Primary;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Loadout") FGuid Secondary;
};

/** The player's look (Milestone 9). Never lost on a failed run. */
USTRUCT(BlueprintType)
struct FZSCharacterLook
{
	GENERATED_BODY()

	/** Survivor body 0..N-1 (ZSCharacterCatalog). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Character") int32 Body = 0;
	/** First-person arms / gloves set. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Character") int32 Arms = 0;
	/** Index into the tint palette (0 = none). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Character") int32 Tint = 0;
	/** Arms follow the body's outfit automatically. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Character") bool bMatchArms = true;
	/** Worn gear (ZSGearCatalog ids; None = nothing). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Character") FName Face;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Character") FName Head;
	/** Modular survivor outfit (ZSGearCatalog ids; None = the standard issue / nothing). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Character") FName Top;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Character") FName Legs;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Character") FName Back;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Character") FName Belt;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Character") FName Kit;
	/** 1 = moved onto the modular survivor (2026-12 seven builds). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Character") int32 LookVersion = 0;
};

UENUM(BlueprintType)
enum class EZSRunOutcome : uint8
{
	None,
	Won,
	Died,
	Abandoned,
	ForceQuit   // detected on the next launch
};

/** A valuable found on an expedition: carried home, then sold to the camp or kept in the stash. */
USTRUCT(BlueprintType)
struct FZSValuable
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Loot") FName Id;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Loot") FString Name;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Loot") int32 Value = 0;
	/** 0 cheap, 1 medium, 2 rare. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Loot") uint8 Tier = 0;
};

/** Everything the results screen shows. */
USTRUCT(BlueprintType)
struct FZSRunResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Run") EZSRunOutcome Outcome = EZSRunOutcome::None;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 RoundReached = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 Kills = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 Headshots = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 TasksCompleted = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") float RunTime = 0.f;

	/** Earned during the run (before win/lose rules). */
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 XPEarned = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 CashEarned = 0;
	/** Win bonus (0 on a fail). */
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 XPBonus = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 CashBonus = 0;
	/** What actually went into the profile. */
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 XPKept = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 CashKept = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 LevelBefore = 1;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 LevelAfter = 1;
	/** XP into the current level / needed for the next, after the run. */
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 LevelXP = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 LevelXPNeeded = 1;

	/** Display names of weapons removed from the inventory by a fail. */
	UPROPERTY(BlueprintReadOnly, Category = "Run") TArray<FText> LostItems;
	/** Expeditions: the haul brought home (or lost) and whether the operation's objective was met. */
	UPROPERTY(BlueprintReadOnly, Category = "Run") bool bExpedition = false;
	UPROPERTY(BlueprintReadOnly, Category = "Run") bool bObjectiveDone = false;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 HaulValue = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 HaulItems = 0;
	/** What was carried (the debrief lists it). */
	UPROPERTY(BlueprintReadOnly, Category = "Run") TArray<FZSValuable> Haul;
	/** Display names of things unlocked by level-ups (market items arrive in Milestone 8). */
	UPROPERTY(BlueprintReadOnly, Category = "Run") TArray<FText> Unlocks;
};

USTRUCT(BlueprintType)
struct FZSLifetimeStats
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Stats") int32 Runs = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Stats") int32 Wins = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Stats") int32 Kills = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Stats") int32 Headshots = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Stats") int32 HighestRound = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Stats") float PlaySeconds = 0.f;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Stats") int32 WeaponsLost = 0;
};
