#include "Animation/ZSLayeredAnimInstance.h"

#include "Animation/ZSBodyStandard.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimNodeBase.h"
#include "AnimationRuntime.h"

void FZSLayeredAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	Layers.Reset();
	ProxyDelta = DeltaSeconds;
	if (const UZSLayeredAnimInstance* Layered = Cast<UZSLayeredAnimInstance>(InAnimInstance))
	{
		Layered->GatherLayers(Layers);
		if (Layered->PoseBlendSerial != PoseBlendSeen)
		{
			PoseBlendSeen = Layered->PoseBlendSerial;
			PoseBlendDur = Layered->PoseBlendSeconds;
			bPoseBlendCapture = bKeepLastPose && PoseBlendDur > 0.01f;
		}
	}
}

std::atomic<const USkeleton*> FZSLayeredAnimProxy::RootLockSkeleton{ nullptr };

void FZSLayeredAnimProxy::LockRoot(FCompactPose& Pose, const UAnimSequence* Clip, bool bAlways) const
{
	const USkeleton* Only = RootLockSkeleton.load(std::memory_order_relaxed);
	if (Pose.GetNumBones() <= 0 || (!bAlways && (!bLockRootTranslation || (Only && (!Clip || Clip->GetSkeleton() != Only)))))
	{
		return;
	}
	const FCompactPoseBoneIndex Root(0);
	// (Only ever a root. A body without one starts at the hips: pinned, those stood at full height and dead ahead in every matched
	// clip, and he floated. Every body has its root since 31 Dec - Docs/BodyStandard.md - and this stays in case one does not.)
	if (!ZSBody::HasRoot(Pose.GetBoneContainer().GetReferenceSkeleton()))
	{
		return;
	}
	FTransform& T = Pose[Root];
	T.SetTranslation(Pose.GetRefPose(Root).GetTranslation());
	// The root's yaw is motion too (a fall that turns the body): keep only the reference orientation.
	T.SetRotation(Pose.GetRefPose(Root).GetRotation());
}

void FZSLayeredAnimProxy::HipsOf(FCompactPose& Pose, const UAnimSequence* Clip, const FAnimExtractContext& Ctx)
{
	// A clip made for another skeleton (the matched rifle set) came out with the hips at this body's standing height however low
	// the clip goes: nobody's hips dipped as he walked, and a man bent low hung 20 to 45 cm over the ground with his legs folded
	// under him (31 Dec). The hips straight from the clip, scaled to this body.
	const FBoneContainer& Bones = Pose.GetBoneContainer();
	const USkeleton* Theirs = Clip ? Clip->GetSkeleton() : nullptr;
	if (!Theirs || Theirs == Bones.GetSkeletonAsset() || Clip->IsValidAdditive())
	{
		return;
	}
	static const FName HipsName(TEXT("pelvis"));
	const int32 From = Theirs->GetReferenceSkeleton().FindBoneIndex(HipsName);
	const int32 To = Bones.GetPoseBoneIndexForBoneName(HipsName);
	const FCompactPoseBoneIndex P = To == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(To));
	if (From == INDEX_NONE || P.GetInt() == INDEX_NONE)
	{
		return;
	}
	const double Was = Theirs->GetReferenceSkeleton().GetRefBonePose()[From].GetTranslation().Size(), Is = Pose.GetRefPose(P).GetTranslation().Size();
	if (Was > 1.0)
	{
		FTransform T;
		Clip->GetBoneTransform(T, FSkeletonPoseBoneIndex(From), Ctx, false);
		Pose[P].SetTranslation(T.GetTranslation() * (Is / Was));
	}
}

