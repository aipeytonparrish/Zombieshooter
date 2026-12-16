#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ZSZombieBase.generated.h"

class UAnimSequence;
class UZSHealthComponent;
class UZSZombieAnimInstance;
class AZSZombieBase;

DECLARE_MULTICAST_DELEGATE_ThreeParams(FZSOnZombieKilled, AZSZombieBase* /*Zombie*/, AController* /*Killer*/, bool /*bHeadshot*/);

UENUM(BlueprintType)
enum class EZSZombieType : uint8
{
	Walker,
	Runner,
	// ---- Specials (Milestone 11) ----
	Crawler,    // legless, low to the ground, hard to hit
	Exploder,   // swollen; bursts when shot dead or when it reaches you
	Spitter,    // lobs acid from range
	Brute,      // huge, tanky, charges and knocks you back
	Screamer,   // shrieks to enrage nearby zombies
	Boss        // round-20 mutant (Milestone 12)
};

UENUM()
enum class EZSBossAction : uint8
{
	None,
	Slam,      // telegraphed ground slam (jump or get out of the ring)
	Throw,     // hurls a chunk of debris at a marked spot
	Roar,      // calls in adds (also on phase change)
	Charge,    // phase 3: rushes the player
	Exposed    // stunned after a slam: weak points take triple damage
};

UENUM(BlueprintType)
enum class EZSZombieState : uint8
{
	Spawning,
	Enraging,   // runner's roar before charging
	Chasing,
	Attacking,
	Staggered,
	Lurking,    // open world: standing about / shuffling until it notices the player
	Dead
};

/** One of the owner's zombie characters: mesh + its own animation set (all on the same skeleton). */
USTRUCT()
struct FZSZombieAppearance
{
	GENERATED_BODY()

	FString MeshPath;
	FString AnimPrefix;               // e.g. /Game/ZombieCity01/Animations/Anim_ZombieCity01_
	TArray<FString> Idles, Walks, Attacks, HitReacts, Deaths;
	FString Run, Rage;
	float WalkAnimSpeed = 120.f;      // cm/s the walk clip was authored at
	float RunAnimSpeed = 380.f;
	TArray<float> AttackHitFractions; // when in each attack clip the blow lands (0..1)
	TArray<FString> Outfits;          // clothing worn over the body: each entry one outfit, mesh paths separated by ';'
	int32 Weight = 1;                 // how often this character is picked
};

