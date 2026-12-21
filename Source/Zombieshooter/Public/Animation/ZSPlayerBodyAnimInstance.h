#pragma once

#include "CoreMinimal.h"
#include "Animation/ZSLayeredAnimInstance.h"
#include "ZSPlayerBodyAnimInstance.generated.h"

class UAnimSequence;
class USkeleton;

namespace ZSBodyProportions
{
	/** Make this body's skeleton keep its own bone lengths when it plays clips made for another skeleton (the rifle set
	 *  and the falls are on the UE4 mannequin): only the root and the pelvis' height come from the clip. Without it every
	 *  bone takes the mannequin's length, which squeezes and stretches the survivors (the "gremlin" look). Once per
	 *  skeleton, in memory only (nothing is saved). zs.Anim.KeepProportions 0 leaves the skeleton as it was loaded. */
	ZOMBIESHOOTER_API void Keep(USkeleton* Skeleton);
}

/** What the character tells its body each frame (game thread). */
struct FZSBodyAnimInput
{
	/** Velocity in the actor's frame: X forward, Y right (cm/s). */
	FVector LocalVelocity = FVector::ZeroVector;
	bool bCrouched = false;
	bool bFalling = false;
	bool bSliding = false;
	bool bSprinting = false;
	bool bWallRunning = false;
	/** Control pitch (deg, + up) relative to the body; drives the aim offset. */
	float AimPitch = 0.f;
	/** 0 relaxed .. 1 weapon up (aiming, firing). */
	float AimAlpha = 0.f;
	/** Behind low cover (crouched pose) or high cover (gun lowered, back straight). */
	bool bLowCover = false;
	bool bHighCover = false;
	/** Body yaw speed (deg/s, + = turning right): stepping turns in place. */
	float YawRate = 0.f;
	bool bMantling = false;
	/** 0..1, up while the gun is firing: shoulder recoil from the mocap shoot loop. */
	float FireAlpha = 0.f;
	/** Lying flat (the rifle set's prone): down, crawling, up again. Getting up while crouched ends in the crouch. */
	bool bProne = false;
	/** The dodge: the movement's count of dashes (a new one starts a roll) and the way it went, in the body's own space
	 *  (X forward, Y right). */
	int32 DashCount = 0;
	FVector DashLocal = FVector::ForwardVector;
	/** Round 4 (the weight): acceleration in the actor's frame (cm/s^2, X forward, Y right) - the upper body leans into
	 *  it on a soft spring; the stick let go (a stop is coming: the rifle set's stopping steps play); how far he will
	 *  still slide before standing (cm, from the movement's braking); in cover; the roll's control back to the stick. */
	FVector LocalAccel = FVector::ZeroVector;
	bool bNoMoveInput = false;
	float StopDistance = 0.f;
	bool bInCover = false;
	bool bRollControlBack = false;
};

/** A hand closing round a bar of the gun (body component space). The bar's centre line runs through Point along Axis;
 *  its cross-section is an ellipse, semi-axis A along Across and B along Axis x Across. Each finger joint bends until
 *  the next joint (or the fingertip) meets the bar's surface, so the fingers wrap whatever size of grip it is. */
struct FZSHandWrap
{
	FVector Point = FVector::ZeroVector;
	FVector Axis = FVector::UpVector;
	FVector Across = FVector::ForwardVector;
	float A = 1.5f;
	float B = 1.5f;
	/** 0 = the hand's own pose (no wrap: the fixed curls are used) .. 1 = closed round the bar. */
	float Alpha = 0.f;
};