void FZSLayeredAnimProxy::EaseInertia(FCompactPose& Pose)
{
	const int32 Num = Pose.GetNumBones();
	const uint16 Serial = Pose.GetBoneContainer().GetSerialNumber();
	if (InertiaPose.Num() != Num || InertiaBones != Serial || ProxyDelta > 0.25f)
	{
		// (The first time, another level of detail, or unseen for a while: nothing to ease from.)
		InertiaSeen = InertiaSerial;
		InertiaLeft = 0.f;
		Inertia.Reset();
		InertiaPose.SetNum(Num);
		InertiaBones = Serial;
	}
	else if (InertiaSeen != InertiaSerial)
	{
		InertiaSeen = InertiaSerial;
		InertiaLeft = 0.6f;
		Inertia.SetNum(Num);
		for (const FCompactPoseBoneIndex I : Pose.ForEachBoneIndex())
		{
			FInertiaBone& B = Inertia[I.GetInt()];
			const FTransform& Was = InertiaPose[I.GetInt()];
			FQuat D = Was.GetRotation() * Pose[I].GetRotation().Inverse();
			D.EnforceShortestArcWith(FQuat::Identity);
			B.Pos = Was.GetTranslation() - Pose[I].GetTranslation();
			B.Rot = D.ToRotationVector();
			// (Its speed starts from nothing: the match already looked for a moment going the same way.)
			B.PosVel = B.RotVel = FVector::ZeroVector;
		}
	}
	if (InertiaLeft > 0.f && Inertia.Num() == Num)
	{
		// A critically damped spring to nothing.
		const float Dt = FMath::Min(ProxyDelta, 0.1f);
		constexpr float Y = 2.f * 0.6931f / 0.1f;
		const float E = FMath::Exp(-Y * Dt);
		InertiaLeft -= Dt;
		for (const FCompactPoseBoneIndex I : Pose.ForEachBoneIndex())
		{
			FInertiaBone& B = Inertia[I.GetInt()];
			const FVector JP = B.PosVel + B.Pos * Y, JR = B.RotVel + B.Rot * Y;
			B.Pos = (B.Pos + JP * Dt) * E;
			B.PosVel = (B.PosVel - JP * (Y * Dt)) * E;
			B.Rot = (B.Rot + JR * Dt) * E;
			B.RotVel = (B.RotVel - JR * (Y * Dt)) * E;
			Pose[I].AddToTranslation(B.Pos);
			Pose[I].SetRotation((FQuat::MakeFromRotationVector(B.Rot) * Pose[I].GetRotation()).GetNormalized());
		}
	}
	for (const FCompactPoseBoneIndex I : Pose.ForEachBoneIndex())
	{
		InertiaPose[I.GetInt()] = Pose[I];
	}
}

