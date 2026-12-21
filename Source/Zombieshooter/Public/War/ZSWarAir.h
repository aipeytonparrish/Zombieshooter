#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSWarAir.generated.h"

class UStaticMeshComponent;
class UBoxComponent;
class UMaterialInstanceDynamic;
class UAudioComponent;
class UZSHealthComponent;
class UStaticMesh;
class USoundBase;
class UMaterialInterface;
class AZSWarAir;
class UVolumetricCloudComponent;
class USkyAtmosphereComponent;
class UExponentialHeightFogComponent;

/**
 * 1947's air war (Docs/War1947.md, "The air war"): one fighter, US or the Reich's (the owner's Meshy models; the German
 * one with every cross, swastika and eagle painted out). Flown by AZSWarAir with simple steering: it turns toward where
 * it is told to go at a fighter's turn rate, banks into the turn, and keeps its speed. Your rounds reach it (a box over the
 * fuselage and one over the wings, on the weapon channel only); the Reich's carry a health component so a hit shows the
 * hit marker and a kill counts as one. Hit hard enough it smokes; at none it burns, spirals down and blows up where it falls.
 */
UCLASS(NotPlaceable, Transient)
class ZOMBIESHOOTER_API AZSWarPlane : public AActor
{
	GENERATED_BODY()

public:
	AZSWarPlane();

	/** bGerman: the Reich's (red), else ours (blue). Health: how much it takes (the duels' fighters less than an attack run's). */
	void Setup(AZSWarAir* InAir, bool bInGerman, float InHealth, float InSpeed, const FVector& InForward);
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Damage, const struct FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	bool IsGerman() const { return bGerman; }
	bool IsDown() const { return bDown; }
	float GetHealth01() const { return MaxHealth > 0.f ? FMath::Clamp(Health / MaxHealth, 0.f, 1.f) : 0.f; }
	const FVector& GetForward() const { return Forward; }
	float GetSpeed() const { return Speed; }
	FVector GetVelocity3() const { return Forward * Speed; }
	/** Where its guns are (the wing roots, a little ahead): Side -1 left, +1 right. */
	FVector GunPoint(float Side) const;

	// ---- Orders (AZSWarAir) ----
	/** Fly toward this point (it turns there at its turn rate; climbs and dives at most MaxClimb degrees). */
	void SteerTo(const FVector& Point) { Goal = Point; bHasGoal = true; }
	float TurnRate = 32.f;   // degrees a second
	float MaxClimb = 28.f;
	float WantSpeed = 12000.f;
	/** 0 a duel overhead, 1 an attack run (strafe), 2 a bomb run, 3 leaving (gone once out of sight), 4 a drone circling low. */
	uint8 AirRole = 0;
	/** The duels: the plane it is after. */
	TWeakObjectPtr<AZSWarPlane> Prey;
	/** The duels: when it next changes its weave (being chased: it jinks). */
	float WeaveIn = 0.f;
	float WeaveYaw = 0.f;
	float WeaveClimb = 0.f;
	/** Firing: seconds left in the burst, and until the next round. */
	float BurstLeft = 0.f;
	float NextRound = 0.f;
	float BurstCooldown = 0.f;
	/** The run it belongs to (index in AZSWarAir's runs; -1 none). */
	int32 Run = -1;
	/** When it went down (world seconds), who brought it down (0 you, 1 the squad, 2 a fighter, 3 flak / the ground's guns). */
	double DownAt = -1.0;
	int32 DownBy = 3;
	/** Where it will come down (set as it goes down: out toward the edge of the town). */
	FVector CrashAt = FVector::ZeroVector;
	/** Damage it has taken from your own rounds this life (for the log). */
	float FromYou = 0.f;
	int32 HitsFromYou = 0;
	/** The duels: this plane will not come out of the next burst fired at it (one goes down every half minute or so). */
	bool bDoomed = false;
	/** Drones: the point it circles, how wide and how high over the ground. */
	FVector Orbit = FVector::ZeroVector;
	float OrbitR = 3000.f;
	float OrbitAlt = 3500.f;

private:
	friend class AZSWarAir;
	void GoDown(int32 By);
	void Crash();
	void TickDown(float DeltaSeconds);
	void Smoke(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Wings;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MID;
	UPROPERTY(Transient) TObjectPtr<UZSHealthComponent> HealthComp;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> EngineSound;
	TWeakObjectPtr<AZSWarAir> Air;
	bool bGerman = true;
	bool bDown = false;
	bool bCrashed = false;
	float Health = 100.f;
	float MaxHealth = 100.f;
	FVector Forward = FVector::ForwardVector;
	float Speed = 12000.f;
	float Bank = 0.f;
	float Spin = 0.f;
	float SpinRate = 0.f;
	FVector Goal = FVector::ZeroVector;
	bool bHasGoal = false;
	float SmokeIn = 0.f;
	float FireIn = 0.f;
	float Life = 0.f;
};

/**
 * The air war over 1947's town (zs.War.Air): started by the war's game mode when the town is built.
 *  - The duels overhead: pairs and fours of each side's fighters circling and chasing 300 to 600 m up, firing bursts of
 *    tracer; now and then one is hit and goes down smoking and burning, spirals in and blows up out toward the edge of
 *    the town, leaving a column of smoke. A fresh one flies in to take its place.
 *  - The Reich's attack runs on where you are, every zs.War.Air.RaidMin to RaidMax seconds once you have landed (never
 *    during the lift-out): a strafing run (a line of strikes and dust walking across the ground, dodgeable: the radio
 *    calls it and the engines scream first) or a bomb run (the bombs seen falling; none aimed at you; big blasts).
 *  - Ours, every zs.War.Air.Ours seconds or so: a strafing or bomb run on their men or their tanks, well clear of yours.
 *  - Your rounds and your squad's bring the Reich's planes down (it takes many); a kill counts.
 *  - The sky of a battle: flak bursting in black puffs round the planes, guns flashing low on the horizon.
 * Tests: "ZSWar air N" (1 strafe on you, 2 bombs near you, 3 ours strafing, 4 ours bombing, 5 a duel overhead now, 6 the
 * nearest of theirs shot down, 7 the camera onto the nearest plane) and "ZSWarAir <kind>" (the same by name). Log lines
 * start "War air:".
 */
UCLASS(NotPlaceable, Transient)
class ZOMBIESHOOTER_API AZSWarAir : public AActor
{
	GENERATED_BODY()

public:
	AZSWarAir();