/** Hand targets in the body mesh's component space (the held gun's grips). */
struct FZSBodyHandIK
{
	FVector Right = FVector::ZeroVector;
	FVector Left = FVector::ZeroVector;
	float RightAlpha = 0.f;
	float LeftAlpha = 0.f;
	/** The held gun's rotation in body component space (X = barrel). The hands' animated grip (a rifle held between
	 *  the right hand and the left) is turned to match it, so the fingers close round the real gun. */
	FQuat Gun = FQuat::Identity;
	bool bHasGun = false;
	/** Grip frames in body component space: wrist -> knuckles, and the way the palm faces. */
	FVector RightFingers = FVector::ForwardVector, RightPalm = FVector::LeftVector;
	FVector LeftFingers = FVector::ForwardVector, LeftPalm = FVector::RightVector;
	/** Curl per joint (deg): middle / ring / pinky, index (trigger finger), thumb. */
	FVector RightCurl = FVector(60.f, 25.f, 25.f);
	FVector LeftCurl = FVector(65.f, 60.f, 20.f);
	/** The bars the hands close round (when set, they replace the fixed curls above). */
	FZSHandWrap RightWrap, LeftWrap;
	/** Right index finger: 0 = laid straight along the receiver, off the trigger .. 1 = on the trigger. */
	float Trigger = 0.f;
	/** Sideways lean of the upper body from the hips (degrees, + = to the body's right): peeking round a corner. */
	float Lean = 0.f;
	/** Degrees the upper body bends forward over the gun (the MG 42 fired from the hip). */
	float ForwardLean = 0.f;
};

/** Worker-thread side: blends the layers, then pins both hands onto the gun. */
struct FZSBodyAnimProxy : public FZSLayeredAnimProxy
{
	FZSBodyAnimProxy() = default;
	explicit FZSBodyAnimProxy(UAnimInstance* Instance) : FZSLayeredAnimProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual void PostBlend(FPoseContext& Output) override;

	FZSBodyHandIK IK;
	/** Feet on the ground (SEAL mission only): how far the ground under each foot is above (+) or below (-) the floor the
	 *  animation stands on, and how far the hips come down so the lower foot reaches - component space, cm. */
	float FootL = 0.f, FootR = 0.f, PelvisDrop = 0.f;
	/** Standing still: the half-width (cm, from the hips' centre line) the feet are brought in to, and how far (0 .. 1). */
	float NarrowTo = 22.f, Narrow = 0.f;
	/** Lying prone: the half-width the feet are spread out to at the least (cm), and how far (0 .. 1). */
	float SpreadTo = 24.f, Spread = 0.f;
	float SprintBack = 0.f;   // (degrees the spine comes back up while sprinting)
	FVector HitKick = FVector::ZeroVector;   // (the hit flinch: axis times degrees, component space)
	float CheekRoll = 0.f, CheekPitch = 0.f;   // (aiming: the head over onto the stock, degrees)
	/** 0 right-handed .. 1 left-handed: the finished pose (hands already on the right-handed gun) mirrored left for
	 *  right, so the man shoulders it on the left (the gun itself is placed at the mirror of its hold). */
	float Lefty = 0.f;
	/** Written by the arms: how far (cm) the shooting hand ended short of its grip on the gun last update (0 = on it). */
	float RightGap = 0.f;

private:
	void PostBlendHands(FPoseContext& Output);
	void MirrorForLefty(FPoseContext& Output);
	/** Each bone's opposite (hand_l <-> hand_r; the spine is its own) and the reference pose's component-space
	 *  rotations, for this LOD's bones: rebuilt when the bone set changes. */
	TArray<FCompactPoseBoneIndex> MirrorBones;
	TCustomBoneIndexArray<FQuat, FCompactPoseBoneIndex> MirrorRefRotations;
	uint16 MirrorSerial = 0;
	int32 MirrorBoneCount = -1;
};

/**
 * Third-person body: the survivor mesh plays the rifle set from RifleAnimsetPro (UE4-mannequin bones, made compatible
 * with each survivor skeleton at runtime). Directional walk / run / sprint and crouch-walk loops share one stride
 * phase; aim pitch is a mesh-space additive; reload / melee / hit reacts play on the upper body only; both hands are
 * pinned onto the held gun by two-bone IK (the gun itself is placed by UZSWeaponComponent toward the aim point).
 * Code-driven like every other animated thing in the game: no Anim Blueprint.
 */
