#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Weapons/ZSWeaponTypes.h"
#include "ZSWeaponComponent.generated.h"

class AZSWeaponBase;
struct FZSInventoryWeapon;
class AZSPlayerCharacter;
class UZSFirstPersonArmsComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FZSOnWeaponHit, const FZSHitInfo&, Hit);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FZSOnWeaponChanged, AZSWeaponBase*, Weapon);

/**
 * The player's gun handling: inventory, firing (hitscan + penetration + range falloff), fire modes, reloads,
 * recoil with player-counter and recovery, spread/bloom, ADS, controller aim assist, rumble, and the procedural
 * first-person view model (hip/ADS placement, sway, bob, sprint pose, kick, reload motion, equip motion) that
 * also drives the IK arms.
 */
/** Magnified scopes are the view itself (zs.Optic.View), not a second picture in the glass. */
bool ZSScopeIsView();

UCLASS(ClassGroup = (ZS), meta = (BlueprintSpawnableComponent))
class ZOMBIESHOOTER_API UZSWeaponComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UZSWeaponComponent();

	/** Weapons given at spawn (Milestone 8 replaces this with the deployed loadout). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZS|Weapons")
	TArray<TSubclassOf<AZSWeaponBase>> DefaultWeapons;

	// ---- Input (called by the character) ----
	void SetTriggerHeld(bool bHeld);
	/** bPressed: the player's own button (a quick press and release is a tap: the sight view). The game's own holds and
	 *  releases (cutscenes, the test bot, going down) never count as taps. */
	void SetADSHeld(bool bHeld, bool bPressed = false);
	void RequestReload();

	/** Melee bash (right stick click / V): a short sweep in front, heavy damage and a shove. */
	void RequestMelee();
	/** First person: the arms throw a grenade. The seconds until it leaves the hand (0 = the arms have no such clip). */
	float PlayGrenadeThrow();
	bool IsThrowing() const;

	/** In-run gun from a wall buy / the mystery box: replaces the held gun when both slots are full. */
	void GiveWeapon(FName ItemId, const TArray<FName>& Attachments);
	bool HasWeapon(FName ItemId) const;
	/** You carry that gun and its reserve is already full (a fallen fighter's magazines are no use). */
	bool IsReserveFullFor(FName ItemId) const;
	/** Full reserve for that gun (wall-buy ammo). */
	void RefillWeapon(FName ItemId);
	/** Mags more of reserve for that gun (a fallen fighter's magazines), up to its most. */
	void AddMagsTo(FName ItemId, int32 Mags);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ZS|Melee") float MeleeDamage = 150.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ZS|Melee") float MeleeRange = 175.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ZS|Melee") float MeleeDuration = 0.55f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ZS|Melee") float MeleeHitTime = 0.13f;
	void RequestSwitchWeapon();
	void RequestCycleFireMode();

	/** Multiplier the character applies to look input this frame (ADS sensitivity x aim-assist friction). */
	float GetLookInputScale(bool bGamepad) const;

	// ---- Queries (HUD) ----
	UFUNCTION(BlueprintPure, Category = "ZS|Weapons")
	AZSWeaponBase* GetCurrentWeapon() const;

	UFUNCTION(BlueprintPure, Category = "ZS|Weapons")
	float GetADSAlpha() const { return ADSAlpha; }

	// ---- The sight view (the mission's third person): a tap of aim looks down the gun's own sights ----
	/** Holding aim stays over the shoulder with a light zoom (zs.Raid.HoldZoom); a quick tap (zs.Raid.SightTap) puts
	 *  the eye down the gun's sights until aim is tapped again, he sprints, reloads or changes guns. */
	bool IsSightView() const { return bSightView; }
	/** 0 over the shoulder .. 1 the eye on the sights. */
	float GetSightAlpha() const { return SightAlpha; }
	/** The power the scope in hand is turned to (0 = none), and turning it: the weapon-switch key while looking through it. */
	float GetScopePower() const;
	bool TurnScope();
	bool CanTurnScope() const;
	/** Where the eye sits behind the sights this frame (world); false when the gun is not held in third person. */
	bool GetSightEye(FVector& OutEye) const { OutEye = SightEye; return bSightEyeValid; }
	/** How far in a high-power scope's picture is: the sight view in the mission's third person, else aiming. */
	float GetScopeAlpha() const;
	/** The missions in first person: holding aim brings the gun's own sights (irons, scope glass) up to the eye. */
	bool UsesFPSights() const;
	void ExitSightView() { bSightView = false; }
	/** Out of the sight view at once (death: the component stops ticking, so nothing would ease it out). */
	void DropSightView() { bSightView = false; SightAlpha = 0.f; ADSAlpha = 0.f; bSightEyeValid = false; }

	// ---- Aim sway and holding your breath ----
	/** The sprint key while aimed: hold your breath (the sights steady for HoldBreathTime, then you gasp). */
	void SetBreathInput(bool bHeld) { bBreathInput = bHeld; }
	/** True when pressing the sprint key now would hold your breath: fully aimed, air in the lungs, not winded out,
	 *  and something to steady (a scope, or sights that are visibly swinging). Otherwise the key sprints as ever. */
	bool CanHoldBreath() const;
	bool IsHoldingBreath() const { return bHoldingBreath; }
	/** 1 = full lungs .. 0 = out of breath (meaningful while aimed). */
	float GetBreathLeft() const { return FMath::Clamp(1.f - BreathHeld / FMath::Max(HoldBreathTime, 0.1f), 0.f, 1.f); }
	bool IsGasping() const { return BreathLockout > 0.f; }
	/** Degrees the sights are swinging by right now (the HUD shows it). */
	float GetAimSwayAmount() const { return AimSwayAmp; }
	float HoldBreathTime = 4.f;

	/** Current bullet cone half-angle in degrees. */
	UFUNCTION(BlueprintPure, Category = "ZS|Weapons")
	float GetCurrentSpread() const { return CurrentSpread; }

	UFUNCTION(BlueprintPure, Category = "ZS|Weapons")
	EZSWeaponState GetWeaponState() const { return State; }

	/** Turn the gun over to look at it (the pack's inspect clip). Only when idle at the hip; aiming, firing,
	 *  sprinting, reloading or switching cuts it short. Returns false if this gun has no inspect. */
	bool Inspect();
	bool IsInspecting() const { return bInspecting; }

	/** 0..1 progress of the current reload (0 when not reloading). */
	UFUNCTION(BlueprintPure, Category = "ZS|Weapons")
	float GetReloadProgress() const;

	UFUNCTION(BlueprintPure, Category = "ZS|Weapons")
	bool IsWeaponLowered() const;

	/** Seconds since the last shot left the gun. */
	float GetTimeSinceShot() const { return GetWorld() ? GetWorld()->GetTimeSeconds() - LastShotTime : 100.f; }
	/** Aiming is wanted: the button held, or the sights tapped down (the body raises the gun for either). */
	bool IsADSHeld() const { return bADSHeld || bSightView; }
	bool IsTriggerHeld() const { return bTriggerHeld; }

	const TArray<FZSHitInfo>& GetRecentHits() const { return RecentHits; }
	float GetLastHitTime() const { return LastHitTime; }

	UPROPERTY(BlueprintAssignable, Category = "ZS|Weapons")
	FZSOnWeaponHit OnWeaponHit;

	UPROPERTY(BlueprintAssignable, Category = "ZS|Weapons")
	FZSOnWeaponChanged OnWeaponChanged;

	/** Refill every carried weapon (debug / ammo crates in Milestone 5). */
	UFUNCTION(BlueprintCallable, Category = "ZS|Weapons")
	void RefillAllAmmo();
	/** Back from the dead (the SEAL mission's checkpoint): ticking again, full magazines, the gun in hand at rest. */
	void ReviveHold();

	/** Spare ammo only (the magazines stay as they are): the ammo crate and Resupply. */
	void RefillAllReserves();
	/** An ammo box: Mags magazines into each gun's reserve (capped at its maximum). */
	void AddReserveMags(int32 Mags);
	double NextRustleTime = 0.0;
	bool AreReservesFull() const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---- Aim assist tuning (controller only) ----
	UPROPERTY(EditAnywhere, Category = "ZS|AimAssist", meta = (ForceUnits = "deg"))
	float AssistAngleHip = 8.f;

	UPROPERTY(EditAnywhere, Category = "ZS|AimAssist", meta = (ForceUnits = "deg"))
	float AssistAngleADS = 6.f;

	/** Bullet magnetism: how far (degrees, on top of the size of the target) a shot may be bent onto a zombie. */
	UPROPERTY(EditAnywhere, Category = "ZS|AimAssist", meta = (ForceUnits = "deg"))
	float MagnetAngleHip = 1.5f;   // 2026-12-14 (owner): the aim help was a little strong

	UPROPERTY(EditAnywhere, Category = "ZS|AimAssist", meta = (ForceUnits = "deg"))
	float MagnetAngleADS = 1.0f;

	UPROPERTY(EditAnywhere, Category = "ZS|AimAssist", meta = (ForceUnits = "cm"))
	float AssistMaxRange = 6000.f;

	/** Look-speed reduction at the centre of a target (0.45 = 45 % slower). */
	UPROPERTY(EditAnywhere, Category = "ZS|AimAssist")
	float FrictionStrength = 0.4f;

	/** Fraction of the angular error closed per second while the player is moving / looking. */
	UPROPERTY(EditAnywhere, Category = "ZS|AimAssist")
	float TrackingRateHip = 1.4f;

	UPROPERTY(EditAnywhere, Category = "ZS|AimAssist")
	float TrackingRateADS = 2.8f;

	UPROPERTY(EditAnywhere, Category = "ZS|AimAssist", meta = (ForceUnits = "deg"))
	float SnapAngle = 12.f;

	/** Fraction of the error removed by the ADS snap. */
	UPROPERTY(EditAnywhere, Category = "ZS|AimAssist")
	float SnapStrength = 0.55f;

	UPROPERTY(EditAnywhere, Category = "ZS|AimAssist", meta = (ForceUnits = "s"))
	float SnapTime = 0.14f;

	// ---- View model feel ----
	UPROPERTY(EditAnywhere, Category = "ZS|ViewModel")
	float SwayPerDegPerSec = 0.012f;

	UPROPERTY(EditAnywhere, Category = "ZS|ViewModel", meta = (ForceUnits = "deg"))
	float SwayMax = 6.f;

	UPROPERTY(EditAnywhere, Category = "ZS|ViewModel")
	float SwayInterpSpeed = 9.f;

	UPROPERTY(EditAnywhere, Category = "ZS|ViewModel")
	FVector SprintPoseOffset = FVector(-4.f, -5.f, -5.f);

	UPROPERTY(EditAnywhere, Category = "ZS|ViewModel")
	FRotator SprintPoseRotation = FRotator(-12.f, 28.f, -14.f);

	UPROPERTY(EditAnywhere, Category = "ZS|ViewModel")
	float BobAmount = 0.6f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// ---- Setup ----
	void SpawnDefaultWeapons();
	void EquipIndex(int32 Index, bool bInstant);
