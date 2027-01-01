#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ZSMovementComponent.generated.h"

/** The whole game's pace (zs.Pace, default 0.8): player and zombie speeds and the spawn rate together, so they stay
 *  in balance. Read when a level starts. */
ZOMBIESHOOTER_API float ZSGamePace();



/** Custom movement modes used with MOVE_Custom. */
UENUM(BlueprintType)
enum class EZSCustomMovementMode : uint8
{
	None    UMETA(Hidden),
	Slide   UMETA(DisplayName = "Slide"),
	WallRun UMETA(DisplayName = "Wall Run"),
	Mantle  UMETA(DisplayName = "Mantle"),
	MAX     UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EZSWallSide : uint8
{
	None,
	Left,
	Right
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FZSMovementEventSignature, EZSCustomMovementMode, Mode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FZSMovementSimpleEventSignature);

/**
 * Full movement kit: sprint, crouch, slide (+ slide-hop), mantle, double jump, wall-run (+ wall jump), dash.
 *
 * Single-player game, but written in the replicated-ready CharacterMovement style: player intent
 * (sprint, dash) travels through saved-move compressed flags and all state changes happen inside the
 * movement update, never directly from input handlers.
 *
 * Every tuning value is an EditDefaultsOnly property so a Blueprint child (or the defaults here)
 * can be tuned without touching code.
 */
UCLASS()
class ZOMBIESHOOTER_API UZSMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

	friend class FZSSavedMove;

public:
	UZSMovementComponent();

	// ---- Input-facing API (called by the character) ------------------------------------------

	/** Multiplier on ground jog / crouch speed (aiming down sights slows the player). */
	void SetExternalSpeedScale(float Scale) { ExternalSpeedScale = FMath::Clamp(Scale, 0.1f, 2.f); }
	/** Cover: slower shuffling along the wall (applies on top of the weapon's ADS scale). */
	void SetCoverSpeedScale(float Scale) { CoverSpeedScale = FMath::Clamp(Scale, 0.1f, 1.f); }
	/** Round 5: the walk while aiming (zs.Move.AimWalk, the mission's player): on top of the gun's own aiming speed. */
	void SetAimMoveScale(float Scale) { AimMoveScale = FMath::Clamp(Scale, 0.3f, 1.f); }
	/** Round 5: how far the body (mesh) is held below (-) or above (+) the capsule, easing out a step up or down (zs.Move.StepSmooth). */
	float GetStepSmoothZ() const { return StepSmoothZ; }

	void SetSprintInput(bool bWantsSprint) { bWantsToSprint = bWantsSprint; }
	/** Prone (the character's): a slow crawl at zs.Prone.Speed; held still while going down or getting up. */
	void SetProne(bool bOn, bool bHeld) { bProneMove = bOn; bProneHeld = bHeld; }
	bool IsProneMove() const { return bProneMove; }
	bool GetSprintInput() const { return bWantsToSprint; }

	/** Queues a dash for the next movement update (respects cooldown / air charges). */
	void RequestDash() { bWantsToDash = true; }

	/** Crouch button pressed. While sprinting fast enough this starts a slide instead of a crouch. */
	void HandleCrouchPressed(bool bToggleMode);
	void HandleCrouchReleased(bool bToggleMode);
	/** The crouch button is physically down right now (either input mode). */
	bool bCrouchHeld = false;

	// ---- State queries -----------------------------------------------------------------------

	UFUNCTION(BlueprintPure, Category = "ZS|Movement")
	bool IsCustomMode(EZSCustomMovementMode Mode) const;

	UFUNCTION(BlueprintPure, Category = "ZS|Movement")
	bool IsSliding() const { return IsCustomMode(EZSCustomMovementMode::Slide); }

	UFUNCTION(BlueprintPure, Category = "ZS|Movement")
	bool IsWallRunning() const { return IsCustomMode(EZSCustomMovementMode::WallRun); }

	UFUNCTION(BlueprintPure, Category = "ZS|Movement")
	bool IsMantling() const { return IsCustomMode(EZSCustomMovementMode::Mantle); }

	/** True while actually sprinting (button held/toggled AND moving forward on the ground). */
	UFUNCTION(BlueprintPure, Category = "ZS|Movement")
	bool IsSprinting() const;

