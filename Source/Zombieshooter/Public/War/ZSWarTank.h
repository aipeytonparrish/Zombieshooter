#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Raid/ZSRaidSoldier.h"
#include "ZSWarTank.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UNiagaraComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;
class UDecalComponent;

/**
 * A tank on 1947's battlefield: the owner's Meshy Tiger (the Reich's) or Sherman (the United States'), cut into hull
 * and turret in Blender (Tools/Blender/split_tanks.py). It drives a route at a walking pace and stops at its end; it
 * finds the nearest of the other side it can see, swings its turret round and fires from the halt: a shell you can see
 * fly (red for the Reich, blue for the United States) that bursts where it lands - a building, the street, a man.
 * Its first round at a new target falls short (a warning); the ones after creep in.
 *
 * Armour: rounds glance off its front and sides, each chipping a little off it (a full magazine some 3 %, an MG 42's belt
 * more: zs.Tank.MagChip / MGChip); the engine deck behind the turret is its weak spot. Grenades close by hurt it badly,
 * and another tank's shells (three to a Tiger, five to a Sherman).
 *
 * It shows what it has taken: every round leaves a bright scuff of bare steel where it struck, every blast a black
 * scorch; its paint dulls and dirties as its armour goes. At two thirds it smokes off the engine deck; at a third it
 * smokes black, sparks, burns a little, its strips flicker and it limps; pieces come off it at each. Killed, it blows
 * up, its turret is thrown off the ring and lands behind it, and the hull sits black and burning to the end.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSWarTank : public AActor
{
	GENERATED_BODY()

public:
	AZSWarTank();

	/** bTiger: the Tiger, else the Sherman. InTeam: whose side it fights for. Route (XY, cm): where it drives; it stops at the
	 *  last point. Bolt: its shells' colour. */
	void Setup(bool bTiger, EZSRaidTeam InTeam, const TArray<FVector2D>& InRoute, const FLinearColor& InBolt, const FText& InName);
	/** Loads the tanks' fire, muzzle flash and dust into Out (keep it alive): no hitch on a tank's first shot or death. */
	static void Preload(TArray<TObjectPtr<UObject>>& Out);
	/** New orders: drive on to these points. */
	void SetRoute(const TArray<FVector2D>& InRoute);
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Damage, const struct FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	/** A blast Distance cm away whose reach is Reach: bShell for another tank's round (else a grenade or a charge). */
	void TakeBlast(float Distance, float Reach, bool bShell);
	/** Fire at this point now, unless the round would burst too close to the gun, or (ours) on or near our own men:
	 *  false then, and nothing fired. bForce: fire whatever (tests). */
	bool FireAt(const FVector& Point, bool bForce = false);

	bool IsAlive() const { return Health > 0.f; }
	float GetHealth01() const { return MaxHealth > 0.f ? FMath::Clamp(Health / MaxHealth, 0.f, 1.f) : 0.f; }
	/** "TIGER" or "SHERMAN": what it is, for its bar (GetTankName is its call sign, "Bulldog", "Tiger 2"). */
	FString GetKindName() const { return bTiger ? TEXT("TIGER") : TEXT("SHERMAN"); }
	/** At the end of its route (its post), and since when (world seconds). */
	bool HasArrived() const { return bArrived; }
	double GetArrivedAt() const { return ArrivedAt; }
	/** When it was destroyed (world seconds; -1 alive). */
	double GetDiedAt() const { return DiedAt; }
	/** The armour battle's post it was sent to (AZSGameMode_War's list; -1 none). */
	int32 Post = -1;
	/** When it was last given a post (world seconds). */
	double PostedAt = 0.0;
	/** Tests ("ZSWar hurttank F"): its armour set to this share of the whole. */
	void DevSetHealth01(float F);
	/** Tests (zs.Tank.Hurt): a blast at Where (a scorch on it) that takes Share of its whole armour. */
	void DevBlastAt(const FVector& Where, float Share);
	/** Tests (zs.Tank.ClearMarks): every scuff and scorch on it taken off. */
	void DevClearMarks();
	/** 0 whole, 1 smoking (two thirds left), 2 burning and limping (a third), 3 destroyed. */
	int32 GetWearStage() const { return WearStage; }
	float GetSpeed() const { return Speed; }
	bool IsTiger() const { return bTiger; }
	const FText& GetTankName() const { return TankName; }
	/** Where its shells come out. */
	FVector GetMuzzle() const;
	/** The middle of its hull, for markers and distances. */
	FVector GetCentre() const;
	/** Seconds since it last fired (a long time if never). */
	float SinceFired() const;
	/** The nearest point of its armour to At (for blasts). */
	float DistanceTo(const FVector& At) const;

	EZSRaidTeam Team = EZSRaidTeam::Hostile;
	/** When a round of yours last struck it (world seconds; -1 never), and whether that one found the engine deck. For
	 *  the HUD: "glancing" or "engine deck" under the crosshair. */
	double PlayerHitAt = -1.0;
	bool bPlayerHitWeak = false;
	/** When it last lost armour to anything (world seconds), for the HUD's bar to flash. */
	double HurtAt = -1.0;

