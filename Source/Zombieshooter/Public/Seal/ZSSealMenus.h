#pragma once

#include "CoreMinimal.h"

class AZSPlayerController;
struct FZSMenuPage;
struct FZSSealState;

/** The SEAL game's front end (zs.War 0): the operation, what you carry and what you wear, over the team at the helicopter. */
namespace ZSSealMenus
{
	struct FOutfit { const TCHAR* Name; const TCHAR* Line; int32 Price; };
	/** The seven outfits, in the order of ZSCharacterCatalog::SealBody. Price 0: issued. */
	const TArray<FOutfit>& Outfits();
	struct FIssue { const TCHAR* Gun; const TCHAR* Line; int32 Price; };
	/** The guns he may take in. */
	const TArray<FIssue>& Guns();

	/** The raid's own page of the profile (null: no profile). */
	FZSSealState* State(const UObject* WorldContext);
	bool OwnsOutfit(const FZSSealState& St, int32 Index);
	bool OwnsGun(const FZSSealState& St, FName Gun);
	/** What he has on and carries, falling back to the issue. */
	int32 Outfit(const UObject* WorldContext);
	FName Primary(const UObject* WorldContext);

	void FillRoot(FZSMenuPage& Page, TWeakObjectPtr<AZSPlayerController> PC);
	int32 RaidXP(bool bWon, int32 Kills);
	/** The next thing worth saving for: the dearest he can afford and does not own, else the cheapest he cannot. False: he has it all. */
	bool NextUnlock(const UObject* WorldContext, FString& Name, int32& Price);
	/** The raid is over: its pay into the account, its line into the record. (A test launch never writes the save.) */
	void Bank(const UObject* WorldContext, bool bWon, int32 Pay, int32 Kills, int32 Loot, float Seconds, bool bAllHome);
}