	UFUNCTION(BlueprintPure, Category = "ZS|Movement")
	bool IsDashing() const { return DashTimeRemaining > 0.f; }

	UFUNCTION(BlueprintPure, Category = "ZS|Movement")
	EZSWallSide GetWallRunSide() const { return WallRunSide; }

	UFUNCTION(BlueprintPure, Category = "ZS|Movement")
	float GetDashCooldownRemaining() const { return DashCooldownRemaining; }
	/** Counts the dashes made (the body's roll starts on a new one) and the way the last one went (world, flat). */
	int32 GetDashCount() const { return DashCount; }
	FVector GetDashDirection() const { return DashDirection; }

	UFUNCTION(BlueprintPure, Category = "ZS|Movement")
	int32 GetAirDashesRemaining() const { return AirDashesRemaining; }

	/** True for a short window after walking (not jumping) off a ledge: the ground jump still works. */
	bool CanCoyoteJump() const;

	/** Short human-readable state for the debug overlay. */
	FString GetDebugStateString() const;

	// ---- Events (camera feel, audio, animation hook into these) ------------------------------

	UPROPERTY(BlueprintAssignable, Category = "ZS|Movement")
	FZSMovementEventSignature OnCustomModeStarted;

	UPROPERTY(BlueprintAssignable, Category = "ZS|Movement")
	FZSMovementEventSignature OnCustomModeEnded;

	UPROPERTY(BlueprintAssignable, Category = "ZS|Movement")
	FZSMovementSimpleEventSignature OnDashStarted;

	UPROPERTY(BlueprintAssignable, Category = "ZS|Movement")
	FZSMovementSimpleEventSignature OnDoubleJump;

	/** Set by the crouch system so the camera can smooth capsule height changes correctly. */
	bool DidLastCrouchMaintainBase() const { return bLastCrouchMaintainedBase; }

	// ---- UCharacterMovementComponent overrides -----------------------------------------------

	virtual float GetMaxSpeed() const override;
	virtual float GetMaxAcceleration() const override;
	virtual float GetMaxBrakingDeceleration() const override;
	virtual bool IsMovingOnGround() const override;
	virtual bool CanCrouchInCurrentState() const override;
	virtual bool CanAttemptJump() const override;
	virtual bool DoJump(bool bReplayingMoves, float DeltaTime) override;
	virtual void Crouch(bool bClientSimulation = false) override;
	virtual void UnCrouch(bool bClientSimulation = false) override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual void UpdateCharacterStateAfterMovement(float DeltaSeconds) override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	/** The mission's weight (zs.Move.Weight 1): ground speed changes at set rates - a start, a stop and a change of
	 *  direction each take their time (zs.Move.StartTime / StopTime / TurnTime) - and the roll owns the velocity while
	 *  it lasts. Elsewhere, and with zs.Move.Weight 0, the engine's own model as before. */
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;

	// ---- The roll (round 4): the dodge travels over the roll clip's whole length, as the clip's own root moves ----
	/** The roll's travel so far as a share of the whole, sampled evenly over its time (first 0, last 1), for the four
	 *  rolls (0 forward, 1 left, 2 right, 3 back): taken from the roll clips' root motion by the body. */
	void SetRollProfile(int32 Dir, const TArray<float>& Cumulative);
	/** Rolling (zs.Roll.Legacy 0): the roll moves the capsule along its curve; control comes back at zs.Roll.Recover. */
	bool IsRollScripted() const { return RollTotal > 0.f; }
	/** 0..1 through the roll (0 when not rolling). */
	float GetRollProgress() const { return RollTotal > 0.f ? FMath::Clamp(RollElapsed / RollTotal, 0.f, 1.f) : 0.f; }
	/** The weight model is on for this body (the mission's player, zs.Move.Weight > 0). */
	bool UsesWeight() const;
	/** How far (cm) the braking would still carry him at today's speed with the stick let go: the stopping steps play to it. */
	float PredictStopDistance() const;

protected:
	virtual void InitializeComponent() override;
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;
	virtual void PhysCustom(float DeltaTime, int32 Iterations) override;
	virtual void SetPostLandedPhysics(const FHitResult& Hit) override;
	/** Round 5: eases the body over a step the capsule took in one frame (zs.Move.StepSmooth). */
	void UpdateStepSmoothing(float DeltaSeconds);

public:
	/**
	 * Survival maps keep the player on ground the zombies can reach (no car roofs, awnings or building tops), as the
	 * classic round-based games do with clip brushes. True when FeetPoint projects onto the zombies' NavMesh within
	 * VerticalReach and that spot has a full path to where the run started. Always true outside Survival or without a NavMesh.
	 */
	bool IsReachableGround(const FVector& FeetPoint, float VerticalReach = 90.f) const;
	void SetPlayAnchor(const FVector& FeetPoint) { PlayAnchor = FeetPoint; bHasPlayAnchor = true; ReachCache.Reset(); UnreachableUntil.Reset(); }
	bool HasPlayAnchor() const { return bHasPlayAnchor; }
	const FVector& GetPlayAnchor() const { return PlayAnchor; }