public:
	/** Animated weapons: show the follower arms on the weapon's driver rig; otherwise the code-posed arms. */
	void SetupArmsFor(AZSWeaponBase* Weapon);
private:
	void UpdateAnimatedViewModel(float DeltaTime, const FRotator& PlayerLookDelta);

	// ---- Firing ----
	bool CanFireNow() const;
	/** The SEAL mission's weight on handling (zs.Raid.Handling): aim-in, sprint-to-fire and reload times; 1 elsewhere. */
	float RaidHandling() const;
	void UpdateFiring(float DeltaTime);
	void FireShot();
	void TraceBullet(const FVector& Start, const FVector& Direction, float BaseDamage);
	/** A round on its way: where it is, what it has left and whom it has gone through already. */
	struct FRound
	{
		TWeakObjectPtr<AZSWeaponBase> Gun;
		FVector At = FVector::ZeroVector, Velocity = FVector::ZeroVector;
		float Travelled = 0.f, Damage = 0.f, DepthLeft = 0.f;
		int32 Penetrations = 0;
		TArray<AActor*> Passed;
		TArray<int32> PassedInStreet;      // (bystanders of the street it went by)
		FCollisionQueryParams Params;
	};
	/** Takes it Distance (cm) further along Direction; false once it has stopped. */
	bool FlyRound(FRound& R, const FVector& Direction, float Distance);
	/** Where rounds fall and drift (FZSBallistics): those in the air, moved on each frame. */
	void TickRounds(float DeltaTime);
	TArray<FRound> Rounds;
