#pragma once

#include "CoreMinimal.h"

/**
 * Deployable levels and the player level that unlocks each (FZSLevelRow DataTable later). The map table in the
 * bunker lists all of them, locked ones greyed out with their required level.
 */
namespace ZSLevelCatalog
{
	struct FEntry
	{
		FName Id;
		FText DisplayName;
		FText Description;
		/** Map URL; empty = not built yet (shown as "coming soon"). */
		FString MapURL;
		int32 RequiredLevel = 1;
		/** Map-table thumbnail (texture object path; empty = a "classified" card). */
		FString Thumbnail;
		/** Operation tuning: valuables are worth this much more, and the infected start at this threat level. */
		float LootScale = 1.f;
		int32 StartThreat = 1;
		FName LootRegion;          // its own valuables (ZSValuableCatalog entries with this Region) join the loot pool
	};

	ZOMBIESHOOTER_API const TArray<FEntry>& All();
	ZOMBIESHOOTER_API const FEntry* Find(FName Id);
	/** The entry whose map is this package (e.g. "/Game/ZS/Maps/L_Harbor"), or null. */
	ZOMBIESHOOTER_API const FEntry* FindByMap(const FString& MapPackage);
	/** An operation's value goal: the base goal times its loot scale, to the nearest $500. */
	inline int32 ScaledValueTarget(int32 Base, float LootScale) { return FMath::Max(500, FMath::RoundToInt(Base * LootScale / 500.f) * 500); }

	/** The bunker (home base) map, with its options ("map?game=..."). */
	ZOMBIESHOOTER_API const TCHAR* BunkerURL();
	/** Travel home to base (BunkerURL, its options passed as options). False if its map is not in the project. */
	ZOMBIESHOOTER_API bool OpenBase(const UObject* WorldContext);
}
