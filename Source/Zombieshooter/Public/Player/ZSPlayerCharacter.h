#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ZSPlayerCharacter.generated.h"

class UZSCameraComponent;
class AZSWeaponBase;
class AZSZombieBase;
class UZSMovementComponent;
class UZSFirstPersonArmsComponent;
class UZSWeaponComponent;
class UZSHealthComponent;
class UStaticMeshComponent;
class UZSInteractionComponent;
class UZSCoverComponent;
class UZSPlayerBodyAnimInstance;
class USpringArmComponent;
class UCameraComponent;
class UAnimSequence;
struct FInputActionValue;

/**
 * The player: a third-person, over-the-shoulder shooter. The survivor body (profile look) is always visible; the camera
 * rides a collision-tested spring arm over the right (or left) shoulder and pushes in tight when aiming. The body
 * faces the crosshair while aiming / firing and its movement direction otherwise. Cover (UZSCoverComponent) and the
 * full movement kit (sprint = roadie run, slide, wall-run, dash, double jump, mantle) share the same controls.
 * GetFirstPersonCamera() is the view camera (historical name; it sits on the shoulder boom).
 */
UCLASS()
class ZOMBIESHOOTER_API AZSPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AZSPlayerCharacter(const FObjectInitializer& ObjectInitializer);

	UFUNCTION(BlueprintPure, Category = "ZS|Player")
	UZSMovementComponent* GetZSMovement() const;

	UFUNCTION(BlueprintPure, Category = "ZS|Player")
	UZSCameraComponent* GetFirstPersonCamera() const { return FirstPersonCamera; }

	UFUNCTION(BlueprintPure, Category = "ZS|Player")
	UZSFirstPersonArmsComponent* GetFirstPersonArms() const { return FirstPersonArms; }

	/** Gloved arms that copy the pose of an animated weapon rig (leader pose). */
	USkeletalMeshComponent* GetAnimatedArms() const { return AnimatedArms; }

	/** The weapon light: on / off (L, D-pad down). Infected caught in the beam close by notice you. */
	void ToggleFlashlight();
	bool IsFlashlightOn() const;

	/** Scene component the held weapon is attached to (moved by the weapon component every frame). */
	USceneComponent* GetViewModelRoot() const { return ViewModelRoot; }

	UFUNCTION(BlueprintPure, Category = "ZS|Player")
	UZSWeaponComponent* GetWeaponComponent() const { return WeaponComponent; }

	UFUNCTION(BlueprintPure, Category = "ZS|Player")
	UZSHealthComponent* GetHealthComponent() const { return HealthComponent; }
	/** The SEAL mission's checkpoint: up off the floor at Feet, looking along View, the gun back in hand, full health,
	 *  and a few seconds in which nothing hurts. */
	void RaidRevive(const FVector& Feet, const FRotator& View, float GraceSeconds);

	UZSInteractionComponent* GetInteraction() const { return Interaction; }
	/** 0..1 while a hold-to-use key is down (the HUD fills the prompt's chip). */
	float GetInteractHoldProgress() const;

	/** World time the player last took damage (HUD damage flash). */
	float GetLastDamageTime() const { return LastDamageTime; }

	/** Ends sprinting (toggle or held). Used when firing or aiming. */
	void CancelSprint();

	/** Applies the profile's character look: survivor body (shadow / third person), arms set and tint. */
	void ApplyLook();

	/** Left / right shoulder (pad: D-pad right, keyboard: X). */
	void SwapShoulder() { bRightShoulder = !bRightShoulder; }
	bool IsRightShoulder() const { return bRightShoulder; }

	UZSCoverComponent* GetCover() const { return Cover; }
	UZSPlayerBodyAnimInstance* GetBodyAnim() const;

	/** Start of a crosshair ray along Dir, moved up to the player so traces never hit what's between camera and player. */
	FVector GetAimRayStart(const FVector& Dir) const;
	/** What the crosshair is on: the first blocking hit of the camera ray past the player (or MaxRange out). */
	FVector GetAimPoint(float MaxRange = 30000.f) const;

	/** 0 relaxed .. 1 the body faces the crosshair with the gun up (aiming, firing, meleeing, popped out of cover). */
	float GetAimAlpha() const { return AimAlpha; }
	/** The mission: how far the camera has gone over to the confirm shot over the Broker (0..1). */
	float GetConfirmCam() const { return ConfirmCam; }
	/** The set shot over the body is up: where its camera looks (the body), for partners to keep out of it. */
	bool IsInConfirmShot() const { return bConfirmShot && ConfirmCam > 0.05f; }
	FVector GetConfirmBodyAt() const { return ConfirmBodyAt; }
	FVector GetConfirmShotPos() const { return ConfirmShotPos; }
	FRotator GetConfirmShotRot() const { return ConfirmShotRot; }
	/** Keeps the body squared to the crosshair for a moment after a shot / melee. */
	void HoldAim(float Seconds) { AimHoldUntil = FMath::Max(AimHoldUntil, GetWorld() ? GetWorld()->GetTimeSeconds() + Seconds : 0.f); }
	/** High-power scope fully in: the camera moves to the eye and the body is hidden. */
	bool IsScopedFirstPerson() const { return bScopedFP; }

	/** First person (the game's view): eye camera, arms and gun on screen, body only in the shadow. zs.ThirdPerson 1 = old shoulder cam. */
	bool IsFirstPerson() const { return bFirstPerson; }
	/** The SEAL mission (AZSGameMode_Raid): always the close over-the-shoulder camera, feet on the ground. */
	bool IsRaid() const { return bRaid; }
	/** Lying flat (Z): down on the ground with the rifle set's own prone - a slow crawl, the gun at the shoulder. Up again
	 *  with Z, jump or sprint (standing) or crouch (to a crouch). Not in cover, a slide or the air. */
	bool IsProne() const { return bProne; }
	void SetProne(bool bOn, bool bToCrouch = false);
	/** The SEAL mission: leaning out to the side to look and shoot round a corner. -1 = full left .. +1 = full right. */
	float GetLean() const { return LeanAlpha; }
	/** The lean as the body shows it (degrees of spine roll, + right) and as the camera shows it (degrees of roll). */
	float GetLeanBodyDegrees() const;
	/** First person, down: how far the view has rolled over as he falls (degrees). */
	float GetDeathViewRoll() const;
	float GetLeanCameraRoll() const;
	/** Hold a lean: -1 left, +1 right, 0 let go. The camera moves to that shoulder. (The lean buttons; tests.) */
	void SetLeanHeld(int32 Side);
	/** One click of a lean button: over to that side and stay, or back up when he is there already. */
	void ClickLean(int32 Side);
	/**
	 * Where a point on the held gun is actually seen: the arms and gun are drawn with their own FOV and pulled toward
	 * the eye, so world-space effects (muzzle flash) must be moved to match. Returns the point unchanged in third person.
	 * OutDepthScale: how much nearer it is drawn (scale the effect by it).
	 */
	FVector ViewModelVisualLocation(const FVector& WorldPoint, float* OutDepthScale = nullptr) const;
	/** The same through the view as drawn this frame (its bob, kick and zoom included): for the HUD, after the camera's update. */
	FVector ViewModelDrawnLocation(const FVector& WorldPoint) const;
	/** Last ordinary zombie swipe that landed (they share a short gate). */
	double LastZombieSwipeTime = -100.0;

	// ---- The body as a weapon. A slide that meets a zombie is a TACKLE, a dash or a dive is a BARGE, a long drop on
	// top of them is a SLAM: each throws them aside and leaves them off balance (exposed to gunfire for a moment), and
	// one that connects has the tactical sprint ready again. zs.BodyHits 0 turns it off.
	/** 0 none, 1 tackle, 2 barge, 3 slam: the last one that connected, how many it has thrown in this chain, and when. */
	int32 GetBodyHitKind() const { return BodyHitKind; }
	int32 GetBodyHitCount() const { return BodyHitCount; }
	double GetBodyHitTime() const { return BodyHitTime; }
	void TickBodyHits(float DeltaSeconds);
	void RegisterBodyHit(int32 Kind, int32 Count);
	int32 BodyHitKind = 0;
	int32 BodyHitCount = 0;
	double BodyHitTime = -100.0;
	float BodyHitScan = 0.f;

	// ---- Grabbed: a zombie that lands a hit can hang on. It bites until you shove it off (melee), dash out of its
	// arms, kill it, or it lets go. One at a time, never twice inside 16 s, never under half health.
	/** Asked by the zombie whose swing just landed. True: it has you. */
	bool TryBeginGrab(AZSZombieBase* By);
	/** bBrokeFree: you threw it off (it reels and staggers). False: it let go, died, or was torn away. */
	void EndGrab(bool bBrokeFree);
	bool IsGrabbed() const { return Grabber.IsValid(); }
	/** Dev (ZSDash): the dash button. */
	void DevDash();
	AZSZombieBase* GetGrabber() const { return Grabber.Get(); }
	double GetGrabStart() const { return GrabStart; }
	/** World time a grab was last broken by the player (the HUD flashes it). */
	double GetGrabBrokenTime() const { return GrabBrokenTime; }
	TWeakObjectPtr<AZSZombieBase> Grabber;
	double GrabStart = -100.0;
	double GrabBrokenTime = -100.0;
	double NextGrabAllowed = 20.0;

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void DisableInput(APlayerController* PlayerController) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void RecalculateBaseEyeHeight() override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual bool CanJumpInternal_Implementation() const override;
	virtual bool CanJumpWhileFalling() const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ZS|Player")
	TObjectPtr<UZSCameraComponent> FirstPersonCamera;

	UPROPERTY(VisibleAnywhere, Category = "ZS|Player")
	TObjectPtr<class USpotLightComponent> Flashlight;
	float FlashlightCheck = 0.f;
	bool bTacLightOn = false;

	/** Builds the NavMesh around the player on the open map (UZSOpenWorldNavigationSystem); ignored elsewhere. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ZS|Player")
	TObjectPtr<class UNavigationInvokerComponent> NavInvoker;

	/** First-person arms (owner-only), posed by IK onto the held weapon. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ZS|Player")
	TObjectPtr<UZSFirstPersonArmsComponent> FirstPersonArms;

	/** Worn gear pieces (ZSGearCatalog), rebuilt by ApplyLook. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> GearParts;
	/** The campaign: the hero's fitted gear (helmet, chest rig), skeletal meshes following his bones (ZSWarGear::Dress). */
	UPROPERTY(Transient) TArray<TObjectPtr<USkeletalMeshComponent>> WarGear;
	/** The war gear hides as the body and the head do: the helmet with the head (on the sights), the rig with the body. */
	void SyncWarGearHide();
	/** The gloves you picked, on the body's own hands (ZSCharacterCatalog::ApplyBodyGloves). */
	UPROPERTY(Transient)
	TObjectPtr<class UZSBodyGlovesComponent> BodyGloves;
	bool bGearArmorGiven = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ZS|Player")
	TObjectPtr<USkeletalMeshComponent> AnimatedArms;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ZS|Player")
	TObjectPtr<USceneComponent> ViewModelRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ZS|Player")
	TObjectPtr<UZSWeaponComponent> WeaponComponent;

	/** Health + regen. Armor arrives in Milestone 5. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ZS|Player")
	TObjectPtr<UZSHealthComponent> HealthComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ZS|Player")
	TObjectPtr<UZSInteractionComponent> Interaction;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ZS|Player")
	TObjectPtr<UZSCoverComponent> Cover;

	/** Over-the-shoulder camera arm (collision-tested so the view never clips into walls). */
	UPROPERTY(VisibleAnywhere, Category = "ZS|Player")
	TObjectPtr<USpringArmComponent> ShoulderBoom;

	// ---- Third-person camera rig (arm length cm, socket offset: Y = shoulder side, Z = up) ----
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera") float ArmLength = 180.f;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera") FVector ShoulderOffset = FVector(0.f, 62.f, 22.f);
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera") float AimArmLength = 95.f;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera") FVector AimShoulderOffset = FVector(0.f, 64.f, 12.f);
	/** Roadie run: low and close, with the camera bouncing. */
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera") float SprintArmLength = 150.f;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera") FVector SprintShoulderOffset = FVector(0.f, 48.f, 2.f);
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera") float CoverArmLength = 160.f;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera") FVector CoverShoulderOffset = FVector(0.f, 70.f, 34.f);
	/** Third person reads better narrower than the first-person setting: final FOV = setting + this. */
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera") float ThirdPersonFOVOffset = -8.f;

	/** Sandbox only: seconds before respawning after death (the round system replaces this with game over). */
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Player")
	float SandboxRespawnDelay = 3.f;

	// ---- Look tuning (controller) ----

	/** Right-stick yaw speed at full deflection, before sensitivity. */
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Look", meta = (ForceUnits = "deg/s"))
	float GamepadYawRate = 240.f;

	UPROPERTY(EditDefaultsOnly, Category = "ZS|Look", meta = (ForceUnits = "deg/s"))
	float GamepadPitchRate = 170.f;

	/** Extra yaw speed added after holding full deflection (look acceleration). */
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Look", meta = (ForceUnits = "deg/s"))
	float GamepadAccelExtraYawRate = 200.f;

	UPROPERTY(EditDefaultsOnly, Category = "ZS|Look", meta = (ForceUnits = "s"))
	float GamepadAccelDelay = 0.12f;

	UPROPERTY(EditDefaultsOnly, Category = "ZS|Look", meta = (ForceUnits = "s"))
	float GamepadAccelRampTime = 0.35f;

	/** Degrees of rotation per mouse count at sensitivity 1. */
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Look")
	float MouseDegreesPerCount = 0.05f;

	/** Camera eye height interpolation speed when crouching / sliding. */
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera")
	float EyeHeightInterpSpeed = 14.f;
	float EyeHeightVel = 0.f;

