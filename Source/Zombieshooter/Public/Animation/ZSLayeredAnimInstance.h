#pragma once

#include "CoreMinimal.h"
#include <atomic>
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "ZSLayeredAnimInstance.generated.h"

class UAnimSequence;

/** One sampled animation and its blend weight, copied to the worker thread each frame. */
struct FZSAnimLayerSample
{
	const UAnimSequence* Anim = nullptr;
	float Time = 0.f;
	float Weight = 0.f;
	bool bLoop = true;
	/** Additive clips are applied on top of the blended base pose instead of blending with it. */
	bool bAdditive = false;
	/** Upper-body clips replace only spine_01 and everything above it (reloads over the legs' locomotion). */
	bool bUpperBody = false;
	/** The root kept at the reference pose whatever the clip does (a clip with its own travel, played in place). */
	bool bLockRoot = false;
};

using FZSAnimLayerArray = TArray<FZSAnimLayerSample, TInlineAllocator<8>>;

/** Worker-thread side: samples the layers and blends them by weight. No Anim Blueprint graph involved. */
struct FZSLayeredAnimProxy : public FAnimInstanceProxy
{
	FZSLayeredAnimProxy() = default;
	explicit FZSLayeredAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	/** After all layers are blended (local space). Subclasses add IK here. */
	virtual void PostBlend(FPoseContext& Output) {}

	FZSAnimLayerArray Layers;

	/** Bone named UpperBodyRoot and everything under it, per compact pose index (rebuilt when the bone set changes). */
	TArray<bool> UpperMask;
	int32 UpperMaskBones = -1;
	FName UpperBodyRoot = TEXT("spine_01");

	/** Pin the root bone to its reference-pose translation on every sampled clip: root-motion clips (the mocap hit
	 *  reactions and falls) then play in place instead of sliding the mesh off its capsule. Set by the zombie proxy. */
	bool bLockRootTranslation = false;

	void LockRoot(FCompactPose& Pose, const UAnimSequence* Clip, bool bAlways = false) const;
	/** The hips of a clip made for another skeleton, from the clip itself. */
	static void HipsOf(FCompactPose& Pose, const UAnimSequence* Clip, const FAnimExtractContext& Ctx);

	/** Round 4: a crossfade out of the last pose shown (an inertial-style blend: cover in and out, the roll's start), over
	 *  the time the instance asked for. Only proxies that set bKeepLastPose remember a pose (the player's body). */
	bool bKeepLastPose = false;
	TArray<FTransform> LastPose, FromPose;
	uint16 LastPoseSerial = 0;
	float PoseBlendT = 0.f;
	float PoseBlendDur = 0.f;
	bool bPoseBlendCapture = false;
	bool bPoseBlendActive = false;
	int32 PoseBlendSeen = 0;
	float ProxyDelta = 0.f;
	/** Round 9 (motion-r9): an inertial change of clip - when InertiaSerial moves on, what each bone was off the new clip
	 *  by is carried over and dies away on a spring (a tenth of a second to half), while the new clip plays on at once: no
	 *  second clip to sample, and no feet dragged through a crossfade. Worked on the blended base pose, under the upper
	 *  body's layers. Only the soldiers' matched legs use it. */
	bool bInertia = false;
	int32 InertiaSerial = 0;
	struct FInertiaBone { FVector Pos = FVector::ZeroVector, PosVel = FVector::ZeroVector, Rot = FVector::ZeroVector, RotVel = FVector::ZeroVector; };
	TArray<FInertiaBone> Inertia;
	TArray<FTransform> InertiaPose;
	int32 InertiaSeen = 0;
	uint16 InertiaBones = 0;
	float InertiaLeft = 0.f;
	void EaseInertia(FCompactPose& Pose);
	/** With bLockRootTranslation: only clips on this skeleton are pinned (the mocap set). Set once, before any clip on it
	 *  is sampled; the worker threads only compare the pointer. Null = pin every clip. */
	static std::atomic<const USkeleton*> RootLockSkeleton;
};

/**
 * Base for code-driven animation: subclasses decide each frame which sequences play at what time and weight
 * (GatherLayers, game thread); the proxy samples and blends them. Used by zombies, first-person arms and weapons,
 * so no Anim Blueprints are needed for any of them.
 */
UCLASS(Abstract, Transient, NotBlueprintable)
class ZOMBIESHOOTER_API UZSLayeredAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** Fill Out with this frame's layers (weights need not sum to 1; they are normalised). */
	virtual void GatherLayers(FZSAnimLayerArray& Out) const {}

	/** Round 4: crossfade from the pose shown now to whatever comes next, over Seconds (smoothstep) - for changes the
	 *  layer weights would otherwise make in a frame or two. Needs a proxy with bKeepLastPose (the player's body). */
	void RequestPoseBlend(float Seconds) { PoseBlendSeconds = Seconds; ++PoseBlendSerial; }
	float PoseBlendSeconds = 0.f;
	int32 PoseBlendSerial = 0;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

	static void AddLayer(FZSAnimLayerArray& Out, const UAnimSequence* Anim, float Time, float Weight, bool bLoop, bool bUpperBody = false);
};
