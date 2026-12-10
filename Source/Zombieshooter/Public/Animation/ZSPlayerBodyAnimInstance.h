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

	enum class EAction : uint8 { Reload, Melee, HitFront, HitLeft, HitRight, Equip, Vault };
	/** One-shot on the upper body (vault: whole body). Duration in seconds; 0 = clip length. */
	void PlayAction(EAction Action, float Duration = 0.f);
	bool IsPlayingAction(EAction Action) const;
	void StopActions();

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
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> Walk;      // F, B, L, R
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> Run;       // F, B, L, R
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Sprint;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> CrouchIdle;
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> CrouchWalk; // F, B, L, R
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Falling;
	// Aim offset (mesh-space additives).
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AimUp;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AimDown;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> CrouchAimUp;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> CrouchAimDown;
	// Actions.
	UPROPERTY(Transient) TArray<TObjectPtr<UAnimSequence>> ActionClips;

	float IdleTime = 0.f;
	float StridePhase = 0.f;    // locomotion cycles
	float CrouchAlpha = 0.f;
	float AirAlpha = 0.f;
	float SprintAlpha = 0.f;
	float LoweredAlpha = 0.f;
	float MoveAlpha = 0.f;      // 0 idle .. 1 moving
	float RunAlpha = 0.f;       // 0 walk .. 1 run
	float DirWeights[4] = { 1.f, 0.f, 0.f, 0.f };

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