	// ============================ Tuning ======================================================

	// ---- Ground speeds ----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Speeds", meta = (ClampMin = "0", ForceUnits = "cm/s"))
	float JogSpeed = 480.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Speeds", meta = (ClampMin = "0", ForceUnits = "cm/s"))
	float SprintSpeed = 720.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Speeds", meta = (ClampMin = "0", ForceUnits = "cm/s"))
	float CrouchSpeed = 276.f;

	/** Sprint applies when moving within this angle of the camera's forward. 180 = omni-sprint: any direction, at
	 *  SprintSideScale sideways and SprintBackScale backwards. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Speeds", meta = (ClampMin = "0", ClampMax = "180", ForceUnits = "deg"))
	float SprintMaxAngle = 180.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Speeds", meta = (ClampMin = "0", ClampMax = "1"))
	float SprintSideScale = 0.9f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Speeds", meta = (ClampMin = "0", ClampMax = "1"))
	float SprintBackScale = 0.65f;

	// ---- Tactical sprint and exertion ----
	/** Sprint pressed again while already sprinting: a burst above sprint speed for TacSprintTime, then a cooldown.
	 *  Not while winded (exertion near full). Returns true if the burst started. */
	bool TryTacticalSprint();
	bool IsTacSprinting() const;
	/** 0 = just used .. 1 = ready. */
	float GetTacSprintReady() const;
	/** 0..1: how winded the survivor is. Rises sprinting (fast in a tactical sprint) and with slides and dashes; holds
	 *  in the air; falls walking, faster standing or crouched. It shakes the sights (UZSWeaponComponent) and drives the
	 *  breathing. */
	float GetExertion() const { return Exertion; }
	/** A respawn: breath back, tactical sprint ready. */
	void ResetStamina() { Exertion = 0.f; TacSprintUntil = 0.0; TacSprintReadyAt = 0.0; GrabbedUntil = 0.0; }
	/** Momentum: a tackle, a barge or a slam that connects has the tactical sprint back within a second (being
	 *  winded still refuses it). */
	void RefillTacSprint() { if (GetWorld()) { TacSprintReadyAt = FMath::Min(TacSprintReadyAt, GetWorld()->GetTimeSeconds() + 1.0); } }
	/** The effort of throwing your weight about. */
	void AddExertion(float Amount) { Exertion = FMath::Clamp(Exertion + Amount, 0.f, 1.f); }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|TacSprint", meta = (ClampMin = "1"))
	float TacSprintScale = 1.22f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|TacSprint", meta = (ForceUnits = "s"))
	float TacSprintTime = 3.5f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|TacSprint", meta = (ForceUnits = "s"))
	float TacSprintCooldown = 7.f;
	double TacSprintUntil = 0.0;
	double TacSprintReadyAt = 0.0;
	float Exertion = 0.f;

