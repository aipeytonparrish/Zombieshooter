#pragma once

#include "CoreMinimal.h"
#include "Core/ZSGameMode_Sandbox.h"
#include "GameFramework/GameStateBase.h"
#include "Profile/ZSProfileTypes.h"
#include "ZSGameMode_Raid.generated.h"

class AZSRaidTerrain;
class AZSRaidSoldier;
class AZSRaidCivilian;
class AZSRaidCompound;
class APlayerStart;
enum class EZSRaidTeam : uint8;

/** Where the mission stands. */
UENUM()
enum class EZSRaidPhase : uint8
{
	/** The commander's briefing, before anything. */
	Briefing,
	/** The ride in and the dismount. */
	Insertion,
	/** On foot from the drop-off to the compound. */
	Approach,
	/** Inside the wall: find the Broker. */
	Assault,
	/** The Broker is down: stand over him and make sure. */
	Confirm,
	/** Confirmed: get to the extraction point. */
	Exfil,
	Success,
	Failed,
};

/** What the team leader has told his three partners to do. */
UENUM()
enum class EZSRaidOrder : uint8
{
	/** Move with me, in formation. */
	Follow,
	/** Stay where you are. */
	Hold,
	/** Go to the place I am looking at and hold it. */
	MoveUp,
	/** Stack on the way in I am looking at, then go through it and take what is on the other side. */
	Breach,
};

/** One partner, as the HUD shows him. */
struct FZSRaidMate
{
	enum EStatus : uint8 { OnYou, Holding, Moving, Contact, InCover, Reloading, Down, Lost };
	FString Name;
	/** The man himself (for where he is this frame), and where he was at the last squad think. */
	TWeakObjectPtr<const AZSRaidSoldier> Man;
	FVector Where = FVector::ZeroVector;
	float Health = 1.f;
	uint8 Status = OnYou;
	bool bUp = true;
	/** Down but not lost: the seconds he has left. */
	float BleedLeft = 0.f;
	/** How many times he has been shot down. */
	int32 TimesDown = 0;
};

/** What the debrief reads: how the mission went, counted as it happened. Times are mission seconds (below zero: never). */
struct FZSRaidTally
{
	float GateTime = -1.f;       // inside the wall
	float JackpotTime = -1.f;    // the Broker confirmed
	float AlarmAt = -1.f;        // the compound stood to
	int32 Rounds = 0;            // fired by the team leader
	int32 RoundsOnTarget = 0;    // ...that hit one of theirs
	int32 HitsTaken = 0;
	int32 OwnFire = 0;           // his rounds and grenades into his own men
	int32 MenDown = 0;           // times a partner was shot down
	int32 HelpedByYou = 0;
	int32 HelpedByTeam = 0;
	int32 YourGrenades = 0;
	int32 TheirGrenades = 0;
	int32 PatrolTotal = 0;       // the men who came back in off the desert
	int32 PatrolDown = 0;
};

/** What the raid's HUD and tests read. Filled in by AZSGameMode_Raid. */
class UAudioComponent;
namespace ZSRaidAudio
{
	/** The mission's made desert wind on its own (the SEAL front end), at this loudness (1 = a steady breeze). */
	ZOMBIESHOOTER_API UAudioComponent* StartWindBed(UObject* Owner, float Loudness, float DroneShare = 1.f);
}

UCLASS()
class ZOMBIESHOOTER_API AZSGameState_Raid : public AGameStateBase
{
	GENERATED_BODY()

public:
	/** Seconds since the team's boots hit the sand. */
	UPROPERTY(BlueprintReadOnly, Category = "ZS|Raid") float MissionTime = 0.f;

