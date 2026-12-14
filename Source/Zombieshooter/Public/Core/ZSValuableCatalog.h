#pragma once

#include "CoreMinimal.h"

struct FZSValuable;

/**
 * Everything worth carrying out of a dead city (expeditions). Three tiers: lots of cheap things (food, books, phones),
 * fewer medium ones (radios, ammo cans, medical kits) and a few expensive ones (gun cases, data cores, gold).
 * The camp buys them at the listed value (Market > SELL VALUABLES), or you keep them in the stash.
 */
namespace ZSValuableCatalog
{
	struct FEntry
	{
		FName Id;
		const TCHAR* Name = TEXT("");
		uint8 Tier = 0;                 // 0 cheap, 1 medium, 2 rare
		int32 MinValue = 50;
		int32 MaxValue = 100;
		const TCHAR* Mesh = nullptr;    // object path; nullptr = a gold bar (an engine cube, painted)
		float Size = 30.f;              // longest side on the ground, cm
	};

	ZOMBIESHOOTER_API const TArray<FEntry>& All();
	ZOMBIESHOOTER_API const FEntry* Find(FName Id);
	/** A random entry of a tier. */
	ZOMBIESHOOTER_API const FEntry& Pick(uint8 Tier, FRandomStream& Rand);
	/** A valuable rolled from an entry: its value is random in the entry's range, rounded to $5. */
	ZOMBIESHOOTER_API FZSValuable Roll(const FEntry& Entry, FRandomStream& Rand);
	ZOMBIESHOOTER_API FLinearColor TierColor(uint8 Tier);
	ZOMBIESHOOTER_API FText TierName(uint8 Tier);
}