	/** A zombie's swipe drags you: speed x HitSlowScale for HitSlowTime seconds (so a horde can trap you). */
	void ApplyHitSlow(float Seconds) { HitSlowUntil = FMath::Max(HitSlowUntil, (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) + Seconds); }
	float HitSlowScale = 0.55f;
	double HitSlowUntil = 0.0;
	float GetHitSlow() const
	{
		const UWorld* World = GetWorld();
		if (!World) { return 1.f; }
		const double Now = World->GetTimeSeconds();
		return Now < GrabbedUntil ? GrabbedScale : (Now < HitSlowUntil ? HitSlowScale : 1.f);
	}
	/** A zombie has hold of you: you can barely drag yourself (and it) along until it is off. 0 seconds lets go. */
	void SetGrabbed(float Seconds) { GrabbedUntil = Seconds > 0.f && GetWorld() ? GetWorld()->GetTimeSeconds() + Seconds : 0.0; }
	bool IsGrabbed() const { return GetWorld() && GetWorld()->GetTimeSeconds() < GrabbedUntil; }
	float GrabbedScale = 0.2f;
	double GrabbedUntil = 0.0;

	/** Dive: crouch pressed just after jumping out of a sprint throws you flat in the move direction, landing in a slide. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Dive", meta = (ForceUnits = "cm/s"))
	float DiveSpeed = 860.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Dive", meta = (ForceUnits = "cm/s"))
	float DiveLift = 240.f;

	bool IsDiving() const { return bDiving; }

	/** Survival maps: ground game only, as in the classic round-based shooters (no wall-run, no air dash). */
	bool bSurvivalMoveset = false;

	/** The SEAL mission: a little quicker on the feet than the zombie modes - faster to start, stop and change direction,
	 *  quicker in a crouch. Amount 1 = the tuned values, 0 = no change. Call once, after the component has initialised. */
	void ApplyRaidAgility(float Amount);
	/** The SEAL mission's pace: jog, sprint and crouch speeds times this (once, after ApplyRaidAgility). */
	void ApplyRaidPace(float Pace);
	bool bRaidAgilityApplied = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Speeds")
	float SprintAcceleration = 3600.f;

	// ---- Slide ----
	/** Minimum horizontal speed needed to start a slide from a sprint. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Slide", meta = (ForceUnits = "cm/s"))
	float SlideMinEnterSpeed = 520.f;

	/** Slide ends (becomes a crouch) below this speed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Slide", meta = (ForceUnits = "cm/s"))
	float SlideMinSpeed = 300.f;   // (x pace) the slide hands back to the run while still moving, so you rise into a jog

	/** Speed added along the movement direction when a slide starts. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Slide", meta = (ForceUnits = "cm/s"))
	float SlideEnterBoost = 360.f;   // a punchier kick into the slide (Apex-style)

	/** Absolute cap on slide speed (protects against slope + slide-hop runaway). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Slide", meta = (ForceUnits = "cm/s"))
	float SlideMaxSpeed = 1150.f;

	/** Downhill pull while sliding. Sliding down slopes gains speed, uphill loses it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Slide")
	float SlideGravityForce = 4000.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Slide")
	float SlideFriction = 1.0f;   // ~1 s from a sprint at pace 0.8; eases in (light at first, firmer as it slows)

	/** Sideways steering acceleration while sliding. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Slide")
	float SlideSteerAcceleration = 900.f;

	/** The enter boost is only granted once per this many seconds (stops boost-spam). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Slide", meta = (ForceUnits = "s"))
	float SlideBoostCooldown = 1.0f;

	/** Jumping out of a slide keeps momentum and adds this horizontal boost (slide-hop). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Slide", meta = (ForceUnits = "cm/s"))
	float SlideHopBoost = 200.f;   // jumping out of a slide carries the speed on

	// ---- Jump / double jump ----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Jump", meta = (ForceUnits = "cm/s"))
	float DoubleJumpZVelocity = 620.f;

	/** 0 = keep current horizontal direction, 1 = snap fully to stick direction on double jump. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Jump", meta = (ClampMin = "0", ClampMax = "1"))
	float DoubleJumpRedirect = 0.75f;

	/** Seconds after running off a ledge during which the ground jump still works. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Jump", meta = (ForceUnits = "s"))
	float CoyoteTime = 0.15f;

	// ---- Wall-run ----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|WallRun", meta = (ForceUnits = "cm/s"))
	float WallRunSpeed = 660.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|WallRun", meta = (ForceUnits = "cm/s"))
	float WallRunMinEnterSpeed = 450.f;

	/** Wall-run ends below this horizontal speed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|WallRun", meta = (ForceUnits = "cm/s"))
	float WallRunMinSpeed = 300.f;

	/** Must be at least this high above the ground to start a wall-run. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|WallRun", meta = (ForceUnits = "cm"))
	float WallRunMinHeight = 60.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|WallRun", meta = (ForceUnits = "s"))
	float WallRunMaxDuration = 1.75f;

	/** Gravity scale during a wall-run, ramped from Start to End over the run. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|WallRun")
	float WallRunGravityScaleStart = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|WallRun")
	float WallRunGravityScaleEnd = 0.6f;

	/** Upward speed kept when entering a wall-run is capped to this. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|WallRun", meta = (ForceUnits = "cm/s"))
	float WallRunMaxEnterZVelocity = 250.f;

	/** How far from the capsule edge we look for a wall. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|WallRun", meta = (ForceUnits = "cm"))
	float WallRunTraceDistance = 45.f;

	/** Walls steeper than this many degrees from vertical are not runnable. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|WallRun", meta = (ForceUnits = "deg"))
	float WallRunMaxWallAngle = 20.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|WallRun", meta = (ForceUnits = "cm/s"))
	float WallJumpOffSpeed = 520.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|WallRun", meta = (ForceUnits = "cm/s"))
	float WallJumpUpSpeed = 600.f;

	/** The same wall (same normal) can't be re-run until landing or this much time has passed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|WallRun", meta = (ForceUnits = "s"))
	float WallRunSameWallCooldown = 1.0f;

	// ---- Mantle ----
	/** Ledges lower than this (above the feet) are stepped/jumped, not mantled. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Mantle", meta = (ForceUnits = "cm"))
	float MantleMinHeight = 50.f;

	/** A jump at a thin wall goes over it (set in the missions). */
	bool bVaultThinWalls = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Mantle", meta = (ForceUnits = "cm"))
	float MantleMaxHeight = 230.f;