private:
	void UpdateBodyAnim();
	void UpdateFacing(float DeltaSeconds);
	void UpdateCameraRig(float DeltaSeconds);
	/** A thin thing (a lamp post, a pole, a sign) between the shoulder camera and you is hidden while it is in the way
	 *  (zs.Raid.ThinFade): in cover beside one, it stood across the middle of the screen. */
	void FadeThinOccluders();
	TArray<TWeakObjectPtr<UPrimitiveComponent>> ThinHidden;
	/** Puts the camera at the eye with the arms / gun on it (first person), or leaves the shoulder rig (third person). */
	void ApplyViewMode();

	bool bFirstPerson = true;
	bool bRaid = false;
	bool bLeanLeftHeld = false;
	bool bLeanRightHeld = false;
	/** The keyboard's E (also interact), kept apart so letting go of one right-lean button does not cancel another. */
	bool bLeanRightKeyHeld = false;
	/** The frame an interact press was used (that press must not also start a lean). */
	uint64 InteractUsedFrame = 0;
	/** A hold-to-use thing (a rifle on the ground): what is being held for, and since when. */
	TWeakObjectPtr<AActor> HoldTarget;
	double HoldStart = 0.0;
	/** A reload press while a hold-to-use thing was in the sights: the frame, and whether it was the same button. */
	uint64 PendingReloadFrame = 0;
	bool bReloadOnTap = false;
	void TickInteractHold();
	float LeanAlpha = 0.f;
	/** The spine's lean into the wall while in cover (degrees, eased). */
	float CoverLean = 0.f;
	void UpdateLean(float DeltaSeconds);
	bool bRightShoulder = true;
	float ShoulderSide = 1.f;
	/** In cover: the side (+1 right, -1 left, 0 not yet) the camera last took on its own - round a left edge or looking left
	 *  along the wall it goes over the left shoulder. */
	int32 CoverShoulderSide = 0;
	/** The mission: out of cover (or the camera swung round behind), turning to face the way he looks until he does. */
	bool bTurnToLook = false;
	bool bWasInCover = false;
	float AimAlpha = 0.f;
	float AimHoldUntil = -10.f;
	float RigAds = 0.f, RigSprint = 0.f, RigCover = 0.f;
	float RigCoverVel = 0.f;
	bool bScopedFP = false;
	bool bBodyHiddenForCamera = false;
	bool bHeadHiddenForSights = false;   // (the sight view: the head and its gear hidden, the eye is where it was)
	/** What the scope hid, and how each was before (hidden from you, its shadow drawn while hidden), put back as it
	 *  leaves; and the gun it was hidden for (another gun in hand is a new picture). */
	struct FScopeWas { bool bNoSee = false; bool bHiddenShadow = false; };
	TMap<TWeakObjectPtr<UPrimitiveComponent>, FScopeWas> ScopeHidden;
	TWeakObjectPtr<AActor> ScopeGun;
	void ShowScopeHidden();
