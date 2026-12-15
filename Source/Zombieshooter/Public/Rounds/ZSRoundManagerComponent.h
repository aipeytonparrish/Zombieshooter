#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "World/ZSPickup.h"
#include "ZSRoundManagerComponent.generated.h"

class AZSZombieBase;
class AZSSpawnPoint;
class AZSGameState_Survival;
class UCurveTable;
class USoundBase;

/** One round's tuning, read from the CurveTable (or the built-in formulas if the table is missing). */
USTRUCT(BlueprintType)
struct FZSRoundTuning
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Round") int32 ZombieCount = 8;
	UPROPERTY(BlueprintReadOnly, Category = "Round") float HealthMultiplier = 1.f;
	UPROPERTY(BlueprintReadOnly, Category = "Round") float SpeedMultiplier = 1.f;
	UPROPERTY(BlueprintReadOnly, Category = "Round") float RunnerChance = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Round") float SpawnInterval = 2.f;
	UPROPERTY(BlueprintReadOnly, Category = "Round") int32 MaxAlive = 10;
};

/**
 * Runs the survival loop on the game mode: pre-game -> round N (spawn budget, out-of-view spawns, live cap) ->
 * break with stinger -> round N+1 ... until the player dies. Round scaling comes from the CurveTable
 * /Game/ZS/Data/CT_ZSRounds (rows ZombieCount, HealthMultiplier, SpeedMultiplier, RunnerChance, SpawnInterval,
 * MaxAlive keyed by round), generated from Data/ZSRounds.csv. The round-20 boss arrives in Milestone 12.
 */
