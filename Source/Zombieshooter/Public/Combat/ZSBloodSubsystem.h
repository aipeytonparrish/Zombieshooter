#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ZSBloodSubsystem.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UDecalComponent;
class USoundBase;

/** What a bullet hit, for impact effects and sounds (guessed from the surface's material / mesh name). */
enum class EZSSurface : uint8
{
	Concrete,
	Metal,
	Wood,
	Glass,
	Dirt,
	Flesh,
};

/**
 * Blood and bullet impacts for the whole world, all pooled:
 *  - particles: billboarded instanced quads (blood mist, droplets, dust, debris, sparks), one draw call per kind;
 *  - decals: textured blood splats / pools that grow in, and bullet holes (oldest recycled past the caps);
 *  - impact sounds per surface (RealWeaponSoundFX bullet cues), throttled so a shotgun blast isn't 9 sounds.
 * Materials and textures are our own (Tools/Import/create_gore_fx.py).
 */
UCLASS()
class ZOMBIESHOOTER_API UZSBloodSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** A bullet / blade hit flesh: exit spray, mist, droplets, a splat on the wall / floor behind. Direction = travel. */
	void SpawnHitBlood(const FVector& Location, const FVector& Direction, float Intensity = 1.f);

	/** Pool of blood under a body (on death). */
	void SpawnPool(const FVector& Location);

	/** A bullet hit world geometry: hole decal, dust / sparks / splinters, impact sound. */
	void SpawnImpact(const FHitResult& Hit, const FVector& Direction, bool bPlaySound = true);
	/** A bullet off an armoured infected's plate: sparks and a ping (bBreak: the plate gives, a burst and fragments). */
	void SpawnArmorHit(const FVector& Where, const FVector& Direction, bool bBreak);

	/** A few drops falling from a point (stumps, gibs in flight). */
	void SpawnDrip(const FVector& Location, const FVector& Velocity, int32 Count = 2);

	/** One smoke billow (AZSSmokeColumn): grows from StartSize to EndSize over Life seconds. */
	void SpawnSmoke(const FVector& Location, const FVector& Velocity, float StartSize, float EndSize, float Life, const FLinearColor& Color, float Opacity);
	/** A glowing ember drifting up. */
	void SpawnEmber(const FVector& Location, const FVector& Velocity);
	/** Muzzle flash: a hot white-yellow star of short additive streaks at the muzzle, mostly forward. */
	/** Brightness scales the flame colour (the weapon passes the map exposure compensation). */
	void SpawnMuzzleFlash(const FVector& Location, const FVector& Forward, float Scale = 1.f, float Brightness = 1.f);
	/** 1947: a charged gun's flash in its own colour (blue for the US's guns, red for the Reich's): a hot core, a tongue
	 *  of flame forward, star points out the sides, a few embers and a wisp of smoke. Scale 1 = a rifle's. */
	void SpawnBoltFlash(const FVector& Location, const FVector& Forward, const FLinearColor& Colour, float Scale = 1.f);
	/** A round striking a soldier's armour or machine parts: sparks off it, a few skipping away as ricochets, in Colour
	 *  (the round's) and white-hot. Direction = the round's travel. */
	void SpawnBodySparks(const FVector& Where, const FVector& Direction, const FLinearColor& Colour, float Scale = 1.f);

	/** A puff of dust (slides, landings). */
	void SpawnDust(const FVector& Location, const FVector& Velocity, float Scale = 1.f);

	/** Splat decal on a surface (normal points out of it). */
	void SpawnSplat(const FVector& Location, const FVector& Normal, float Size);

	/** Round 4 (zs.Blood.Rich): one of the player's rounds is about to hurt Victim (the bone it struck, its damage, a head
	 *  shot): the blood that his hit spills next knows where it went in and how hard. Called just before the damage. */
	void NoteRound(AActor* Victim, FName Bone, const FVector& Where, const FVector& Dir, float Damage, bool bHead);

	static EZSSurface SurfaceOf(const FHitResult& Hit);

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	int32 MaxParticles = 2200;   // room for the expedition's fires, smoke columns and ash on top of a fight
	int32 MaxBloodDecals = 160;   // three times the crowd: the street keeps the mess longer
	int32 MaxHoleDecals = 160;