	/** How far ahead of the capsule a ledge can be detected. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Mantle", meta = (ForceUnits = "cm"))
	float MantleReach = 60.f;

	/** Mantle duration for a low ledge (MantleMinHeight) and a high ledge (MantleMaxHeight). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Mantle", meta = (ForceUnits = "s"))
	float MantleDurationLow = 0.28f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Mantle", meta = (ForceUnits = "s"))
	float MantleDurationHigh = 0.55f;

	/** Speed kept moving forward after a mantle completes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Mantle", meta = (ForceUnits = "cm/s"))
	float MantleExitSpeed = 350.f;

	/** While airborne, pushing forward into a ledge mantles automatically (no button needed). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Mantle")
	bool bAutoMantleInAir = true;

	// ---- Dash ----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Dash", meta = (ForceUnits = "cm/s"))
	float DashSpeed = 1520.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Dash", meta = (ForceUnits = "s"))
	float DashDuration = 0.16f;

	/** Horizontal speed is clamped to this when the dash ends. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Dash", meta = (ForceUnits = "cm/s"))
	float DashExitSpeed = 820.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Dash", meta = (ForceUnits = "s"))
	float DashCooldown = 1.1f;

	/** Dashes allowed per airtime (refilled on landing / wall-run). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Dash")
	int32 MaxAirDashes = 1;

	// ---- Air ----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ZS|Movement|Air")
	float ZSAirControl = 0.55f;

	float ExternalSpeedScale = 1.f;
	float CoverSpeedScale = 1.f;
	float AimMoveScale = 1.f;
	float StepSmoothZ = 0.f;
	FVector StepPrevLoc = FVector::ZeroVector;
	FVector StepPrevFloorN = FVector::UpVector;
	bool bStepPrevWalking = false;
	TWeakObjectPtr<const UPrimitiveComponent> StepLastBase;
	FVector StepLastBaseLoc = FVector::ZeroVector;
	bool bProneMove = false;
	bool bProneHeld = false;

private:
	bool bDiving = false;
	double NextDiveTime = 0.0;

	// ---- Play area (IsReachableGround) ----
	FVector PlayAnchor = FVector::ZeroVector;
	bool bHasPlayAnchor = false;
	mutable TMap<uint64, bool> ReachCache;
	mutable TMap<uint64, double> UnreachableUntil;
	mutable double ReachCacheTime = 0.0;

	// ---- Intent (replicated-ready via compressed flags) ----
	bool bWantsToSprint = false;
	bool bWantsToDash = false;

	// ---- Slide state ----
	bool bWantsToSlide = false;
	/** Hold-to-crouch released mid-slide: the slide carries on, then stands up. */
	bool bStandAfterSlide = false;
	float SlideBoostCooldownRemaining = 0.f;