UCLASS(Transient, NotBlueprintable)
class ZOMBIESHOOTER_API UZSPlayerBodyAnimInstance : public UZSLayeredAnimInstance
{
	GENERATED_BODY()

public:
	void SetInput(const FZSBodyAnimInput& In) { Input = In; }
	void SetHandIK(const FZSBodyHandIK& In) { HandIK = In; }
	const FZSBodyHandIK& GetHandIK() const { return HandIK; }
	/** Degrees the upper body tips sideways (+ = the body's right). Kept apart from the hand IK, which only a held gun sets. */
	void SetLean(float Degrees) { LeanDegrees = Degrees; }
	/** 0 right-handed .. 1 left-handed (the shoulder swap, in the mission). */
	void SetLefty(float Alpha) { LeftyAlpha = Alpha; }
	float GetLefty() const { return LeftyAlpha; }
	void GetFeet(float& OutL, float& OutR, float& OutPelvis) const { OutL = FootOffL; OutR = FootOffR; OutPelvis = PelvisOff; }
	float GetLean() const { return LeanDegrees; }
	float GetSprintAlpha() const { return SprintAlpha; }
	float GetAimAlpha() const { return Input.AimAlpha; }
	/** Prone: 0 standing (or crouched) .. 1 the prone clips have the body (going down, lying, getting up). */
	float GetProneAlpha() const { return ProneW; }
	/** Lying flat and settled (not going down or getting up): 0 .. 1. */
	float GetLyingAlpha() const { return LyingW; }
	/** 0 .. 1: standing still on his feet (not crouched, lying, sliding or in the air) - the feet are brought in to shoulder width. */
	float GetStandStill() const { return StandStillAlpha * (1.f - CrouchAlpha); }
	/** 0 standing .. 1 crouched (the carry rides higher and closer crouched: zs.Hold.Crouch). */
	float GetCrouchAlpha() const { return CrouchAlpha; }
	/** Flat on the ground and settled (not going down or getting up): he can crawl and shoot. */
	bool IsProneSettled() const { return ProneMode == 2; }
	/** Going down or getting up (he stays where he is). */
	bool IsProneMoving() const { return ProneMode == 1 || ProneMode == 3; }
	/** The prone clips loaded. */
	bool HasProne() const { return ProneIdle && ProneDown && ProneUp; }

	/** A round striking him: the upper body is knocked the way the round was going and springs back, on top of any hit
	 *  clip (zs.Anim.HitKick). ShotDirWorld: the round's way, world space; Strength 1 = a rifle round. */
	void AddHitKick(const FVector& ShotDirWorld, float Strength = 1.f);
	/** The flinch now: a turn (axis times degrees) in the mesh's component space. */
	FVector GetHitKick() const { return KickRot; }

	enum class EAction : uint8 { Reload, Melee, HitFront, HitLeft, HitRight, Equip, Vault, Holster, Land, Interact, Climb, HitHeavy, RollF, RollL, RollR, RollB, Count };
	/** One-shot on the upper body (vault: whole body). Duration in seconds; 0 = clip length. */
	void PlayAction(EAction Action, float Duration = 0.f);
	static bool IsRoll(EAction A) { return A >= EAction::RollF && A <= EAction::RollB; }
	/** Rolling (the dodge): the body holds its heading till the roll is done. */
	bool IsRolling() const { return Action.Clip >= static_cast<int32>(EAction::RollF) && Action.Clip <= static_cast<int32>(EAction::RollB) && !Action.bEnding; }
	/** Round 4: how much of the roll pose is on (0-1, through its blend in and out), so the camera goes down and comes back
	 *  up with the body instead of rising while he is still on the ground. */
	float GetRollWeight() const { return Action.Clip >= static_cast<int32>(EAction::RollF) && Action.Clip <= static_cast<int32>(EAction::RollB) ? Action.Weight : 0.f; }
	bool IsPlayingAction(EAction Action) const;
	void StopActions();
	/** 0..1: how far an action has the support hand off the gun (pressing a button, opening a door). */
	float GetLeftHandFree() const;

