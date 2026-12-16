#pragma once

#include "CoreMinimal.h"
#include "Animation/ZSLayeredAnimInstance.h"
#include "ZSZombieAnimInstance.generated.h"

class UAnimSequence;

/** Worker-thread side for zombies: the blended clips, then each bullet's jolt on the spine and head. */
struct FZSZombieAnimProxy : public FZSLayeredAnimProxy
{
	FZSZombieAnimProxy() = default;
	explicit FZSZombieAnimProxy(UAnimInstance* Instance) : FZSLayeredAnimProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual void PostBlend(FPoseContext& Output) override;

	/** Component-space rotation vectors (axis * degrees). */
	FVector Spine = FVector::ZeroVector;
	FVector Head = FVector::ZeroVector;
};

/**
 * Code-driven zombie animation: idle / walk / run locomotion blended by speed (play rate matched to the
 * real movement speed so feet don't slide), plus one-shot actions (attack, hit react, rage) that blend in
 * over locomotion and back out. Works directly with the owner's per-zombie animation sets.
 */
UCLASS(Transient, NotBlueprintable)
class ZOMBIESHOOTER_API UZSZombieAnimInstance : public UZSLayeredAnimInstance
{
	GENERATED_BODY()

public:
	/** Locomotion set. WalkSpeed / RunSpeed are the ground speeds (cm/s) the clips were authored at. */
	void SetLocomotion(UAnimSequence* InIdle, UAnimSequence* InWalk, UAnimSequence* InRun, float InWalkSpeed, float InRunSpeed);

	/** Play a one-shot over locomotion. Returns its duration in seconds (0 if Anim is null). */
	float PlayAction(UAnimSequence* Anim, float PlayRate = 1.f, float BlendIn = 0.15f, float BlendOut = 0.25f);

	void StopAction(float BlendOut = 0.2f);

	/** Play a one-shot from the spine up while the legs keep their locomotion (a swing thrown mid-stride). */
	float PlayUpperAction(UAnimSequence* Anim, float PlayRate = 1.f, float BlendIn = 0.12f, float BlendOut = 0.25f);

	bool IsPlayingAction() const { return ActionAnim != nullptr && !bActionEnding; }
	bool IsPlayingUpperAction() const { return UpperAnim != nullptr && !bUpperEnding; }
	/** Blend the upper-body action out now (the zombie lost its legs, died, was knocked down). */
	void StopUpperAction(float BlendOut = 0.15f);

	/** 0..1 progress of the current action (0 when none). */
	float GetActionProgress() const;

	/** Freeze everything (used the moment ragdoll takes over). */
	void Freeze()
	{
		bFrozen = true;
		SpinePunch = SpinePunchVel = HeadPunch = HeadPunchVel = FVector::ZeroVector;
	}

	/** A bullet's jolt: the upper body (or the head) snaps away from the shot and springs back. Strength in degrees. */
	void AddHitPunch(const FVector& WorldShotDir, float Strength, bool bHead);

	FVector GetSpinePunch() const { return SpinePunch; }
	FVector GetHeadPunch() const { return HeadPunch; }

	virtual void GatherLayers(FZSAnimLayerArray& Out) const override;

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Idle;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Walk;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Run;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> ActionAnim;

	float WalkSpeed = 120.f;
	float RunSpeed = 400.f;

	float IdleTime = 0.f, WalkTime = 0.f, RunTime = 0.f;
	bool bPhaseSeeded = false;
	float IdleWeight = 1.f, WalkWeight = 0.f, RunWeight = 0.f;

	float ActionTime = 0.f;
	float ActionRate = 1.f;
	float ActionBlendIn = 0.15f;
	float ActionBlendOut = 0.25f;
	float ActionWeight = 0.f;
	bool bActionEnding = false;
	bool bFrozen = false;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> UpperAnim;
	float UpperTime = 0.f;
	float UpperRate = 1.f;
	float UpperBlendIn = 0.12f;
	float UpperBlendOut = 0.25f;
	float UpperWeight = 0.f;
	bool bUpperEnding = false;

	// Hit jolt springs (component-space axis * degrees, and their rates).
	FVector SpinePunch = FVector::ZeroVector, SpinePunchVel = FVector::ZeroVector;
	FVector HeadPunch = FVector::ZeroVector, HeadPunchVel = FVector::ZeroVector;
};