	EZSRaidPhase Phase = EZSRaidPhase::Approach;
	/** What the team is doing now, and where (the HUD's marker). */
	FText Objective;
	FText ObjectiveLabel;
	FVector ObjectivePoint = FVector::ZeroVector;
	bool bObjectivePoint = false;
	int32 GuardsTotal = 0;
	int32 GuardsDown = 0;
	int32 SquadTotal = 0;
	int32 SquadUp = 0;
	bool bBrokerDown = false;
	bool bConfirmed = false;
	/** Who put the Sarab Network's men down: the team leader, or his partners. */
	int32 KillsByYou = 0;
	int32 KillsBySquad = 0;
	/** The compound has been stood to (gunfire, or a guard who saw the team). */
	bool bAlarm = false;
	/** When the objective last changed (world seconds): the HUD announces each new one, and ticks off the one before. */
	float ObjectiveTime = -100.f;
	FText PrevObjective;
	/** The Broker confirmed: his ledger (the intel) to take before the team leaves. */
	bool bIntelStep = false;
	bool bIntelTaken = false;
	/** 0..1 while standing over the Broker. */
	float ConfirmProgress = 0.f;
	/** Helping a downed partner up: 0..1, and what the bar says. */
	float HelpProgress = 0.f;
	FString HelpLabel;
	/** A grenade of theirs in the air or on the ground. */
	TWeakObjectPtr<AActor> LiveGrenade;
	/** What that bar is counting (empty: confirming the target). */
	FString ProgressLabel;
	/** The truck on the way out: seconds until it is at the point (while rolling), and there. */
	float MuleEta = -1.f;
	bool bMuleWaiting = false;
	/** Jobs nobody ordered (the SEAL raid): small marks on the HUD while they are near and not done. */
	struct FSideJob { FVector At = FVector::ZeroVector; FString Label; bool bOn = false; };
	TArray<FSideJob> SideJobs;
	// ---- What he earns while he is out there (AZSGameMode_Seal::CountXP; drawn by AZSHUD::DrawXP) ----
	/** The last lot of XP: how much (kills close together add up), and when. */
	int32 XPPop = 0;
	double XPPopTime = -100.0;
	/** The level he began the raid with, and the last one he made in it, with its rank; a new rank is said louder than a level. */
	int32 LevelBefore = 0;
	int32 LevelMade = 0;
	double LevelTime = -100.0;
	bool bNewRank = false;
	// ---- The city and the rooftop (AZSGameMode_City, AZSGameMode_Roof): drawn by AZSHUD::DrawOps ----
	/** A clock that runs out (world seconds; below zero: none), and what happens then. */
	double OpsClockEnd = -1.0;
	FString OpsClockLabel;
	/** What is known of the man they are after, a line each; and the last word on the one in the sights (1 it is him, -1 it is not). */
	TArray<FString> OpsNotes;
	/** What the end page says of this operation in place of the valley's Quartermaster and alarm: what, how it went, and was that good. */
	struct FOpsFact { FString What, How; bool bGood = true; };
	TArray<FOpsFact> OpsFacts;
	FString OpsVerdict;
	int32 OpsVerdictKind = 0;
	double OpsVerdictTime = -100.0;
	/** The man in the crowd who has been named (the HUD stops calling him a civilian). */
	TWeakObjectPtr<AActor> OpsNamed;
	/** ProgressLabel asks for a button; E and the pad's X do that here, and nothing else. */
	bool bProgressAsk = false;
	/** The label says something that no button answers (and so takes none away from him). */
	bool bProgressSay = false;
	/** Kuwait: the case went off with all of them in the building (the end page must not say they are still up). */
	bool bBlownUp = false;
	bool bFolkLost = false;      // (the bomb went off among the people)
	/** The part of the city his telephone was last heard in. */
	FVector OpsArea = FVector::ZeroVector;
	float OpsAreaRadius = 0.f;
	/** The rooftop: the wind (m/s, the way it blows), and what the rangefinder says (m; 0 = nothing). */
	bool bOpsWind = false;
	FVector OpsWind = FVector::ZeroVector;
	float OpsRange = 0.f;
	/** ...the hold worked out for him (STANDARD only), in mils: down, and into the wind. */
	FVector2D OpsHold = FVector2D::ZeroVector;
	bool bOpsHold = false;
	/** When the team got in the truck (the mission's last picture). */
	float OutroTime = -100.f;
	/** The last thing said on the radio, and when (world seconds). */
	FString RadioWho;
	FString RadioLine;
	float RadioTime = -100.f;
	/** How long the line is being said (0: no recording). Its subtitle stays at least that long. */
	float RadioFor = 0.f;
	/** A guard's shout close enough to hear, as a subtitle in translation (the HUD, above the radio), and when. */
	FString ShoutLine;
	float ShoutTime = -100.f;
	/** The last code word passed to the commander. */
	FString CodeWord;
	FString CodeWordMeaning;
	float CodeWordTime = -100.f;
	/** When the mission ended (world seconds), and the line under the result. */
	float EndTime = -1.f;
	FText EndReason;
	/** Not yet decided whether there is a briefing (the first moments of the level): the screen stays black. */
	bool bIntroPending = true;
	/** The briefing: which page, when it was turned to, and how long it takes to read out. */
	static constexpr int32 BriefingPages = 3;
	int32 BriefingPage = 0;
	float BriefingPageTime = 0.f;
	float BriefingPageReadTime = 0.f;
	/** When the ride in began, and when its picture began to give way to the player's own eyes. */
	float InsertionTime = -100.f;
	float InsertionOutTime = -100.f;
	/** The SEAL raid's ride: how much of the hold that skips it is done (0..1). */
	float SkipHold = 0.f;
	/** The ride's one decision: what is asked, when it was, and what he said (0 nothing yet, 1 fire, 2 hold). */
	FString RideAsk;
	float RideAskTime = -100.f;
	int32 RideAnswer = 0;
	/** The team is on the ground (the ride's last shot). */
	bool bDismounted = false;
	/** The squad's standing order, where it points, and when it was given. */
	EZSRaidOrder SquadOrder = EZSRaidOrder::Follow;
	FVector OrderPoint = FVector::ZeroVector;
	float OrderTime = -100.f;
	/** The three partners, for the HUD's squad panel and the tags over their heads. */
	TArray<FZSRaidMate> Mates;
	/** When the compound's alarm went up (seconds; below zero: it has not). */
	float AlarmTime = -100.f;
	/** The breach's flashbang: when and where it went off (the HUD whites out the screen of whoever was facing it). */
	float FlashTime = -100.f;
	/** How hard the last flashbang whites your screen out (1; less when it was your own team's breach and you knew). */
	float FlashGlare = 1.f;
	FVector FlashWhere = FVector::ZeroVector;
	/** When Kestrel One went down (below zero: he has not): the camera rises off him before the debrief. */
	float DeathCamTime = -100.f;
	/** Checkpoints: when the last one was taken (the "CHECKPOINT" notice), when Kestrel One last went down with one to
	 *  go back to (the death camera, black, and back in it: RetrySpan seconds in all), and how often. */
	float CheckpointTime = -100.f;
	float RetryDeathTime = -100.f;
	int32 Retries = 0;
	static constexpr float RetryAt = 3.6f;
	static constexpr float RetrySpan = 5.2f;
	bool IsRetrying(float Now) const { return RetryDeathTime > 0.f && Now - RetryDeathTime < RetrySpan; }
	/** Rules of engagement: civilians hurt and killed (by anyone), the leader's own rounds in them, when the team
	 *  last shouted "check fire", and whether the operation was called off for it. */
	int32 CiviliansHurt = 0;
	int32 CiviliansKilled = 0;
	int32 CivilianHitsByYou = 0;
	/** How many more may be hit before it is over (the warning on the screen says it). */
	int32 CheckFiresLeft = 1;
	/** Rounds of his that went past a bystander. */
	int32 NearMisses = 0;
	float CheckFireTime = -100.f;
	bool bRulesBroken = false;
	/** Called off for a dead civilian (else for rounds into them after the warning). */
	bool bCivilianKilled = false;
	/** A guard has seen the team (the alarm proper follows a few seconds later). */
	bool bSpotted = false;
	/** 0 quiet, 1 suspicious (someone has gone to look), 2 spotted, 3 alerted (everyone stands to), 4 lockdown. */
	int32 AlarmStage = 0;
	/** The lake: the light on him and the noise he makes, 0..1 (below zero: no such thing here); how near somebody is to calling it in; the men marked. */
	float StealthLight = -1.f;
	float StealthNoise = 0.f;
	float StealthKnown = 0.f;
	/** Who it is that calls it in: he has to be found before he is done. */
	TWeakObjectPtr<AActor> StealthCaller;
	struct FStealthMark { TWeakObjectPtr<AActor> Man; bool bReady = false; };
	TArray<FStealthMark> StealthMarks;
	/** The hospital: the case he is bent over - its wires as they lie (Turn: which one it was, once cut), and what is known about them. */
	struct FDefuse
	{
		struct FWire { FString Name; FLinearColor Colour; FVector At; int32 Turn = 0; };
		struct FNote { FString Text; bool bFound = false; };
		bool bOn = false;
		int32 Chosen = 0, Mistakes = 0, Missing = 0;
		double FlashAt = -1.0;
		TArray<FWire> Wires;
		TArray<FNote> Notes;
	};
	FDefuse Defuse;
	/** The garrison's ammunition (where the leader can fill up), and whether he has any use for it just now. */
	TArray<FVector> AmmoPoints;
	bool bAmmoWanted = false;
	/** Round 6: the spare ammunition is unlimited (zs.Ammo.Unlimited), so the ammunition points only give grenades back. */
	bool bAmmoGrenadesOnly = false;
	/** The debrief: the count, and the commander's last word. */
	FZSRaidTally Tally;
	FString Verdict;

