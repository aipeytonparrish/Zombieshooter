#pragma once

#include "CoreMinimal.h"
#include "Core/ZSGameMode_Sandbox.h"
#include "GameFramework/GameStateBase.h"
#include "Profile/ZSProfileTypes.h"
#include "ZSGameMode_Raid.generated.h"

class AZSRaidTerrain;
class AZSRaidSoldier;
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
	ZOMBIESHOOTER_API UAudioComponent* StartWindBed(UObject* Owner, float Loudness);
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
	/** When the team got in the truck (the mission's last picture). */
	float OutroTime = -100.f;
	/** The last thing said on the radio, and when (world seconds). */
	FString RadioWho;
	FString RadioLine;
	float RadioTime = -100.f;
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
	/** A guard has seen the team (the alarm proper follows a few seconds later). */
	bool bSpotted = false;
	/** 0 quiet, 1 suspicious (someone has gone to look), 2 spotted, 3 alerted (everyone stands to), 4 lockdown. */
	int32 AlarmStage = 0;
	/** The garrison's ammunition (where the leader can fill up), and whether he has any use for it just now. */
	TArray<FVector> AmmoPoints;
	bool bAmmoWanted = false;
	/** The debrief: the count, and the commander's last word. */
	FZSRaidTally Tally;
	FString Verdict;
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

	// ---- The mission ----
	bool IsMissionOver() const;
	/** Aboard the truck and leaving: the last shot before the debrief (nobody has his hands on anything). */
	bool IsOutro() const { return ExfilStage >= 3; }
	/** From the end screen: back to the bunker, or (bAgain) the mission again. Ignored until the screen is up. */
	void LeaveEndScreen(bool bAgain);
	/** Where the Broker is (alive: where he stands; dead: where his body lies). */
	FVector GetBrokerLocation() const;
	const TArray<TObjectPtr<AZSRaidSoldier>>& GetSquad() const { return Squad; }

	// ---- The squad as a team (ZSRaidSquad.cpp) ----
	/** Where this partner belongs right now, and the way he watches when the team has stopped. False: not placed. */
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
	void SkipInsertion();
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
	void NoteLeaderHit(const AZSRaidSoldier* By, float Distance);
	void NoteOwnFire();
	void NoteHelped(bool bByYou);
	/** From the pause menu: start the mission again, or go back to the bunker. Nothing is lost either way. */
	void AbandonMission(bool bRestart);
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
	TArray<FZSInventoryWeapon> GetLoadoutWeapons() const;

	AZSRaidTerrain* GetTerrain() const { return Terrain; }

	// ---- Everyone with a gun (both sides) ----
	void RegisterSoldier(AZSRaidSoldier* Soldier);
	void UnregisterSoldier(AZSRaidSoldier* Soldier);
	const TArray<TObjectPtr<AZSRaidSoldier>>& GetSoldiers() const { return Soldiers; }
	/** Puts a fighter on whatever floor is at (or just under) Where: the sand, a roof, a tower's deck. */
	AZSRaidSoldier* SpawnSoldier(EZSRaidTeam Team, const FVector& Where, float Yaw, int32 Body, FName GunId, const FText& CallSign = FText(), bool bLeader = false, float Toughness = 1.f);
	/**
	 * A loud sound made at From by someone on Maker's side. The guards within Radius react: to the SEALs' noise they go
	 * to where it came from; to their own side's gunfire they go to About (where the shooter was shooting).
	 */
	void ReportNoise(const FVector& About, const FVector& From, float Radius, EZSRaidTeam Maker, bool bGunfire);
	/** Spotter has seen (or been shot by) Enemy: his side near by is told. */
	void ReportContact(AZSRaidSoldier* Spotter, AActor* Enemy, const FVector& Where);
	void NotifySoldierDied(AZSRaidSoldier* Soldier, AController* Killer);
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

private:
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

	bool TickIntro(float DeltaSeconds);
	void BeginInsertion();
	void EndIntro();
	void UpdateInsertionCamera(float T);
	void Dismount();
	void SpawnSquad();
	// ---- Men down, your own fire, grenades (ZSRaidCasualty.cpp) ----
