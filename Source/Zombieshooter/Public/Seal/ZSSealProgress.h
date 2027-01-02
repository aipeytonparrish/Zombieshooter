#pragma once

#include "CoreMinimal.h"
#include "Seal/ZSSealKit.h"

struct FZSSealState;

/**
 * Round 11: what a man has earned and what he stands to lose.
 *  - His level (1 to 100, twenty prestiges) opens guns, kit and colours to buy. A gun's own level (1 to 30, by kills with it)
 *    opens what bolts onto it. Money buys them, as many of each as he likes.
 *  - A mission lost costs him one of everything he paid for and had with him. It stays open to him: he buys another.
 *    The issue rifle, pistol and clothes cost nothing and are never short, so he can always go again.
 *  - Paint, patterns and badges are his for good.
 *  - Whatever he owned before these rules came, he keeps, several of each, and may buy more at any level.
 */
namespace ZSSealProgress
{
	/** The level at which each may be bought (1: from the start). */
	ZOMBIESHOOTER_API int32 GunLevel(FName Gun);
	ZOMBIESHOOTER_API int32 KitLevel(const ZSSealKit::FItem& Item);
	ZOMBIESHOOTER_API int32 DyeLevel(const ZSSealKit::FDye& Dye);
	/** The GUN's level at which this part may be bought for it. */
	ZOMBIESHOOTER_API int32 PartLevel(FName Part);

	/** How many he has in the store room. */
	ZOMBIESHOOTER_API int32 Stock(const FZSSealState& St, FName Id);
	/** Puts so many more in it, and remembers that he may always buy them. */
	ZOMBIESHOOTER_API void Add(FZSSealState& St, FName Id, int32 Count = 1);
	ZOMBIESHOOTER_API bool Knows(const FZSSealState& St, FName Id);

	/** A save from before round 11: everything in it goes into the store room, three of each. Once. */
	ZOMBIESHOOTER_API void CarryOver(FZSSealState& St, int32 Level);

	/** A mission lost: one of each thing he paid for and had with him goes. Their names, dearest first. */
	struct FLoss { FString Name; int32 Price = 0; int32 Left = 0; };
	ZOMBIESHOOTER_API TArray<FLoss> TakeLosses(FZSSealState& St, const TArray<struct FZSInventoryWeapon>& Guns, const ZSSealKit::FKit& Kit);

	/** What he has chosen to carry and wear but has none left of, and what it costs to have it all again. */
	ZOMBIESHOOTER_API int32 Short(const FZSSealState& St, TArray<FName>& Ids);

	/** His money and experience are worth this much more: 1.0, then a tenth more with every prestige. */
	ZOMBIESHOOTER_API float Multiplier(int32 Prestige);

	/** What opens at this level, dearest first. */
	ZOMBIESHOOTER_API TArray<FString> OpensAt(int32 Level);
	/** What opens next for a man of this level, and when (0: nothing more). */
	ZOMBIESHOOTER_API int32 NextOpening(int32 Level, FString& Name);
	/** What a gun's next level with something in it brings (0: nothing more). */
	ZOMBIESHOOTER_API int32 NextPart(FName Gun, int32 GunLevel, FString& Name);

	/** The twenty badges. */
	struct FBadge { const TCHAR* Name; const TCHAR* Line; };
	ZOMBIESHOOTER_API const TArray<FBadge>& Badges();
	ZOMBIESHOOTER_API FString BadgePicture(int32 Rank);
}
