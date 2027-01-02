#pragma once

#include "CoreMinimal.h"
#include "Animation/ZSLayeredAnimInstance.h"
#include "Animation/ZSMotionMatch.h"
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
	/** Stands up straight when he stands still (the SEAL raid). */
	bool bUpright = false;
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
	/** Round 5, the NPC soldiers only (the player leaves both at 0): degrees the spine bends forward over the gun and cm
	 *  the hips come down, the knees bending under them - a man running bent low between covers, or a wounded one. */
	float Hunch = 0.f;
	float Lower = 0.f;
	/** Round 5 (motion-r5): the mission's player only - soldiers leave it false and keep the old blends. Turns on the
	 *  orientation warp, turn in place, distance-matched starts and the plant-and-pivot (each has its own zs.Anim CVar). */
	bool bPlayerMotion = false;
	/** The stick in the actor's frame (X forward, Y right; length 0..1). */
	FVector LocalStick = FVector::ZeroVector;
	/** Round 9 (motion-r9), the soldiers only: the legs by motion matching (zs.Soldier.MotionMatch), and where he will be
	 *  and which way he will face at ZSMotionMatch::TrajTimes from now, in the actor's frame (X forward, Y right, cm; the
	 *  yaw in degrees, + = right). bMatchCrouch: crouched too. bMatchNear: near enough for planted feet. */
	bool bMotionMatch = false;
	bool bMatchCrouch = false;
	bool bMatchNear = false;
	FVector2f TrajPos[ZSMotionMatch::TrajNum] = { FVector2f::ZeroVector, FVector2f::ZeroVector, FVector2f::ZeroVector };
	float TrajYaw[ZSMotionMatch::TrajNum] = { 0.f, 0.f, 0.f };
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
	/** Its cross-section: 2 = an oval, 3 and up = a box with rounded corners. */
	float Round = 2.f;
	/** 0 = the hand's own pose (no wrap: the fixed curls are used) .. 1 = closed round the bar. */
	float Alpha = 0.f;
};

/** Round 5: one gun's hands as posed in Blender on the game's skeleton and that gun's mesh (Tools/Blender/hand_poses.py,
 *  imported by Tools/Import/import_hand_poses.py): the local rotations of each hand's fifteen finger bones - [0] at the
 *  carry, [1] aimed; then [0] right, [1] left; then thumb, index, middle, ring, pinky; then the three joints. Static per
 *  gun and read-only once loaded, so the worker thread may read it through a pointer. */
struct FZSHandPoseData
{
	bool bValid = false;
	FQuat Rot[2][2][5][3];
	/** The same pose as each joint's bend from a straight finger (degrees; the first joint from the line of the hand), which is what the hands are closed by: it holds on any body, whichever way its finger bones are turned. */
	float Bend[2][2][5][3] = {};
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
	/** A stick or a tool, not a gun: the right index closes with the others. */
	bool bFist = false;
	/** Round 5 (zs.Grip.Pose): the gun's Blender-made finger poses, laid on the finger bones in place of the wrap; and how
	 *  far from the carry's (0) to the aimed one (1). Null = the wrap. */
	const FZSHandPoseData* Pose = nullptr;
	/** The support hand's fingers take the pose too (zs.Hold.PerGunLeft); otherwise only the shooting hand's. */
	bool bPoseLeft = false;
	float PoseAim = 0.f;
	/** Round 5 (zs.Grip.LeftSlide): cm the support hand may come back along what it holds when the arm cannot reach it. */
	float LeftSlideMax = 0.f;
	/** 30 Dec (zs.Grip.FitLeft): what the support hand may roll and slant on to keep its wrist straight - 0 nothing (as placed), 1 a handguard, 2 a vertical grip. */
	int32 LeftFit = 0;
	/** The shooting hand settles on its grip the same way (1): a little round it and up or down it, for a straight wrist. */
	int32 RightFit = 0;
	/** A pistol in both hands: the thumbs lie forward along the left of its frame, one above the other. */
	bool bThumbsForward = false;
	/** The front of the trigger's blade, how far the finger has gone to it (0 .. 1), the hand's length, and how far short of it the finger ended (cm, written by Apply). */
	FVector TriggerPoint = FVector::ZeroVector;
	float OnTrigger = 0.f, HandLen = 0.f;
	mutable float TriggerGap = 0.f;
	/** Sideways lean of the upper body from the hips (degrees, + = to the body's right): peeking round a corner. */
	float Lean = 0.f;
	/** Degrees the upper body bends forward over the gun (the MG 42 fired from the hip). */
	float ForwardLean = 0.f;
	/** Round 6 (zs.Hold.R6): the chest turned about the spine (degrees, + = the left shoulder forward: bladed to the
	 *  target, the support arm reaching the fore-end), the head kept on the aim; and degrees the upper body leans back
	 *  against a heavy gun carried at the hip. */
	float TorsoTwist = 0.f;
	float BackLean = 0.f;
	/** Round 6: 0..1, the firing elbow drawn back behind the ribs (the gun held at the hip or under the arm). */
	float ElbowBack = 0.f;
	/** Round 6 (main, zs.Hold.Posture): 0..1, how far the back, neck and shoulders are straightened from the aiming clip's
	 *  hunch to how he stands. */
	float Posture = 0.f;
	/** Round 6 (main, zs.Stance.Rest): 0..1, the gun down at rest: the hips forward and the legs straight when he stands still. */
	float Rest = 0.f;
};