public:
	/** The scope view: hides you and the gun from your own camera while it is up (UpdateCameraRig, last; in first person by the weapons, once the aim has moved). */
	void UpdateScopeHide(class UZSWeaponComponent* WC);
private:
	bool bDevInspecting = false;   // (dev: zs.CamInspect was on last frame)
	bool bCrouchPressWasCover = false;
	/** How the last press of crouch is meant: it stays until the next one (true), or lasts while the key is held. */
	bool bCrouchByPress = true;
	bool bBodyRunning = false;
	float LastBodyYaw = 0.f;
	/** Round 4: last frame's velocity (the body leans into the change: the weight). */
	FVector LastBodyVel = FVector::ZeroVector;
	/** Round 4: cover - the body's turn into and out of it eases up (0 .. 1 over zs.Cover.TurnEase seconds). */
	float CoverTurnEase = 1.f;
	bool bCoverTurnWas = false;
	/** Round 5: 0 .. 1, aiming down the sights (the walk slows by zs.Move.AimWalk). */
	float AimWalkEase = 0.f;
	FDelegateHandle LookChangedHandle;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> BodyIdle;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> BodyRun;

	// ---- Input handlers ----
	void Input_Move(const FInputActionValue& Value);
	void Input_MoveCompleted(const FInputActionValue& Value);
	void Input_LookMouse(const FInputActionValue& Value);
	void Input_LookGamepad(const FInputActionValue& Value);
	void Input_LookGamepadCompleted(const FInputActionValue& Value);
	void Input_JumpStarted(const FInputActionValue& Value);
	void Input_JumpCompleted(const FInputActionValue& Value);
	void Input_CrouchStarted(const FInputActionValue& Value);
	void Input_Prone(const FInputActionValue& Value);
	void Input_ProneHold(const FInputActionValue& Value);
	/** Prone, each tick: up again if the ground goes, the movement held while the body goes down or gets up. */
	void UpdateProne();
	void Input_Lethal(const FInputActionValue& Value);
