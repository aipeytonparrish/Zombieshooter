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

/** What the raid's HUD and tests read. Filled in by AZSGameMode_Raid. */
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
	/** 0..1 while standing over the Broker. */
	float ConfirmProgress = 0.f;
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
	/** Where the Broker is (alive: where he stands; dead: where his body lies). */
	FVector GetBrokerLocation() const;
	const TArray<TObjectPtr<AZSRaidSoldier>>& GetSquad() const { return Squad; }

	/** The guns of the player's active loadout (with attachments), read without starting a run: nothing is at risk. */
	TArray<FZSInventoryWeapon> GetLoadoutWeapons() const;

	AZSRaidTerrain* GetTerrain() const { return Terrain; }

	// ---- Everyone with a gun (both sides) ----
	void RegisterSoldier(AZSRaidSoldier* Soldier);
	void UnregisterSoldier(AZSRaidSoldier* Soldier);
	const TArray<TObjectPtr<AZSRaidSoldier>>& GetSoldiers() const { return Soldiers; }
	/** Puts a fighter on whatever floor is at (or just under) Where: the sand, a roof, a tower's deck. */
	AZSRaidSoldier* SpawnSoldier(EZSRaidTeam Team, const FVector& Where, float Yaw, int32 Body, FName GunId, const FText& CallSign = FText(), bool bLeader = false);
	/**
	 * A loud sound made at From by someone on Maker's side. The guards within Radius react: to the SEALs' noise they go
	 * to where it came from; to their own side's gunfire they go to About (where the shooter was shooting).
	 */
	void ReportNoise(const FVector& About, const FVector& From, float Radius, EZSRaidTeam Maker, bool bGunfire);
	/** Spotter has seen (or been shot by) Enemy: his side near by is told. */
	void ReportContact(AZSRaidSoldier* Spotter, AActor* Enemy, const FVector& Where);
	void NotifySoldierDied(AZSRaidSoldier* Soldier, AController* Killer);
	/** The player fired a shot (from the weapon component). */
	void NotifyPlayerShot(const FVector& From, bool bSuppressed);
	int32 CountFit(EZSRaidTeam Team) const;

	/** Dev / tests ("ZSRaid <what> [a] [b] [c]" in the console): see the .cpp for the list. */
	void DevCommand(class AZSPlayerController* PC, const FString& What, float A, float B, float C);

private:
	UPROPERTY(Transient) TObjectPtr<AZSRaidTerrain> Terrain;
	UPROPERTY(Transient) TObjectPtr<AZSRaidCompound> Compound;
	UPROPERTY(Transient) TObjectPtr<APlayerStart> RaidStart;
	UPROPERTY(Transient) TArray<TObjectPtr<AZSRaidSoldier>> Soldiers;
	UPROPERTY(Transient) TArray<TObjectPtr<AZSRaidSoldier>> Squad;
	UPROPERTY(Transient) TObjectPtr<AZSRaidSoldier> Broker;

	void StartMission();
	void TickMission(float DeltaSeconds);
	void SetPhase(EZSRaidPhase NewPhase);
	/** A line on the team's radio (shown by the HUD). */
	void Radio(const TCHAR* Who, const FString& Line);
	void CodeWord(const TCHAR* Word, const TCHAR* Meaning);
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
};
