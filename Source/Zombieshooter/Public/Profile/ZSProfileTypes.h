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

/** The SEAL raid (ZSSealMenus): what he wears and carries, what he has bought, and his record. (Money and level are the
 *  profile's own.) */
USTRUCT(BlueprintType)
struct FZSSealState
{
	GENERATED_BODY()

	/** 0..6, from ZSCharacterCatalog::SealBody. */
	UPROPERTY(SaveGame) uint8 Outfit = 0;
	UPROPERTY(SaveGame) TArray<uint8> OwnedOutfits;
	/** A ZSWeaponCatalog id; none = the issue rifle. */
	UPROPERTY(SaveGame) FName Primary;
	UPROPERTY(SaveGame) TArray<FName> OwnedGuns;
	/** The wardrobe (ZSSealKit): what is worn in each slot, how each piece is dyed, and every piece and dye bought. */
	UPROPERTY(SaveGame) TMap<FName, FName> KitItem;
	UPROPERTY(SaveGame) TMap<FName, FName> KitDye;
	UPROPERTY(SaveGame) TArray<FName> OwnedKit;
	/** The gunsmith (ZSSealMenus): attachments by "GUN.PLACE", the finish of each gun, the sidearm, the attachments bought. */
	UPROPERTY(SaveGame) TMap<FName, FName> GunPart;
	UPROPERTY(SaveGame) TMap<FName, FName> GunFinish;
	UPROPERTY(SaveGame) TArray<FName> OwnedParts;
	UPROPERTY(SaveGame) FName Sidearm;
	UPROPERTY(SaveGame) int32 Runs = 0;
	UPROPERTY(SaveGame) int32 Won = 0;
	UPROPERTY(SaveGame) int32 AllHome = 0;
	UPROPERTY(SaveGame) int32 Kills = 0;
	UPROPERTY(SaveGame) int32 Intel = 0;
	UPROPERTY(SaveGame) int32 BestPay = 0;
	UPROPERTY(SaveGame) float Fastest = 0.f;
	/** The same for each operation (AZSGameMode_Seal::GetOperation). */
	UPROPERTY(SaveGame) TMap<int32, float> FastestBy;
	/** Won, by operation. */
	UPROPERTY(SaveGame) TMap<int32, int32> WonBy;

	// ---- Round 11 (ZSSealProgress) ----
	/** The rules this page was last written under: 0 before round 11 (ZSSealProgress::CarryOver). */
	UPROPERTY(SaveGame) int32 Rules = 0;
	/** The store room: how many he has of each gun, attachment and piece of kit he paid for. */
	UPROPERTY(SaveGame) TMap<FName, int32> Stock;
	/** What he may buy at any level, having had it before. */
	UPROPERTY(SaveGame) TArray<FName> Known;
	/** Paint bought for one gun, by "GUN.FIN_x". Never lost. (A FIN_ in OwnedParts, from before, is good on every gun.) */
	UPROPERTY(SaveGame) TArray<FName> GunSkins;
	/** The black suit for the night mission, apart from the rest of his wardrobe. */
	UPROPERTY(SaveGame) TMap<FName, FName> NightItem;
	UPROPERTY(SaveGame) TMap<FName, FName> NightDye;
	/** The badge he shows, 1 to 20 (0: his newest). */
	UPROPERTY(SaveGame) int32 Badge = 0;
};

/**
 * 1947 (the war game, ZSWar): the side you fight for, the codex orbs you have brought home, who holds each territory
 * of the war map and how strong they are there, and the men who drop in with you. Never written by a test launch.
 */
USTRUCT(BlueprintType)
struct FZSWarState
{
	GENERATED_BODY()