	/** Falls dead (or wounded): a whole-body death clip picked by the way the round was travelling (in the body's actor
	 *  space, X forward, Y right; a head shot drops him where he stands), held on its last frame. Returns when the body
	 *  should go limp (s): the end of a clip that lies him down, or part-way through one that only buckles him (the
	 *  collapses made in Blender), so physics finishes the fall onto whatever is there. 0 when no clip could be loaded. */
	float PlayDeath(const FVector& ShotDirLocal, bool bHead);
	/** Back to the living poses (a downed man helped up). */
	void ClearDeath();
	bool IsDying() const { return DeathClip != nullptr; }
	/** The clip playing only buckles him (a collapse made in Blender): the ragdoll takes over part-way and keeps his speed. */
	bool IsDeathCollapse() const { return DeathClip != nullptr && bDeathCollapse; }
	/** How fast the hips were going in the death clip's last update (world, cm/s): the ragdoll starts at that speed. */
	FVector GetDeathPelvisVelocity() const { return DeathPelvisVelW; }
	float GetDeathWeight() const { return DeathClip ? DeathW : 0.f; }

	/** True when the rifle clips loaded (the pack is on this PC). */
	bool HasClips() const { return Idle != nullptr; }
	/** A pose that takes the whole body, looping (the front end's men at ease, sat or knelt); none = the usual. */
	void SetPoseClip(UAnimSequence* Clip, float StartTime = 0.f) { PoseClip = Clip; PoseTime = StartTime; }
	bool HasPoseClip() const { return PoseClip != nullptr; }

	/** Round 4: the upper body's lean into speed changes (degrees: X forward, Y to the right), the weight's spring. */
	FVector2D GetMoveLean() const { return MoveLean; }
	/** 0..1: the stopping steps' share of the standing body. */
	float GetStopAlpha() const { return StopW; }

	/** Wrist to middle knuckle in this body's reference pose (cm): where the wrist goes for a palm on a grip scales with it. */
	float GetHandLength() const { return HandLength; }
	/** How far (cm) the shooting hand ended short of the gun's grip at the last update (0 = on it): dev checks. */
	float GetRightGripGap() const;

	virtual void GatherLayers(FZSAnimLayerArray& Out) const override;

protected:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	void LoadClips();
	/** Probes the ground under both feet (game thread) and eases the offsets the worker thread puts them on with. */
	void UpdateFeet(float DeltaSeconds);

	FZSBodyAnimInput Input;
	bool bSealWorld = false;
	float FootOffL = 0.f, FootOffR = 0.f, PelvisOff = 0.f;
	FZSBodyHandIK HandIK;

	// Locomotion.
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Idle;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> IdleLowered;
	/** Eight directions, clockwise from forward: F, FR, R, BR, B, BL, L, FL. */
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> Walk;
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> Run;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Sprint;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> CrouchIdle;
	/** The sprint slide's legs and hips (MovementAnimsetPro): run in, drop onto the hip, legs out ahead - held there while
	 *  the slide lasts, the arms keeping the rifle from the crouch above it. */
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> SlideClip;
	/** UltimateTraversals' run-and-slide: the drop onto the hip, then the slide held as a loop. */
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> SlideStart;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> SlideLoop;
	/** The same pack's knee slide: down on the knees, the body upright and the rifle up. */
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> KneeSlideStart;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> KneeSlideLoop;
	float SlideW = 0.f;
	float SlideT = 0.f;
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> CrouchWalk; // F, B, L, R
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Falling;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> JumpStart;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> TurnLeft;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> TurnRight;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> ShootLoop;
	// Aim offset (mesh-space additives).
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AimUp;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AimDown;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> CrouchAimUp;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> CrouchAimDown;
	// Prone (the rifle set's own): lying still, crawling forward and back, down from standing or a crouch and up again,
	// its aim offset and its reload.
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> ProneIdle;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> ProneFwd;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> ProneBwd;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> ProneDown;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> ProneDownCrouch;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> ProneUp;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> ProneUpCrouch;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> ProneAimUp;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> ProneAimDown;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> ProneReload;
	// Actions.
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> ActionClips;

