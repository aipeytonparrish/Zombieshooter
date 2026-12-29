#pragma once

#include "CoreMinimal.h"

struct FZSWarState;
struct FZSValuable;
struct FZSWeaponStats;
class UZSHealthComponent;
class UZSMovementComponent;
namespace ZSWarGear { struct FItem; }

/**
 * 1947, 20 December, evening: the war game is an extraction shooter again (Docs/War1947.md, "Back to the market").
 * - The Reich's men drop loot where they fall: walk over it to carry it. Get out on the lift and it is yours (the stash);
 *   go down, or walk away, and everything you carried is lost with you.
 * - A contract pays credits when you get out; the fence buys the loot.
 * - Credits buy guns (the gunrunner), helmets and rigs (the quartermaster) and implants (the clinic). Your level decides
 *   what they will sell you; one piece a day is on offer at a quarter off.
 * - Implants are the fun upgrades: three ranks each, bought with credits, on top of the stat points your levels give.
 */
namespace ZSWarMarket
{
	// ---- Loot ----
	/** Rarity: 0 scrap, 1 salvage, 2 rare, 3 prized, 4 legendary (the beam's colour on the ground and the row's in the menus). */
	constexpr int32 NumRarities = 5;
	ZOMBIESHOOTER_API FLinearColor RarityColor(int32 Rarity);
	ZOMBIESHOOTER_API FString RarityName(int32 Rarity);

	struct FLoot
	{
		FName Id;
		const TCHAR* Name;
		uint8 Rarity;
		int32 MinValue;
		int32 MaxValue;
		/** A static mesh to lie on the ground (nullptr: a painted bar). */
		const TCHAR* Mesh;
		/** Longest side on the ground, cm. */
		float Size;
	};
	ZOMBIESHOOTER_API const TArray<FLoot>& LootTable();
	ZOMBIESHOOTER_API const FLoot* FindLoot(FName Id);
	/** A drop: its rarity rolled (Luck: the man's tier and the PROSPECTOR implant push it up), then a piece of that rarity
	 *  and its value. */
	ZOMBIESHOOTER_API FZSValuable RollLoot(float Luck, int32 MinRarity = 0);
	/** What the fence pays for a piece (its value, plus the HAGGLER implant's share). */
	ZOMBIESHOOTER_API int32 SellPrice(const FZSWarState& War, const FZSValuable& Item);
	ZOMBIESHOOTER_API int32 StashValue(const FZSWarState& War);
	/** "$1,240". */
	ZOMBIESHOOTER_API FString Money(int64 Credits);

	// ---- The contract's pay ----
	/** Credits for getting out alive (nothing for a mission lost): the job, each kill, their commander, his intel, each orb. */
	struct FReward
	{
		int32 Job = 0, Kills = 0, Boss = 0, Intel = 0, Orbs = 0;
		int32 Total() const { return Job + Kills + Boss + Intel + Orbs; }
		/** "JOB $2,000   KILLS $1,260   BOSS $1,000   INTEL $1,500". */
		ZOMBIESHOOTER_API FString Text() const;
	};
	/** Kind: ZSWarCampaign::EKind (Berlin pays double). */
	ZOMBIESHOOTER_API FReward MissionReward(int32 YourKills, int32 AllKills, int32 Orbs, bool bIntel, uint8 Kind);

	// ---- Implants (the clinic) ----
	constexpr int32 MaxRank = 3;
	struct FImplant
	{
		FName Id;
		const TCHAR* Name;
		/** What one rank does, in words ("+15 HEALTH A RANK"). */
		const TCHAR* Desc;
		/** The price of rank 1, 2, 3. */
		int32 Price[MaxRank];
		/** The level the clinic fits it from. */
		int32 Level;
		/** Ranks it has (some are a single piece). */
		int32 Ranks;
		/** A Bionic 47 picture for its row. */
		const TCHAR* Icon;
	};
	ZOMBIESHOOTER_API const TArray<FImplant>& Implants();
	ZOMBIESHOOTER_API const FImplant* FindImplant(FName Id);
	ZOMBIESHOOTER_API int32 Rank(const FZSWarState& War, FName Implant);
	/** The next rank's price (0: full). */
	ZOMBIESHOOTER_API int32 NextPrice(const FZSWarState& War, FName Implant);
	/** What this many ranks do, in words. */
	ZOMBIESHOOTER_API FString ImplantEffect(FName Implant, int32 Ranks);
	/** Buys the next rank (false: not enough credits, too low a level, or full). Does not save. */
	ZOMBIESHOOTER_API bool BuyImplant(FZSWarState& War, FName Implant, int32 Level);

	// What the implants do in a mission.
	ZOMBIESHOOTER_API void ApplyToHealth(const FZSWarState& War, UZSHealthComponent* Health);
	/** The armour he goes in with: helmet and rig (ZSWarGear::ArmourOf) and DERMAL PLATING's ranks - what the menus show. */
	ZOMBIESHOOTER_API int32 TotalArmour(const FZSWarState& War);
	ZOMBIESHOOTER_API float PaceScale(const FZSWarState& War);
	ZOMBIESHOOTER_API void ApplyToGun(const FZSWarState& War, FZSWeaponStats& S);
	/** How far off a piece of loot is picked up (cm), and the luck its drops are rolled with (0..1). */
	ZOMBIESHOOTER_API float LootReach(const FZSWarState& War);
	ZOMBIESHOOTER_API float LootLuck(const FZSWarState& War);
	/** The chance a fallen man drops something (the SCAVENGER implant raises it). */
	ZOMBIESHOOTER_API float DropChance(const FZSWarState* War);

	// ---- The merchants ----
	enum class EMerchant : uint8 { Fence, Gunrunner, Quartermaster, Clinic };
	ZOMBIESHOOTER_API FString MerchantName(EMerchant M);
	ZOMBIESHOOTER_API FString MerchantLine(EMerchant M);
	/** Today's offer (a ZSWarGear id): a gun or a piece of gear at a quarter off; it changes after every contract. */
	ZOMBIESHOOTER_API FName DealOfTheDay(const FZSWarState& War);
	/** What a piece of gear costs today (the deal's discount on it). */
	ZOMBIESHOOTER_API int32 GearPrice(const FZSWarState& War, FName GearId);
	/** The level a merchant sells a piece from (half the old unlock level, rounded up). */
	ZOMBIESHOOTER_API int32 MarketLevel(const ZSWarGear::FItem& I);
	/** Buys a piece of gear (false: owned, too low a level, or not enough credits). Does not save. */
	ZOMBIESHOOTER_API bool BuyGear(FZSWarState& War, FName GearId, int32 Level);
	/** Sells one piece of the stash (by index) or all of it; the credits it brought. Does not save. */
	ZOMBIESHOOTER_API int32 SellOne(FZSWarState& War, int32 Index);
	ZOMBIESHOOTER_API int32 SellAll(FZSWarState& War);
}