	/** Starts the air war over the war's map (once; zs.War.Air 0: not at all). Loads the planes into Keep (held alive). */
	static void Start(class AZSGameMode_War* InWar, TArray<TObjectPtr<UObject>>& Keep);
	static AZSWarAir* Get(const UObject* WorldContext);
	/** "ZSWar air N" / "ZSWarAir <kind>" (see the class comment). */
	static void DevCommand(const UObject* WorldContext, const FString& Kind, float A = 0.f);

	virtual void Tick(float DeltaSeconds) override;

	/** A plane is down (counted, said on the radio). */
	void PlaneDown(AZSWarPlane* Plane);
	/** It has hit the ground at At: the blast, the fire and the column of smoke. */
	void PlaneCrashed(AZSWarPlane* Plane, const FVector& At);
	UStaticMesh* GetPlaneMesh(bool bGerman) const;
	int32 GetDownCount(int32 By) const { return By >= 0 && By < 4 ? Downs[By] : 0; }

protected:
	virtual void BeginPlay() override;

private:
	enum class ERun : uint8 { Strafe, Bomb };
	struct FBomb
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		FVector From = FVector::ZeroVector;
		FVector To = FVector::ZeroVector;
		FVector Vel0 = FVector::ZeroVector;
		float T = 0.f;
		float Fall = 5.f;
		bool bGerman = true;
		bool bWhistle = false;
	};
	struct FRunPlan
	{
		ERun Kind = ERun::Strafe;
		bool bGerman = true;
		TArray<TWeakObjectPtr<AZSWarPlane>> Planes;
		/** The line on the ground (strafe: where the strikes walk from A to B; bombs: where they fall). */
		FVector A = FVector::ZeroVector, B = FVector::ZeroVector;
		FVector Dir = FVector::ForwardVector;
		float Alt = 4500.f;
		float Clock = 0.f;
		float Lead = 9.f;      // seconds from its start until the first strike
		int32 Pass = 0;
		int32 Passes = 1;
		bool bScreamed = false;
		bool bFiring = false;
		bool bDone = false;
		/** Between strafing passes: turning back toward you before the next line is laid. */
		bool bTurning = false;
		float StrikeIn = 0.f;
		float Along = 0.f;     // how far along A->B the strikes have walked (cm)
		int32 Side = 1;
		/** Bombs: where each falls, and which have been let go. */
		TArray<FVector> BombAt;
		TArray<bool> Dropped;
		/** Damage already done to you on this run (capped). */
		float ToYou = 0.f;
		FString What;
	};