/** Turns each hand's palm onto the gun, closes the fingers round it (the wrap, or the gun's own Blender-made pose) and
 *  shares the wrist's turn with the forearm. Shared by the body and the first-person arms. */
namespace ZSHandGrip
{
	void Apply(FCSPose<FCompactPose>& CS, const FZSBodyHandIK& IK, const FZSHandWrap& LeftWrapUse);
	/** The support hand's own turn on what it holds: rolled round the bar and slanted along it (degrees, eased). */
	struct FFit { float Roll = 0.f, Slant = 0.f, Slide = 0.f; bool bSet = false; float Bend = 0.f; };
	/** The left wrist, fingers and palm for that turn, the palm staying on the bar. */
	void PlaceLeft(FZSBodyHandIK& IK, const FZSHandWrap& Wrap, const FFit& Fit);
	/** From where the elbow came out: ease toward the turn that bends the wrist least. IK and Wrap as given by the gun. */
	void EaseLeft(const FZSBodyHandIK& IK, const FZSHandWrap& Wrap, const FVector& Elbow, float Dt, FFit& Fit);
	/** The shooting hand's. */
	void PlaceRight(FZSBodyHandIK& IK, const FFit& Fit);
	void EaseRight(const FZSBodyHandIK& IK, const FVector& Elbow, float Dt, FFit& Fit);
}

/** Where the hips and the chest are in a pose, off how the body stands at rest: degrees bent forward, leaned to his right and
 *  turned to his right, and the hips' place, cm. (The body check: as the clip has them, and as they are shown.) */
