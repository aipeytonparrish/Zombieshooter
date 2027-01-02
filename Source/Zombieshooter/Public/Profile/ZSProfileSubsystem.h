#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Profile/ZSProfileTypes.h"
#include "ZSProfileSubsystem.generated.h"

class UZSSaveGame;
class UCurveTable;

/** What a run earned, handed to EndRun. */
struct FZSRunStats
{
	int32 RoundReached = 0;
	int32 Kills = 0;
	int32 Headshots = 0;
	int32 TasksCompleted = 0;
	float RunTime = 0.f;
	int32 XPEarned = 0;
	int32 CashEarned = 0;
	/** Guns looted in the run: banked on a win, left behind otherwise. */
	TArray<FZSInventoryWeapon> Loot;
	/** Expeditions: valuables carried (to the stash on exfil, lost on death) and whether the objective was met
	 *  (the completion bonus is only paid then; an early exfil keeps what you carry and nothing more). */
	TArray<FZSValuable> Haul;
	bool bExpedition = false;
	bool bObjectiveDone = false;
};

/** One item for sale in today's market. */
struct FZSMarketOffer
{
	FName ItemId;
	int32 Price = 0;
	int32 FullPrice = 0;
	bool bDeal = false;      // deal of the day (discounted)
	bool bStarter = false;   // always in stock
};

/**
 * The player profile for the whole session: XP / level (CurveTable CT_ZSLevels), cash, owned weapons (each with its
 * own attachments), 5 loadout presets, the character look and lifetime stats, plus the risk rules:
 *  - deploy (BeginRun) saves an "active run" flag, so force-quitting mid-run counts as a fail on the next launch;
 *  - win: keep the loadout, bank all run XP / cash plus a win bonus;
 *  - fail (death / abandon / force quit): the deployed weapons (and their attachments) are removed from the inventory
 *    and the run's XP and cash are not banked. The character look is never lost.
 */