	/** 0 not chosen yet, 1 the United States, 2 the Reich (EZSWarSide). */
	UPROPERTY(SaveGame) uint8 Side = 0;
	/** Codex orbs brought home: what new soldiers are made from. */
	UPROPERTY(SaveGame) int32 Orbs = 0;
	/** The territories (ZSWar::Territories ids): who holds each (an EZSWarSide), and that side's strength there, 0..100. */
	UPROPERTY(SaveGame) TMap<FName, uint8> Holder;
	UPROPERTY(SaveGame) TMap<FName, float> Strength;
	/** The three men who drop in with you, by tier (1 = a man, 4 = mostly machine). */
	UPROPERTY(SaveGame) TArray<uint8> Roster;
	/** Your own soldier's tier, and the gun you take in (a ZSWeaponCatalog id; none = your side's rifle). */
	UPROPERTY(SaveGame) uint8 Tier = 1;
	UPROPERTY(SaveGame) FName Primary;
	/** The territory last chosen on the war map. */
	UPROPERTY(SaveGame) FName Target;
	UPROPERTY(SaveGame) int32 Won = 0;
	UPROPERTY(SaveGame) int32 Lost = 0;
	UPROPERTY(SaveGame) int32 Kills = 0;

	// ---- The campaign (20 December): contracts, the market, the hero's gear, how the war ends ----
	/** Money: contracts pay it, the market takes it. */
	UPROPERTY(SaveGame) int32 Credits = 500;
	/** Market items bought (ZSWarGear ids). */
	UPROPERTY(SaveGame) TArray<FName> Owned;
	/** What the hero wears into the next run, per slot (none = bare). */
	UPROPERTY(SaveGame) FName FitHead;
	UPROPERTY(SaveGame) FName FitChest;
	/** 0 the war goes on; 1 won (the Dread Commander is dead); 2 lost (the President is dead). */
	UPROPERTY(SaveGame) uint8 Outcome = 0;
	/** The Reich has reached the President's headquarters: the next mission is to defend him. */
	UPROPERTY(SaveGame) bool bPresidentThreatened = false;
	/** Contracts run, and wars fought with this soldier (a new war after a defeat can keep him). */
	UPROPERTY(SaveGame) int32 Contracts = 0;
	UPROPERTY(SaveGame) int32 Wars = 1;
	/** What the Reich's last strike back took or hit (for the war map's report line). */
	UPROPERTY(SaveGame) FName LastStrike;

	// ---- 20 December: the soldier's own record (ZSWarProgress). Credits and Owned above are kept (gear is unlocked by
	// level now; whatever was bought before stays usable). ----
	/** The hero's experience, all told; his level (1..30) is worked out from it (ZSWarProgress::LevelOf). */
	UPROPERTY(SaveGame) int32 XP = 0;
	/** Stat points spent, by stat id (AGILITY, SPEED, AIM, HANDLING, STEADINESS), 0..10 each. A level gives one point. */
	UPROPERTY(SaveGame) TMap<FName, int32> StatPoints;
	/** Each gun's own experience (by ZSWeaponCatalog id, e.g. WW_GARAND); its level (1..10) is worked out from it. */
	UPROPERTY(SaveGame) TMap<FName, int32> GunXP;
	/** The reticle picked for each gun's sight view (0 ring and dot, 1 dot, 2 chevron, 3 crosshair ring). */
	UPROPERTY(SaveGame) TMap<FName, uint8> GunReticle;
	/** The finish picked for each gun (a ZSWeaponCatalog camo id; none = as it left the factory). */
	UPROPERTY(SaveGame) TMap<FName, FName> GunFinish;
	/** 0 = a profile from before the 20 December round: its record is turned into experience once (then 1). */
	UPROPERTY(SaveGame) int32 ProgressVersion = 0;
	/** The last strike on your ground: how much it took, and whether the territory fell (the war map's report). */
	UPROPERTY(SaveGame) float LastStrikeHit = 0.f;
	UPROPERTY(SaveGame) bool bLastStrikeFell = false;

	// ---- 20 December, evening: back to the market (ZSWarMarket). Loot is carried out of a mission and sold; credits buy guns,
	// gear and implants. ----
	/** Loot brought home and not yet sold (the fence buys it). */
	UPROPERTY(SaveGame) TArray<FZSValuable> Stash;
	/** Implants fitted at the clinic, by ZSWarMarket implant id: the rank (1..3). */
	UPROPERTY(SaveGame) TMap<FName, int32> Implants;
	/** The record: loot brought out (its value), and credits earned in all. */
	UPROPERTY(SaveGame) int32 LootBanked = 0;
	UPROPERTY(SaveGame) int32 CreditsEarned = 0;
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