struct FZSHipPose
{
	float Pitch = 0.f, Roll = 0.f, Yaw = 0.f, ChestPitch = 0.f, ChestRoll = 0.f, ChestYaw = 0.f;
	FVector3f At = FVector3f::ZeroVector;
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
	/** The lie of the ground under each foot, in the body's space (the sole goes flat to it). */
	FVector GroundL = FVector::UpVector, GroundR = FVector::UpVector;
	/** Standing still: the half-width (cm, from the hips' centre line) the feet are brought in to, and how far (0 .. 1). */
	float NarrowTo = 22.f, Narrow = 0.f;
	/** Lying prone: the half-width the feet are spread out to at the least (cm), and how far (0 .. 1). */
	float SpreadTo = 24.f, Spread = 0.f;
	float SprintBack = 0.f;   // (degrees the spine comes back up while sprinting)
	float HipShare = 0.f;     // (how much of a lean forward the hips take, the rest in the spine)
	float PostureNow = 0.f;   // (round 6: how much of the straight back is on, eased - zs.Hold.Posture)
	float RestNow = 0.f, HipsMost = 180.f, StandTall = 0.f;   // (standing still with a gun: zs.Stance.Rest)
	FVector HitKick = FVector::ZeroVector;   // (the hit flinch: axis times degrees, component space)
	float CheekRoll = 0.f, CheekPitch = 0.f;   // (aiming: the head over onto the stock, degrees)
	/** 0 right-handed .. 1 left-handed: the finished pose (hands already on the right-handed gun) mirrored left for
	 *  right, so the man shoulders it on the left (the gun itself is placed at the mirror of its hold). */
	float Lefty = 0.f;
	/** Written by the arms: how far (cm) the shooting hand ended short of its grip on the gun last update (0 = on it). */
	float RightGap = 0.f, TriggerOff = 0.f;
	FZSHipPose HipsClip, HipsShown;   // (the body check)
	/** Round 5: the same for the support hand, and how far (cm) it slid back along the handguard to reach. */
	float LeftGap = 0.f, LeftSlid = 0.f;
	ZSHandGrip::FFit LeftFit, RightFit;
	/** Round 5: the legs' yaw off the body (degrees about up, + = right, before the lefty mirror) - the orientation warp
	 *  toward the way he goes, or the feet still planted while the body turned (turn in place). The spine takes it back
	 *  out, so the chest, the head and the gun stay on the aim. */
	float LegYaw = 0.f;
	/** Round 5: the share of the run's up-and-down kept in the upper body (zs.Anim.Bounce; 1 = as the clip), this frame's
	 *  time, and the hips' slow mean height it is measured from. */
	float BounceKeep = 1.f;
	float BounceDt = 0.f;
	float PelvisZAvg = 0.f;
	bool bHaveBounce = false;
	/** Round 5: the crouch walk's strides lengthened by this (zs.Anim.CrouchStride), along this way (X forward, Y right). */
	float StrideK = 1.f;
	FVector2D StrideDir = FVector2D(1.f, 0.f);
	/** Round 9 (motion-r9): the matched legs' weight, their strides (shorter too, below 1), and which feet the clip has on
	 *  the ground (1 left, 2 right). Such a foot is held where it came down, in the world, until the clip lifts it; let go
	 *  too far from the clip's own place, it takes a small step there. */
	float MatchW = 0.f;
	float MatchStride = 1.f;
	uint8 MatchFeet = 0;
	bool bPlant = false;
	/** The straight back over the pack's low, bent run sat him back on his heels: the hips up this far (cm; no further than
	 *  the legs reach), eased. */
	float MatchTall = 0.f, MatchRise = 0.f;
	float GoLean = 0.f;   // (how much of that forward lean is on)
	float MatchOver = 0.f, MatchHips = 0.f;   // (standing, gun low: how far the hips are brought in over the feet, cm)
	struct FPlant {
		float Rest = -1.f;                   // (the ball's own height as he stands)
		float Step = 1.f;                    // (0..1: a short step back under him from where it was held)
		FVector StepFrom = FVector::ZeroVector;
		float StepYaw = 0.f;
		FVector Shown = FVector::ZeroVector; // (the ball of the foot as last drawn, in the world)
		float Pace = 0.f;                    // (how fast it travels, cm/s)
		bool bDown = false; FVector At = FVector::ZeroVector; float Yaw = 0.f; FVector Off = FVector::ZeroVector; float YawOff = 0.f; float Lift = 0.f; };
	FPlant Plants[2];

private:
	void PlantFeet(FCSPose<FCompactPose>& CS, FVector (&FootAt)[2], FQuat (&FootTurn)[2]);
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
	void GetGround(FVector& L, FVector& R) const { L = GroundOffL; R = GroundOffR; }
	float GetLean() const { return LeanDegrees; }
	float GetSprintAlpha() const { return SprintAlpha; }
	float GetAimAlpha() const { return Input.AimAlpha; }
	/** Round 5 (soldiers only): the forward bend and the hips' drop the soldier asked for (FZSBodyAnimInput::Hunch, Lower). */
	float GetHunch() const { return Input.Hunch; }
	float GetLower() const { return Input.Lower; }
	/** The locomotion loops' shared stride phase (cycles; its fraction is where in the stride the feet are). */
	float GetStridePhase() const { return StridePhase; }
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
	/** Round 6 (deaths-r6): plays this very clip as the death - the soldier picks it by where he was hit (ZSRaidSoldier.cpp,
	 *  StartHitDeath) and hands the body to the ragdoll part-way. Returns the clip's length at that rate (s), 0 if it cannot play. */
	float PlayDeathClip(UAnimSequence* Clip, float BlendIn, float Rate);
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
	float GetPoseTime() const { return PoseTime; }
	/** A filmed idle over the standing body, looping, in and out on a blend (a bored guard, a smoke, the map on the table); none = out. */
	void SetLoiterClip(UAnimSequence* Clip, float StartTime = 0.f)
	{
		if (Clip && !bLoiterOnce && (!LoiterClip || LoiterW < 0.01f)) { LoiterClip = Clip; LoiterTime = StartTime; }
		if (bLoiterOnce) { return; }   // (a filmed one-shot is on)
		bLoiterOn = Clip != nullptr;
	}
	/** A filmed clip for the whole body, once, quickly in and out (a man buckling as he is hit). */
	void PlayOnce(UAnimSequence* Clip, float From = 0.f, float In = 9.f)
	{
		if (Clip) { LoiterClip = Clip; LoiterTime = From; LoiterW = 0.f; LoiterIn = In; bLoiterOnce = true; bLoiterOn = true; }
	}
	void StopOnce() { if (bLoiterOnce && LoiterClip) { LoiterTime = 1.e6f; } }
	bool IsPlayingOnce() const { return bLoiterOnce; }
	/** 0..1: how much of him the filmed idle has. */
	float GetLoiter() const { return LoiterW * LoiterW * (3.f - 2.f * LoiterW); }

