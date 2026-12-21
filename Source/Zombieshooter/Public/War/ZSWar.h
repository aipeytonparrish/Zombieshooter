#pragma once

#include "CoreMinimal.h"

struct FZSWarState;
struct FRandomStream;
class UObject;

/** Who you fight for in 1947. (Saved as a byte in FZSWarState::Side.) */
enum class EZSWarSide : uint8
{
	None = 0,
	US = 1,
	Reich = 2,
};

/**
 * 1947: the futuristic Second World War (Docs/War1947.md). The data the war game is built from: the two sides, their
 * soldiers by tier (a man at tier 1, mostly machine at tier 4), their guns and the colour of their fire (the United
 * States blue, the Reich red), the territories of the war map and who holds them, the codex orbs, and the briefings.
 * The mission itself is AZSGameMode_War; the menus are ZSWarMenus.
 */
namespace ZSWar
{
	/** zs.War (1, the default): the front end and PLAY are the war's. 0 brings back the SEAL game's. */
	ZOMBIESHOOTER_API bool IsOn();

	ZOMBIESHOOTER_API EZSWarSide Enemy(EZSWarSide Side);
	ZOMBIESHOOTER_API FString SideName(EZSWarSide Side);        // "UNITED STATES" / "THE REICH"
	ZOMBIESHOOTER_API FString ArmyName(EZSWarSide Side);        // "the US Vanguard" / "the Reich's Second Wave"
	/** The side's colour on the map and the HUD (flat), and of its fire (bright enough to glow). */
	ZOMBIESHOOTER_API FLinearColor SideColor(EZSWarSide Side);
	ZOMBIESHOOTER_API FLinearColor BoltColor(EZSWarSide Side);

	// ---- Soldiers ----
	constexpr int32 MaxTier = 4;
	/** ZSCharacterCatalog::Bodies() index for a side's soldier of a tier. */
	ZOMBIESHOOTER_API int32 BodyFor(EZSWarSide Side, int32 Tier);
	/** How much harder than a man a tier is to put down, and how much bigger it stands. */
	ZOMBIESHOOTER_API float ToughnessFor(int32 Tier);
	ZOMBIESHOOTER_API float ScaleFor(EZSWarSide Side, int32 Tier);
	ZOMBIESHOOTER_API FString TierName(EZSWarSide Side, int32 Tier);
	/** Codex orbs to raise a soldier to this tier. */
	ZOMBIESHOOTER_API int32 TierCost(int32 Tier);

	// ---- Round 4: who fights (the owner: "normal German soldiers... the big guys tier 4, way less of them, more allies") ----
	/** A tier for a soldier of that side, from its mix (zs.War.ReichMix "55 30 12 4", zs.War.AllyMix "50 30 15 5": weights
	 *  of tiers 1-4). Hold 0..1: how hard the Reich holds the ground - the plate (tiers 3 and 4) thins where it is weak. */
	ZOMBIESHOOTER_API int32 PickTier(EZSWarSide Side, FRandomStream& Rng, float Hold = 1.f);
	/** The same mix kept close over a mission: the tier most behind its share of those sent so far (Sent[1..4]), with
	 *  zs.War.MixJitter of luck. Tiers above TopTier (at their cap) are left out. */
	ZOMBIESHOOTER_API int32 PickTierEven(EZSWarSide Side, FRandomStream& Rng, float Hold, const int32 (&Sent)[MaxTier + 1], int32 TopTier = MaxTier);
	/** The gun a tier carries, by its role (0 rifle, 1 submachine gun, 2 machine gun): the Reich's machine knights and most
	 *  iron guards carry the MG 42, a grenadier mostly the rifle. */
	ZOMBIESHOOTER_API int32 PickRole(EZSWarSide Side, int32 Tier, FRandomStream& Rng);
	/** How much harder a tier of the other side hits (times zs.Raid.EnemyDamage), and how straight it shoots. */
	ZOMBIESHOOTER_API float DamageFor(int32 Tier);
	ZOMBIESHOOTER_API float HitChanceFor(bool bTheirs, int32 Tier);
	/** The most machine knights (tier 4) the Reich puts into one mission (zs.War.KnightsMax). */
	ZOMBIESHOOTER_API int32 KnightsMax();
	/** The side's guns: 0 rifle, 1 submachine gun, 2 machine gun. */
	ZOMBIESHOOTER_API FName GunFor(EZSWarSide Side, int32 Role);
	ZOMBIESHOOTER_API TArray<FName> GunsOf(EZSWarSide Side);
	/** Whose make a gun is, which is the colour it fires whoever holds it: the US's blue-lit guns (and the G41 the US took
	 *  and refitted blue), the Reich's red-lit ones. None for any gun that is not the war's. */
	ZOMBIESHOOTER_API EZSWarSide GunSide(FName ItemId);
	/** The colour a gun's rounds and muzzle flash burn: its own make's (a Reich rifle picked up by an American fires red);
	 *  a gun that is not the war's burns Fallback's colour. */
	ZOMBIESHOOTER_API FLinearColor GunBolt(FName ItemId, EZSWarSide Fallback);
	/** The player's call sign, his squad's names, his headquarters' and the squad's. */
	ZOMBIESHOOTER_API FString LeaderName(EZSWarSide Side);   // "VANGUARD ONE"
	ZOMBIESHOOTER_API FString SquadName(EZSWarSide Side);    // "VANGUARD"
	ZOMBIESHOOTER_API FString HQName(EZSWarSide Side);       // "BEACON"
	ZOMBIESHOOTER_API const TCHAR* MateName(EZSWarSide Side, int32 Index);