/**
 * Zombie base (Milestone 4: Walker + Runner). Chases the player on the NavMesh (or straight at them when the
 * level has no NavMesh, e.g. the quick-test map), attacks in melee, flinches when shot, and goes full ragdoll on
 * death with an impulse from the killing shot. Headshots come from the physics-asset head body.
 * Specials (Crawler, Exploder, ...) subclass this in Milestone 11.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSZombieBase : public ACharacter
{
	GENERATED_BODY()

public:
	/** Set when spawned outside a boarded window: the zombie has to get through it first. Cleared once inside. */
	UPROPERTY(Transient)
	TObjectPtr<class AZSBarricade> Barricade;

	/** Alight from a Cinder round until this world time (burns don't stack). */
	double BurningUntil = 0.0;

	AZSZombieBase();

	/** Sends it to a boarded window (fresh progress tracking for the walk there). */
	void SetBarricade(class AZSBarricade* InBarricade) { Barricade = InBarricade; BarricadeBestDist = 1.e9f; BarricadeStuck = 0.f; }

	/** Overlay material (wounds, special glow) on the body and its clothes. */
	void SetOverlayOnBody(UMaterialInterface* Overlay);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Zombie", meta = (ExposeOnSpawn = true))
	EZSZombieType ZombieType = EZSZombieType::Walker;

	// ---- Tuning (per type; set in ApplyTypeDefaults, override in Blueprint children) ----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Zombie")
	float WalkerHealth = 55.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Zombie")
	float RunnerHealth = 40.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Zombie")
	FVector2D WalkerSpeedRange = FVector2D(95.f, 140.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Zombie")
	FVector2D RunnerSpeedRange = FVector2D(320.f, 385.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Zombie")
	float AttackDamage = 40.f;   // 3 swipes down an unarmoured survivor (and they hurt)

	/** Start an attack when the player is this close (2D, cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Zombie")
	float AttackRange = 135.f;

	/** The blow connects if the player is still within AttackRange + this when it lands. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Zombie")
	float AttackReachBonus = 45.f;

	/** Chance a non-lethal hit makes the zombie flinch (headshots always do). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Zombie")
	float FlinchChance = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Zombie")
	float FlinchCooldown = 1.2f;

	/** Ragdoll impulse from the killing shot (scaled by damage). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Zombie")
	float DeathImpulse = 9000.f;

	/** Seconds a ragdoll stays before being removed (pooling arrives with the round system). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Zombie")
	float CorpseLifetime = 25.f;

	/** Round scaling, set by the round manager before the zombie finishes spawning. */
	UPROPERTY(BlueprintReadWrite, Category = "ZS|Zombie", meta = (ExposeOnSpawn = true))
	float HealthMultiplier = 1.f;

	UPROPERTY(BlueprintReadWrite, Category = "ZS|Zombie", meta = (ExposeOnSpawn = true))
	float SpeedMultiplier = 1.f;

	/** A walker that jogs (round-based pace tiers: shamble, jog, sprint). Set before FinishSpawning. */
	bool bJogger = false;
	/** Open world: starts out lurking (idle, shuffling about) until it sees or hears the player, or is hurt. Set
	 *  before FinishSpawning. */
	bool bLurker = false;
	/** Open world: one of the field - the zombies scattered over the whole city when the run starts (not counted in the
	 *  hunters' cap, never recycled; far from the player they sleep). Set before FinishSpawning. */
	bool bField = false;
	/** Asleep: no actor, movement, AI or health ticking (a lurker far from the player). Waking or any hit undoes it. */
	void SetDormant(bool bSleep);
	bool IsDormant() const { return bDormant; }
	/** A chaser left far behind goes back to standing about where it is (the field keeps its numbers). */
	void ReturnToLurk();
	/** Open world: plated (a Division-style armour bar). Body shots spend the armour first and only spark; headshots go
	 *  straight through. Set before FinishSpawning. */
	bool bArmored = false;
	bool HasArmorLeft() const;
	/** A surge's leader: a big, plated sprinter in burned skin. While it lives the infected round it run faster; killing
	 *  it staggers them. Set before FinishSpawning (it forces plates and a runner). */
	bool bAlpha = false;
	bool IsAlpha() const { return bAlpha; }
	/** Plays a stagger (stops it in its tracks for a moment), as a heavy hit does. */
	void PlayStagger();
	/** In the beam of a weapon light: takes +10 % damage until then (game time). */
	float LitUntil = -1.f;
	bool IsLurking() const { return State == EZSZombieState::Lurking; }
	bool IsCrawling() const { return bCrawling; }

	/** Body on the UE4 mannequin skeleton: the shared mocap set (Mocap_Zombie) plays on it - varied walks, runs and
	 *  sprints, ten more swings, directional hit reactions, knock-backs and directional falls. */
	bool bMocap = false;
	/** Lurking -> hunting (a snarl, sprinters scream first). bAlertPack wakes the lurkers standing round it. */
	void WakeUp(bool bAlertPack = true);
	/** A loud noise (a gunshot, a blast, a boot on concrete): lurkers within Radius * WakeFraction know it is you and
	 *  come; the ones further out only heard something - they walk to where it came from, look about, and settle again
	 *  if they find nothing there (zs.Investigate 0: everyone in Radius wakes, as before). */
	static void AlertNoise(UWorld* World, const FVector& Where, float Radius, float WakeFraction = 0.5f);
	/** Lurking: go and look at Where (see AlertNoise). */
	void Investigate(const FVector& Where);
	bool IsInvestigating() const { return bInvestigating; }

	// ---- The grab: a walker whose swing lands can hang on (AZSPlayerCharacter::TryBeginGrab decides). It bites until
	// you shove it off (melee), dash out of its arms, kill it, or it lets go.
	bool IsGrabbing() const { return bGrabbing; }
	/** Thrown off: it reels back along ShoveDir and staggers. */
	void BreakGrab(const FVector& ShoveDir);
	/** A shove from the player's melee: pushed back a step and staggered (no damage). Breaks a grab. The same body
	 *  cannot be shoved again for two seconds (no holding a crowd off for ever with the knife) unless bForce.
	 *  True: it was shoved. */
	bool Shove(const FVector& Dir, bool bForce = false, float Push = 360.f);
	/** Off balance (just shoved, tackled, slammed or thrown off): for a moment every bullet into it counts half as
	 *  much again. The opening is short - shove, then shoot. */
	bool IsExposed() const { return GetWorld() && GetWorld()->GetTimeSeconds() < ExposedUntil; }
	double ExposedUntil = 0.0;
	/** The damage being applied right now got the exposed bonus (the shooter reads it back for the hit marker). */
	bool bLastHitExposed = false;
	bool IsStaggered() const { return State == EZSZombieState::Staggered; }
	/** Open to a finishing blow: on its belly, or reeling from a wound (not from a mere shove). */
	bool IsFinishable() const { return bCrawling || (State == EZSZombieState::Staggered && !bShoveStagger); }
	double ShoveImmuneUntil = 0.0;
	bool bShoveStagger = false;
	/** Dev (ZSHerd): blood-trail marks laid since the game started. */
	static int32 TrailMarks;
	/** Dev (ZSHerd): rounds that landed with the exposed bonus since the game started. */
	static int32 ExposedHits;
	/** The scream that starts a rush. */
	void Howl() { Vocalize(2); }
	/** Bullet hits that paid hit cash this life (capped), and whether the hit being applied is a knife. */
	int32 PaidHits = 0;
	bool bMeleeHit = false;

	/** Fires once when this zombie dies. */
	FZSOnZombieKilled OnKilled;

	static FText TypeName(EZSZombieType Type);
	bool IsSpecial() const { return ZombieType >= EZSZombieType::Crawler; }

	/** A bullet into the body once it's down: the part it hits jerks (a small push, not a throw) and bleeds where it went in. */
	void OnCorpseShot(const FHitResult& Hit, const FVector& ShotDir, float Damage);

	/** Legs gone: drop to the ground and crawl (uses the mannequin crawl clips through a compatible skeleton). */
	void BecomeCrawler(bool bHideLegs);
	/** Exploder burst (also used when one dies). */
	void Explode();
	/** Screamer buff: move faster for a while. */
	void ApplySpeedBuff(float Multiplier, float Duration);

	// ---- Boss ----
	static constexpr float BossMaxHealth = 16000.f;
	bool IsBoss() const { return ZombieType == EZSZombieType::Boss; }
	int32 GetBossPhase() const { return BossPhase; }
	bool IsBossExposed() const { return BossAction == EZSBossAction::Exposed; }

	UFUNCTION(BlueprintPure, Category = "ZS|Zombie")
	EZSZombieState GetZombieState() const { return State; }

	UFUNCTION(BlueprintPure, Category = "ZS|Zombie")
	bool IsDead() const { return State == EZSZombieState::Dead; }
	float GetMoveSpeed() const { return MoveSpeed; }

	/** The round's last stragglers break into a run: raises the base pace for good (any type, brutes included).
	 *  Crawlers stay crawling. */
	void Hurry(float Speed);

	UZSHealthComponent* GetHealth() const { return Health; }
	bool IsDirectChasing() const { return bDirectChase; }
	/** World time of the last damage taken (the HUD shows a health bar over recently hit zombies). */
	float GetLastHitTime() const { return LastHitTime; }

	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	/**
	 * Bullet test against the body as drawn: the animated mesh's own triangles (TraceMesh); the skeleton capsules
	 * (TraceCapsules) only where the mesh's CPU data can't be read. A shot that visibly lands on the zombie counts, edges of the
	 * silhouette included. Fills OutHit like a hit on the mesh (BoneName = the body part hit). Severed parts don't count.
	 */
	bool TraceBody(const FVector& Start, const FVector& End, FHitResult& OutHit);

	/**
	 * Exact test against the skinned triangles of the LOD being drawn (CPU-skinned once per frame, only when a shot comes
	 * near; body-part boxes skip most triangles). bOutMeshAvailable: false when the mesh's CPU data can't be read.
	 */
	bool TraceMesh(const FVector& Start, const FVector& End, FHitResult& OutHit, bool* bOutMeshAvailable = nullptr);

	/** Capsules built from the skeleton (torso, shoulders, limbs, head), a touch inside the silhouette. */
	bool TraceCapsules(const FVector& Start, const FVector& End, FHitResult& OutHit);

	/** Number of living zombies (for debug / the round system). */
	static int32 GetLiveCount() { return LiveCount; }
	/** Loads every zombie mesh into Out (kept alive by the caller). */
	static void PreloadMeshes(TArray<TObjectPtr<UObject>>& Out);
	/** Where it stands now counts as its ground (after a spawn or a teleport). */
	void ResetGroundHeight() { GroundZ = GetActorLocation().Z; bHasGroundZ = true; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, Category = "ZS|Zombie")
	TObjectPtr<UZSHealthComponent> Health;

	UPROPERTY(VisibleAnywhere, Category = "ZS|Zombie")
	TObjectPtr<USceneComponent> AimBody;

	UPROPERTY(VisibleAnywhere, Category = "ZS|Zombie")
	TObjectPtr<USceneComponent> AimHead;

private:
	/** Vocals: groans while it hunts, a snarl on each swing, screams from sprinters, a rattle on death. At most a few
	 *  voices sound at once across the horde. Kind: 0 groan, 1 snarl, 2 scream, 3 death. */
	void Vocalize(int32 Kind);
	float NextVocalTime = 0.f;
	void UpdateLurk(float DeltaSeconds);
	float LurkCheckTimer = 0.f;
	float LurkMoveTimer = 0.f;
	// Investigating a noise (still Lurking: it has not seen you).
	bool bInvestigating = false;
	bool bInvestigateArrived = false;
	FVector InvestigateLoc = FVector::ZeroVector;
	double InvestigateUntil = 0.0;
	double InvestigateRedirectAt = 0.0;
	// Grabbing the player (State is Attacking throughout).
	bool bGrabbing = false;
	float GrabBiteTimer = 0.f;
	void StartGrab();
	void UpdateGrab(float DeltaSeconds);
	void EndGrab();
	// A wounded body leaves a trail.
	float BleedTimer = 0.f;
	void TickBleed(float DeltaSeconds);
	// Hanging back and watching you (a stalker, the ring before a rush): its eyes widen.
	double WatchingUntil = 0.0;
	float EyeWatch = 0.f;
	void TickEyes(float DeltaSeconds);
	void ApplyAppearance();
	void ApplyTypeDefaults();
	UAnimSequence* LoadAnim(const FString& Name) const;
	UAnimSequence* RandomAnim(const TArray<TObjectPtr<UAnimSequence>>& From) const;

	void UpdateChase(float DeltaSeconds);
	void UpdateAttack(float DeltaSeconds);
	void StartAttack();
	void FaceTarget(float DeltaSeconds, float Rate);
	APawn* GetTarget() const;

	UFUNCTION()
	void HandleDeath(UZSHealthComponent* InHealth, AController* Killer, AActor* DamageCauser);

	void EnterRagdoll();

	// ---- Specials ----
	void ApplySpecialLook();
	/** Two small glowing eyes on the head bone (amber, red on specials); they go out on death or when the head comes off. */
	void AddGlowingEyes();
	void PutOutEyes();
	void UpdateSpecial(float DeltaSeconds);
	bool TrySpecialAction(float Dist2D, APawn* Target);
	void FireSpit();
	void Scream();
	bool HasLineOfSight(const APawn* Target) const;

	// ---- Gore ----
	/** Maps a hit bone to the bone that gets cut (or None). */
	static FName SeverBoneFor(FName HitBone);
	void Sever(FName Bone, const FVector& Direction);

	TMap<FName, float> LimbDamage;
	TSet<FName> Severed;
	float SpecialCooldown = 0.f;
	float SpecialTime = -1.f;     // >= 0 while a special action runs
	bool bSpecialFired = false;
	bool bExploded = false;
	bool bCrawling = false;
	float BuffTime = 0.f;
	float BuffMultiplier = 1.f;
	float AlphaAuraTimer = 0.f;
	float ChargeTime = 0.f;
	TWeakObjectPtr<AController> LastInstigator;

	// ---- Boss (ZSZombieBoss.cpp) ----
	void ApplyBossDefaults();
	void UpdateBoss(float DeltaSeconds);
	void StartBossAction(EZSBossAction Action);
	void BossSlamImpact();
	void BossThrow();
	void BossRoar(int32 Adds);
	float BossDamageScale(FName Bone) const;
	void PublishBoss();
	int32 BossPhase = 1;
	EZSBossAction BossAction = EZSBossAction::None;
	float BossActionTime = 0.f;
	bool bBossActionFired = false;
	float SlamCooldown = 4.f;
	float ThrowCooldown = 6.f;
	float RoarCooldown = 25.f;
	float BossChargeCooldown = 8.f;
	FVector ThrowTarget = FVector::ZeroVector;
	UPROPERTY(Transient) TObjectPtr<AActor> Telegraph;

	UZSZombieAnimInstance* GetZombieAnim() const;

	FZSZombieAppearance Appearance;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> AttackAnims;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> HitAnims;

	/** Death clips: the first moments of a death play out and blend into the ragdoll (see EnterRagdoll). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> DeathAnims;

	float RagdollBlend = 1.f;
	float RagdollBlendTime = 0.35f;
	bool bBlendingToRagdoll = false;
	void UpdateRagdollBlend(float DeltaSeconds);

	/** The idle chosen for this body (kept so the locomotion set can be re-picked when it wakes or lurks). */
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> IdleAnim;

	/** Locomotion clips for this zombie's type and pace (the pack's own and the mocap set's); bLurk = the lurker's shamble. */
	void PickLocomotion(bool bLurk);
	/** A hit reaction for the last shot: where it hit (bone) and from where (direction), heavier for bigger hits. */
	UAnimSequence* PickHitReact(float Damage, bool& bOutKnockBack) const;
	/** A death clip that falls away from the killing shot (headshots have their own). */
	UAnimSequence* PickDeathClip() const;
	/** Footfalls heard up to ~20 m: a shuffle and drag for walkers, slaps for runners. */
	void TickFootsteps(float DeltaSeconds);
	float StepTimer = 0.f;
	/** Bit 1 = left arm shot up, bit 2 = right: its swings are weaker (both: half) and a little slower. */
	uint8 CrippledArms = 0;
	/** The current swing is thrown mid-stride (upper body only) while the legs keep coming. */
	bool bWalkingAttack = false;
	/** How many of AttackAnims are the body's own pack swings (the mocap swings follow them). */
	int32 PackAttackCount = 0;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> RageAnim;

	EZSZombieState State = EZSZombieState::Spawning;
	float StateTime = 0.f;
	float StateDuration = 0.f;
	float RepathTimer = 0.f;
	/** The pack gave it somewhere other than the player's feet to path to (an approach slot, a stalking spot). */
	bool bPackGoal = false;
	FVector PackGoalLoc = FVector::ZeroVector;
	bool bDirectChase = false;
	float StuckTime = 0.f;
	/** Straggler check: distance to the player at the start of the current window. */
	float ProgressTimer = 0.f;
	/** Clear line (no wall) to the target, re-checked a few times a second: no attacking through walls. */
	bool CanReachTarget(const AActor* Target, bool bForce = false);
	float LastReachCheck = -10.f;
	float DeathTime = 0.f;
	float LastCorpseShot = -1.f;
	int32 CorpseShots = 0;
	bool bReachClear = true;
	float WallBlockedTime = 0.f;   // close to the player but on the wrong side of a wall
	float ProgressStartDist = 1.e9f;
	float SidestepTime = 0.f;
	FVector SidestepDir = FVector::ZeroVector;
	int32 AttackIndex = 0;
	float AttackHitFraction = 0.45f;
	bool bAttackLanded = false;
	float FlinchTimer = 0.f;
	/** The hit being applied struck plate (sparks, no blood, no wound, no limb damage). */
	bool bPlateHit = false;
	/** The plate just broke: this hit always staggers. */
	bool bForceFlinch = false;
	/** Left by a leg shot: the zombie's stride stalls until it runs out. */
	float LegBuckleTime = 0.f;
	float MoveSpeed = 120.f;

	// Last hit (for the ragdoll impulse).
	FVector LastHitLocation = FVector::ZeroVector;
	FVector LastHitDirection = FVector::ForwardVector;
	FName LastHitBone = NAME_None;
	float LastHitDamage = 0.f;
	float LastHitTime = -100.f;
	bool bLastHitHead = false;

	// Physical hit reaction: the bodies below HitReactRoot blend toward physics for a moment and get shoved, so every
	// bullet visibly knocks the body part it hit (head snaps back, shoulders twist, legs buckle).
	/** Barricade logic (walk to the window, tear boards, climb in). True while it owns the zombie's frame. */
	bool UpdateBarricade(float DeltaSeconds);
	float TearTimer = 0.f;
	float BarricadeStuck = 0.f;
	float BarricadeBestDist = 1.e9f;   // closest it has got to its window (progress, not speed: sliding along a pole isn't progress)
	int32 NoProgressStrikes = 0;
	float VaultTime = -1.f;
	/** Where it last stood on the ground: far below that means it fell out of the level. */
	float GroundZ = 0.f;
	bool bHasGroundZ = false;
	FVector VaultStart = FVector::ZeroVector;

	void StartPhysicalHit(FName Bone, const FVector& Direction, float Damage);
	void UpdatePhysicalHit(float DeltaSeconds);
	void StopPhysicalHit();
	float HitReactAlpha = 0.f;
	/**
	 * Wound blood: a stain pinned to the body where a bullet landed (M_ZS_BloodOverlay, up to 8 wounds in pre-skinned mesh
	 * space, so it moves with the body and every zombie bleeds where *it* was shot). Nearby hits grow the same wound.
	 */
	void AddWound(const FVector& WorldPoint, FName Bone, float Radius, const FVector& ShotDir = FVector::ZeroVector);
	UMaterialInstanceDynamic* EnsureBloodOverlay();
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> BloodMID;
	TArray<FVector4> Wounds;   // xyz = pre-skinned position, w = radius
	int32 NextWound = 0;

	/** Clothing meshes following the body's pose (the dismemberment pack's zombies wear separate skinned clothes). */
	UPROPERTY(Transient) TArray<TObjectPtr<USkeletalMeshComponent>> Clothes;
	UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> Eyes;

	struct FHitCapsule
	{
		int32 Bone = INDEX_NONE;   // the part (and its label)
		int32 To = INDEX_NONE;     // segment Bone -> To, or (INDEX_NONE) along From -> Bone, Off0..Off1 past Bone
		int32 From = INDEX_NONE;
		float Off0 = 0.f;
		float Off1 = 0.f;
		float Radius = 8.f;        // mesh-space cm
	};
	TArray<FHitCapsule> HitCapsules;
	bool bHitCapsulesBuilt = false;
	void BuildHitCapsules();
	bool PassesBodyBounds(const FVector& Start, const FVector& End) const;
	TArray<FVector3f> SkinnedPositions;   // TraceMesh: this frame's skinned vertices (component space)
	TArray<FMatrix44f> SkinRefToLocal;
	TArray<FBox3f> PartBoxes;             // per body part, this frame
	uint64 SkinnedFrame = MAX_uint64;
	int32 SkinnedLOD = INDEX_NONE;
	FRotator Jolt = FRotator::ZeroRotator;
	FRotator JoltVel = FRotator::ZeroRotator;

	static int32 LiveCount;
	bool bDormant = false;
};