private:
	enum class EKind : uint8 { Puff, Drop, Spark };

	struct FParticle
	{
		FVector Location;
		FVector Velocity;
		FLinearColor Color;
		float Life = 0.f;
		float MaxLife = 0.5f;
		float Size = 5.f;
		float EndSize = 5.f;
		float Gravity = 0.f;      // fraction of world gravity
		float Drag = 0.f;         // velocity damping per second
		float Opacity = 1.f;
		float Stretch = 0.f;      // length scale from speed (drops / sparks)
		EKind Kind = EKind::Puff;
		bool bFresh = true;       // not aged on its spawn frame (short flashes must be drawn at least once)
	};

	struct FDecalSlot
	{
		TObjectPtr<UDecalComponent> Decal;
		TObjectPtr<class UMaterialInstanceDynamic> MID;
		float Grow = 1.f;       // 0..1 growth in progress
		float TargetSize = 10.f;
		float GrowRate = 2.5f;  // per second
		float Aspect = 1.f;     // length along the decal's Y over its width (Z): spatter thrown along a surface runs long
	};

	/** Round 4: a man our blood has marked - his wounds (drawn on his body and clothes), his trail while he bleeds, and
	 *  the pool that spreads under him once he is down. */
	struct FVictim
	{
		TWeakObjectPtr<APawn> Who;
		TWeakObjectPtr<class UMaterialInstanceDynamic> WoundMID;
		TArray<FVector4> Wounds;      // pre-skinned centre (cm) and radius
		int32 NextWound = 0;
		int32 Hits = 0;
		float Bleed = 0.f;            // 0..1: how hard he bleeds now (trails), ebbing away
		double LastHit = 0.0;
		double DeadSince = 0.0;
		FVector LastTrail = FVector::ZeroVector;
		float DripClock = 0.f;
		bool bPooled = false;
		bool bCyborg = false;         // a converted Reich soldier: oil in the blood, sparks off the machine in him
		bool bBig = false;
		bool bHeadHit = false;
		// Round 6: the wound that killed him goes on spurting for a second as he falls, and a second pool spreads from it.
		FName LastBone;
		FVector LastOut = FVector::ForwardVector;
		int32 Spurts = 0;
		double NextSpurt = 0.0;
		bool bLobe = false;
	};
	TArray<FVictim> Victims;
	FVictim* VictimFor(APawn* Who, bool bAdd);
	void TickVictims(float DeltaTime);
	void AddWoundMark(FVictim& V, const FVector& Where, FName Bone, const FVector& Dir, float Radius);
	/** The rich hit: the pack's spray out of the wound, exit splatter on the wall / floor behind, drops under him. */
	void SpawnRichHit(const FVector& Location, const FVector& Dir, float Intensity);
	/** A splatter decal for a wall or the floor (the owner's blood decals, or oil). */
	UMaterialInterface* SplatterDecal(bool bOil);
	/** Puts a splat: Along (a direction across the surface) is the way it runs, Aspect how long it runs. */
	void PlaceSplat(const FVector& Location, const FVector& Normal, float Size, const FVector& Along, float Aspect, UMaterialInterface* Material, float Grow0, float GrowRate);
	/** A pool under a body: wide, slow, glossy (oil for the machine in a converted man). */
	void PlacePool(const FVector& Ground, const FVector& Normal, float Size, bool bOil, float GrowRate);
	class UNiagaraSystem* PackSpray(const TCHAR* Folder, const TCHAR* Name);
	bool SprayBudget();

	struct FNote
	{
		TWeakObjectPtr<AActor> Victim;
		FName Bone;
		FVector Where = FVector::ZeroVector;
		float Damage = 0.f;
		bool bHead = false;
		uint64 Frame = 0;
	};
	FNote Note;
	TArray<double> SprayTimes;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInterface>> OwnerSplats;   // /Game/blooddecals (normal-mapped, wet)
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInterface>> OilSplats;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> DustSplats;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> DustPool;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> OilPool;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> WoundBase;
	UPROPERTY(Transient) TMap<FString, TObjectPtr<class UNiagaraSystem>> Sprays;
	bool bRichTried = false;
	void EnsureRich();

	void EnsureResources();
	UInstancedStaticMeshComponent* MakeISM(const TCHAR* Name, UMaterialInterface* Material);
	FParticle* AddParticle(EKind Kind);
	FDecalSlot* NextSlot(TArray<FDecalSlot>& Pool, int32& Next, int32 Max, UMaterialInterface* Material);
	void UpdateISM(UInstancedStaticMeshComponent* ISM, EKind Kind, const FVector& CamLoc);
	void PlayImpactSound(EZSSurface Surface, const FVector& Location);

	UPROPERTY(Transient) TObjectPtr<AActor> Host;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> PuffISM;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> DropISM;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> SparkISM;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> SplatMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> PoolMaterial;
	/** The mission's wet blood from the owner's RealisticBlood pack (pools and wall splatter), when it is installed. */
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInterface>> PackPools;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInterface>> PackSplats;
	bool bPackTried = false;
	/** Round 4: the pack puddles are run as dynamic instances (nothing saved); their own SpecularValue, Darkness and
	 *  DistortIntensity (-1 = not found), scaled live by zs.Blood.PoolLook. */
	TArray<FVector3f> PoolBase;
	FString PoolLookApplied;
	void ApplyPoolLook();
	/** A pack pool / splatter for the mission (null elsewhere, or without the pack). */
	UMaterialInterface* PackBlood(bool bPool);
public:
	/** Loads the mission's pack blood now (the briefing), not on the first hit of the first firefight. */
	void WarmPackBlood() { PackBlood(true); }
	/** The rich blood too (the owner's decals, the pack's sprays): loaded now, not on the first hit. */
	void WarmRichBlood() { EnsureRich(); }
private:
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> HoleMaterial;
	UPROPERTY(Transient) TMap<uint8, TObjectPtr<USoundBase>> ImpactSounds;
	UPROPERTY(Transient) TObjectPtr<USoundBase> FleshSound;

	TArray<FParticle> Particles;
	TArray<FDecalSlot> BloodDecals;
	TArray<FDecalSlot> HoleDecals;
	int32 NextBlood = 0;
	int32 NextHole = 0;
	double LastImpactSoundTime = -1.0;
	double LastFleshSoundTime = -1.0;
	bool bTriedResources = false;
};