	// ---- Dash state ----
	float DashTimeRemaining = 0.f;
	float DashCooldownRemaining = 0.f;
	int32 AirDashesRemaining = 1;
	FVector DashDirection = FVector::ForwardVector;
	int32 DashCount = 0;

	// ---- Roll state (round 4) ----
	float RollElapsed = 0.f;
	float RollTotal = 0.f;      // (0 = not a scripted roll)
	float RollDistance = 0.f;
	int32 RollDir = 0;
	FVector RollStart = FVector::ZeroVector;
	// (Into a wall: the roll ends once it has been held up for a moment, not rolling on against it like a treadmill.)
	FVector RollLastLoc = FVector::ZeroVector;
	float RollLastSpeed = 0.f;
	float RollBlocked = 0.f;
	TArray<float> RollProfiles[4];
	/** The roll's travel share at U (0..1) for this direction: the clip's curve, else a push-off-and-ease curve. */
	float RollShareAt(float U) const;

	// ---- Jump state ----
	float TimeSinceLeftGround = 0.f;
	bool bLeftGroundByJumping = false;

	// ---- Wall-run state ----
	EZSWallSide WallRunSide = EZSWallSide::None;
	FVector WallRunNormal = FVector::ZeroVector;
	float WallRunElapsed = 0.f;
	FVector LastWallRunNormal = FVector::ZeroVector;
	float LastWallRunEndTime = -100.f;

	// ---- Mantle state ----
	FVector MantleStartLocation = FVector::ZeroVector;
	FVector MantleTargetLocation = FVector::ZeroVector;
	float MantleDuration = 0.f;
	float MantleElapsed = 0.f;
	FVector MantleForward = FVector::ForwardVector;

	bool bLastCrouchMaintainedBase = false;


	// ---- Helpers ----
	bool IsMovingForward(float MaxAngleDeg) const;
	float GetHorizontalSpeed() const { return Velocity.Size2D(); }
	FVector GetInputDirection2D() const;
	float GetWorldTime() const;

	// Slide
	bool CanSlide() const;
	void EnterSlide();
	void ExitSlide(bool bStandUp);
	bool FindSlideSurface(FHitResult& OutHit) const;
	void PhysSlide(float DeltaTime, int32 Iterations);

	// Wall-run
	bool TryStartWallRun();
	bool FindRunnableWall(EZSWallSide& OutSide, FHitResult& OutHit) const;
	bool IsWallRunnable(const FHitResult& Hit) const;
	void ExitWallRun();
	void PhysWallRun(float DeltaTime, int32 Iterations);

	// Mantle
	bool TryStartMantle();
	/** Over a wall too thin to stand on, to the far side (the missions). Face: where he touches it, Into: the way over. */
	bool TryStartVault(const FVector& Face, const FVector& Into, ECollisionChannel Channel, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response);
	void PhysMantle(float DeltaTime, int32 Iterations);

	// Dash
	void TickDash(float DeltaSeconds);
	bool TryStartDash();

	void SetCustomMode(EZSCustomMovementMode Mode);
	float GetCapsuleRadius() const;
	float GetCapsuleHalfHeight() const;
};

/** Saved move carrying our extra intent bits, so the component works the same if networking is ever added. */
class FZSSavedMove : public FSavedMove_Character
{
public:
	typedef FSavedMove_Character Super;

	uint8 bSavedWantsToSprint : 1;
	uint8 bSavedWantsToDash : 1;

	virtual void Clear() override;
	virtual uint8 GetCompressedFlags() const override;
	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override;
	virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override;
	virtual void PrepMoveFor(ACharacter* C) override;
};

class FZSNetworkPredictionData_Client : public FNetworkPredictionData_Client_Character
{
public:
	typedef FNetworkPredictionData_Client_Character Super;

	explicit FZSNetworkPredictionData_Client(const UCharacterMovementComponent& ClientMovement);
	virtual FSavedMovePtr AllocateNewMove() override;
};
