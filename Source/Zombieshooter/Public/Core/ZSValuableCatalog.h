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
		const TCHAR* Mesh = nullptr;    // object path; nullptr = a painted block (an engine cube): a gold bar by default
		float Size = 30.f;              // longest side on the ground, cm
		const TCHAR* Region = nullptr;  // nullptr = found everywhere; else only on operations with this loot region
		FLinearColor Paint = FLinearColor(0.85f, 0.6f, 0.12f);   // painted block colour (no mesh)
		FVector PaintSize = FVector(30.f, 14.f, 9.f);             // painted block size, cm
	};

	ZOMBIESHOOTER_API const TArray<FEntry>& All();
	ZOMBIESHOOTER_API const FEntry* Find(FName Id);
	/** A random entry of a tier. Region: the operation's loot region - its own finds join the pool (twice as likely). */
	ZOMBIESHOOTER_API const FEntry& Pick(uint8 Tier, FRandomStream& Rand, FName Region = NAME_None);
	/** A valuable rolled from an entry: its value is random in the entry's range, rounded to $5. */
	/** Scale: the operation's loot scale (a richer district). */
	ZOMBIESHOOTER_API FZSValuable Roll(const FEntry& Entry, FRandomStream& Rand, float Scale = 1.f);
	ZOMBIESHOOTER_API FLinearColor TierColor(uint8 Tier);
	ZOMBIESHOOTER_API FText TierName(uint8 Tier);
}