private:
	void Drive(float DeltaSeconds);
	void Aim(float DeltaSeconds);
	void PickTarget();
	void Fire();
	void Die();
	void TickShells();
	bool CanSee(const FVector& From, const AActor* Who, const FVector& Point) const;
	/** Something solid across the leg From -> To (a box as wide as it, above the kerbs): the town's walls, wrecks, heaps,
	 *  sandbags, another tank. Out: where. */
	bool LegBlocked(const FVector2D& From, const FVector2D& To, FVector* OutWhere = nullptr) const;
	/** Its route from Leg on, moved round whatever stands across it (each blocked leg's end slid sideways, up to 10 m,
	 *  to the first clear one; or a point put in beside what is in the way). Cheap: a few sweeps, now and then. */
	bool ClearRoute();   // (true when it found a way round all of it)
	double NextRouteCheck = 0.0;
	double ArrivedAt = 0.0;
	/** Its gun has a clear line to Point (traced from where the muzzle would be, turned toward it): a house front
	 *  between it and the target is not a shot - that is where the shells "into a wall" came from. */
	bool LineOfFire(const AActor* Who, const FVector& Point) const;
	/** Killed: the ammunition going up a beat after the first blast, then again. */
	void CookOff();
	int32 CookOffs = 0;
	double NextSmoke = 0.0;
	FTimerHandle CookOffTimer;

	// ---- Wear: the marks of what struck it, its paint, its stages ----
	/** Armour lost (any cause): Amount off its health, At/Dir where and which way it struck (Dir zero: unknown). */
	void Hurt(float Amount, const FVector& At, const FVector& Dir);
	/** The paint for its state (Wear 0 new .. 1 nearly gone; bDead: burnt). */
	void ApplyPaint(float Wear, bool bDead);
	/** Into a new stage (1 smoking, 2 burning): the log line, pieces off the side struck, the speed it can make. */
	void EnterStage(int32 Stage, const FVector& At, const FVector& Dir);
	/** A mark at At on its armour: a round's bright scuff (bScorch false; Dir the round's travel, Normal the face) or a
	 *  blast's black scorch (Size cm across). On the turret if bTurret (it turns with it). bOnFace: At is on the mesh's
	 *  own face (a shallow mark); else on a box round it (projected deeper, to reach the face). */
	void AddMark(const FVector& At, const FVector& Normal, const FVector& Dir, bool bScorch, float Size, bool bTurret, bool bOnFace);
	/** The armour's own face along From -> To (the hull's and turret's meshes, traced alone): false if it misses them. */
	bool ArmourFace(const FVector& From, const FVector& To, FHitResult& Out, bool& bOnTurret);
	/** A blast's scorch, from the blast's own point B (or, unknown, the side toward the player). */
	void ScorchFrom(const FVector& B, float Size);
	/** Where the blast that is hurting it now went off (its flash's light, spawned this frame), if it can be found. */
	bool FindBlast(float Distance, FVector& Out) const;
	/** A man wedged against it (its hull a hair into him, something solid at his back: the engine moves him no further) goes
	 *  through its edge to clear ground beside it, instead of running on the spot. */
	void FreeWedged(double Now);
	double NextFree = 0.0;
	TMap<TWeakObjectPtr<AZSRaidSoldier>, FVector> WedgedAt;
	TArray<TWeakObjectPtr<AZSRaidSoldier>> LetThrough;
	/** Alive and hurt: the smoke, sparks and fire of its stage. */
	void TickWear(double Now);
	/** Dead: the turret's flight, the hull settling, the smoke. */
	void TickWreck(double Now, float DeltaSeconds);

	int32 WearStage = 0;
	float WearShown = -1.f;
	double NextWearSmoke = 0.0;
	double NextSpark = 0.0;
	float CruiseWhole = 240.f;
	/** A blast whose point is known (a shell of another tank's): taken by the next TakeBlast. */
	bool bPendingBlast = false;
	FVector PendingBlast = FVector::ZeroVector;
	/** The last scorch (not two for one blast). */
	FVector LastScorch = FVector::ZeroVector;
	double LastScorchAt = -1.0;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UDecalComponent>> Scuffs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UDecalComponent>> Scorches;
	int32 NextScuff = 0;
	int32 NextScorch = 0;
	/** Each Paint instance's own values, to wear from. */
	TArray<FLinearColor> PaintTint;
	TArray<float> PaintSat;
	TArray<float> PaintRough;
	TArray<float> PaintMetal;
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> SmallFire;
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> RingFire;
	/** The wreck: the turret ring in the actor's frame; the turret's flight from where it sat to where it lands. */
	FVector RingLocal = FVector::ZeroVector;
	FTransform TurretFrom;
	FVector TurretLand = FVector::ZeroVector;
	FQuat TurretLandRot = FQuat::Identity;
	FVector TumbleAxis = FVector::ForwardVector;
	float TurretFlight = 1.5f;
	float TurretApex = 450.f;
	bool bTurretThrown = false;
	bool bTurretLanded = false;
	/** The wreck's fires have burnt out (zs.Tank.WreckBurn): only a thin smoke now, then none. */
	bool bBurntOut = false;
	double BurntOutAt = 0.0;
	/** The thrown turret is down but a man stands where it lies: its box blocks only once he is clear. */
	bool bTurretBoxPending = false;
	double NextTurretBoxTry = 0.0;
	FVector DeadAt = FVector::ZeroVector;
	FRotator DeadRot = FRotator::ZeroRotator;
	float SettleRoll = 0.f;
	/** Limping, it lists to the side it was struck on (+1 right, -1 left). */
	float ListSide = 1.f;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UBoxComponent> HullBox;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UBoxComponent> TurretBox;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Hull;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Turret;
	/** The strips' glow: the instances made for it, each one's own strength, and the share of it shown now (less with
	 *  the camera against the hull). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> GlowMIDs;
	TArray<float> GlowBase;
	float GlowShown = -1.f;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> MuzzleLight;
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> TrackDust;
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> Burning;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Paint;

	TArray<FVector2D> Route;
	int32 Leg = 0;
	bool bTiger = true;
	FLinearColor Bolt = FLinearColor::Red;
	FText TankName;
	float Scale = 1.3f;
	/** In the hull mesh's own frame (cm, unscaled): the turret ring, and the muzzle from the ring. */
	FVector Pivot = FVector::ZeroVector;
	FVector MuzzleFromPivot = FVector(0.f, 340.f, 50.f);
	/** The mesh's forward is +Y; the actor's is +X. */
	float MeshYaw = -90.f;
	float HalfLength = 300.f;
	float HalfWidth = 120.f;
	float Speed = 0.f;
	float Cruise = 240.f;
	float Health = 900.f;
	float MaxHealth = 900.f;
	float TurretYaw = 0.f;       // turret's yaw relative to the hull (degrees)
	float Pitch = 0.f, Roll = 0.f;
	double NextShot = 0.0;
	double NextLook = 0.0;
	double LastShot = -1000.0;
	double HaltUntil = 0.0;
	double DiedAt = -1.0;
	double NextDust = 0.0;
	float Blocked = 0.f;
	/** A target it could not safely fire on (too close, or ours too near it): left alone for a few seconds. */
	TWeakObjectPtr<AActor> Refused;
	double RefusedUntil = 0.0;
	/** Its last try at a shot was refused: it does not stop again for that target until it has fired. */
	bool bLastRefused = false;
	bool bArrived = false;
	float Recoil = 0.f;
	TWeakObjectPtr<AActor> Target;
	int32 ShotsAtTarget = 0;
	/** The tank it last ranged on and its rounds at it: switching to a man and back is not a new ranging round. */
	TWeakObjectPtr<AActor> RangedOn;
	int32 RangedShots = 0;
	/** Its rounds at you (kept while it looks away and back, for 40 s): the first falls short, the next creep in. */
	int32 ShotsAtMe = 0;
	double LastAtMe = -1000.0;
	FVector2D TurretPopDir = FVector2D::ZeroVector;

	struct FShell
	{
		FVector From = FVector::ZeroVector;
		FVector To = FVector::ZeroVector;
		FVector Normal = FVector::UpVector;
		double ArriveAt = 0.0;
		bool bWall = false;
		/** It strikes another tank: a heavier burst, sparks off the armour, and the round's own punch on top of the burst. */
		bool bOnTank = false;
		TWeakObjectPtr<AZSWarTank> HitTank;
	};
	TArray<FShell> Shells;
};