	// ---- Names the HUD shows (the SEAL mission's unless the war's game mode sets its own) ----
	FString OperationName = TEXT("OPERATION EMBER TIDE");
	FString LeaderName = TEXT("KESTREL ONE");
	FString TeamName = TEXT("KESTREL");
	FString HQName = TEXT("ANCHOR");
	FString InsertionPlace = TEXT("SOUTHERN AFGHANISTAN");
	FString InsertionClock = TEXT("18:38 LOCAL");

	// ---- 1947 (AZSGameMode_War) ----
	bool bWar = false;
	/** The side played (an EZSWarSide byte) and the territory fought over. */
	uint8 WarSide = 0;
	FName WarTerritory;
	FString WarTerritoryName;
	/** The other side's strength in the territory when the mission began, and now (each kill takes a little off). */
	float WarStrengthStart = 100.f;
	float WarStrength = 100.f;
	/** The garrison to break, and the orbs to bring out. */
	int32 WarKills = 0;
	int32 WarQuota = 0;
	int32 WarOrbs = 0;
	int32 WarOrbsWanted = 0;
	int32 WarFlakDown = 0;
	int32 WarFlakTotal = 2;
	bool bWarCheckpointTaken = false;
	/** Drops left to put the player back in after he goes down. */
	int32 WarReinforcements = 0;
	int32 WarReinforcementsUsed = 0;
	/** When he went down and is waiting for the next drop (seconds; below zero: not waiting). */
	float WarRedeployTime = -100.f;
	/** The extraction: seconds left until the ship is overhead (below zero: not called). */
	float WarExtractLeft = -1.f;
	/** 1947: you are at a flak gun setting a charge (the bar under the crosshair is that, not the landing zone's hold). */
	bool bWarSettingCharge = false;
	/** The campaign's health bars, top middle (below zero: none): the Dread Commander's (the last mission), and the
	 *  President's (defending him). 0..1. */
	float WarBossHealth = -1.f;
	FString WarBossName;
	float WarVipHealth = -1.f;
	FString WarVipName;
	/** The checklist the HUD shows under the objective (each line, and whether it is done). */
	TArray<TPair<FString, bool>> WarChecklist;
	/** The descent's moments: when the squad jumped, and when they landed (the HUD's titles). */
	float WarJumpTime = -100.f;
	/** The debrief's war line: what the mission did to the territory. */
	FString WarOutcome;
	/** The briefing's pages (head, paragraphs, caption), from ZSWar::Briefing. */
	TArray<FString> WarBriefHeads;
	TArray<TArray<FString>> WarBriefParas;
	TArray<FString> WarBriefCaptions;
};