	/** Round 4: the upper body's lean into speed changes (degrees: X forward, Y to the right), the weight's spring. */
	FVector2D GetMoveLean() const { return MoveLean; }
	/** 0..1: the stopping steps' share of the standing body. */
	float GetStopAlpha() const { return StopW; }
	/** Round 9 (motion-r9): the matcher's state, and how far the matched legs have the body (0-1, on his feet). */
	const ZSMotionMatch::FState& GetMatch() const { return MatchState; }
	float GetMatchWeight() const;
	/** Round 5: the legs' yaw off the body (degrees, before the lefty mirror): the orientation warp plus turn in place. */
	float GetLegYaw() const { return LegYaw; }
	/** Round 5: the share of the run's bob kept in the chest (zs.Anim.Bounce, the player moving; 1 otherwise). */
	float GetBounceKeep() const;
	/** Round 5: how much longer the crouch walk's strides are drawn (1 = as the clip), and the way he goes (X forward, Y right). */
	void GetStrideWarp(float& OutK, FVector2D& OutDir) const;
	float GetCrouchStrideScale() const;
	/** Round 5, dev: what the legs are doing (turn / start / pivot / warp), for the test log. */
	FString GetMotionDebug() const;

	/** Wrist to middle knuckle in this body's reference pose (cm): where the wrist goes for a palm on a grip scales with it. */
	float GetHandLength() const { return HandLength; }
	/** How far (cm) the shooting hand ended short of the gun's grip at the last update (0 = on it): dev checks. */
	float GetRightGripGap() const;
	/** The hips and chest last update, as the clip had them (bShown false) or as the layers over it left them. */
	FZSHipPose GetHipPose(bool bShown) const;
	/** Dev: cm the pointing finger ended off the trigger, last update (0 when it is not asked for). */
	float GetTriggerGap() const;
	/** Motion matching: how far the body stood forward over its feet at the last update (cm), for the gun to go with it. */
	float GetMatchHips() const;
	float GetLeftGripGap() const;
	/** What the legs are playing (tests). */
	FString GetMatchText() const;
	/** How much of the standing body is the matched clip's (0..1). */
	float GetMatchShare() const;
	float GetLeftGripSlide() const;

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
	/** How far a filmed move has to come down for this body: its knee on the ground, not over it. */
	float FilmDrop = 0.f;
	FVector GroundOffL = FVector::UpVector, GroundOffR = FVector::UpVector;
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
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> UprightClip;
	float UprightW = 0.f;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> LoiterClip;
	float LoiterIn = 9.f;
	float LoiterTime = 0.f;
	float LoiterW = 0.f;
	bool bLoiterOn = false;
	bool bLoiterOnce = false;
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

	// ---- Round 9 (motion-r9): the soldiers' legs by motion matching ----
	void UpdateMatch(float Dt, float Speed, bool bAir);
	ZSMotionMatch::FState MatchState;

