#include "Zombies/ZSZombieAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "GameFramework/Pawn.h"
#include "Components/SkeletalMeshComponent.h"
#include "BonePose.h"
#include "Animation/AnimInstanceProxy.h"

static TAutoConsoleVariable<float> CVarZSHitPunch(TEXT("zs.HitPunch"), 1.f,
	TEXT("Scale of the per-bullet jolt on zombies' spine and head (0 = off)."));

void UZSZombieAnimInstance::AddHitPunch(const FVector& WorldShotDir, float Strength, bool bHead)
{
	const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	const float Scale = CVarZSHitPunch.GetValueOnGameThread();
	if (bFrozen || !Mesh || Scale <= 0.f)
	{
		return;
	}
	FVector Dir = WorldShotDir.GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		return;
	}
	// Tip the top of the bone away along the shot: rotate about up x shot. A little random twist so hits don't repeat.
	FVector AxisWorld = FVector::CrossProduct(FVector::UpVector, Dir) + FVector(0.f, 0.f, FMath::FRandRange(-0.35f, 0.35f));
	AxisWorld.Normalize();
	const FVector Axis = Mesh->GetComponentTransform().InverseTransformVectorNoScale(AxisWorld);
	const float Kick = Strength * Scale * 26.f;   // initial rate (deg/s); peaks near Strength degrees
	if (bHead)
	{
		HeadPunchVel += Axis * Kick;
		SpinePunchVel += Axis * Kick * 0.3f;
	}
	else
	{
		SpinePunchVel += Axis * Kick;
		HeadPunchVel += Axis * Kick * 0.4f;
	}
	// A shotgun's pellets land at once: cap the rate so the body jolts rather than pinning at the limit.
	SpinePunchVel = SpinePunchVel.GetClampedToMaxSize(600.f);
	HeadPunchVel = HeadPunchVel.GetClampedToMaxSize(600.f);
}

FAnimInstanceProxy* UZSZombieAnimInstance::CreateAnimInstanceProxy()
{
	FZSZombieAnimProxy* Proxy = new FZSZombieAnimProxy(this);
	Proxy->bLockRootTranslation = true;   // the mocap reactions and falls carry root motion; the capsule is the authority (mocap clips only: RootLockSkeleton)
	return Proxy;
}

float UZSZombieAnimInstance::PlayUpperAction(UAnimSequence* Anim, float PlayRate, float BlendIn, float BlendOut)
{
	if (!Anim || bFrozen)
	{
		return 0.f;
	}
	UpperAnim = Anim;
	UpperTime = 0.f;
	UpperRate = FMath::Max(PlayRate, 0.05f);
	UpperBlendIn = FMath::Max(BlendIn, 0.01f);
	UpperBlendOut = FMath::Max(BlendOut, 0.01f);
	bUpperEnding = false;
	return Anim->GetPlayLength() / UpperRate;
}

void FZSZombieAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FZSLayeredAnimProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	if (const UZSZombieAnimInstance* Z = Cast<UZSZombieAnimInstance>(InAnimInstance))
	{
		Spine = Z->GetSpinePunch();
		Head = Z->GetHeadPunch();
	}
}

void FZSZombieAnimProxy::PostBlend(FPoseContext& Output)
{
	if (Spine.SizeSquared() < 0.04f && Head.SizeSquared() < 0.04f)
	{
		return;
	}
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	const FReferenceSkeleton& Ref = Bones.GetReferenceSkeleton();
	FCSPose<FCompactPose> CS;
	CS.InitPose(Output.Pose);
	// Bones one after another (each picks up its parent's new pose): the spine bends over three joints, the head on top.
	static const FName NSpine1(TEXT("spine_01")), NSpine2(TEXT("spine_02")), NSpine3(TEXT("spine_03")), NNeck(TEXT("neck_01")), NHead(TEXT("head"));
	TArray<FBoneTransform, TInlineAllocator<1>> Set;
	auto Turn = [&](const FName& Name, const FVector& RotVec, float Share)
	{
		const int32 MeshIndex = Ref.FindBoneIndex(Name);
		if (MeshIndex == INDEX_NONE || Share <= 0.f)
		{
			return;
		}
		const FCompactPoseBoneIndex I = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
		if (I.GetInt() == INDEX_NONE)
		{
			return;
		}
		const float Deg = RotVec.Size() * Share;
		if (Deg < 0.05f)
		{
			return;
		}
		FTransform X = CS.GetComponentSpaceTransform(I);
		X.SetRotation(FQuat(RotVec.GetSafeNormal(), FMath::DegreesToRadians(Deg)) * X.GetRotation());
		Set.Reset();
		Set.Emplace(I, X);
		CS.SafeSetCSBoneTransforms(Set);
	};
	Turn(NSpine1, Spine, 0.25f);
	Turn(NSpine2, Spine, 0.35f);
	Turn(NSpine3, Spine, 0.4f);
	Turn(NNeck, Head, 0.4f);
	Turn(NHead, Head, 0.6f);
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Output.Pose);
}

