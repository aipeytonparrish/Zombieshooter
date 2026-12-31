#pragma once

#include "CoreMinimal.h"
#include "Animation/ZSLayeredAnimInstance.h"
#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "ZSFPAnimInstance.generated.h"

class UAnimSequence;
class UAnimMontage;
class USoundBase;

/** Support-hand IK for guns that borrow another gun's rig: the left hand is pulled onto this gun's handguard. */
struct FZSFPHandIK
{
	float Alpha = 0.f;
	/** The gun's frame relative to the bone it hangs from, and the support grip in the gun's frame. */
	FTransform GunInBone = FTransform::Identity;
	FVector LeftGrip = FVector::ZeroVector;
	FName GunBone = NAME_None;
	/** The missions' guns: both hands closed on the gun by its own per-gun holds (Grip, in the gun's frame) instead of the
	 *  borrowed clip's hands; GripAlpha 0..1. Alpha above still says how much of the support hand is on it. */
	FZSBodyHandIK Grip;
	bool bGrip = false;
	float GripAlpha = 0.f;
	/** 0..1, a clip playing on both arms (a reload): the left shoulder is held back out of the lens, the hand where the clip has it. */
	float ShoulderBack = 0.f;
};

/** Worker-thread side: blend the clips, then pull the support hand onto the gun. */
struct FZSFPAnimProxy : public FZSLayeredAnimProxy
{
	FZSFPAnimProxy() = default;
	explicit FZSFPAnimProxy(UAnimInstance* Instance) : FZSLayeredAnimProxy(Instance) {}
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual void PostBlend(FPoseContext& Output) override;
	/** Both hands on the gun by its own holds (IK.bGrip). */
	void PostBlendGrip(FPoseContext& Output);
	FZSFPHandIK IK;
	ZSHandGrip::FFit LeftFit;
};

/** A sound to play at a point (0..1) of an action. */
struct FZSActionSound
{
	float Fraction = 0.f;
	TObjectPtr<USoundBase> Sound;
};

/**
 * Code-driven first-person animation for the arms rig and for animated weapon meshes:
 *  - base loops: idle / walk / sprint (hip) and idle / walk (aimed), blended by speed, sprint and ADS
 *  - one action at a time on top (fire, reload, equip, holster) with blend in / out
 *  - sounds during the action: PlaySound notifies harvested from a montage, plus explicit timed sounds
 */
UCLASS(Transient, NotBlueprintable)
class ZOMBIESHOOTER_API UZSFPAnimInstance : public UZSLayeredAnimInstance
{
	GENERATED_BODY()

public:
	void SetLoops(UAnimSequence* InIdle, UAnimSequence* InWalk, UAnimSequence* InSprint, UAnimSequence* InAimIdle, UAnimSequence* InAimWalk);

	/** Called every frame by the weapon component. Speed01: 0 = still, 1 = jogging. */
	void SetLocomotionState(float InSpeed01, float InSprintAlpha, float InADSAlpha);

	/**
	 * Play a one-shot. Returns its duration in seconds. NotifySource: a montage whose PlaySound notifies should fire
	 * in sync (e.g. the weapon's reload montage). Sounds play attached to SoundAttach (or at the owner).
	 */
	float PlayAction(UAnimSequence* Anim, float PlayRate = 1.f, float BlendIn = 0.08f, float BlendOut = 0.2f,
		const UAnimMontage* NotifySource = nullptr, const TArray<FZSActionSound>* TimedSounds = nullptr);

	void StopAction(float BlendOut = 0.15f);

	bool IsPlayingAction() const { return ActionAnim != nullptr && !bActionEnding; }

	/** The pack's magazine cues in the current action's notify source (its reload montage): the gun's own magazine
	 *  hidden, a fresh one shown in the hand, and how many times the old one has been dropped. */
	bool IsMainMagHiddenCue() const { return bCueHideMain; }
	bool IsReserveMagCue() const { return bCueShowReserve; }
	int32 GetMagDropCount() const { return MagDropCount; }
	/** The clip's own sounds stay silent (its magazine cues still run): the gun's own voice plays them (ZSGunVoice). */
	bool bMuteClipSounds = false;

	/** Every frame for borrowed-rig guns: where the support hand goes (bWant = false lets the clip have it, e.g. reloads). */
	void SetLeftHandIK(bool bWant, const FTransform& GunInBone, const FVector& LeftGrip, FName GunBone);
	/** Every frame for the missions' guns: the gun's own holds for both hands (AZSWeaponBase::FillBodyHandIK in its own
	 *  frame). bLeft = false lets the clip have the support hand (reloads), bRight = false the shooting hand. */
	void SetGripIK(bool bLeft, bool bRight, const FTransform& GunInBone, const FZSBodyHandIK& Grip, FName GunBone);
	/** Wrist to middle knuckle on the arms' skeleton (cm). */
	float GetHandLength();
	const FZSFPHandIK& GetHandIK() const { return HandIK; }

	virtual void GatherLayers(FZSAnimLayerArray& Out) const override;

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	void FireSounds(float FromTime, float ToTime);

	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Idle;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Walk;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Sprint;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AimIdle;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AimWalk;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> ActionAnim;
	UPROPERTY(Transient) TObjectPtr<const UAnimMontage> ActionNotifySource;

	TArray<FZSActionSound> ActionTimedSounds;

	float Speed01 = 0.f, SprintAlpha = 0.f, ADSAlpha = 0.f;
	float IdleTime = 0.f, WalkTime = 0.f, SprintTime = 0.f;

	float ActionTime = 0.f;
	float ActionRate = 1.f;
	float ActionBlendIn = 0.08f;
	float ActionBlendOut = 0.2f;
	float ActionWeight = 0.f;
	bool bActionEnding = false;
	FZSFPHandIK HandIK;
	float HandIKTarget = 0.f;
	float GripTarget = 0.f;
	float HandLength = 0.f;
	void UpdateMagCues();
	bool bCueHideMain = false;
	bool bCueShowReserve = false;
	int32 MagDropCount = 0;
};