bool FZSLayeredAnimProxy::Evaluate(FPoseContext& Output)
{
	float Accumulated = 0.f;
	for (const FZSAnimLayerSample& L : Layers)
	{
		if (!L.Anim || L.Weight <= KINDA_SMALL_NUMBER || L.bAdditive || L.bUpperBody)
		{
			continue;
		}
		const FAnimExtractContext Ctx(static_cast<double>(L.Time), false, FDeltaTimeRecord(), L.bLoop);
		if (Accumulated <= 0.f)
		{
			FAnimationPoseData OutData(Output);
			L.Anim->GetAnimationPose(OutData, Ctx);
			HipsOf(Output.Pose, L.Anim, Ctx);
			LockRoot(Output.Pose, L.Anim, L.bLockRoot);
			Accumulated = L.Weight;
		}
		else
		{
			FPoseContext Temp(Output);
			FAnimationPoseData TempData(Temp);
			L.Anim->GetAnimationPose(TempData, Ctx);
			HipsOf(Temp.Pose, L.Anim, Ctx);
			LockRoot(Temp.Pose, L.Anim, L.bLockRoot);
			FAnimationPoseData OutData(Output);
			const float Total = Accumulated + L.Weight;
			FAnimationRuntime::BlendTwoPosesTogetherInPlace(OutData, TempData, Accumulated / Total);
			Accumulated = Total;
		}
	}
	if (Accumulated <= 0.f)
	{
		Output.ResetToRefPose();
	}
	if (bInertia)
	{
		EaseInertia(Output.Pose);
	}

	// Upper-body layers: blended over the base pose from the spine up, in order.
	bool bAnyUpper = false;
	for (const FZSAnimLayerSample& L : Layers)
	{
		bAnyUpper |= L.Anim && L.bUpperBody && !L.bAdditive && L.Weight > KINDA_SMALL_NUMBER;
	}
	if (bAnyUpper)
	{
		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		const int32 Num = Output.Pose.GetNumBones();
		if (UpperMaskBones != Num || UpperMask.Num() != Num)
		{
			UpperMask.Init(false, Num);
			UpperMaskBones = Num;
			const FReferenceSkeleton& Ref = Bones.GetReferenceSkeleton();
			for (FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
			{
				const int32 MeshIndex = Bones.MakeMeshPoseIndex(I).GetInt();
				const FCompactPoseBoneIndex Parent = Output.Pose.GetParentBoneIndex(I);
				UpperMask[I.GetInt()] = (MeshIndex != INDEX_NONE && Ref.GetBoneName(MeshIndex) == UpperBodyRoot) ||
					(Parent.GetInt() != INDEX_NONE && UpperMask[Parent.GetInt()]);
			}
		}
		for (const FZSAnimLayerSample& L : Layers)
		{
			if (!L.Anim || !L.bUpperBody || L.bAdditive || L.Weight <= KINDA_SMALL_NUMBER)
			{
				continue;
			}
			FPoseContext Temp(Output);
			FAnimationPoseData TempData(Temp);
			L.Anim->GetAnimationPose(TempData, FAnimExtractContext(static_cast<double>(L.Time), false, FDeltaTimeRecord(), L.bLoop));
			const float W = FMath::Clamp(L.Weight, 0.f, 1.f);
			for (FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
			{
				if (UpperMask[I.GetInt()])
				{
					Output.Pose[I].BlendWith(Temp.Pose[I], W);
				}
			}
		}
	}

	// Additive layers (e.g. fire / reload clips authored as deltas over an idle or aim pose).
	for (const FZSAnimLayerSample& L : Layers)
	{
		if (!L.Anim || L.Weight <= KINDA_SMALL_NUMBER || !L.bAdditive)
		{
			continue;
		}
		FPoseContext Additive(Output.AnimInstanceProxy, true);
		FAnimationPoseData AdditiveData(Additive);
		L.Anim->GetAnimationPose(AdditiveData, FAnimExtractContext(static_cast<double>(L.Time), false, FDeltaTimeRecord(), L.bLoop));
		FAnimationPoseData OutData(Output);
		FAnimationRuntime::AccumulateAdditivePose(OutData, AdditiveData, FMath::Min(L.Weight, 1.f), L.Anim->GetAdditiveAnimType());
		Output.Pose.NormalizeRotations();
	}

	// Round 4: the crossfade out of the pose last shown (before the IK, which runs again on the result), so a change the
	// layers make at once - into cover, out of it, into a roll - eases over a fifth of a second instead of popping.
	if (bKeepLastPose)
	{
		const int32 Num = Output.Pose.GetNumBones();
		const uint16 Serial = Output.Pose.GetBoneContainer().GetSerialNumber();
		if (bPoseBlendCapture)
		{
			bPoseBlendCapture = false;
			if (LastPose.Num() == Num && LastPoseSerial == Serial && Num > 0)
			{
				FromPose = LastPose;
				PoseBlendT = 0.f;
				bPoseBlendActive = true;
			}
		}
		if (bPoseBlendActive)
		{
			PoseBlendT += FMath::Min(ProxyDelta, 0.1f);
			const float U = PoseBlendT / FMath::Max(PoseBlendDur, 0.01f);
			if (U >= 1.f || FromPose.Num() != Num || LastPoseSerial != Serial)
			{
				bPoseBlendActive = false;
			}
			else
			{
				const float A = U * U * (3.f - 2.f * U);
				for (const FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
				{
					FTransform Mixed;
					Mixed.Blend(FromPose[I.GetInt()], Output.Pose[I], A);
					Output.Pose[I] = Mixed;
				}
				Output.Pose.NormalizeRotations();
			}
		}
		LastPose.SetNum(Num);
		for (const FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
		{
			LastPose[I.GetInt()] = Output.Pose[I];
		}
		LastPoseSerial = Serial;
	}
	PostBlend(Output);
	return true;
}

FAnimInstanceProxy* UZSLayeredAnimInstance::CreateAnimInstanceProxy()
{
	return new FZSLayeredAnimProxy(this);
}

void UZSLayeredAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}

void UZSLayeredAnimInstance::AddLayer(FZSAnimLayerArray& Out, const UAnimSequence* Anim, float Time, float Weight, bool bLoop, bool bUpperBody)
{
	if (Anim && Weight > 0.001f)
	{
		FZSAnimLayerSample& S = Out.AddDefaulted_GetRef();
		S.Anim = Anim;
		const float Length = FMath::Max(Anim->GetPlayLength(), 0.01f);
		S.Time = bLoop ? FMath::Fmod(FMath::Max(Time, 0.f), Length) : FMath::Clamp(Time, 0.f, Length);
		S.Weight = Weight;
		S.bLoop = bLoop;
		S.bAdditive = Anim->IsValidAdditive();
		S.bUpperBody = bUpperBody;
	}
}