/**
 * Operation Ember Tide: the Navy SEAL team's one mission (Docs/SealMission.md). Third person, close over the shoulder.
 *
 * Built on the sandbox mode, not on survival: no rounds, no zombies, and no deployed "at risk" run - the guns come from
 * the player's active loadout and nothing is lost on death. Select it with "?game=Raid" on /Game/ZS/Maps/L_Raid.
 * The desert, the dusk and (later builds) the compound and everyone in it are built in code when the level starts.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSGameMode_Raid : public AZSGameMode_Sandbox
{
	GENERATED_BODY()

public:
	AZSGameMode_Raid();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual void Tick(float DeltaSeconds) override;
	/** The team leader going down ends the mission (no respawn). */
	virtual bool HandlePlayerDeath(class AZSPlayerCharacter* Player) override;
	/** 1947's mission (AZSGameMode_War) rather than the SEAL raid. */
	virtual bool IsWar() const { return false; }

	// ---- The mission ----
	bool IsMissionOver() const;
	/** Aboard the truck and leaving: the last shot before the debrief (nobody has his hands on anything). */
	bool IsOutro() const { return ExfilStage >= 3; }
	/** From the end screen: back to the bunker, or (bAgain) the mission again. Ignored until the screen is up. */
	void LeaveEndScreen(bool bAgain);
	/** Where the Broker is (alive: where he stands; dead: where his body lies). */
	FVector GetBrokerLocation() const;
	const TArray<TObjectPtr<AZSRaidSoldier>>& GetSquad() const { return Squad; }

	// ---- Civilians and the rules of engagement (ZSRaidCivilians.cpp) ----
	/** A civilian hit (bKilled: killed) by By's fire. The leader's rounds: a "check fire" the first time, the end of
	 *  the operation after that or for a death (zs.Raid.CheckFires). */
	virtual void CivilianHurt(AZSRaidCivilian* Civilian, AController* By, bool bKilled);
	/** A living civilian within Margin of the line From -> To (short of To): the team holds its fire. */
	bool IsCivilianInLine(const FVector& From, const FVector& To, float Margin) const;
	/** What their rounds and blasts do to the player, times this: 0.75 on STANDARD in the SEAL theatre, else 1. */
	static float LeaderHurt();
	/** The test player: would a round at this man, or one that misses him, hurt somebody who has nothing to do with it? Up to the first wall behind him. */
	bool BotFoul(const FVector& From, const FVector& At) const;
	const TArray<TObjectPtr<AZSRaidCivilian>>& GetCivilians() const { return Civilians; }

	// ---- The squad as a team (ZSRaidSquad.cpp) ----
	/** Where this partner belongs right now, and the way he watches when the team has stopped. False: not placed. */
	/** The man sent to open a shut door for the leader: his place is at the door, whatever the order (AZSGameMode_Seal::TickDoor). */
	bool IsDoorMan(const AZSRaidSoldier* Soldier) const { return Soldier && DoorMan.Get() == Soldier; }
	TWeakObjectPtr<AZSRaidSoldier> DoorMan;
	FVector DoorManAt = FVector::ZeroVector;
	float DoorManYaw = 0.f;
	bool GetSquadSlot(const AZSRaidSoldier* Soldier, FVector& OutSlot, float& OutFaceYaw, bool* bOutGood = nullptr) const;
	/** The team leader is crouch-walking: so do they. */
	bool IsLeaderLow() const { return bSquadLeaderLow; }
	/** The leader is moving at more than a walk: the team runs. */
	bool IsSquadRunning() const { return bSquadRun || SquadOrder == EZSRaidOrder::MoveUp || SquadOrder == EZSRaidOrder::Breach; }
	/** The leader has stopped for a few seconds (the team takes a knee), or is crouched himself; or they are holding. */
	bool IsSquadKneeling() const { return SquadOrder == EZSRaidOrder::Follow ? (bSquadLeaderStill || bSquadLeaderCrouched) : SquadOrder != EZSRaidOrder::Breach; }
	// ---- Before the mission (ZSRaidIntro.cpp) ----
	bool IsBriefing() const;
	/** The briefing or the ride in (or the moment before either): the player has no control yet. */
	bool IsIntro() const { return IntroStage < 3 && !bMissionStarted; }
	bool IsInsertion() const;
	/** ENTER / A on the ride in: straight to the dismount. */
	virtual void SkipInsertion();
	/** A mission's own dev commands ("ZSRaid WHAT A"), tried first; true = it was one of them. */
	virtual bool DevExtra(const FString& What, float A) { return false; }
	virtual bool HoldsToSkip() const { return false; }
	class AZSRaidTruck* GetTruck() const { return Truck; }
	/** ENTER / A on the briefing: finish the page being read out, then the next page, then mount up. bAll: skip it. */
	void AdvanceBriefing(bool bAll = false);
	/** The next start of this mode goes straight to the mission ("go again"). */
	static void SkipIntroNextTime();
	// ---- Orders ----
	/** The team leader gives an order (move up and breach go to the place he is looking at). */
	void GiveOrder(EZSRaidOrder Order);
	EZSRaidOrder GetSquadOrder() const { return SquadOrder; }
	bool IsSquadFollowing() const { return SquadOrder == EZSRaidOrder::Follow; }
	/** On the way somewhere they were sent (they keep going through a fight). */
	bool IsSquadPushing() const { return SquadOrder == EZSRaidOrder::MoveUp || SquadOrder == EZSRaidOrder::Breach; }
	/** A doorway or a gap in a wall: nobody stops there. */
	bool IsNarrowPlace(const FVector& Feet, float Reach = 125.f) const;
	bool IsGapDeep(const FVector& Feet, const FVector& Axis) const;
	/** Goes up with every order (and when a breach goes in): a man knows whether he has got where this one sent him. */
	int32 GetOrderSerial() const { return OrderSerial; }
	/** The debrief's count: one of the leader's rounds hit one of theirs; one hit one of his own; a man was helped up. */
	void NotePlayerHit();
	/** A guard's round is on its way to the leader from this far: may it land (zs.Raid.HitSpacing)? And: it did. */
	bool MayHitLeader(float Distance) const;
	/** One of theirs fires at the leader. After a quiet spell the first second or so of it only goes past him: he hears it before he feels it (zs.Raid.FirstRounds). */
	void LeaderShotAt();
	void NoteLeaderHit(const AZSRaidSoldier* By, float Distance);
	/** Did this man hit the team leader just now? (The team shoots at him before all others.) */
	bool JustHitLeader(const AActor* Who) const;
	TWeakObjectPtr<const AZSRaidSoldier> LeaderHitBy;
	void NoteOwnFire();
	void NoteHelped(bool bByYou);
	/** From the pause menu: start the mission again, or go back to the bunker. Nothing is lost either way. */
	void AbandonMission(bool bRestart);
	/** He walks away from a mission that is not over (to base, to start again, or out of the game): what that costs him. */
	virtual void WalkedAway() {}
	/** That place is in front of the leader's rifle while he is aiming or shooting. OutSide: the way out of it. */
	bool InLeadersLine(const FVector& Point, FVector& OutSide, float& OutLateral) const;
	/** This partner is in the leader's line of fire or in his way: where to step to get out of it. */
	bool MakeWay(const AZSRaidSoldier* Soldier, FVector& OutStep) const;
	bool IsSquadInFile() const { return bSquadFile; }
	/** A partner says something on the team's radio (rate limited; a higher Priority may cut in). False: not said. */
	bool Callout(const AZSRaidSoldier* Speaker, const FString& Line, int32 Priority = 1);
	/** "Contact front left, 40 metres": where Where is from the leader, as a man would say it. */
	FString DescribeBearing(const FVector& Where) const;
	void CalloutContact(const AZSRaidSoldier* Spotter, const AActor* Enemy, const FVector& Where);
	void CalloutDeath(const AZSRaidSoldier* Soldier, const AController* Killer);
	/** The partner nearest a place who can still talk (null: none). */
	const AZSRaidSoldier* NearestOfSquad(const FVector& Where, const AZSRaidSoldier* Not = nullptr) const;

	/** The guns of the player's active loadout (with attachments), read without starting a run: nothing is at risk. */
	virtual TArray<FZSInventoryWeapon> GetLoadoutWeapons() const;

	AZSRaidTerrain* GetTerrain() const { return Terrain; }

	// ---- Everyone with a gun (both sides) ----
	void RegisterSoldier(AZSRaidSoldier* Soldier);
	void UnregisterSoldier(AZSRaidSoldier* Soldier);
	const TArray<TObjectPtr<AZSRaidSoldier>>& GetSoldiers() const { return Soldiers; }
	/** Someone not a soldier that Team's soldiers fight as well (1947: the Dread Commander, for your squad). */
	virtual AActor* GetExtraEnemy(EZSRaidTeam Team) const { return nullptr; }
	/** Puts a fighter on whatever floor is at (or just under) Where: the sand, a roof, a tower's deck. */
	/** The place on the floor beside a loose thing (pots, a table) he was to stand on or in; Ground itself when there is none. */
	FVector BesideLoose(const FHitResult& Hit, const FVector& Ground, const FString& Who) const;
	AZSRaidSoldier* SpawnSoldier(EZSRaidTeam Team, const FVector& Where, float Yaw, int32 Body, FName GunId, const FText& CallSign = FText(), bool bLeader = false, float Toughness = 1.f, const FString& Wears = FString());
	/**
	 * A loud sound made at From by someone on Maker's side. The guards within Radius react: to the SEALs' noise they go
	 * to where it came from; to their own side's gunfire they go to About (where the shooter was shooting).
	 */
	void ReportNoise(const FVector& About, const FVector& From, float Radius, EZSRaidTeam Maker, bool bGunfire);
	/** The last shot anybody fired, and where (the village's animals listen for it). */
	FVector LastShotFrom = FVector::ZeroVector;
	double LastShotTime = -1.0;
	/** Spotter has seen (or been shot by) Enemy: his side near by is told. */
	virtual void ReportContact(AZSRaidSoldier* Spotter, AActor* Enemy, const FVector& Where);
	/** How much further or less far than usual these eyes see him (the lake: how much light he stands in). 0 = not at all. */
	virtual float SightShare(const AZSRaidSoldier* Eyes, const AActor* Of) const { return 1.f; }
	/** A man going down is heard by his friends within this (cm); a shot through a suppressor within that. */
	virtual float DeathHeardAt() const { return 1600.f; }
	virtual float QuietShotHeardAt() const { return 1800.f; }
	/** The pad's order button while he aims: a mission with marks of its own takes it. */
	virtual bool TakeMark() { return false; }
	virtual void NotifySoldierDied(AZSRaidSoldier* Soldier, AController* Killer);
	/** The player fired a shot (from the weapon component): heard, and felt by anyone it passes close to. */
	void NotifyPlayerShot(const FVector& From, const FVector& Direction, bool bSuppressed);
	/** Every round the player fires (not rate limited): the guards it passes close to get their heads down. */
	void NotifyPlayerRound(const FVector& From, const FVector& Direction);
	/** Guards out looking for somebody (investigating a noise, or after a man they lost sight of). */
	int32 CountLooking() const;
	/** The compound knows it is under attack: a few seconds later every guard is standing to. */
	void RaiseAlarm(const FVector& Where, bool bByLookout = false);
	bool IsAlarmRaised() const { return bAlarm; }
	int32 CountFit(EZSRaidTeam Team) const;
	/**
	 * Only a few guards at a time shoot to hit any one man; the rest are shooting at where he is (their rounds go
	 * wide: noise, tracers and chips off the wall). Without this, thirty rifles kill anyone who shows himself in a
	 * second, which is neither fair nor how it goes. True: this guard's round is an aimed one.
	 */
	bool ClaimAimedShot(AZSRaidSoldier* Shooter, AActor* Target);

	/** Dev / tests ("ZSRaid <what> [a] [b] [c]" in the console): see the .cpp for the list. */
	void DevCommand(class AZSPlayerController* PC, const FString& What, float A, float B, float C);