public:
	/** Pipe charges carried (thrown with G / RB). Start of a run 2, +2 each new round, carry 4. */
	int32 Grenades = 2;

	/** Survival effects held loaded for the match (pipe-charge blast, forged-round burn and arc). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> PreloadedFX;
	static constexpr int32 MaxGrenades = 4;
	void AddGrenades(int32 Count) { Grenades = FMath::Clamp(Grenades + Count, 0, MaxGrenades); }
	void ThrowGrenade();
	/** The mission: a round cracked past your head. The view closes in and jolts, and it holds while the fire keeps
	 *  coming (Amount about 0.1 - 0.3 a round; zs.Raid.Suppression scales it). */
	void AddSuppression(float Amount);
	float GetSuppression() const { return Suppression; }
private:
	double NextGrenadeTime = 0.0;
	/** It leaves the hand (at once, or when the arms' throw gets there). */
	void ReleaseGrenade();
	FTimerHandle GrenadeRelease;
	int32 GrenadeWaits = 0;
	void Input_CrouchCompleted(const FInputActionValue& Value);
	void Input_SprintGamepadStarted(const FInputActionValue& Value);
	void Input_SprintGamepadCompleted(const FInputActionValue& Value);
	void Input_SprintKeyboardStarted(const FInputActionValue& Value);
	void Input_SprintKeyboardCompleted(const FInputActionValue& Value);
	void Input_Dash(const FInputActionValue& Value);
	void Input_ToggleMovementDebug(const FInputActionValue& Value);
	void Input_FireStarted(const FInputActionValue& Value);
	void Input_FireCompleted(const FInputActionValue& Value);
	void Input_ADSStarted(const FInputActionValue& Value);
	void Input_ADSCompleted(const FInputActionValue& Value);
	void Input_Reload(const FInputActionValue& Value);
	void Input_SwitchWeapon(const FInputActionValue& Value);
	void Input_FireMode(const FInputActionValue& Value);
	void Input_Interact(const FInputActionValue& Value);
	void Input_InteractCompleted(const FInputActionValue& Value);
	void Input_Melee(const FInputActionValue& Value);
	void Input_Cover(const FInputActionValue& Value);
	void Input_ShoulderSwap(const FInputActionValue& Value);
	void Input_ShoulderSwapReleased(const FInputActionValue& Value);
	void Input_LeanLeftStarted(const FInputActionValue& Value);
	void Input_LeanLeftCompleted(const FInputActionValue& Value);
	void Input_LeanRightKeyStarted(const FInputActionValue& Value);
	void Input_LeanRightKeyCompleted(const FInputActionValue& Value);
	/** World-space movement wish from the stick / keys (camera-relative). */
	FVector GetWorldMoveInput() const;
	float SlideDustTimer = 0.f;

	// Footsteps: a boot on the surface under you every stride, a landing thud, the scrape of a slide. Steps are noise
	// too: a sprint wakes lurkers within 10 m, a jog within 6 m, a crouch-walk none (sneaking past the field works).
	void TickFootsteps(float DeltaSeconds);
	void PlayFootstep(float Strength, bool bLanding);
	float StepDistance = 0.f;
	FVector LastStepPos = FVector::ZeroVector;
	bool bHadStepPos = false;
	bool bWasSlidingForSound = false;

	/** Keeps the player inside the play area: off the zombies' ground for a second, or falling through the map, puts
	 *  them back on the last safe footing. */
	void UpdatePlayBounds(float DeltaSeconds);
	void ReturnToSafeSpot(bool bOutOfBounds);
	bool bReturningToSafeSpot = false;