UCLASS()
class ZOMBIESHOOTER_API UZSProfileSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UZSProfileSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// ---- Tuning ----
	static constexpr int32 MaxLevel = 100;
	static constexpr int32 WinBonusXP = 2500;
	static constexpr int32 WinBonusCash = 1000;
	static constexpr int32 NumLoadouts = 5;
	static constexpr int32 MaxWeapons = 24;
	static constexpr float SellFraction = 0.4f;
	static constexpr float DealDiscount = 0.25f;
	/** Rotating (non-starter) weapons in stock each day. */
	static constexpr int32 DailyWeaponSlots = 3;

	// ---- Prestige (Milestone 13): an additive long-tail track, never a wipe ----
	static constexpr int32 MaxPrestige = 20;
	/** (Round 11: going round again pays more experience instead, ZSSealProgress::Multiplier.) */
	static constexpr float PrestigeXPScale = 1.f;
	static constexpr float PrestigeBonusPerRank = 0.02f;
	static constexpr float MaxPrestigeBonus = 0.4f;
	int32 GetPrestige() const;
	/** Level used for every unlock check: once you have prestiged, everything earned stays unlocked. */
	int32 GetUnlockLevel() const;
	bool CanPrestige() const;
	/** Level back to 1, rank +1, cash payout. Inventory, cash, outfits and unlocks are kept. */
	bool DoPrestige(FText& OutMessage);
	/** Permanent XP / cash bonus on banked (won) runs, e.g. 0.06 at rank 3. */
	float GetPrestigeBonus() const;
	static int32 PrestigeCashReward(int32 Rank) { return 2500 * Rank; }
	static FText PrestigeTier(int32 Rank);
	static FLinearColor PrestigeColor(int32 Rank);
	/** What reaching this rank grants (confirm page). */
	static TArray<FText> PrestigeRewards(int32 Rank);

	// ---- Queries ----
	int32 GetLevel() const;
	int32 GetLevelXP() const;
	int32 GetXPToNextLevel() const { return XPToNext(GetLevel()); }
	int64 GetCash() const;
	int32 XPToNext(int32 Level) const;
	const TArray<FZSInventoryWeapon>& GetWeapons() const;
	const FZSInventoryWeapon* FindWeapon(const FGuid& Id) const;

	// ---- Stash (expedition valuables) ----
	const TArray<FZSValuable>& GetStash() const;
	int32 GetStashValue() const;
	/** Sell every stash item with this id (NAME_None = the whole stash) to the camp. Returns the cash paid. */
	int32 SellStash(FName Id, FText& OutMessage);
	/** Bought gear being worn (it goes on an expedition with you, and is lost if you die there). */
	TArray<FText> GetWornPaidGearNames() const;
	const FZSLifetimeStats& GetStats() const;

	// ---- Loadouts ----
	int32 GetActiveLoadoutIndex() const;
	FZSLoadout GetLoadout(int32 Index) const;
	void SetActiveLoadout(int32 Index);
	/** Puts a weapon in the preset's primary or sidearm slot (decided by the weapon). */
	bool AssignToLoadout(int32 Index, const FGuid& WeaponId);
	void ClearLoadoutSlot(int32 Index, bool bPrimary);
	/** Display names of a preset's weapons (-1 = the active preset), primary first. */
	TArray<FText> GetLoadoutNames(int32 Index = -1) const;
	/** "M4 Tactical +2" style name of an owned weapon. */
	FText DescribeWeapon(const FGuid& WeaponId) const;

	// ---- Market / armory ----
	static int32 MarketDay();
	static FTimespan TimeToMarketRefresh();
	TArray<FZSMarketOffer> GetMarketOffers() const;
	/** Buys a weapon from today's market (adds it to the active preset if that slot is empty). */
	bool BuyWeapon(FName ItemId, FText& OutMessage);
	int32 GetSellPrice(const FGuid& WeaponId) const;
	bool SellWeapon(const FGuid& WeaponId, FText& OutMessage);
	/** Why this attachment can't be fitted (empty = it can). */
	FText CanFitAttachment(const FGuid& WeaponId, FName AttachmentId) const;

	// ---- Weapon levels (per gun type: kills with it level it up; levels unlock its attachments and camos) ----
	static constexpr int32 MaxWeaponLevel = 30;
	/** XP to go from Level to Level + 1. */
	static int32 WeaponXPToNext(int32 Level) { return 350 + 150 * (Level - 1); }
	int32 GetWeaponLevel(FName ItemId) const;
	/** XP into the current level and the XP that level needs. */
	void GetWeaponLevelProgress(FName ItemId, int32& OutXP, int32& OutNeeded) const;
	/** Adds weapon XP; returns a message per level gained (with what it unlocked). */
	TArray<FText> AddWeaponXP(FName ItemId, int32 Amount);
	FName GetWeaponCamo(FName ItemId) const;
	bool SetWeaponCamo(FName ItemId, FName CamoId, FText& OutMessage);
	/** Premium camos: owned (bought once), and buying one (it then goes on ItemId). */
	bool OwnsCamo(FName CamoId) const;
	bool BuyCamo(FName ItemId, FName CamoId, FText& OutMessage);
	/** Charms: the one on a gun type; owning; hanging one (buys it first when it isn't owned yet). */
	FName GetWeaponCharm(FName ItemId) const;
	bool OwnsCharm(FName CharmId) const;
	bool SetWeaponCharm(FName ItemId, FName CharmId, FText& OutMessage);
	bool BuyAttachment(const FGuid& WeaponId, FName AttachmentId, FText& OutMessage);
	/** Removing scraps the attachment (no refund). */
	bool RemoveAttachment(const FGuid& WeaponId, FName AttachmentId);

	// ---- Character ----
	const FZSCharacterLook& GetLook() const;
	void SetLook(const FZSCharacterLook& Look);
	/** Wearable gear (ZSGearCatalog): owned pieces, buy (and wear), wear / take off. */
	bool OwnsGear(FName Id) const;
	bool BuyGear(FName Id, FText& OutMessage);
	void WearGear(FName Id, bool bWear);
	/** Take off whatever is worn in a slot (0 face, 1 head). */
	void ClearGear(int32 Slot);
	/** Broadcast after SetLook (player arms, locker preview). */
	FSimpleMulticastDelegate OnLookChanged;

	// ---- Runs ----
	/** Deploy: validates the active preset, saves the active-run flag. Returns the deployed weapons (primary first). */
	TArray<FZSInventoryWeapon> BeginRun(bool bExpedition = false);
	bool IsRunActive() const;
	/** Weapons currently deployed (empty outside a run). */
	TArray<FZSInventoryWeapon> GetDeployedWeapons() const;
	TArray<FName> GetDeployedItemIds() const;
	/** Display names of what a fail would cost right now. */
	TArray<FText> GetAtRiskNames() const;

	/** Apply the win / lose rules and save. */
	FZSRunResult EndRun(EZSRunOutcome Outcome, const FZSRunStats& Stats);

	/** Set when the previous session ended mid-run (force quit); shown once, then cleared. */
	bool ConsumeForceQuitNotice(FZSRunResult& OutResult);

	/** Generic per-key counters other systems persist here (missions etc.). */
	UZSSaveGame* GetSave() const { return Profile; }

	// ---- Debug ----
	void ResetProfile();
	void GiveCash(int64 Amount);
	void GiveXP(int32 Amount);
	/** XP in the middle of a raid: his at once, in memory; written by whatever ends the raid (SaveEarned), or when he makes a level. How many levels it made. */
	int32 EarnXP(int32 Amount);
	/** ...and the gun in his hands learns too. How many levels it made. */
	int32 EarnGunXP(FName Gun, int32 Amount);
	void SaveEarned();
	void SetPrestigeDebug(int32 Rank);

	void Save();

	/** Writes a save beside the old one and then puts it in its place, keeping the one before; false when nothing could be written. */
	static bool WriteSlot(class USaveGame* Object, const FString& Slot);
	/** Reads a save; the one before it when the newest will not open. */
	static class USaveGame* ReadSlot(const FString& Slot);

private:
	void Load();
	void EnsureStarterWeapons();
	void EnsureLoadouts();
	FGuid AddWeapon(FName ItemId);
	FZSInventoryWeapon* FindWeaponMutable(const FGuid& Id);
	FZSLoadout& ActiveLoadoutRef();
	/** Drops references to weapons that no longer exist from every preset. */
	void CleanLoadouts();
	/** Fills a preset's empty slots with an owned weapon of the right kind. */
	void FillEmptySlots(FZSLoadout& L);
	/** Adds XP, handling level-ups. Returns levels gained. */
	int32 AddXP(int32 Amount);
	bool bEarnedUnsaved = false;
	/** Removes the deployed weapons; returns their names. */
	TArray<FText> LoseDeployedWeapons();
	/** Expedition loss: the bought (paid) gear being worn is gone. Returns its names. No look broadcast (the pawn is
	 *  still on screen; the next level reads the new look). */
	TArray<FText> LoseWornPaidGear();

	UPROPERTY(Transient)
	TObjectPtr<UZSSaveGame> Profile;

	UPROPERTY(Transient)
	TObjectPtr<UCurveTable> LevelCurves;

	bool bHasForceQuitNotice = false;
	FZSRunResult ForceQuitResult;

	static const TCHAR* SlotName;
};