	// Dying: one clip over everything, held on its last frame.
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> DeathClip;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> PoseClip;
	float PoseTime = 0.f;
	/** Every death clip, loaded with the map (the first use of each hitched mid-fight). */
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> DeathPreload;
	float DeathTime = 0.f;
	float DeathRate = 1.f;
	float DeathW = 0.f;
	float DeathBlend = 0.08f;
	bool bDeathCollapse = false;
	bool bHaveCollapses = false;   // (the Blender collapses loaded: they live in the git-ignored imports folder)
	FVector DeathPelvisPrevW = FVector::ZeroVector, DeathPelvisVelW = FVector::ZeroVector;

	float LeanDegrees = 0.f;
	float LeftyAlpha = 0.f;
	FVector KickRot = FVector::ZeroVector, KickVel = FVector::ZeroVector;   // the hit flinch (degrees, component space)
	float HandLength = 10.f;
	float IdleTime = 0.f;
	float StridePhase = 0.f;    // locomotion cycles
	float CrouchAlpha = 0.f;
	float StandStillAlpha = 0.f;
	bool bWasStill = false;
	float AirAlpha = 0.f;
	float SprintAlpha = 0.f;
	float LoweredAlpha = 0.f;
	float MoveAlpha = 0.f;      // 0 idle .. 1 moving
	float RunAlpha = 0.f;       // 0 walk .. 1 run
	float DirWeights[4] = { 1.f, 0.f, 0.f, 0.f };   // crouch walk: F, B, L, R
	float Dir8[8] = { 1.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f };
	float TurnAlpha = 0.f;
	float TurnPhase = 0.f;
	float TurnSide = 1.f;
	float AirTime = 0.f;
	float FireAlpha = 0.f;
	float FireTime = 0.f;
	bool bWasAir = false;
	int32 LastDashCount = 0;
	/** 0 not prone, 1 going down, 2 lying, 3 getting up; the time into the going down / getting up; its clip; the prone
	 *  clips' weight over the rest; the crawl's own phase. */
	uint8 ProneMode = 0;
	float ProneT = 0.f;
	const UAnimSequence* ProneMoveClip = nullptr;
	float ProneW = 0.f;
	float LyingW = 0.f;
	float ProneCrawl = 0.f;
	float ProneDir = 1.f;   // (1 crawling forward .. 0 back)

	struct FActionState
	{
		int32 Clip = INDEX_NONE;
		float Time = 0.f;
		float Rate = 1.f;
		float Weight = 0.f;
		bool bEnding = false;
		bool bFullBody = false;
	};
	FActionState Action;

	// ---- Round 4: weight, stops, the roll's curve ----
	FVector2D MoveLean = FVector2D::ZeroVector;      // (degrees: X forward, Y right)
	FVector2D MoveLeanVel = FVector2D::ZeroVector;
	FVector2D AccelSmooth = FVector2D::ZeroVector;
	/** The rifle set's stopping steps (root-motion copies, played in place): walking forward, back, left, right, then the
	 *  sprint's - each with the left foot up (even) and the right (odd). */
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> StopClips;
	/** Per stop clip: the ground its root still has to cover (cm) at evenly spaced times through it. */
	TArray<TArray<float>> StopRemain;
	int32 StopClip = INDEX_NONE;
	float StopT = 0.f;
	float StopW = 0.f;
	bool bStopEnding = false;
	bool bWasInCover = false;
	int32 RollSent = 0;
	/** Samples the root's ground covered over a clip (cm, from its start, evenly spaced in time). */
	static TArray<float> RootTravel(const UAnimSequence* Clip, int32 Samples);
	void UpdateStop(float Dt, const FVector2D& V, float Speed, bool bAir);
};