public:
	/** A partner shot down who can still be helped up. */
	void NotifySoldierDown(AZSRaidSoldier* Soldier);
	/** A grenade has gone off: what it does to the men of the raid (the grenade itself deals with its thrower). */
	void GrenadeBlast(const FVector& Where, float Radius, AController* By, AActor* Grenade);
	/** The share of the team leader's damage his own men take (zs.Raid.FriendlyFire). */
	static float FriendlyFireScale();
private:
	void TickCasualties(float DeltaSeconds);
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
private:
	void StartAudio();
	void TickAudio(float DeltaSeconds);
	void AudioRadio(const FString& Line);
	void LogAudio() const;
	TSharedPtr<struct FZSRaidSynth, ESPMode::ThreadSafe> Synth;
	int32 ShotsVoiced = 0;
	UPROPERTY(Transient) TObjectPtr<class USoundWaveProcedural> RaidWave;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> RaidBed;
	double NextRoofCheck = 0.0;
	double LastCrack = -10.0;
	bool bUnderRoof = false;
	bool bRoofLast = false;
	/** The squad's places were last worked out under this order. */
	int32 SquadSlotsSerial = -1;
	int32 RadioClicks = 0;
	int32 NearMisses = 0;
	// ---- The garrison (ZSRaidGarrison.cpp) ----
	void SpawnGarrison();
	void TickGarrison(float DeltaSeconds);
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
	FVector SquadStartPlace(int32 Index) const;
	UPROPERTY(Transient) TObjectPtr<class AZSRaidTruck> Truck;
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
	FString MakeVerdict() const;
	double BreachStageSince = 0.0;
	double PadOrderDown = 0.0;
	void LogSquadStats() const;
	TArray<FVector> SquadSlots;
	TArray<float> SquadSlotYaw;
	TArray<bool> SquadSlotOk;
	TArray<int32> SquadSlotTry;
	TArray<double> SquadSlotBetterSince;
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
	double LastCalloutTime = -100.0;
	bool bInCallout = false;
	int32 LastCalloutPriority = 0;
	double LastContactCallout = -100.0;
	FVector LastContactWhere = FVector::ZeroVector;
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
	double SquadStatDist = 0.0;
	float SquadStatMaxDist = 0.f;

	void StartMission();
	void TickMission(float DeltaSeconds);
	void SetPhase(EZSRaidPhase NewPhase);
	/** A line on the team's radio (shown by the HUD). */
	void Radio(const TCHAR* Who, const FString& Line);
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
	// The test bot ("ZSRaid bot 2" plays the mission).
	TWeakObjectPtr<const AZSRaidSoldier> BotTarget;
	TWeakObjectPtr<const AZSRaidSoldier> BotSkip;
	double BotTargetSince = 0.0;
	double BotSkipUntil = 0.0;
	double BotNextPath = 0.0;
	double BotNextLog = 0.0;
	double BotDrySince = -1.0;
	bool bBotDryGaveUp = false;
	double BotLastKill = 0.0;
	double BotAdvanceUntil = 0.0;
	int32 BotLastDown = 0;
	TArray<FVector> BotPath;
	int32 BotPathIndex = 0;
	/** Dev / tests: "ZSRaid bot": 0 off, 1 = aim at and shoot the nearest guard in view, 2 = play the mission. */
	int32 BotMode = 0;
	float DevLastHealth = 100.f;
	int32 DevHitsTaken = 0;
	void TickBot(float DeltaSeconds);
	/** "ZSRaid turn": degrees still to swing the view, and how fast. */
	float DevTurnLeft = 0.f;
	float DevTurnRate = 0.f;
	bool bNavChecked = false;
	/** "ZSRaid quitwhenover": a test run ends itself a few seconds after the end screen (a picture first). */
	bool bDevQuitWhenOver = false;
	int32 DevQuitStage = 0;
};