public:
	/** 0 outside a magnified scope, 1 with the eye through it (from the sight view's own alpha). */
	static float ScopeThrough(float Sight);
	/** The gun's rounds, metres a second. */
	float GetMuzzleSpeed() const;
	/** Rounds fired, and rounds that struck a man, since the mission began. */
	int32 RoundsOut = 0, RoundsIn = 0;
	/** Fired and still on their way (only where rounds take their time: FZSBallistics). */
	int32 RoundsInAir() const { return Rounds.Num(); }
private:
	void BeginReload();
	void CancelReload();

	// ---- Per-frame systems ----
	void UpdateStateMachine(float DeltaTime);
	void UpdateADS(float DeltaTime);
	void UpdateSpread(float DeltaTime);
	void UpdateRecoil(float DeltaTime, const FRotator& PlayerLookDelta);
	/** Aimed, the sights drift in a slow figure of eight: a touch at rest, a lot when winded; holding breath stills it. */
	void UpdateAimSway(float DeltaTime);
	bool bBreathInput = false;
	bool bHoldingBreath = false;
	float BreathHeld = 0.f;
	float BreathLockout = 0.f;
	float AimSwayPhase = 0.f;
	float AimSwayAmp = 0.f;
	FRotator AimSwayApplied = FRotator::ZeroRotator;
	void UpdateAimAssist(float DeltaTime, const FRotator& PlayerLookDelta);
	void UpdateViewModel(float DeltaTime, const FRotator& PlayerLookDelta);
	/** First person: the gun and arms on the camera (hip / ADS placement, sway, bob, kick, procedural reload, hand IK). */
	void UpdateViewModelFP(float DeltaTime, const FRotator& PlayerLookDelta);