	// ---- Round 5 (motion-r5): omni movement, turn in place, starts, pivots - the player's body only ----
	/** The root's yaw turned since the clip's start (degrees, + = right), evenly spaced in time. */
	static TArray<float> RootYaw(const UAnimSequence* Clip, int32 Samples);
	/** How far the left foot is ahead of the right (cm, along the clip's forward), evenly spaced in time. */
	static TArray<float> FootLead(const UAnimSequence* Clip, int32 Samples);
	/** The time (s) at which a sampled, rising curve first reaches Value. */
	static float TimeAtValue(const TArray<float>& Curve, float Value, float Length);
	/** The loop's phase (0..1) whose foot lead matches the given one, moving the same way. */
	static float MatchFootPhase(const UAnimSequence* Loop, float Lead, float Slope);
	void UpdateDirection(float Dt, const FVector2D& V, float Speed);
	void UpdateTurnInPlace(float Dt, float Speed, bool bAir);
	void UpdateStart(float Dt, const FVector2D& V, float Speed, bool bAir);
	void UpdatePivot(float Dt, const FVector2D& V, float Speed, bool bAir);
	bool LegsFree(bool bAir) const;
	float MirrorSign() const { return LeftyAlpha > 0.5f ? -1.f : 1.f; }
	/** Loads the turn, start, pivot and crouch-strafe clips (ZSPlayerBodyMotion.cpp). */
	void LoadMotionClips();
	/** The orientation warp and the new turn in place are on for this body (the player, their CVars on). */
	bool WarpOn() const;
	bool TurnInPlaceOn() const;
	/** The legs' layers this round adds - the start, the pivot (each a share of the standing body) - and the weight left
	 *  for the usual standing layers. Called by GatherLayers. */
	float GatherMotionLayers(FZSAnimLayerArray& Out, float StandAfterStop) const;

	float LegYaw = 0.f;          // (sent to the proxy)
	float WarpYaw = 0.f;
	int32 DirSector = 0;         // (the one 8-way clip the legs are on; Dir8 springs to it)
	float LastActorYaw = 0.f;
	bool bHaveActorYaw = false;
	float ActorYawRate = 0.f;
	/** Turn in place: the feet's heading off the body (degrees, world sense: + = the feet face right of the body). */
	float TurnOffset = 0.f;
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> TurnClips;   // L90, R90, L180, R180, crouch L90, crouch R90
	TArray<TArray<float>> TurnYawCurve;
	int32 TurnClip = INDEX_NONE;
	float TurnT = 0.f;
	float TurnW = 0.f;
	float TurnFeetFrom = 0.f;    // (world yaw of the feet when the turn began)
	float TurnSettle = 0.f;      // (seconds the feet have stood off the body)
	bool bTurnEnding = false;
	bool bTurnCrouch = false;
	/** Starts: forward, back, left, right, the sprint. */
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> StartClips;
	TArray<TArray<float>> StartTravel;
	TArray<float> StartHandoff;  // (cm: where each start has got up to its pace)
	int32 StartClip = INDEX_NONE;
	float StartT = 0.f;
	float StartW = 0.f;
	float StartDist = 0.f;
	bool bStartEnding = false;
	FVector2D StartStick = FVector2D::ZeroVector;
	/** Pivots (MovementAnimsetPro's run turns): left with the left foot up, left / right foot, right / left, right / right. */
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> PivotClips;
	TArray<TArray<float>> PivotYawCurve;
	int32 PivotClip = INDEX_NONE;
	float PivotT = 0.f;
	float PivotW = 0.f;
	float PivotFrom = 0.f;       // (world yaw of the body when the pivot began)
	float PivotTurn = 0.f;       // (degrees he has to turn, signed)
	float PivotCool = 0.f;
	bool bPivotEnding = false;
	/** The rifle set's eight crouch directions (F, FR, R, BR, B, BL, L, FL), for the warp. */
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> Crouch8;
	bool bWasStillForStart = true;
	float MotionLogT = 0.f;
	FVector2D StrideDirNow = FVector2D(1.f, 0.f);
	/** Round 5: the start clips' own turn (degrees, + = right; the 90 and 180 turn-starts), and a turn-start under way. */
	TArray<TArray<float>> StartYawCurve;
	bool bStartTurn = false;
	float StartTurnFrom = 0.f;
	float StartTurnTotal = 0.f;
};