void UZSZombieAnimInstance::SetLocomotion(UAnimSequence* InIdle, UAnimSequence* InWalk, UAnimSequence* InRun, float InWalkSpeed, float InRunSpeed)
{
	Idle = InIdle;
	Walk = InWalk;
	Run = InRun;
	WalkSpeed = FMath::Max(InWalkSpeed, 10.f);
	RunSpeed = FMath::Max(InRunSpeed, WalkSpeed + 10.f);
	// Desync crowds - once. A later swap (waking up, going back to lurking) keeps the stride where it was: no pose pop.
	if (!bPhaseSeeded)
	{
		bPhaseSeeded = true;
		IdleTime = FMath::FRand() * 5.f;
		WalkTime = FMath::FRand() * 2.f;
		RunTime = FMath::FRand() * 2.f;
	}
}

void UZSZombieAnimInstance::StopUpperAction(float BlendOut)
{
	if (UpperAnim)
	{
		bUpperEnding = true;
		UpperBlendOut = FMath::Max(BlendOut, 0.01f);
	}
}

float UZSZombieAnimInstance::PlayAction(UAnimSequence* Anim, float PlayRate, float BlendIn, float BlendOut)
{
	if (!Anim || bFrozen)
	{
		return 0.f;
	}
	ActionAnim = Anim;
	ActionTime = 0.f;
	ActionRate = FMath::Max(PlayRate, 0.05f);
	ActionBlendIn = FMath::Max(BlendIn, 0.01f);
	ActionBlendOut = FMath::Max(BlendOut, 0.01f);
	bActionEnding = false;
	return Anim->GetPlayLength() / ActionRate;
}

void UZSZombieAnimInstance::StopAction(float BlendOut)
{
	if (ActionAnim)
	{
		bActionEnding = true;
		ActionBlendOut = FMath::Max(BlendOut, 0.01f);
	}
}

float UZSZombieAnimInstance::GetActionProgress() const
{
	return ActionAnim ? FMath::Clamp(ActionTime / FMath::Max(ActionAnim->GetPlayLength(), 0.01f), 0.f, 1.f) : 0.f;
}

void UZSZombieAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	if (bFrozen)
	{
		return;
	}

	// Hit jolt springs: stiff and a bit underdamped, so a hit snaps the body and it settles in ~0.3 s.
	{
		const float Dt = FMath::Min(DeltaSeconds, 1.f / 30.f);
		auto Spring = [Dt](FVector& X, FVector& V, float K, float C)
		{
			V += (-K * X - C * V) * Dt;
			X += V * Dt;
			X = X.GetClampedToMaxSize(28.f);
			if (X.SizeSquared() < 0.01f && V.SizeSquared() < 0.25f) { X = V = FVector::ZeroVector; }
		};
		Spring(SpinePunch, SpinePunchVel, 260.f, 20.f);
		Spring(HeadPunch, HeadPunchVel, 320.f, 22.f);
	}

	const APawn* Pawn = TryGetPawnOwner();
	const float Speed = Pawn ? Pawn->GetVelocity().Size2D() : 0.f;

	// Locomotion weights: idle -> walk -> run.
	float TargetIdle = 0.f, TargetWalk = 0.f, TargetRun = 0.f;
	if (Speed < WalkSpeed * 0.35f)
	{
		const float A = FMath::Clamp(Speed / (WalkSpeed * 0.35f), 0.f, 1.f);
		TargetIdle = 1.f - A;
		TargetWalk = A;
	}
	else if (!Run || Speed <= WalkSpeed * 1.2f)
	{
		TargetWalk = 1.f;
	}
	else
	{
		const float A = FMath::Clamp((Speed - WalkSpeed * 1.2f) / FMath::Max(RunSpeed * 0.7f - WalkSpeed * 1.2f, 1.f), 0.f, 1.f);
		TargetWalk = 1.f - A;
		TargetRun = A;
	}
	if (!Walk) { TargetIdle += TargetWalk; TargetWalk = 0.f; }
	if (!Run) { TargetWalk += TargetRun; TargetRun = 0.f; }

	const float BlendSpeed = 6.f;
	IdleWeight = FMath::FInterpTo(IdleWeight, TargetIdle, DeltaSeconds, BlendSpeed);
	WalkWeight = FMath::FInterpTo(WalkWeight, TargetWalk, DeltaSeconds, BlendSpeed);
	RunWeight = FMath::FInterpTo(RunWeight, TargetRun, DeltaSeconds, BlendSpeed);

	// Play rates matched to ground speed so feet don't slide.
	const float WalkRate = FMath::Clamp(Speed / WalkSpeed, 0.6f, 1.6f);
	const float RunRate = FMath::Clamp(Speed / RunSpeed, 0.7f, 1.45f);
	IdleTime += DeltaSeconds;
	WalkTime += DeltaSeconds * WalkRate;
	RunTime += DeltaSeconds * RunRate;

	// One-shot action.
	if (ActionAnim)
	{
		ActionTime += DeltaSeconds * ActionRate;
		const float Length = ActionAnim->GetPlayLength();
		const float Remaining = (Length - ActionTime) / ActionRate;
		if (!bActionEnding && Remaining <= ActionBlendOut)
		{
			bActionEnding = true;
		}
		if (bActionEnding)
		{
			ActionWeight = FMath::Max(0.f, ActionWeight - DeltaSeconds / ActionBlendOut);
			if (ActionWeight <= 0.f)
			{
				ActionAnim = nullptr;
			}
		}
		else
		{
			ActionWeight = FMath::Min(1.f, ActionWeight + DeltaSeconds / ActionBlendIn);
		}
	}
	else
	{
		ActionWeight = 0.f;
	}

	// Upper-body one-shot (the swing thrown mid-stride).
	if (UpperAnim)
	{
		UpperTime += DeltaSeconds * UpperRate;
		const float Length = UpperAnim->GetPlayLength();
		const float Remaining = (Length - UpperTime) / UpperRate;
		if (!bUpperEnding && Remaining <= UpperBlendOut)
		{
			bUpperEnding = true;
		}
		if (bUpperEnding)
		{
			UpperWeight = FMath::Max(0.f, UpperWeight - DeltaSeconds / UpperBlendOut);
			if (UpperWeight <= 0.f)
			{
				UpperAnim = nullptr;
			}
		}
		else
		{
			UpperWeight = FMath::Min(1.f, UpperWeight + DeltaSeconds / UpperBlendIn);
		}
	}
	else
	{
		UpperWeight = 0.f;
	}
}

void UZSZombieAnimInstance::GatherLayers(FZSAnimLayerArray& Out) const
{
	const float LocoScale = 1.f - ActionWeight;
	const float Sum = FMath::Max(IdleWeight + WalkWeight + RunWeight, KINDA_SMALL_NUMBER);

	auto Add = [&Out](const UAnimSequence* Anim, float Time, float Weight, bool bLoop) { AddLayer(Out, Anim, Time, Weight, bLoop); };

	Add(Idle, IdleTime, LocoScale * IdleWeight / Sum, true);
	Add(Walk, WalkTime, LocoScale * WalkWeight / Sum, true);
	Add(Run, RunTime, LocoScale * RunWeight / Sum, true);
	Add(ActionAnim, ActionTime, ActionWeight, false);
	// A full-body action owns the upper body too; otherwise the upper layer sits over the legs' locomotion.
	AddLayer(Out, UpperAnim, UpperTime, UpperWeight * (1.f - ActionWeight), false, true);
}