UCLASS(ClassGroup = (ZS), meta = (BlueprintSpawnableComponent))
class ZOMBIESHOOTER_API UZSRoundManagerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UZSRoundManagerComponent();

	UPROPERTY(EditAnywhere, Category = "ZS|Rounds")
	TSoftObjectPtr<UCurveTable> RoundCurves;

	UPROPERTY(EditAnywhere, Category = "ZS|Rounds", meta = (ForceUnits = "s"))
	float PreGameDuration = 8.f;

	UPROPERTY(EditAnywhere, Category = "ZS|Rounds", meta = (ForceUnits = "s"))
	float BreakDuration = 15.f;

	/** Hard ceiling on live zombies whatever the curve says (performance). */
	UPROPERTY(EditAnywhere, Category = "ZS|Rounds")
	int32 MaxAliveCeiling = 32;

	UPROPERTY(EditAnywhere, Category = "ZS|Spawning", meta = (ForceUnits = "cm"))
	float MinSpawnDistance = 900.f;

	UPROPERTY(EditAnywhere, Category = "ZS|Spawning", meta = (ForceUnits = "cm"))
	float MaxSpawnDistance = 3500.f;

	/** How long (s) spawning waits for a point out of view before it uses one the player can see. */
	UPROPERTY(EditAnywhere, Category = "ZS|Spawning")
	float VisibleSpawnGrace = 8.f;

	/** Chance a killed zombie drops a pickup, and the split between health and armor. */
	UPROPERTY(EditAnywhere, Category = "ZS|Pickups")
	float PickupDropChance = 0.07f;
	/** Open world only: chance a kill drops an ammo box (two magazines for every gun). */
	UPROPERTY(EditAnywhere, Category = "ZS|Pickups", meta = (ClampMin = "0", ClampMax = "1"))
	float OpenAmmoDropChance = 0.11f;

	/** Chance per kill of a power-up. At most MaxPowerUpsPerRound a round; a dry spell of PowerUpPityKills kills forces
	 *  one. Types come from a shuffled cycle, so every kind turns up before any repeats. */
	UPROPERTY(EditAnywhere, Category = "ZS|Rounds")
	float PowerUpDropChance = 0.03f;

	UPROPERTY(EditAnywhere, Category = "ZS|Rounds")
	int32 MaxPowerUpsPerRound = 4;

	UPROPERTY(EditAnywhere, Category = "ZS|Rounds")
	int32 PowerUpPityKills = 45;

	float StragglerTime = 0.f;
	bool bStragglersHurried = false;
	int32 PowerUpsThisRound = 0;
	int32 KillsSincePowerUp = 0;
	TArray<EZSPickupType> PowerUpCycle;

	UPROPERTY(EditAnywhere, Category = "ZS|Pickups")
	float ArmorDropShare = 0.5f;

	/** Loot guns (build 3): chance per kill = base + per round (x2 for specials; brutes 35%; the boss always, Rare or better). About 8-12 a full run. */
	UPROPERTY(EditAnywhere, Category = "ZS|Pickups")
	float LootDropBase = 0.003f;
	UPROPERTY(EditAnywhere, Category = "ZS|Pickups")
	float LootDropPerRound = 0.0004f;

	UPROPERTY(EditAnywhere, Category = "ZS|Pickups")
	int32 MaxPickupsAlive = 6;

	UPROPERTY(EditAnywhere, Category = "ZS|Audio")
	TObjectPtr<USoundBase> RoundStartSound;

	UPROPERTY(EditAnywhere, Category = "ZS|Audio")
	TObjectPtr<USoundBase> RoundEndSound;

	bool bRitualStings = false;

	/** Tuning for a round (1-based). */
	FZSRoundTuning GetTuning(int32 Round) const;

	/** Stop everything: the player died. */
	void EndRun();

	/** Adds zombies to the current round (boss roars). */
	void SpawnExtra(int32 Count);

	/** Open world: one lurking infected (a walker, now and then a sprinter) at a given spot, e.g. inside a stash
	 *  house. Counted with the rest. Null if it couldn't be placed. */
	class AZSZombieBase* SpawnLurkerAt(const FVector& Location, float Yaw, int32 ForceType = -1);

	/** True during the boss round (the round ends when the boss dies, not by count). */
	bool IsBossRound() const { return bBossRound; }

	/** Debug: jump straight to a round (kills the current zombies). */
	void SkipToRound(int32 Round);

	/** Zones (AZSSpawnPoint::Zone) opened by bought doors. */
	void OpenZone(FName Zone);
	bool IsZoneOpen(FName Zone) const { return Zone.IsNone() || OpenZones.Contains(Zone); }

	/** A zombie that has made no progress towards the player for a while (stuck on debris, lost behind a wall) is
	 *  moved to a fresh spawn point out of view. Returns false if it was left where it is (no point, or visible). */
	bool RelocateStraggler(AZSZombieBase* Zombie, bool bForce = false);

	/** Horde surges: from this round on, every SurgeInterval seconds of a round a burst of zombies arrives at once. */
	UPROPERTY(EditAnywhere, Category = "ZS|Rounds")
	int32 SurgeFromRound = 3;
	UPROPERTY(EditAnywhere, Category = "ZS|Rounds", meta = (ForceUnits = "s"))
	float SurgeInterval = 25.f;

	// ---- Open world (expeditions) ----
	/** Endless mode for the open map: no rounds. A population is kept in a ring around the player; the round number
	 *  becomes a threat level that rises every ThreatInterval (tougher, faster, more of them, specials join). */
	UPROPERTY(EditAnywhere, Category = "ZS|OpenWorld")
	bool bOpenWorld = false;
	UPROPERTY(EditAnywhere, Category = "ZS|OpenWorld", meta = (ForceUnits = "s"))
	float ThreatInterval = 210.f;
	UPROPERTY(EditAnywhere, Category = "ZS|OpenWorld")
	int32 MaxThreat = 12;
	UPROPERTY(EditAnywhere, Category = "ZS|OpenWorld", meta = (ForceUnits = "cm"))
	float OpenSpawnMin = 3800.f;   // 2026-12-15 (owner): hunters no longer appear close by
	UPROPERTY(EditAnywhere, Category = "ZS|OpenWorld", meta = (ForceUnits = "cm"))
	float OpenSpawnMax = 6800.f;

	/** Open world: share of spawns that are lurking packs (2-4 standing about further out, 32-58 m) rather than
	 *  hunters. Lurkers wake when they see or hear the player. */
	UPROPERTY(EditAnywhere, Category = "ZS|Rounds|Open world")
	float LurkerShare = 0.3f;
	/** Open world: the field - this many zombies scattered over the whole operation area as the run starts (standing
	 *  about in packs of 1-5, in streets, yards and buildings). Asleep beyond FieldSleepDistance, so a city of them
	 *  costs little; the hunters still come on top. zs.Field.Count overrides (dev). */
	UPROPERTY(EditAnywhere, Category = "ZS|OpenWorld")
	int32 FieldCount = 500;
	UPROPERTY(EditAnywhere, Category = "ZS|OpenWorld", meta = (ForceUnits = "cm"))
	float FieldSleepDistance = 4500.f;   // asleep beyond 45 m, awake inside 35 m (they notice you at 16 m at most)
	/** Zombies left this far behind (and out of view) are quietly removed; the population refills near the player. */
	UPROPERTY(EditAnywhere, Category = "ZS|OpenWorld", meta = (ForceUnits = "cm"))
	float RecycleDistance = 8000.f;

	/** Tuning for a threat level in the open world. */
	FZSRoundTuning GetOpenTuning(int32 Threat) const;
	/** The exfil hold: zombies pour in around Center (more alive, quicker spawns, more sprinters) until switched off. */
	void SetSiege(bool bOn, const FVector& Center = FVector::ZeroVector);
	bool IsSieging() const { return bSiege; }

	/** Open world: every HordeInterval a mob of 100-200 comes at the player from one direction (warned HordeWarning
	 *  ahead). The steady trickle pauses while it's on you; it's over when the last of it is dead. */
	UPROPERTY(EditAnywhere, Category = "ZS|OpenWorld", meta = (ForceUnits = "s"))
	float HordeInterval = 300.f;
	UPROPERTY(EditAnywhere, Category = "ZS|OpenWorld", meta = (ForceUnits = "s"))
	float HordeWarning = 20.f;
	/** Most of a horde alive at once (the rest come as they fall). */
	UPROPERTY(EditAnywhere, Category = "ZS|OpenWorld")
	int32 HordeAliveCap = 75;
	/** Dev: the next horde's warning starts now. */
	void ForceHorde() { HordeClock = HordeInterval; }
	/** Dev: the blackout starts its 8 s warning now (even if this run already had one). */
	void ForceBlackout();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	void StartRound(int32 Round);
	/** False if no spawn point could be used right now (the caller retries shortly). */
	bool SpawnOne();
	/** bForSpawn: a new zombie (runs the wait-then-allow-visible clock). Relocations pass false and may use a visible point only if bAllowVisible. */
	bool PickSpawnLocation(FVector& OutLocation, FRotator& OutRotation, bool& bOutAllowRunners, bool bForSpawn = true, bool bAllowVisible = false) const;
	bool IsVisibleToPlayer(const FVector& Point) const;
	void HandleZombieKilled(AZSZombieBase* Zombie, AController* Killer, bool bHeadshot);
	/** The next surge zombie is its alpha. */
	bool bAlphaPending = false;
	void MaybeDropPickup(const FVector& Location);
	void MaybeDropLoot(const AZSZombieBase* Zombie, const FVector& At);
	void PlayStinger(USoundBase* Sound, float Volume, float Pitch) const;

	AZSGameState_Survival* GetState() const;
	APawn* GetPlayerPawn() const;

	UPROPERTY(Transient)
	TObjectPtr<UCurveTable> LoadedCurves;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AZSSpawnPoint>> SpawnPoints;

	FZSRoundTuning Tuning;
	TSet<FName> OpenZones;
	/** The spawn point PickSpawnLocation chose last (for its barricade). */
	mutable TWeakObjectPtr<const class AZSSpawnPoint> LastPickedPoint;

	/** Last time a spawn point out of view of the player was found. */
	/** When spawning started failing because every open point was in view or too close (-1 = not blocked). */
	mutable float SpawnBlockedSince = -1.f;

	/** Every zombie mesh, loaded at map start so spawning mid-fight never waits on a load. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> PreloadedZombieMeshes;
	float SurgeTimer = 0.f;
	int32 SurgeLeft = 0;
	void StartSurge();
	// ---- Open-world hordes ----
	void TickHorde(float DeltaTime);
	/** Once a run, between hordes: the power fails for BlackoutDuration s. Runners pour in, an alpha leads them, the
	 *  flashlight and laser earn their keep, and everything found in the dark is worth double. */
	void TickBlackout(float DeltaTime);
	float BlackoutAt = -1.f;        // run time the warning starts (rolled at the first tick)
	float LastHordeEnd = -1000.f;   // run time the last horde ended (the blackout waits 30 s after one)
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Expedition") float BlackoutEarliest = 330.f;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Expedition") float BlackoutLatest = 470.f;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Expedition") float BlackoutDuration = 60.f;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Expedition") float BlackoutWarning = 8.f;
	bool PickHordeLocation(FVector& OutLocation, FRotator& OutRotation) const;
	float HordeClock = 0.f;
	float HordeWarnLeft = 0.f;
	int32 HordeToSpawn = 0;
	int32 HordeNum = 0;
	float HordeSpawnTimer = 0.f;
	float HordeFailTime = 0.f;
	bool bHordeSwung = false;
	bool bHordeFallback = false;
	float HordeTime = 0.f;
	bool bHordeSpawning = false;
	TArray<TWeakObjectPtr<AZSZombieBase>> HordeMembers;
	/** The field (see FieldCount): placed a few a frame (a time budget) until done. */
	void TickField();
	bool PlaceFieldPack();
	AZSZombieBase* SpawnFieldZombie(const FVector& Location, float Yaw, const FZSRoundTuning& FieldTuning);
	TArray<TWeakObjectPtr<AZSZombieBase>> FieldZombies;
	int32 FieldWanted = -1;     // -1: not started
	int32 FieldPlaced = 0;
	int32 FieldAttempts = 0;
	int32 FieldAmbush = 0;      // the next of the game mode's ambush spots (by the abandoned traffic) to fill
	double FieldStartTime = 0.0;
	FRandomStream FieldRand;
	/** Distance-based detail for the crowd (movement tick rate, shadows), every half second. */
	void TickZombieLOD();
	float LODTimer = 0.f;
	/** Horde director (build-up -> horde -> relief), fed by damage taken, zombies close by and kills. */
	void TickDirector(float DeltaTime);
	float GetReliefSpawnScale() const;
	float Intensity = 0.f;
	float LastPlayerHealth = -1.f;
	float LastPlayerArmor = 0.f;
	float LastHurtTime = -100.f;
	float ReliefLeft = 0.f;
	float ReliefTime = 0.f;
	float BuildUpTime = 0.f;
	float ScanTimer = 0.f;
	int32 CloseZombies = 0;
	int32 ToSpawn = 0;
	bool bBossRound = false;
	bool bBlitzRound = false;   // every 5th round: runners only, a few fewer; a cash bonus and full ammo for surviving it
	void SpawnBoss();
	int32 Alive = 0;
public:
	int32 GetAliveCount() const { return Alive; }
private:
	float SpawnTimer = 0.f;
	float PhaseTimer = 0.f;
	bool bRunOver = false;

	// Open world.
	bool PickOpenSpawnLocation(FVector& OutLocation, FRotator& OutRotation, float MinOverride = -1.f, float MaxOverride = -1.f) const;
	/** Open world: the rest of a lurking pack still to place round LurkAnchor. */
	int32 LurkGroupLeft = 0;
	FVector LurkAnchor = FVector::ZeroVector;
	void RaiseThreat();
	void RecycleFarZombies();
	bool bSiege = false;
	FVector SiegeCenter = FVector::ZeroVector;
	float ThreatTimer = 0.f;
	float RecycleTimer = 0.f;
};
