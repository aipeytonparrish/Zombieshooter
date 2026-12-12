#pragma once

#include "CoreMinimal.h"
#include "Profile/ZSProfileTypes.h"

struct FZSWeaponStats;

/**
 * Loot (build 3): rarity tiers, gear score and rolled bonus stats on guns. Guns drop in a run (AZSPickup, Loot type)
 * and are banked into the inventory only if the run is survived; the market's guns are Common.
 */
namespace ZSLoot
{
	ZOMBIESHOOTER_API FText RarityName(EZSRarity Rarity);
	ZOMBIESHOOTER_API FLinearColor RarityColor(EZSRarity Rarity);
	ZOMBIESHOOTER_API FText BonusText(const FZSRolledStat& Bonus);

	/** Rarity of a dropped gun (Uncommon 85 / Rare 10 / Epic 4 / Exotic 1 %), nudged up by Luck (0..1+). */
	ZOMBIESHOOTER_API EZSRarity PickRarity(FRandomStream& Rng, float Luck);
	/** A fresh looted gun: ItemId at Rarity with 0-3 bonuses (by tier) scaled by the round. */
	ZOMBIESHOOTER_API FZSInventoryWeapon Roll(FName ItemId, EZSRarity Rarity, int32 Round, FRandomStream& Rng);
	/** Gear score: 100 + 40 per tier + the bonuses' weight (0 GearScore on old saves is computed on the fly). */
	ZOMBIESHOOTER_API int32 GearScore(const FZSInventoryWeapon& W);
	/** Applies rolled bonuses to a gun's stats (after its attachments). */
	ZOMBIESHOOTER_API void ApplyBonuses(const TArray<FZSRolledStat>& Bonuses, FZSWeaponStats& Stats);
	/** "RARE  SCAR-L  GS 212" */
	ZOMBIESHOOTER_API FText Describe(const FZSInventoryWeapon& W);
	/** What a gun is worth sold or salvaged: 40% of its price, +15% per rarity tier, plus its attachments' share. */
	ZOMBIESHOOTER_API int32 SellValue(int32 BasePrice, EZSRarity Rarity);
}
