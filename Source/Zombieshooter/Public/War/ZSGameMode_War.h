#pragma once

#include "CoreMinimal.h"
#include "Raid/ZSGameMode_Raid.h"
#include "War/ZSWar.h"
#include "Profile/ZSProfileTypes.h"
#include "ZSGameMode_War.generated.h"

class AZSWarTown;
class AZSWarOrb;
class UNiagaraComponent;

/**
 * 1947: one mission of the war (Docs/War1947.md). The player and his squad of three drop by jump pack into a field
 * south of a town the other side holds, put down 30 to 40 of them wherever they stand (the number is rolled), kill the
 * commander that brings out, take the intel off him, then hold the landing zone until the ship comes and lift out, with
 * a big reward and whatever was picked up on the way (28 December). Paris is a defence instead. What it did goes into
 * the war: the territory's strength drops, and at zero it changes hands.
 *
 * 20 December: one life (zs.War.Reinforcements 0): going down ends the mission, lost. Walking away from it (back to base,
 * or starting it again) counts as lost too. A win takes 30% off them there, a loss gives them 30% back (and at 100%, they
 * strike one of yours). The hero's level, stats and each gun's level (ZSWarProgress) are put on him as he comes in.
 *
 * Built on the SEAL mission's mode (the soldiers, the squad, men down, the made sounds and the HUD are the same);
 * select it with "?game=War" on /Game/ZS/Maps/L_Raid. Everything on the map is put down in code when the level starts.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSGameMode_War : public AZSGameMode_Raid
{
	GENERATED_BODY()

public:
	AZSGameMode_War();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void InitGameState() override;
	virtual bool IsWar() const override { return true; }
	/** Down: the mission is lost (one life). With zs.War.Reinforcements raised for tests, the next man drops in beside
	 *  the squad until there are none left. */
	virtual bool HandlePlayerDeath(class AZSPlayerCharacter* Player) override;
	/** His side's gun (the one fitted at the outfitter), with its level's long magazine if it has one. */
	virtual TArray<FZSInventoryWeapon> GetLoadoutWeapons() const override;
	virtual void NotifySoldierDied(AZSRaidSoldier* Soldier, AController* Killer) override;
	virtual void SkipInsertion() override;

	/** A codex orb picked up (by him, or one of his squad). */
	void OrbTaken(AZSWarOrb* Orb, bool bByYou);
	EZSWarSide GetSide() const { return Side; }
	AZSWarTown* GetTown() const { return Town; }
	/** Tests ("ZSWar <what> [a]"): see the .cpp. */
	void WarCommand(const FString& What, float A);
	/** A tank is burning (either side's). */
	void TankDestroyed(class AZSWarTank* Tank);
	const TArray<TObjectPtr<class AZSWarTank>>& GetTanks() const { return Tanks; }
	/** The campaign's last mission: the Dread Commander is dead. */
	void LeaderDown(class AZSWarLeader* Dead, AController* Killer);
	/** Your squad shoots at the Dread Commander like any of theirs. */
	virtual AActor* GetExtraEnemy(EZSRaidTeam Team) const override;
	/** ZSWarCampaign::EKind of this mission (0 contract, 1 defend the President, 2 the last mission). */
	uint8 GetKind() const { return Kind; }

	// ---- The debrief (20 December): what the mission did to the war and to the soldier, once it is over ----
	/** The result as applied (empty until the mission is over). */
	const ZSWar::FResult& GetLastResult() const { return LastResult; }
	bool HasResult() const { return bResultApplied; }
	/** "CHAMPAGNE HIT 34%:  66%  >  32%" / "... FELL TO THE REICH" / "... THE PRESIDENT IS IN DANGER" (empty: nothing of yours
	 *  was hit). */
	const FString& GetStrikeLine() const { return StrikeLine; }
	/** "+1,215 XP   LEVEL 3 > 4" (and the carried gun's: "M1 GARAND +380 XP   LEVEL 2"). */
	const FString& GetXPLine() const { return XPLine; }
	const FString& GetGunXPLine() const { return GunXPLine; }

	// ---- The market (20 Dec, evening): loot carried, and banked only if he gets out ----
	/** The hero walked over a piece of loot: he carries it now (lost if he goes down). */
	void LootTaken(class AZSWarLoot* Loot);
	/** A piece of loot on the ground here (Luck 0..2 pushes its rarity up; MinRarity: at least this). */
	void DropLoot(const FVector& Where, float Luck, int32 MinRarity = 0);
	const TArray<FZSValuable>& GetCarriedLoot() const { return CarriedLoot; }
	int32 GetCarriedValue() const;
	/** The debrief: "6 PIECES  $1,240  BANKED" or "$1,240 LOST WITH YOU", and the contract's pay. */
	const FString& GetLootLine() const { return LootLine; }
	const FString& GetPayLine() const { return PayLine; }
	const FString& GetPayParts() const { return PayParts; }
	/** Pick-up notes for the HUD: what, its colour, and when (world seconds). */
	struct FLootNote { FString Text; FLinearColor Color; double At; };
	const TArray<FLootNote>& GetLootNotes() const { return LootNotes; }
	/** The nearest piece of loot on the ground (the test bot picks it up on its way; false: none within MaxDist). */
	bool NearestLoot(const FVector& From, float MaxDist, FVector& Out) const;
	/** Stage 4, the ride up on the packs: nobody has his hands on anything (the pause menu keeps his input off). */
	bool IsLifting() const { return Stage == 4; }
	/** Walking away from a mission under way counts as lost: applies the loss now (once; nothing before the drop or after
	 *  the end). Leaving the level calls it (EndPlay); the pause menu's QUIT GAME should call it before it quits. */
	void ForfeitMission();