protected:
	UPROPERTY(Transient) TObjectPtr<AZSRaidTerrain> Terrain;
	UPROPERTY(Transient) TObjectPtr<AZSRaidCompound> Compound;
	UPROPERTY(Transient) TObjectPtr<APlayerStart> RaidStart;
	UPROPERTY(Transient) TArray<TObjectPtr<AZSRaidSoldier>> Soldiers;
	UPROPERTY(Transient) TArray<TObjectPtr<AZSRaidSoldier>> Squad;
	UPROPERTY(Transient) TObjectPtr<AZSRaidSoldier> Broker;
	/** The 35 (not the Broker, not anyone a test spawned). */
	UPROPERTY(Transient) TArray<TObjectPtr<AZSRaidSoldier>> Garrison;
	FVector BrokerLastSpot = FVector::ZeroVector;
	/** The call sign of a partner who is still up (for a line on the radio), else the commander's. */
	const TCHAR* SquadVoice() const;

	virtual bool TickIntro(float DeltaSeconds);
	virtual void BeginInsertion();
	void EndIntro();
	void UpdateInsertionCamera(float T);
	void Dismount();
	virtual void SpawnSquad();
	// ---- Men down, your own fire, grenades (ZSRaidCasualty.cpp) ----
public:
	/** A partner shot down who can still be helped up. */
	void NotifySoldierDown(AZSRaidSoldier* Soldier);
	/** Whether a man of the team who is hit lies there waiting to be helped up (not where nobody can reach him). */
	virtual bool CanHelpMen() const { return true; }
	/** The man they came for fell to the player himself. */
	bool bBrokerByYou = false;
	/** A grenade has gone off: what it does to the men of the raid (the grenade itself deals with its thrower). */
	void GrenadeBlast(const FVector& Where, float Radius, AController* By, AActor* Grenade);
	/** Blasts from this actor (an enemy tank's shells) are the other side's, under the mission's rules. */
	void MarkHostileBlaster(AActor* Blaster) { TheirGrenades.Add(Blaster); }
	/** The share of the team leader's damage his own men take (zs.Raid.FriendlyFire). */
	static float FriendlyFireScale();
	/** The breach: a flashbang thrown in ahead of the team, going off after its fuse at Where. */
	void BreachFlash(const FVector& Where, float Fuse);
protected:
	void TickCasualties(float DeltaSeconds);
	void FlashBang(const FVector& Where, float LightScale = 1.f);
	/** The alarm: searchlights on the two towers come on and sweep the ground. */
	void LightTowers();
	void TickSearchlights(float DeltaSeconds);
	UPROPERTY(Transient) TArray<TObjectPtr<class USpotLightComponent>> Searchlights;
	bool ThrowEnemyGrenade(AZSRaidSoldier* Thrower, const FVector& At);
	TWeakObjectPtr<AZSRaidSoldier> HelpWho;
	float HelpHeld = 0.f;
	int32 EnemyGrenadesLeft = -1;
	/** The garrison's grenades still in the air (theirs even if the man who threw one is dead before it goes off). */
	TArray<TWeakObjectPtr<AActor>> TheirGrenades;
	double LastEnemyGrenade = -100.0;
	double NextGrenadeCheck = 0.0;
	double NextHelperPick = 0.0;
	FVector StillAnchor = FVector::ZeroVector;
	double StillSince = 0.0;
	// ---- The mission's made sounds (ZSRaidAudio.cpp) ----
public:
	/** A hostile round that missed: if it went close by the player's head, he hears it crack. */
	void NotifyNearMiss(const FVector& From, const FVector& To);
	/** A gun going off (or, Size 3 and up, a grenade): the made thump and rolling echo under it, from where it is. */
	void AudioGunshot(const FVector& At, bool bYours, bool bSuppressed, float Size = 1.f);