	void TickDuels(float DeltaSeconds);
	void TickPlaneGuns(AZSWarPlane* P, float DeltaSeconds);
	void TickRuns(float DeltaSeconds);
	void TickRun(FRunPlan& R, float DeltaSeconds);
	void TickBombs(float DeltaSeconds);
	void TickGroundFire(float DeltaSeconds);
	void TickSky(float DeltaSeconds);
	AZSWarPlane* SpawnPlane(bool bGerman, const FVector& At, const FVector& Fwd, float InHealth, float InSpeed, uint8 InRole);
	void FillDuels(bool bNow);
	/** A run: bGerman on where you are (else ours on theirs). False if there was nothing to run at. */
	bool StartRun(ERun Kind, bool bGerman);
	void Strike(FRunPlan& R, AZSWarPlane* From, const FVector& At);
	void BombBlast(const FVector& At, bool bGerman);
	void Say(const FString& Line, int32 Priority);
	FString FromWhere(const FVector& Dir) const;
	bool MayRaid() const;
	FVector PlayerAt() const;
	FVector DuelCentre() const;

	friend class AZSWarPlane;
	/** Planes leaving (their run done): climbing away, gone once far off. */
	void TickLeaving(float DeltaSeconds);
	/** Drones: a few of each side circling low over the street (zs.War.Air.Drones). */
	void TickDrones(float DeltaSeconds);

	UPROPERTY(Transient) TObjectPtr<UStaticMesh> MeshUS;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> MeshDE;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> DroneUS;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> DroneDE;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> BombMesh;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> BombMat;
	UPROPERTY(Transient) TArray<TObjectPtr<USoundBase>> Sounds;
	UPROPERTY(Transient) TArray<TObjectPtr<AZSWarPlane>> Planes;
	TWeakObjectPtr<class AZSGameMode_War> War;
	TArray<FRunPlan> Runs;
	TArray<FBomb> Bombs;
	int32 Downs[4] = { 0, 0, 0, 0 };
	int32 Crashes = 0;
	float NextRaid = -1.f;
	float NextOurs = -1.f;
	float NextFill = 0.f;
	float NextFlak = 2.f;
	float NextHorizon = 3.f;
	float GroundFireIn = 0.f;
	/** The duels: until the next one overhead is shot down (zs.War.Air.DuelLethality). */
	float DuelKillIn = 18.f;
	float NextDrones = 2.f;
	/** The columns of smoke on the horizon are up (45 s into the mission, with the air war on). */
	bool bColumns = false;
	double LandedAt = -1.0;
	FRandomStream Rng;
	TWeakObjectPtr<AZSWarPlane> Focus;
	/** The planned strikes of the last run (tests: where to look). */
	FVector LastTarget = FVector::ZeroVector;
	/** Where the last plane came down and the last bomb burst (tests: where to look). */
	FVector LastCrash = FVector::ZeroVector;
	FVector LastBlast = FVector::ZeroVector;
	FVector LastDir = FVector::ForwardVector;
	enum ESound { SRoar, SGun, SGunFar, SBoom, SWhistle, SNum };

	/** The war-front sky (zs.War.Sky): the terrain's cloud deck lower and heavier, the air smoky. Live; 0 puts back the sky as made. */
	void TickWarSky();
public:
	/** Tests: one of the cloud material's parameters set by name (a vector's every channel). */
	void SetCloudParam(const FString& Name, float Value);
private:
	TWeakObjectPtr<UVolumetricCloudComponent> SkyClouds;
	TWeakObjectPtr<USkyAtmosphereComponent> SkyAtmos;
	TWeakObjectPtr<UExponentialHeightFogComponent> SkyHaze;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> CloudBase;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> CloudMID;
	bool bSkyFound = false;
	float SkyWas[10] = { -1.f, -1.f, -1.f, -1.f, -1.f, -1.f, -1.f, -1.f, -1.f, -1.f };
	/** The sky as made (put back by zs.War.Sky 0). */
	float OrigBase = 5.f, OrigDepth = 10.f, OrigMieScale = 0.004f, OrigMieAbsScale = 0.0004f, OrigRayScale = 0.033f;
	FLinearColor OrigMie = FLinearColor::White, OrigMieAbs = FLinearColor::White;
	float OrigFogMax = 0.9f, OrigFogCut = 0.f;
};