protected:
	/** Leaving the mission before it is over (back to base, or starting it again from the pause menu) counts as lost. */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual bool TickIntro(float DeltaSeconds) override;
	virtual void BeginInsertion() override;
	virtual void SpawnSquad() override;
	virtual void SpawnCivilians() override {}
	virtual void SpawnGarrison() override;
	virtual void TickGarrison(float DeltaSeconds) override;
	virtual void StartMission() override;
	virtual void TickMission(float DeltaSeconds) override;
	virtual FString MakeVerdict() const override;
	virtual FVector BotGoal() const override;
	/** The landing zone, not the raid's pickup point. */
	virtual FVector BotExfilGoal() const override { return BotGoal(); }
	/** A flak gun's charge burning within 12 m: out of its reach. */
	virtual bool BotFlee(const FVector& From, FVector& Out) const override;
	virtual const TArray<FVector>& GetAmmoPoints() const override;

private:
	/** A soldier of either side (Team Seal is the player's own, whichever side that is) at a tier, in a role (0 rifle,
	 *  1 submachine gun, 2 machine gun). */
	AZSRaidSoldier* SpawnWarSoldier(EZSRaidTeam Team, const FVector& Where, float Yaw, int32 Tier, int32 GunRole, const FText& CallSign);
	void SetStage(int32 NewStage);
	void UpdateChecklist();
	/** 28 December, the one loop: kill 30-40 of theirs (stage 2), their commander (5), take his intel (7), get out (3, 4). */
	void StartArmour();
	void DropIntel(const FVector& Where);
	/** "Colonel Voss" / "The Dread Commander", and in capitals for the HUD. */
	FString BossSpoken() const;
	FString BossTitle() const;
	FString BossSurname;
	UPROPERTY(Transient) TObjectPtr<AZSWarOrb> Intel;
	bool bIntelTaken = false;
	/** "JOB $2,000   KILLS $1,260 ..." for the debrief. */
	FString PayParts;
	/** Men coming down by jump pack (the squad at the start, the other side's reinforcements): moved down each frame,
	 *  set on their feet when they land. */
	void StartDrop(ACharacter* Who, const FVector& Feet, float Delay, float Height, float Duration);
	void TickDrops();
	void Landed(ACharacter* Who, const FVector& Feet);
	void SendWave(bool bToLandingZone);
	/** Defending the President: the next drop at him, from the second on in two halves on two sides of him; and one such half. */
	void SendAtPresident();
	void DropAtPresident(float Bearing, int32 Count, bool bOtherSide);
	void TickFlak(float DeltaSeconds, const FVector& P, bool bAlive);
	void BlowFlak(int32 Index);
	void Redeploy();
	void StartLift();
	void Finish(bool bWon, const FText& Reason);
	void ApplyWarResult();
	FVector FlakPoint(int32 Index) const;
	/** The nearest orb still on the ground, or else the nearest of the other side still standing (false: neither). */
	bool NearestOrb(const FVector& From, FVector& Out) const;
	bool NearestEnemy(const FVector& From, FVector& Out) const;
	/** The test bot's goal in the garrison: the nearest of theirs, leaving for a minute one it has stood within 5 m of for
	 *  8 s without putting down (inside a wall, up on a roof: nothing it can reach or see). */
	bool NearestEnemyForBot(const FVector& From, FVector& Out) const;
	mutable TWeakObjectPtr<const AZSRaidSoldier> BotGoalSoldier;
	mutable double BotGoalNearSince = -1.0;
	mutable float BotGoalBest = 1.e12f;   // (the nearest the bot has come to that soldier since it last got nearer)
	mutable double BotGoalBestSince = -1.0;
	mutable TArray<TPair<TWeakObjectPtr<const AZSRaidSoldier>, double>> BotGoalSkip;

	UPROPERTY(Transient) TObjectPtr<AZSWarTown> Town;
	UPROPERTY(Transient) TArray<TObjectPtr<class AZSWarTank>> Tanks;
	/** bTheirs: the other side's tank (else ours). Yaw: which way it faces to start. */
	class AZSWarTank* SpawnTank(bool bTheirs, const FVector2D& At, float Yaw, const TArray<FVector2D>& Route);
	bool bEnemyArmour = false;
	// ---- The armour battle (tanks-r4, 20 Dec): each side's tanks up to zs.War.OurTanks / TheirTanks, sent to posts down
	// the street and the square, moved on now and then; the lost replaced from a reserve (zs.War.OurReserve / TheirReserve).
	/** Called from TickMission: sends replacements when due, moves tanks that have held a post a while to another. */
	void TickArmour();
	/** One of a side's tanks into the fight: from its side's end of town, along the open streets, to a free post. */
	class AZSWarTank* SendTank(bool bTheirs, bool bFirst);
	/** A route from From to a post along the open streets (the main street's middle, then across to it). */
	TArray<FVector2D> ArmourRoute(bool bTheirs, const FVector2D& From, int32 PostIndex) const;
	int32 FreePost(bool bTheirs, const class AZSWarTank* For) const;
	bool bArmourBattle = false;
	double NextArmourTick = 0.0;
	double ArmourDueAt[2] = { -1.0, -1.0 };
	int32 ArmourReserve[2] = { 0, 0 };
	int32 ArmourSent[2] = { 0, 0 };
	/** When the squad last said where the gate's last defenders are. */
	double LastGateCall = 0.0;
	/** Theirs this near the gate (2D, cm) keep it from being taken. */
	static constexpr float GateClearRadius = 2600.f;
	UPROPERTY(Transient) TArray<TObjectPtr<AZSWarOrb>> Orbs;
	UPROPERTY(Transient) TArray<TObjectPtr<UNiagaraComponent>> Thrusters;
	/** The blasts' and tanks' effects, loaded as the mission starts and held, so the first of each is not a hitch. */
	UPROPERTY(Transient) TArray<TObjectPtr<UObject>> WarmFX;
	/** The loot, blood and bodies loading in the background from the moment the level opens (ZSWarPreload; QA round 5). */
	TSharedPtr<struct FStreamableHandle> PreloadHandle;
	UPROPERTY(Transient) TObjectPtr<class ACameraActor> DropCam;

	EZSWarSide Side = EZSWarSide::US;
	FName Territory;
	/** ZSWarCampaign::EKind: 0 a contract, 1 defend the President (stage 6), 2 the last mission (stage 5: the Dread Commander). */
	uint8 Kind = 0;
	UPROPERTY(Transient) TObjectPtr<class AZSWarLeader> Leader;
	UPROPERTY(Transient) TObjectPtr<AZSRaidSoldier> President;
	void SpawnLeader();
	void SpawnPresident();
	/** Defending the President: the drops sent at him so far, when he went down (below zero: on his feet). */
	int32 DefendWavesSent = 0;
	/** The drop's other half: how many men (0 = none due), when, and from what bearing off him (degrees). */
	int32 DefendSecondMen = 0;
	double DefendSecondAt = 0.0;
	float DefendSecondBearing = 0.f;
	double PresidentDownAt = -1.0;
	float PresidentLow = 1.f;   // (the least life he has had left, 0..1: for the log)
	/** Round 6 (main): since when only the last few of their drops are left with none of them falling (below zero: not
	 *  now), how many that is, and when the squad last said where. */
	double DefendStragglersSince = -1.0;
	int32 DefendStragglersLeft = 0;
	double LastStragglerCall = -100.0;
	bool bCalledLeaderHalf = false;
	/** (Since 28 December a mission runs 2, 5, 7, 3, 4: the hunt, their commander, his intel, the landing zone, out. 0 the gate and
	 *  1 the flak guns are only reached by tests.) 6 holding the drops off the President (defending him). */
	int32 Stage = -1;
	struct FDrop
	{
		TWeakObjectPtr<ACharacter> Who;
		TWeakObjectPtr<UNiagaraComponent> Thruster;
		FVector From = FVector::ZeroVector;
		FVector Feet = FVector::ZeroVector;
		double Start = 0.0;
		float Duration = 6.f;
		bool bLanded = false;
	};
	TArray<FDrop> Drops;
	/** The descent at the start: when the player's own boots touched, and the beats after it. */
	double YouLandedAt = -1.0;
	int32 DescentBeat = 0;
	/** The other side's men, by tier (for the orbs they carry). */
	TMap<TWeakObjectPtr<AZSRaidSoldier>, int32> Tiers;

	// ---- Round 4: who fights (ZSWar::PickTier; the owner: "the big guys tier 4, way less of them, more allies") ----
	/** A tier for one of theirs (bTheirs) or ours, from the side's mix; theirs past zs.War.KnightsMax knights: tier 3. */
	int32 PickWarTier(bool bTheirs, FRandomStream& Rng);
	/** Men sent in so far, by tier (1-4): theirs, and the infantry fighting beside you (not your squad). */
	int32 TheirTiers[5] = { 0, 0, 0, 0, 0 };
	int32 OurTiers[5] = { 0, 0, 0, 0, 0 };
	/** "War units: theirs T1 20 T2 11 T3 4 T4 1 (36), 31 standing; ours ..." in the log. */
	void LogUnits(const TCHAR* When) const;
	double NextUnitsLog = 0.0;
	/** The US infantry fighting in the town beside you (zs.War.Allies sections of zs.War.AllySize): each section keeps
	 *  round a marker the mission moves up the street with the fight (they follow it as your squad follows you, take
	 *  cover and fight from it); a section gone is replaced by a fresh one dropped in behind you (zs.War.AllyDrops). */
	struct FAllySection
	{
		TArray<TWeakObjectPtr<AZSRaidSoldier>> Men;
		/** -1 the west side of the street, +1 the east, 0 the middle. */
		float Lane = 0.f;
		/** How far ahead of you (cm along the street) its marker goes. */
		float Lead = 0.f;
		double GoneSince = -1.0;
		int32 Number = 0;
	};
	TArray<FAllySection> Allies;
	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> AllyMarkers;
	int32 AllySectionsSent = 0;
	/** Set while one of those infantry is being made (SpawnWarSoldier tunes him as infantry, not as your squad). */
	bool bSpawningAlly = false;
	int32 AllyKills = 0;
	int32 AlliesLost = 0;
	double NextAllyTick = 0.0;
	void SpawnAllies();
	void SpawnAllySection(int32 Index, bool bLate);
	void TickAllies();
	/** Where a section's marker goes now (false: nowhere new). */
	bool AllyMarkerPlace(const FAllySection& Section, FVector& OutAt, float& OutYaw) const;
	bool IsAlly(const AZSRaidSoldier* S) const;
	/** "ZSWar lineup [m]" (tests): the Reich's four tiers and ours, side by side, posed, in front of the camera. */
	void SpawnLineup(float Distance, bool bTheirsOnly);
	/** The flak guns: the charge being set (seconds held), when it goes off (0: not set), and whether it has. */
	float FlakHeld[2] = { 0.f, 0.f };
	double FlakFuseAt[2] = { 0.0, 0.0 };
	bool bFlakDown[2] = { false, false };
	double NextWave = -1.0;
	int32 WavesSent = 0;
	bool bWaveFromEast = false;
	double LiftStart = -1.0;
	bool bResultApplied = false;
	bool bCalledHalf = false;
	bool bCalledQuota = false;
	bool bCalledOrbs = false;
	double LastProgress = 0.0;
	/** The squad's places whose man was lost (a tier 1 man takes the place). */
	TArray<int32> LostPlaces;
	FTimerHandle RedeployTimer;
	FVector RedeployFeet = FVector::ZeroVector;

	// ---- 20 December: one life, the soldier's level ----
	/** The hero's level, stats and guns' levels put on him: his legs once per body, each gun once as it comes to hand
	 *  (the one he carried in, and any picked up). */
	void TuneHero(class AZSPlayerCharacter* Me);
	TWeakObjectPtr<class AZSPlayerCharacter> TunedBody;
	TArray<TWeakObjectPtr<class AZSWeaponBase>> TunedGuns;
	/** His own kills, and by which gun (each gun's experience). */
	int32 YourKills = 0;
	TMap<FName, int32> GunKills;
	/** He went down (one life): the debrief says so. */
	bool bYouWentDown = false;
	/** Walked away before it was over (EndPlay): applied as a loss. */
	bool bAbandoned = false;
	ZSWar::FResult LastResult;
	FString StrikeLine;
	FString XPLine;
	FString GunXPLine;
	TArray<FZSValuable> CarriedLoot;
	TArray<FLootNote> LootNotes;
	UPROPERTY(Transient) TArray<TObjectPtr<class AZSWarLoot>> LootOnGround;
	FString LootLine;
	FString PayLine;
	/** The test bot: when it first went for each piece of loot (it gives up on one it has not reached in 15 s). */
	mutable TMap<TWeakObjectPtr<class AZSWarLoot>, double> BotLootSince;
};