public:
	/** First person: where the gun is in his hands as others see him (a filmed scene, his shadow), and his body's hands put
	 *  on it - the third-person hold. False when this gun has none. */
	bool HoldOnBody(float Aim, FTransform& OutWeaponToWorld);
private:
	void ApplyControlDelta(const FRotator& Delta);

	bool FindAimAssistTarget(FVector& OutPoint, float& OutAngle, float& OutCone) const;

	/** Bullet magnetism: a shot that just misses a zombie is bent onto it (mouse and pad). */
	FVector MagnetizeShot(const FVector& Eye, const FVector& Dir, float Range) const;
public:
	bool IsUsingGamepad() const;
private:
	void Rumble(float Intensity, float Duration) const;
	void PlayHitConfirm(bool bKill, bool bHead);
	/** Kill feel: the victim freezes for a few frames, then is knocked back; the camera punches in. */
	void KillFeel(AActor* Victim, const FVector& Direction, bool bHead);
	/** Spits a brass casing out of the right side of the gun (pooled, physics, a tinkle when it lands). */
	void EjectCasing(AZSWeaponBase* Weapon);
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> CasingPool;
	UPROPERTY(Transient) TObjectPtr<class UStaticMesh> CasingMesh;
	UPROPERTY(Transient) TObjectPtr<class USoundBase> CasingSound;
	bool bCasingAssetsTried = false;
	int32 NextCasing = 0;
	double LastKillFeelTime = -1.0;
	void DoMeleeHit();
	AZSWeaponBase* SpawnWeapon(TSubclassOf<AZSWeaponBase> Class, FName ItemId, const TArray<FName>& Attachments, const FZSInventoryWeapon* Loot = nullptr);
	void AwardWeaponKill(AZSWeaponBase* W, bool bHead);
	bool bMeleeHitDone = false;
	float MeleeAlpha = 0.f;
	bool bInspecting = false;
	double InspectEndTime = 0.0;
	double ThrowUntil = 0.0;
	/** The sidearm goes out of his hand while that hand throws. */
	TWeakObjectPtr<class USkeletalMeshComponent> AwayForThrow;
	/** A weapon switch asked for while a grenade is being thrown: done when the throw is over. */
	bool bSwitchAfterThrow = false;
	void StopInspect();
	bool bMeleeAnimated = false;
	double LastConfirmSoundTime = -1.0;
	UPROPERTY(Transient) TObjectPtr<class USoundBase> HitConfirmSound;
	UPROPERTY(Transient) TObjectPtr<class USoundBase> KillConfirmSound;
	UPROPERTY(Transient) TObjectPtr<class USoundBase> FleshHitSound;
	UPROPERTY(Transient) TObjectPtr<class USoundBase> LowAmmoSound;
	bool bLowAmmoSoundTried = false;
	double LastNoiseTime = -10.0;
	UPROPERTY(Transient) TObjectPtr<class USoundBase> HeadPingSound;

	AZSPlayerCharacter* GetCharacter() const;
	APlayerController* GetPC() const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AZSWeaponBase>> Weapons;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> ViewModelRoot;

	UPROPERTY(Transient)
	TObjectPtr<UZSFirstPersonArmsComponent> Arms;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> AnimatedArms;

	int32 CurrentIndex = INDEX_NONE;
	int32 PendingIndex = INDEX_NONE;
	EZSWeaponState State = EZSWeaponState::Idle;
	float StateTime = 0.f;
	float StateDuration = 0.f;
	bool bReloadWasEmpty = false;
	bool bReloadCommitted = false;
	/** The staged first-person reload's one-shot beats (mag out, dropped, seated, bolt). */
	bool bReloadMagOut = false;
	int32 ReloadMagDrops = 0;   // the gun anim's drop-cue count when the reload began
	bool bReloadMagDropped = false;
	bool bReloadMagIn = false;
	bool bReloadRacked = false;
	UPROPERTY(Transient) TObjectPtr<USoundBase> MagOutSound;
	UPROPERTY(Transient) TObjectPtr<USoundBase> MagInSound;
	UPROPERTY(Transient) TObjectPtr<USoundBase> BoltRackSound;
	UPROPERTY(Transient) TObjectPtr<USoundBase> MagDropSound;

	// Trigger
	bool bTriggerHeld = false;
	bool bFireQueued = false;
	float FireQueuedTime = 0.f;
	int32 BurstRemaining = 0;
	float TimeSinceLastShot = 10.f;
	int32 ShotsInSequence = 0;
	bool bDryFired = false;
	bool bTailPending = false;
	float EmptyTime = 0.f;

	// ADS
	bool bADSHeld = false;
	bool bWasADSActive = false;
	/** Down a real scope (zs.Aim.ScopeZoom) the look slows with the extra zoom, as it was tuned at the old zoom. */
	float ScopeLookScale = 1.f;
	float ADSAlpha = 0.f;
	bool bSightView = false;
	TWeakObjectPtr<AZSWeaponBase> SightGlowGun;   // (the gun whose glow the sight view last dimmed)
	float SightAlpha = 0.f;
	float ScopeZoomNow = 0.f;
	double ADSPressedAt = -100.0;
	bool bPressLeftSight = false;   // (this press of aim ended the sight view: its release is not a tap)
	FVector SightEye = FVector::ZeroVector;
	bool bSightEyeValid = false;
	/** The tap-or-hold aim applies (the mission, over the shoulder). */
	bool UsesSightTap() const;

	// Sprint gating
	float TimeSinceSprint = 10.f;
	float SprintAlpha = 0.f;
	/** 0..1 while tactical sprinting: the gun comes up and across the chest, out of the way of the run. */
	float TacAlpha = 0.f;
	float LowerAlpha = 0.f;
	/** 0 right-handed .. 1 left-handed: in the mission the shoulder swap moves the gun to the other shoulder. */
	float LeftyAlpha = 0.f;
	/** Degrees the body bends over the MG 42 held at the hip (to the body anim with the hands). */
	float HipLean = 0.f;
	/** 0..1: the rifle carried up across the chest through a slide (zs.Slide.Port), eased. */
	float SlideHold = 0.f;
	/** 0..1 while sliding: the gun cants over and drops a little. */
	float SlideAlpha = 0.f;

	// Spread
	float Bloom = 0.f;
	float CurrentSpread = 0.f;

	// Recoil (X = yaw, Y = pitch, degrees)
	FVector2D PendingRecoil = FVector2D::ZeroVector;
	FVector2D RecoilOffset = FVector2D::ZeroVector;
	FVector2D RecoilPeak = FVector2D::ZeroVector;

	// Control rotation bookkeeping so player look input can be told apart from our own changes.
	FRotator LastControlRotation = FRotator::ZeroRotator;
	bool bHasLastControlRotation = false;

	// Aim assist
	float FrictionScale = 1.f;
	FRotator SnapRemaining = FRotator::ZeroRotator;
	float SnapTimeLeft = 0.f;

	// Third-person gun placement
	float LastShotTime = -100.f;
	FQuat HeldRotation = FQuat::Identity;
	bool bHasHeldRotation = false;
	/** Third person: the trigger finger, 0 laid along the receiver .. 1 on the trigger. */
	float TriggerAlpha = 0.f;

	// View model
	FRotator SwayRotation = FRotator::ZeroRotator;
	FRotator SwayVelocity = FRotator::ZeroRotator;
	/** Spring the gun's look-lag toward its target: a little overshoot so it has weight, frame-rate independent. */
	void StepSway(const FRotator& Target, float DeltaTime);
	float BobPhase = 0.f;
	float EquipAlpha = 0.f;
	float KickBack = 0.f;
	float KickBackVel = 0.f;
	float KickPitch = 0.f;
	float KickPitchVel = 0.f;
	/** 28 December, first person: the gun also jumps, twists and slews in the hands with each round, hangs back from his steps,
	 *  breathes, and comes in front of him to be loaded. */
	float KickRoll = 0.f, KickRollVel = 0.f, KickYaw = 0.f, KickYawVel = 0.f, KickUp = 0.f, KickUpVel = 0.f;
	FVector CarryLag = FVector::ZeroVector, CarryLagVel = FVector::ZeroVector;
	float ReloadPoseAlpha = 0.f;
	/** The handling sounds still to come in this reload: when (share of it) and which (ZSGunVoice::ECue). */
	TArray<TPair<float, uint8>> ReloadCues;
	bool UsesGunVoice() const;

	// Hits
	TArray<FZSHitInfo> RecentHits;
	float LastHitTime = -10.f;
};