	// ---- The war map ----
	struct FTerritory
	{
		FName Id;
		const TCHAR* Name;
		const TCHAR* Country;
		double Lat, Lon;
		/** Who holds it when the war starts. */
		EZSWarSide Start;
		/** The heart of the Reich (taking it ends the war). */
		bool bCapital = false;
	};
	ZOMBIESHOOTER_API const TArray<FTerritory>& Territories();
	ZOMBIESHOOTER_API const FTerritory* FindTerritory(FName Id);
	/** Pairs of territories that border each other (the map's lines; where an attack can go). */
	ZOMBIESHOOTER_API const TArray<TPair<FName, FName>>& Borders();
	ZOMBIESHOOTER_API bool Borders(FName A, FName B);

	/** The profile's war state, filled in with the war's opening position the first time (null: no profile). */
	ZOMBIESHOOTER_API FZSWarState* State(const UObject* WorldContext);
	/** The side being played (-ZSWarSide=US / Reich in tests; else the profile's; else the United States). */
	ZOMBIESHOOTER_API EZSWarSide PlayerSide(const UObject* WorldContext);
	ZOMBIESHOOTER_API EZSWarSide HolderOf(const FZSWarState& War, FName Territory);
	ZOMBIESHOOTER_API float StrengthOf(const FZSWarState& War, FName Territory);
	/** Held by the other side and on a border with one of yours: a mission can be run there. */
	ZOMBIESHOOTER_API bool CanAttack(const FZSWarState& War, EZSWarSide Side, FName Territory);
	/** The territory the next mission goes to (-ZSWarTerritory= in tests; the one chosen on the map; the first that can be attacked). */
	ZOMBIESHOOTER_API FName MissionTerritory(const UObject* WorldContext);
	/** The squad's tiers (always three; an empty place is a tier 1 man). */
	ZOMBIESHOOTER_API int32 RosterTier(const FZSWarState& War, int32 Index);

	/** What a mission does to the holder's strength where it was fought (20 December): a win takes zs.War.WinTake (30)
	 *  off, a loss gives zs.War.LossGive (30) back, up to 100. */
	ZOMBIESHOOTER_API float WinTake();
	ZOMBIESHOOTER_API float LossGive();

	/** What a mission did to the war, written into the profile (and saved, unless this is a test launch). */
	struct FResult
	{
		FName Territory;
		bool bWon = false;
		int32 Kills = 0;
		int32 Orbs = 0;
		/** The squad's places whose man was lost (they come back as tier 1 men). */
		TArray<int32> Lost;
		// Filled in: the holder's strength before and after, and whether it changed hands.
		float StrengthBefore = 0.f;
		float StrengthAfter = 0.f;
		bool bTaken = false;
		bool bTheirs = true;   // (the territory was the enemy's going in; a contract in your own leaves your hold as it was)
		// The campaign (ZSWarCampaign): what kind of mission it was, what the contract paid (nothing since 20 December:
		// gear is unlocked by level), where the Reich struck back, and whether the war ended (won: the Dread Commander is
		// dead; lost: the President is).
		uint8 Kind = 0;
		int32 Credits = 0;
		FName Struck;
		bool bWarWon = false;
		bool bWarLost = false;

		// ---- 20 December: one life, levels ----
		/** The mission was walked away from (back to base, or started again): it counts as lost. */
		bool bAbandoned = false;
		/** The player's own kills (the rest of Kills are his squad's), and the objectives done (the checklist's lines). */
		int32 YourKills = 0;
		int32 Objectives = 0;
		/** Kills by the player with each gun (catalog id), and the gun he went in with (it gets a share of the mission). */
		TMap<FName, int32> GunKills;
		FName Carried;
		/** A loss where they already stood at 100%: they struck one of yours (Struck): its strength before and after, how
		 *  much the strike took, whether it fell to them, and whether it was the President's city (it cannot fall: he is in
		 *  danger instead, and the next mission is to defend him). */
		float StruckBefore = 0.f;
		float StruckAfter = 0.f;
		float StruckHit = 0.f;
		bool bStruckFell = false;
		bool bPresidentHit = false;
		/** Experience (ZSWarProgress::Award): the mission's, the soldier's level before and after, and the carried gun's. */
		int32 XP = 0;
		int32 LevelBefore = 1;
		int32 LevelAfter = 1;
		int32 GunXP = 0;
		int32 GunLevelBefore = 1;
		int32 GunLevelAfter = 1;
	};
	ZOMBIESHOOTER_API void ApplyResult(const UObject* WorldContext, FResult& Result);

	// ---- The briefing ----
	struct FBriefPage
	{
		FString Head;
		TArray<FString> Paras;
		FString Caption;
	};
	/** The three pages read before a mission (side, territory, the numbers the mission will ask for). Reinforcements is 0
	 *  in the campaign (one life: going down loses the mission); tests can raise zs.War.Reinforcements. */
	ZOMBIESHOOTER_API TArray<FBriefPage> Briefing(EZSWarSide Side, FName Territory, float Strength, int32 Quota, int32 OrbsWanted, int32 Reinforcements);
}