protected:
	void StartAudio();
	void TickAudio(float DeltaSeconds);
	void AudioRadio(const FString& Line, float Seconds = 0.f);
	void LogAudio() const;
	double LastLoudShot = -1000.0, LastEchoAt = -1.0, NextBirdAt = -1.0;   // (the valley: its echo and its birds)
	TSharedPtr<struct FZSRaidSynth, ESPMode::ThreadSafe> Synth;
	int32 ShotsVoiced = 0;
	UPROPERTY(Transient) TObjectPtr<class USoundWaveProcedural> RaidWave;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> RaidBed;
	double NextRoofCheck = 0.0;
	double LastCrack = -10.0;
	bool bUnderRoof = false;
	bool bRoomSound = false;
	bool bSirenHeard = false;
	float SirenOver = 1.f;
	UPROPERTY(Transient) TObjectPtr<class UReverbEffect> RoomSound;
	bool bRoofLast = false;
	/** The squad's places were last worked out under this order. */
	int32 SquadSlotsSerial = -1;
	int32 RadioClicks = 0;
	int32 NearMisses = 0;
	// ---- Civilians (ZSRaidCivilians.cpp) ----
	virtual void SpawnCivilians();
	void TickCivilians(float DeltaSeconds);
	/** Your sights resting on a partner or a civilian for a second: the team says so (no penalty). */
	void TickMuzzleDiscipline(float DeltaSeconds);
	TWeakObjectPtr<AActor> MuzzleOn;
	float MuzzleOnTime = 0.f;
	float MuzzleCheck = 0.f;
	double LastFlankTime = -100.0;
	/** The mission's own flanking (below 0: zs.Raid.FlankAfter and FlankGap), how far off a man may still start one (cm), and
	 *  how many have gone. */
	float FlankAfterHere = -1.f;
	float FlankGapHere = -1.f;
	float FlankFarHere = 2700.f;
	int32 FlanksRun = 0;
	double LastFallBackTime = -100.0;
	int32 FellBack = 0;
	FVector CampAnchor = FVector::ZeroVector;
	double CampSince = 0.0;
	double LastMuzzleWarning = -100.0;
	AZSRaidCivilian* SpawnCivilian(const FVector2D& Home, float Yaw, const FVector2D& Shelter, bool bStays, TArray<FVector2D> Walk, int32 Look, float FloorZ, uint8 Job = 0);
	void CallOffForCivilian(bool bKilled);
	/** The phase it ends in when it is called off (the SEAL raids close their books here as after any other loss). */
	virtual void EndCalledOff() { SetPhase(EZSRaidPhase::Failed); }
	UPROPERTY(Transient) TArray<TObjectPtr<AZSRaidCivilian>> Civilians;
	bool bCiviliansSpawned = false;
	bool bVillageCalled = false;
	bool bCiviliansScared = false;
	double LastCivilianCall = -100.0;
	/** The leader's last round into a civilian: the pellets of one shotgun pull, or one short burst, count as one. */
	double LastCivilianHitByYou = -100.0;

	// ---- The garrison (ZSRaidGarrison.cpp) ----
	virtual void SpawnGarrison();
	virtual void TickGarrison(float DeltaSeconds);
	UPROPERTY(Transient) TArray<TObjectPtr<AZSRaidSoldier>> Reserve;
	UPROPERTY(Transient) TArray<TObjectPtr<AZSRaidSoldier>> GateGuards;
	bool bReserveSent = false;
	bool bGarrisonSpawned = false;
	double LastSuspicion = -100.0;
	double LastSuspicionCall = -100.0;
	/** Seconds the alarm takes to get round (shorter when a tower lookout raised it). */
	double AlarmDelay = 3.5;
	// ---- The way out (ZSRaidExfil.cpp) ----
	void TickExfil(float DeltaSeconds, class AZSPlayerCharacter* Me, bool bAlive);
	void SpawnPursuit(const FVector& PlayerAt);
	void UpdateOutroCamera();
	/** The patrol that comes in off the desert on the way out (not part of the 35). */
	UPROPERTY(Transient) TArray<TObjectPtr<AZSRaidSoldier>> Pursuit;
	/** 0 not yet, 1 Mule is rolling, 2 Mule is waiting, 3 aboard and away. */
	int32 ExfilStage = 0;
	int32 ExfilBeat = 0;
	double ExfilStageTime = 0.0;
	double NextHuntUpdate = 0.0;
	float BoardHeld = 0.f;
	FVector OutroCamAt = FVector::ZeroVector;
	/** The ride out: the partners walking up the ramp in front of the camera before Mule pulls away. */
	TArray<TWeakObjectPtr<AZSRaidSoldier>> Boarding;
	TArray<int32> BoardingSeat;
	TArray<FVector2D> OutroRun;
	bool bOutroRolling = false;
	float AllAboardAt = -1.f;
	FVector SquadStartPlace(int32 Index) const;
	/** PAPER KITE: the man in the crowd the team has named as the one to shoot: nobody calls him a civilian any more. */
	virtual bool IsNamedTarget(const AActor* Who) const;
public:
	/** Somebody in the crowd who is no bystander, named or not (PAPER KITE's man). */
	virtual bool IsQuarry(const AActor* Who) const { return IsNamedTarget(Who); }
	/** A round of the leader's that was meant for an armed man on the same line (fit, or only just down) and would have struck a
	 *  bystander behind him or beside him: it goes past, and the bystander gets down (zs.Raid.NearMiss). */
	bool RoundGoesBy(const FVector& From, const FVector& Dir, float ToBystander) const;
	/** How many rounds of his may wound a bystander before the next ends it (zs.Raid.CheckFires; by the difficulty). */
	static int32 CheckFiresAllowed();
	/** The next round of his into a bystander is still a warning: it wounds, it does not kill. */
	bool MayStillWarn() const;
	/** Where people are between the leader and the armed men, or just behind those: they get down, out of the way of both. */
protected:
	void TickFireLanes(float DeltaSeconds);
	float LaneCheck = 0.f;
	void StrayTest();
public:
	static bool IsHardcoreNow();
