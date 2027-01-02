#pragma once

#include "CoreMinimal.h"
#include "Seal/ZSSealProgress.h"

class AZSPlayerController;
struct FZSMenuPage;
struct FZSSealState;

/** The SEAL game's front end (zs.War 0): the operation, what you carry and what you wear, over the team at the helicopter. */
namespace ZSSealMenus
{
	struct FOutfit { const TCHAR* Name; const TCHAR* Line; int32 Price; };
	/** The seven outfits, in the order of ZSCharacterCatalog::SealBody. Price 0: issued. */
	const TArray<FOutfit>& Outfits();

	/** The raid's own page of the profile (null: no profile). */
	FZSSealState* State(const UObject* WorldContext);
	bool OwnsOutfit(const FZSSealState& St, int32 Index);
	bool OwnsGun(const FZSSealState& St, FName Gun);
	/** What he has on and carries, falling back to the issue. */
	int32 Outfit(const UObject* WorldContext);
	FName Primary(const UObject* WorldContext);

	void FillRoot(FZSMenuPage& Page, TWeakObjectPtr<AZSPlayerController> PC);
	/** Display, sound, controls and rules (the main menu's and the pause menu's). */
	void OpenSettings(TWeakObjectPtr<AZSPlayerController> PC);
	int32 RaidXP(const UObject* WorldContext, bool bWon, int32 Kills);
	constexpr int32 KillXP = 50;
	/** His rank at a level, and the level at which the next one comes (0 = there is none above it). */
	const TCHAR* RankName(int32 Level);
	int32 NextRankLevel(int32 Level);
	/** The overhead photograph and the way in and out, for a page that shows them. */
	void FillMap(FZSMenuPage& Page);
	/** The next thing worth saving for: the dearest he can afford and does not own, else the cheapest he cannot. False: he has it all. */
	bool NextUnlock(const UObject* WorldContext, FString& Name, int32& Price);
	/** The raid is over: its pay into the account, its line into the record. (A test launch never writes the save.) */
	void Bank(const UObject* WorldContext, bool bWon, int32 Pay, int32 Kills, int32 Loot, float Seconds, bool bAllHome, int32 XPAlreadyHis = 0);
	/** The mission is lost: one of everything he paid for and had with him is gone (before Bank). And what that was. */
	void Lose(const UObject* WorldContext, const TArray<FZSInventoryWeapon>& Guns);
	const TArray<ZSSealProgress::FLoss>& Lost();
	/** The piece of kit the last win released to him (after Bank). False: none. */
	bool Released(FString& Name, FString& Kind, FString& Picture, FLinearColor& Colour);
}