public:
	/** Forget the last safe footing (respawn, dev teleports): the next ground stood on becomes it. */
	void ResetPlayBounds() { bHasSafeSpot = false; OffGroundTime = 0.f; }
	FVector PlayAnchorPoint() const;
	virtual bool TeleportTo(const FVector& DestLocation, const FRotator& DestRotation, bool bIsATest = false, bool bNoCheck = false) override;
private:
	FVector SafeSpot = FVector::ZeroVector;
	bool bHasSafeSpot = false;
	float OffGroundTime = 0.f;
	float BoundsTimer = 0.f;
	float LowHealthSaturation = 1.f;

	/** The heartbeat that fades in (and quickens) as health runs low. */
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> HeartbeatComp;

	bool bTriedHeartbeat = false;

	/** Your own breath, louder and quicker the more winded you are (UZSMovementComponent::GetExertion). */
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> BreathComp;
	bool bTriedBreath = false;
	float BreathLevel = 0.f;
	/** Real time of the last sprint press: a second press inside 0.35 s is a tactical sprint. */
	double LastSprintPress = -10.0;
	/** The sprint key that is down right now went to holding breath; in hold-sprint mode it becomes a sprint the moment
	 *  the aim is let go with the key still down. */
	bool bSprintKeyIsBreath = false;
	bool bSprintKeyToggle = false;

	void StartSprint(bool bToggleMode);
	void StopSprint(bool bToggleMode);

	/** Radial dead zone + rescale. Returns 0 inside the inner dead zone. */
	static FVector2D ApplyRadialDeadZone(const FVector2D& Raw, float Inner, float Outer);

	void UpdateEyeHeight(float DeltaSeconds);
	/** 1947, third person: a faint light from the camera on him alone (lighting channel 1), so against the low sun he is
	 *  a man and not a black cut-out. */
	void UpdateHeroFill(float DeltaSeconds);
	/** First person: a copy of the gun in his hands while a scene's own camera films him. */
	void UpdateSceneGun();
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> SceneGun;
	TArray<FTransform> SceneGunRel;
	TWeakObjectPtr<const AZSWeaponBase> SceneGunOf;
	UPROPERTY(Transient)
	TObjectPtr<class UPointLightComponent> HeroFill;
	float HeroFillCheckIn = 0.f;
	/** Round 6 (main): the fill's eased strength before the sight view takes it out (candelas). */
	float HeroFillBase = 0.f;
	/** Third person: dust and grit thrown up from under the knees through a slide (zs.Slide.Dust). */
	void UpdateSlideDust(float DeltaSeconds);
	float SlideDustIn = 0.f;
	void DrawMovementDebug() const;

	UFUNCTION()
	void HandleDamaged(UZSHealthComponent* InHealth, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	UFUNCTION()
	void HandleDeath(UZSHealthComponent* InHealth, AController* Killer, AActor* DamageCauser);

	void SandboxRespawn();

	float LastDamageTime = -10.f;
	/** 0..1, eased: how much is on top of you out of sight (UZSPackSubsystem::GetDread). Drives the camera's dread. */
	float DreadAlpha = 0.f;
	/** 0..1: rounds going past in the mission (see AddSuppression). */
	float Suppression = 0.f;
	double SuppressedAt = -100.0;
	/** 0..1 once you are down in the mission: the camera rises off the body. */
	float DeathCam = 0.f;
	/** Standing over the Broker: the camera stands back and looks down on the two of them (0..1, eased). */
	float ConfirmCam = 0.f;
	/** 1947: 0-1, the camera up over his head while he sets a charge on a flak gun. */
	float ChargeCam = 0.f;
	bool bProne = false;
	bool bProneUpToCrouch = false;
	float ProneCam = 0.f;
	/** The view's pitch when the confirm camera took over (-100 = none), eased back to as it lets go. */
	float ConfirmPitchBefore = -100.f;
	float ConfirmProgressSeen = 0.f;   // last frame's confirm progress (the camera steers only while the hold is filling)
	/** The confirm's set shot: where it stands and looks, picked once as the confirm starts. */
	bool bConfirmShot = false;
	bool bConfirmShotTried = false;   // (picked once per hold: a late pick cut the view in one frame)
	FVector ConfirmShotPos = FVector::ZeroVector;
	FVector ConfirmBodyAt = FVector::ZeroVector;   // (the body on the floor, for the fill light)
	FVector ConfirmStepPush = FVector::ZeroVector;   // (the step back off the body last frame: not mistaken for the stick)
	FRotator ConfirmShotRot = FRotator::ZeroRotator;
	bool PickConfirmShot(const FVector& Target);
	/** What the body was before it went limp, and where the rifle was held before it fell (for RaidRevive). */
	bool bHavePreDeath = false;
	/** The mission's fill light: a soft lamp by the camera on a lighting channel of its own, so One reads against a dusk
	 *  sky instead of a black shape. It lights him and what he carries, nothing else. zs.Raid.PlayerFill. */
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> FillLight;
	/** First person (28 December): a key from the upper left and a rim from the right, on the arms and the gun only. */
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> GunKey;
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> GunRim;
	/** The confirm's set shot: a weak fill from the camera's side on the body (and One). */
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> ConfirmFill;
	float FillRefresh = 0.f;
	/** The fill out of the sun: weaker (in shade it lit him brighter than the sun did). */
	float ShadeCheckIn = 0.f;
	float ShadeFill = 1.f;
	bool bInShade = false;
	bool bIndoors = false;
	/** Room beside the head on the shoulder's side (cm, smoothed): indoors the camera slides in toward the middle
	 *  instead of the arm squeezing up against the wall until the wall fills the frame. */
	float CamSideRoom = 100.f;
	/** 0..1: the camera standing back for a roll (1) or a slide (0.6), eased (zs.Roll.CamBack). */
	float LowMovePull = 0.f;
	void TickRaidFill(float DeltaSeconds);
	/** The body goes limp when the fall animation ends: cleared by RaidRevive, or a revived man would ragdoll on his feet. */
	FTimerHandle LimpTimer;
	/** Input back once the picture has faded in after a checkpoint (RaidRevive). */
	FTimerHandle ReviveInputTimer;
	ECollisionEnabled::Type PreDeathCollision = ECollisionEnabled::QueryOnly;
	ECollisionChannel PreDeathObjectType = ECC_Pawn;
	FCollisionResponseContainer PreDeathResponses;
	EVisibilityBasedAnimTickOption PreDeathTick = EVisibilityBasedAnimTickOption::AlwaysTickPose;
	ECollisionResponse PreDeathCapsulePawn = ECR_Block;   // (the capsule lets partners through while he lies there)
	TWeakObjectPtr<AActor> DroppedGun;
	TWeakObjectPtr<USceneComponent> DroppedGunParent;
	FName DroppedGunSocket;
	FTransform DroppedGunRelative;

	float GamepadFullDeflectionTime = 0.f;
	float CurrentEyeHeight = 0.f;
	FVector2D LastMoveInput = FVector2D::ZeroVector;
	float TimeWithoutMoveInput = 0.f;
	bool bSprintToggled = false;
};