protected:
	UPROPERTY(Transient) TObjectPtr<class AZSRaidTruck> Truck;
	/** Assets kept loaded for the whole mission: the ride in's vehicle comes back for the extraction, and loading its
	 *  parts afresh then stalled the game for half a second. */
	UPROPERTY(Transient) TArray<TObjectPtr<UObject>> KeptAssets;
	UPROPERTY(Transient) TObjectPtr<class ACameraActor> IntroCam;
	/** How far the ride in has got: 0 driving, 1 Mule has spoken, 2 Anchor has, 3 dismounted, 4 the truck is leaving, 5 back to his own eyes. */
	int32 InsertionBeat = 0;
	int32 InsertionShot = -1;
	double DismountTime = 0.0;
	bool bInsertionSkipped = false;
	/** 0 not decided, 1 briefing, 2 the ride in, 3 done. */
	int32 IntroStage = 0;
	void TickSquad(float DeltaSeconds);
	void TickOrders(float DeltaSeconds);
	EZSRaidOrder SquadOrder = EZSRaidOrder::Follow;
	TArray<FVector> OrderSlots;
	FVector OrderPoint = FVector::ZeroVector;
	FVector OrderDir = FVector::ForwardVector;
	int32 BreachStage = 0;
	int32 OrderSerial = 0;
	TWeakObjectPtr<AZSRaidSoldier> HelpCalledFor;
	int32 HelpCalledTime = 0;
	float TallyLastHealth = -1.f;
	float ResupplyHeld = 0.f;
	double LastLeaderHit = -100.0;
	double LeaderFireBegan = -100.0, LastAtLeader = -100.0;
	void TickResupply(class AZSPlayerCharacter* Me, AZSGameState_Raid* GS, float DeltaSeconds, bool bLive);
	/** Tests: the leader's rounds into the men he killed; frames and real seconds since the last report, and the worst frame. */
	int32 DevKillRounds = 0;
	int32 DevKillsCounted = 0;
	int32 DevFrames = 0;
	double DevFrameTime = 0.0;
	float DevWorstFrame = 0.f;
	void LogFrameRate(const TCHAR* What);
	uint64 TallyHitFrame = 0;
	uint64 TallyOwnFrame = 0;
	virtual void TestEnd(bool bWon) {}
	virtual FString MakeVerdict() const;
	double BreachStageSince = 0.0;
	double PadOrderDown = 0.0;
	void LogSquadStats() const;
	TArray<FVector> SquadSlots;
	TArray<float> SquadSlotYaw;
	TArray<bool> SquadSlotOk;
	TArray<int32> SquadSlotTry;
	TArray<double> SquadSlotBetterSince;
	/** The man kept ahead in the frame (the point man, the open-ground left flanker): out or back, held a second. */
	TArray<uint8> SquadAhead;
	TArray<double> SquadAheadSince;
	double SquadMovedAt = 0.0;
	bool bSquadLeaderLow = false;
	float SquadHeading = 0.f;
	bool bSquadHeadingSet = false;
	bool bSquadFile = false;
	bool bSquadRun = false;
	bool bSquadLeaderStill = false;
	bool bSquadLeaderCrouched = false;
	double SquadStillSince = 0.0;
	double SquadNextSlots = 0.0;
	/** When a partner was last in the player's view, and the one sent up into it when none has been for a while. */
	double SquadSeenAt = 0.0;
	double SquadMagShareAt = 0.0;   // (a partner passed One magazines: not again before this)
	int32 ShowMate = -1;
	double ShowMateUntil = 0.0;
	double LastCalloutTime = -100.0;
	bool bInCallout = false;
	int32 LastCalloutPriority = 0;
	FString LastCalloutLine;
	double LastContactCallout = -100.0;
	FVector LastContactWhere = FVector::ZeroVector;
	FString LastContactReport;
	double LastAimedYield = -100.0;
	double LastKillCallout = -100.0;
	double LastYouHitCallout = -100.0;
	float SquadLeaderHp = 0.f;
	double LastFightTime = -100.0;
	bool bCalledClear = true;
	// (Tests.)
	int32 SquadStatSamples = 0;
	int32 SquadStatFar = 0;
	int32 SquadStatInLine = 0;
	int32 SquadStatTicks[2] = { 0, 0 };   // (open ground, among the buildings)
	int32 SquadStatSeen[2] = { 0, 0 };    // (of those, with a partner in the camera's view)
	double SquadStatDist = 0.0;
	float SquadStatMaxDist = 0.f;

	virtual void StartMission();
	virtual void TickMission(float DeltaSeconds);
	void SetPhase(EZSRaidPhase NewPhase);
	/** The objective line and the marker; a new line is announced (and the old one ticked off). */
	/** bQuiet: the same job with a new number in it ("11 left"): the line changes, nothing is announced, no checkpoint. */
	void SetObjective(const FText& Text, const FText& Label, const FVector& Point, bool bQuiet = false);
	/** Where you stand now becomes the place you go back to if you go down (zs.Raid.Checkpoints). */
	void TakeCheckpoint();
	/** Up again at the last checkpoint, the fit partners with you. */
	void RetryFromCheckpoint();
	bool bHasCheckpoint = false;
	/** A checkpoint is due but he was off his feet (a vault, a fall): taken as soon as he stands, for a few seconds. */
	float CheckpointDueUntil = -1.f;
	FVector CheckpointFeet = FVector::ZeroVector;
	FRotator CheckpointView = FRotator::ZeroRotator;
	FTimerHandle RetryTimer;
	/** The slow motions' way back (the breach's and the Broker's): one at a time, the newer clearing the older. */
	FTimerHandle SlowEaseTimer;
	FTimerHandle SlowBackTimer;
	/** The Broker's ledger and papers on the floor beside him. False if the props could not be loaded. */
	bool SpawnIntel(const FVector& Near);
	/** No headway for a while: one of the team says where the objective is from where you stand. */
	void NudgeTowardObjective();
	/** A line on the team's radio (shown by the HUD). */
	void Radio(const TCHAR* Who, const FString& Line);
public:
	/** What a guard shouts to his own men: heard (a subtitle) only within some 35 m of you, a few seconds apart. */
	enum class EShout : uint8 { Contact, Reload, Grenade, ManDown, Pinned, Alarm, Flank };
	void EnemyShout(const AZSRaidSoldier* Who, EShout Kind);
	/** What the other side speaks here (the speakers of voices.json). */
	virtual const TCHAR* EnemyTongue() const { return TEXT("dari"); }
	/** One of them says a line of his own, in his tongue, with its words below; quiet lines carry a shorter way. */
	void EnemySays(AZSRaidSoldier* Who, const TCHAR* Line, float WithinMetres = 35.f);
	/** Flanking: may this guard go round to the side of the man he is fighting? One man at a time, and only on the
	 *  team leader once he has dug in (zs.Raid.Flanking). */
	bool MayFlank(const AZSRaidSoldier* Who, const AActor* Target) const;
	/** Falling back (the SEAL raid, zs.Seal.FallBack): the men round him are dead and he is as good as alone. Where are the next
	 *  of his own, further from the enemy than he is? False: he stays and fights where he is. */
	bool WhereToFallBack(const AZSRaidSoldier* Who, const AActor* Enemy, FVector& Out) const;
	void NoteFallBack(const AZSRaidSoldier* Who, const FVector& Spot);
	/** The breach: the world slows for a moment as the flashbang goes off, with the team leader at the door. */
	void SlowForBreach(const FVector& Where);
	/** The Broker dropping, with One close: a beat of slow motion (zs.Raid.BrokerSlowMo). */
	void SlowForBroker(const FVector& Where);
	/** He is going: he shouts for it, and the nearest of the team warns you which side. */
	void NoteFlank(const AZSRaidSoldier* Who, const FVector& Spot);
	/** How long the team leader has stayed within a few metres of one place. */
	float PlayerStillFor() const;
