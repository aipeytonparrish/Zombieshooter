#pragma once

#include "CoreMinimal.h"
#include "Animation/ZSLayeredAnimInstance.h"
#include "ZSPlayerBodyAnimInstance.generated.h"

class UAnimSequence;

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
	/** Sideways lean of the upper body from the hips (degrees, + = to the body's right): peeking round a corner. */
	float Lean = 0.f;
};

/** Worker-thread side: blends the layers, then pins both hands onto the gun. */
struct FZSBodyAnimProxy : public FZSLayeredAnimProxy
{
	FZSBodyAnimProxy() = default;
	explicit FZSBodyAnimProxy(UAnimInstance* Instance) : FZSLayeredAnimProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual void PostBlend(FPoseContext& Output) override;

	FZSBodyHandIK IK;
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
	float GetLean() const { return LeanDegrees; }

	enum class EAction : uint8 { Reload, Melee, HitFront, HitLeft, HitRight, Equip, Vault, Holster, Land, Interact, Climb, HitHeavy, Count };
	/** One-shot on the upper body (vault: whole body). Duration in seconds; 0 = clip length. */
	void PlayAction(EAction Action, float Duration = 0.f);
	bool IsPlayingAction(EAction Action) const;
	void StopActions();
	/** 0..1: how far an action has the support hand off the gun (pressing a button, opening a door). */
	float GetLeftHandFree() const;

	/** True when the rifle clips loaded (the pack is on this PC). */
	bool HasClips() const { return Idle != nullptr; }

	virtual void GatherLayers(FZSAnimLayerArray& Out) const override;

protected:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	void LoadClips();

	FZSBodyAnimInput Input;
	FZSBodyHandIK HandIK;

	// Locomotion.
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Idle;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> IdleLowered;
	/** Eight directions, clockwise from forward: F, FR, R, BR, B, BL, L, FL. */
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> Walk;
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> Run;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Sprint;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> CrouchIdle;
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
	// Actions.
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> ActionClips;

	float LeanDegrees = 0.f;
	float IdleTime = 0.f;
	float StridePhase = 0.f;    // locomotion cycles
	float CrouchAlpha = 0.f;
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
};