protected:
	double LastEnemyShout = -100.0;
	int32 ShoutTurn = 0;
	void CodeWord(const TCHAR* Word, const TCHAR* Meaning);
	bool bAlarm = false;
	bool bAlarmPassed = false;
	double AlarmTime = 0.0;
	FVector AlarmWhere = FVector::ZeroVector;
	bool bMissionStarted = false;
	/** "-ZSRaidEmpty": an empty desert for tests of one thing. */
	bool bMissionOff = false;
	bool bCalledBrass = false;
	bool bCalledDelta = false;
	bool bLeaving = false;
	float ConfirmHeld = 0.f;
	/** Assault: once you are in the house (or after a while) the marker goes on the Broker himself. */
	bool bHuntingBroker = false;
	/** Where the hunt's marker stands: the upstairs door when he went up, else where he was last seen. Not on him. */
	FVector BrokerHuntPoint = FVector::ZeroVector;
	double AssaultStart = 0.0;
	double LastNudge = 0.0;
	int32 Nudges = 0;
	FVector IntelPoint = FVector::ZeroVector;
	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> IntelProps;
	// The test bot ("ZSRaid bot 2" plays the mission).
	TWeakObjectPtr<const AZSRaidSoldier> BotTarget;
	TWeakObjectPtr<const AZSRaidSoldier> BotSkip;
	double BotTargetSince = 0.0;
	/** Going for the ship: since when he has stood to fight without moving on, and till when he walks past whoever is close. */
	double BotOutFightSince = -1.0, BotWalkOnUntil = -1.0;
	double BotSkipUntil = 0.0;
	double BotSideAt = 0.0;                     // (the test player, side-stepping to a clear shot)
	FVector BotSide = FVector::ZeroVector;
	double BotNextPath = 0.0;
	/** Unsticking: where he was last time he checked, since when he has not got anywhere, and a sidestep under way. */
	FVector BotStuckAt = FVector::ZeroVector;
	double BotStuckSince = -1.0;
	double BotSidestepUntil = -1.0;
	FVector BotSidestep = FVector::ZeroVector;
	/** How many times running it has stepped round in the same place (and where that began): a jump at the second, put
	 *  back on its path at the fifth. */
	int32 BotStuckTries = 0;
	FVector BotWatchAt = FVector::ZeroVector;   // (the watchdog: where he was, and since when)
	double BotWatchSince = -1.0;
	FVector BotStuckFirst = FVector::ZeroVector;
	/** In the war, since when it has been up off the ground (a roof, a wall top) getting no nearer its goal, and the
	 *  nearest it got: after 6 s it is put on the ground. */
	double BotHighSince = -1.0;
	float BotHighBest = 0.f;
	double BotNextLog = 0.0;
	double BotDrySince = -1.0;
	bool bBotDryGaveUp = false;
	double BotLastKill = 0.0;
	/** Round 6: when the bot last logged its fight with the Dread Commander. */
	double BotBossLogAt = -100.0;
	double BotAdvanceUntil = 0.0;
	int32 BotLastDown = 0;
	TArray<FVector> BotPath;
	int32 BotPathIndex = 0;
	/** How many of theirs at once shoot to hit any one man in this mission (0 = zs.Raid.AimedShooters). */
	int32 AimedShootersHere = 0;
	/** Until this moment all their fire goes past him (he has just been put down in the middle of it and needs to see where he is). */
	double NoHitBefore = -1.0;
	/** Dev / tests: "ZSRaid bot": 0 off, 1 = aim at and shoot the nearest guard in view, 2 = play the mission. */
	int32 BotMode = 0;
	float DevWalk = 0.f;   // (ZSRaid walk: the stick held forward / back)
	float DevLastHealth = 100.f;
	int32 DevHitsTaken = 0;
	void TickBot(float DeltaSeconds);
	/** Where the test bot is going when there is nobody to shoot. */
	virtual FVector BotGoal() const;
	/** Somebody who is no soldier, or too far for the bot's own eyes, to be shot at now: where to point the gun. */
	virtual bool BotMark(FVector& Out) const { return false; }
	/** Where the test bot heads once the mission is on its way out (the raid: the truck, or the pickup point). */
	virtual FVector BotExfilGoal() const;
	/** Something is about to go off beside the test bot: true, and where to run to (it stops shooting and goes). */
	/** The test bot: at its goal it stays and fights at any range (the SEAL raid's farm). */
	virtual bool BotHolds() const { return false; }
	/** The test bot goes low and slow, and lets be whoever it need not touch (the lake, until the alarm). */
	virtual bool BotSneaks() const { return false; }
	/** The test player stays low and still: the team is finding its shots. */
	virtual bool BotWaits() const { return false; }
	/** Tests: a place near About from which, stood up, he has one or two of them and, crouched, none has him. Kept for a few seconds; false when there is none or it has gone quiet there. */
	bool BotStandOff(const FVector& About, float Near, float Far, int32 Enough, FVector& Out) const;
	mutable FVector BotOffAt = FVector::ZeroVector;
	mutable double BotOffNext = 0.0, BotOffSince = -1.0, BotOffNot = 0.0, BotOffFrom = 0.0, BotOffBegan = -1.0;
	virtual bool BotLeaves(const AZSRaidSoldier* S, float D) const { return false; }
	virtual bool BotFlee(const FVector& From, FVector& Out) const { return false; }
	/** Tests: the nearest walkable spot none of theirs can see (his own first). False when there is none within 14 m. */
	bool BotCover(const class AZSPlayerCharacter* Char, FVector& Out) const;
	/** The test player's fighting from cover (ZSRaidBotFight.cpp): 0 = nothing of its own to do, 1 = it has the controls, 2 = on the
	 *  way to BotSpot. */
	void TestPinch(class AZSPlayerCharacter* Char, float Metres);
	/** Dev pictures of every gun in a man's hands from all sides (ZSRaidHoldSheet.cpp). */
	void HoldSheet(class APlayerController* PC, int32 Mode, int32 Who, int32 Only);
	int32 TickBotFight(class AZSPlayerCharacter* Char, const AZSRaidSoldier* Best, const FVector& BestAt, float BestD, float DeltaSeconds);
	bool BotFightSpot(const class AZSPlayerCharacter* Char, const AZSRaidSoldier* At, FVector& Out) const;
	bool BotWaitsForSquad(const class AZSPlayerCharacter* Char) const;
	void BotCrouch(class AZSPlayerCharacter* Char, bool bDown);
	int32 BotFight = 0;
	bool bBotSpot = false, bBotUp = true, bBotDown = false;
	FVector BotSpot = FVector::ZeroVector;
	double BotFightSince = 0.0, BotPhaseSince = 0.0, BotPhaseUntil = 0.0, BotContactAt = -100.0, BotWaitSince = -1.0;
	float BotHpWas = 1.f;
	bool bBotHurt = false;
	bool bBotHide = false;
	double BotHideNext = 0.0;
	double BotHurtSince = 0.0;
	double BotBossRunUntil = 0.0;
	FVector BotHideAt = FVector::ZeroVector;
	/** Where the leader can fill up his magazines. */
	virtual const TArray<FVector>& GetAmmoPoints() const;
	/** "ZSRaid turn": degrees still to swing the view, and how fast. */
	float DevTurnLeft = 0.f;
	float DevTurnRate = 0.f;
	bool bNavChecked = false;
	/** "ZSRaid quitwhenover": a test run ends itself a few seconds after the end screen (a picture first). */
	bool bDevQuitWhenOver = false;
	int32 DevSoakStage = 0;
	int32 DevQuitStage = 0;
};
