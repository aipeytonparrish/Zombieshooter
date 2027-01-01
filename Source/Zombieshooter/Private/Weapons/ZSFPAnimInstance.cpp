#include "Weapons/ZSFPAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify_PlaySound.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Animation/AnimNodeBase.h"
#include "BonePose.h"
#include "TwoBoneIK.h"

void UZSFPAnimInstance::SetLoops(UAnimSequence* InIdle, UAnimSequence* InWalk, UAnimSequence* InSprint, UAnimSequence* InAimIdle, UAnimSequence* InAimWalk)
{
	Idle = InIdle;
	Walk = InWalk;
	Sprint = InSprint;
	AimIdle = InAimIdle ? InAimIdle : InIdle;
	AimWalk = InAimWalk ? InAimWalk : AimIdle.Get();
}

void UZSFPAnimInstance::SetLocomotionState(float InSpeed01, float InSprintAlpha, float InADSAlpha)
{
	Speed01 = FMath::Clamp(InSpeed01, 0.f, 1.5f);
	SprintAlpha = FMath::Clamp(InSprintAlpha, 0.f, 1.f);
	ADSAlpha = FMath::Clamp(InADSAlpha, 0.f, 1.f);
}

float UZSFPAnimInstance::PlayAction(UAnimSequence* Anim, float PlayRate, float BlendIn, float BlendOut, const UAnimMontage* NotifySource, const TArray<FZSActionSound>* TimedSounds)
{
	if (!Anim)
	{
		return 0.f;
	}
	// Restarting the same action (e.g. every shot of full auto) keeps the current weight so it doesn't pop.
	if (ActionAnim != Anim)
	{
		ActionWeight = FMath::Min(ActionWeight, 0.5f);
	}
	ActionAnim = Anim;
	ActionTime = 0.f;
	ActionRate = FMath::Max(PlayRate, 0.05f);
	ActionBlendIn = FMath::Max(BlendIn, 0.01f);
	ActionBlendOut = FMath::Max(BlendOut, 0.01f);
	bActionEnding = false;
	ActionNotifySource = NotifySource;
	ActionTimedSounds.Reset();
	if (TimedSounds)
	{
		ActionTimedSounds = *TimedSounds;
	}
	// Anything scheduled at the very start.
	FireSounds(-1.f, 0.f);
	return Anim->GetPlayLength() / ActionRate;
}

void UZSFPAnimInstance::UpdateMagCues()
{
	// Held through the blend-out too: the pack's windows run to the clip's end, by which time the fresh magazine is
	// in the gun on the reserve bone and the old one is gone.
	bCueHideMain = bCueShowReserve = false;
	if (!ActionAnim || !ActionNotifySource)
	{
		return;
	}
	for (const FAnimNotifyEvent& Event : ActionNotifySource->Notifies)
	{
		if (!Event.NotifyStateClass)
		{
			continue;
		}
		const float T = Event.GetTriggerTime();
		if (ActionTime < T || ActionTime > T + Event.GetDuration())
		{
			continue;
		}
		const FString Name = Event.NotifyStateClass->GetClass()->GetName();
		if (Name.Contains(TEXT("HideMainMag"))) { bCueHideMain = true; }
		else if (Name.Contains(TEXT("ShowReserveMag"))) { bCueShowReserve = true; }
	}
}

void UZSFPAnimInstance::StopAction(float BlendOut)
{
	if (ActionAnim)
	{
		bActionEnding = true;
		ActionBlendOut = FMath::Max(BlendOut, 0.01f);
		ActionNotifySource = nullptr;
		ActionTimedSounds.Reset();
	}
}

void UZSFPAnimInstance::FireSounds(float FromTime, float ToTime)
{
	USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	auto Play = [Mesh, this](USoundBase* Sound, float Volume, float Pitch)
	{
		if (!Sound || bMuteClipSounds)
		{
			return;
		}
		if (Mesh)
		{
			UGameplayStatics::SpawnSoundAttached(Sound, Mesh, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true, Volume, Pitch);
		}
		else
		{
			UGameplayStatics::PlaySound2D(this, Sound, Volume, Pitch);
		}
	};

	if (ActionNotifySource)
	{
		for (const FAnimNotifyEvent& Event : ActionNotifySource->Notifies)
		{
			const float T = Event.GetTriggerTime();
			if (T > FromTime && T <= ToTime)
			{
				if (const UAnimNotify_PlaySound* PlaySound = Cast<UAnimNotify_PlaySound>(Event.Notify))
				{
					Play(PlaySound->Sound, PlaySound->VolumeMultiplier, PlaySound->PitchMultiplier);
				}
				else if (Event.Notify && Event.Notify->GetClass()->GetName().Contains(TEXT("DropMagazine")))
				{
					++MagDropCount;   // the pack's "drop the magazine" cue (its blueprint notify; we act on it in C++)
				}
			}
		}
	}

	if (ActionAnim && ActionTimedSounds.Num() > 0)
	{
		const float Length = FMath::Max(ActionAnim->GetPlayLength(), 0.01f);
		for (const FZSActionSound& S : ActionTimedSounds)
		{
			const float T = S.Fraction * Length;
			if (T > FromTime && T <= ToTime)
			{
				Play(S.Sound, 1.f, 1.f);
			}
		}
	}
}

void UZSFPAnimInstance::SetLeftHandIK(bool bWant, const FTransform& GunInBone, const FVector& LeftGrip, FName GunBone)
{
	HandIKTarget = bWant && GunBone != NAME_None && !LeftGrip.IsNearlyZero() ? 1.f : 0.f;
	HandIK.GunInBone = GunInBone;
	HandIK.LeftGrip = LeftGrip;
	HandIK.GunBone = GunBone;
	HandIK.bGrip = false;
}

void UZSFPAnimInstance::SetGripIK(bool bLeft, bool bRight, const FTransform& GunInBone, const FZSBodyHandIK& Grip, FName GunBone)
{
	HandIKTarget = bLeft && GunBone != NAME_None ? 1.f : 0.f;
	GripTarget = bRight && GunBone != NAME_None ? 1.f : 0.f;
	HandIK.GunInBone = GunInBone;
	HandIK.LeftGrip = Grip.Left;
	HandIK.Grip = Grip;
	HandIK.GunBone = GunBone;
	HandIK.bGrip = true;
}

float UZSFPAnimInstance::GetHandLength()
{
	if (HandLength <= 0.f)
	{
		HandLength = 10.f;
		const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
		if (const USkeletalMesh* Asset = Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr)
		{
			const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
			const int32 Hand = Ref.FindBoneIndex(TEXT("hand_r"));
			int32 Bone = Ref.FindBoneIndex(TEXT("middle_01_r"));
			if (Hand != INDEX_NONE && Bone != INDEX_NONE)
			{
				FTransform X = FTransform::Identity;
				for (; Bone != INDEX_NONE && Bone != Hand; Bone = Ref.GetParentIndex(Bone))
				{
					X = X * Ref.GetRefBonePose()[Bone];
				}
				HandLength = FMath::Clamp(float(X.GetLocation().Size()), 6.f, 16.f);
			}
		}
	}
	return HandLength;
}

FAnimInstanceProxy* UZSFPAnimInstance::CreateAnimInstanceProxy()
{
	return new FZSFPAnimProxy(this);
}

void FZSFPAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FZSLayeredAnimProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	if (const UZSFPAnimInstance* FP = Cast<UZSFPAnimInstance>(InAnimInstance))
	{
		IK = FP->GetHandIK();
	}
}

void FZSFPAnimProxy::PostBlend(FPoseContext& Output)
{
	if (IK.bGrip)
	{
		PostBlendGrip(Output);
		return;
	}
	if (IK.Alpha <= 0.001f || IK.GunBone == NAME_None)
	{
		return;
	}
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	const FReferenceSkeleton& Ref = Bones.GetReferenceSkeleton();
	auto Find = [&Bones, &Ref](FName Name)
	{
		const int32 MeshIndex = Ref.FindBoneIndex(Name);
		return MeshIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
	};
	const FCompactPoseBoneIndex Gun = Find(IK.GunBone);
	const FCompactPoseBoneIndex A = Find(TEXT("upperarm_l")), B = Find(TEXT("lowerarm_l")), C = Find(TEXT("hand_l"));
	if (Gun.GetInt() == INDEX_NONE || A.GetInt() == INDEX_NONE || B.GetInt() == INDEX_NONE || C.GetInt() == INDEX_NONE)
	{
		return;
	}
	FCSPose<FCompactPose> CS;
	CS.InitPose(Output.Pose);
	// The gun rides this bone, so its grip is exact for this very pose (no frame of lag against recoil or sway).
	const FTransform GunXf = IK.GunInBone * CS.GetComponentSpaceTransform(Gun);
	FVector Target = GunXf.TransformPosition(IK.LeftGrip);
	FTransform TA = CS.GetComponentSpaceTransform(A);
	FTransform TB = CS.GetComponentSpaceTransform(B);
	FTransform TC = CS.GetComponentSpaceTransform(C);
	{
		// The hand holds the handguard where the clip's hand already is (slid along the barrel, never past the grip
		// point), and never further out than the arm reaches: long guns (marksman rifles) are held further back
		// instead of the arm locking straight with an open hand.
		const FVector Barrel = GunXf.GetUnitAxis(EAxis::X);   // weapon space is X-forward
		const float Along = FMath::Clamp(FVector::DotProduct(TC.GetLocation() - Target, Barrel), -30.f, 4.f);
		Target += Barrel * Along;
	}
	// Out of the arm's reach (a long gun held far out): keep the clip's own hold rather than a straight arm and a
	// hand hanging in the air.
	const float Reach = 0.97f * (FVector::Dist(TA.GetLocation(), TB.GetLocation()) + FVector::Dist(TB.GetLocation(), TC.GetLocation()));
	const float ReachAlpha = FMath::Clamp(1.f - (FVector::Dist(TA.GetLocation(), Target) - Reach) / 8.f, 0.f, 1.f);
	if (ReachAlpha <= 0.001f)
	{
		return;
	}
	const FQuat HandRot = TC.GetRotation();
	const FVector Effector = FMath::Lerp(TC.GetLocation(), Target, FMath::Clamp(IK.Alpha, 0.f, 1.f) * ReachAlpha);
	const FVector Hint = TB.GetLocation() + FVector(0.f, 0.f, -10.f);
	AnimationCore::SolveTwoBoneIK(TA, TB, TC, Hint, Effector, false, 1.0, 1.0);
	TC.SetRotation(HandRot);   // the clip's hand angle already matches a rifle handguard
	TArray<FBoneTransform> Set = { FBoneTransform(A, TA), FBoneTransform(B, TB), FBoneTransform(C, TC) };
	CS.SafeSetCSBoneTransforms(Set);
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(CS, Output.Pose);
}

void FZSFPAnimProxy::PostBlendGrip(FPoseContext& Output)
{
	const float RightW = FMath::Clamp(IK.GripAlpha, 0.f, 1.f), LeftW = FMath::Clamp(IK.Alpha, 0.f, 1.f);
	if ((RightW <= 0.001f && LeftW <= 0.001f && IK.ShoulderBack <= 0.001f) || IK.GunBone == NAME_None)
	{
		return;
	}
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	const FReferenceSkeleton& Ref = Bones.GetReferenceSkeleton();
	auto Find = [&Bones, &Ref](const TCHAR* Name)
	{
		const int32 MeshIndex = Ref.FindBoneIndex(FName(Name));
		return MeshIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
	};
	const FCompactPoseBoneIndex Gun = Find(*IK.GunBone.ToString());
	if (Gun.GetInt() == INDEX_NONE)
	{
		return;
	}
	FCSPose<FCompactPose> CS;
	CS.InitPose(Output.Pose);
	// The gun rides this bone: its holds, from its own frame into the arms' (exact for this very pose).
	const FTransform GunXf = IK.GunInBone * CS.GetComponentSpaceTransform(Gun);
	FZSBodyHandIK G = IK.Grip;
	auto At = [&GunXf](FVector& P) { P = GunXf.TransformPosition(P); };
	auto Dir = [&GunXf](FVector& V) { V = GunXf.TransformVectorNoScale(V); };
	G.Gun = GunXf.GetRotation() * G.Gun;
	At(G.Right); At(G.Left); At(G.TriggerPoint);
	Dir(G.RightFingers); Dir(G.RightPalm); Dir(G.LeftFingers); Dir(G.LeftPalm);
	for (FZSHandWrap* W : { &G.RightWrap, &G.LeftWrap })
	{
		At(W->Point); Dir(W->Axis); Dir(W->Across);
	}
	G.RightAlpha = RightW;
	G.LeftAlpha = LeftW;
	auto Solve = [&CS, &Find](const TCHAR* Upper, const TCHAR* Lower, const TCHAR* Hand, const FVector& Target, float Alpha)
	{
		const FCompactPoseBoneIndex A = Find(Upper), B = Find(Lower), C = Find(Hand);
		if (Alpha <= 0.001f || A.GetInt() == INDEX_NONE || B.GetInt() == INDEX_NONE || C.GetInt() == INDEX_NONE)
		{
			return;
		}
		FTransform TA = CS.GetComponentSpaceTransform(A), TB = CS.GetComponentSpaceTransform(B), TC = CS.GetComponentSpaceTransform(C);
		const FVector Hint = TB.GetLocation() + FVector(0.f, 0.f, -10.f);   // (the clip's elbow, a little lower: never up)
		AnimationCore::SolveTwoBoneIK(TA, TB, TC, Hint, FMath::Lerp(TC.GetLocation(), Target, Alpha), true, 1.0, 1.08);
		TArray<FBoneTransform> Set = { FBoneTransform(A, TA), FBoneTransform(B, TB), FBoneTransform(C, TC) };
		CS.SafeSetCSBoneTransforms(Set);
	};
	Solve(TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), G.Right, RightW);
	if (IK.ShoulderBack > 0.001f)
	{
		// (The clips were made for another camera: as the hand comes back to the gun the upper arm grazed the lens and its
		// sleeve was cut open across the picture. Back and down as far as the hand still reaches.)
		const FCompactPoseBoneIndex A = Find(TEXT("upperarm_l")), B = Find(TEXT("lowerarm_l")), C = Find(TEXT("hand_l"));
		if (A.GetInt() != INDEX_NONE && B.GetInt() != INDEX_NONE && C.GetInt() != INDEX_NONE)
		{
			FTransform TA = CS.GetComponentSpaceTransform(A), TB = CS.GetComponentSpaceTransform(B), TC = CS.GetComponentSpaceTransform(C);
			const FVector Hand = TC.GetLocation();
			const float Reach = 0.985f * float(FVector::Dist(TA.GetLocation(), TB.GetLocation()) + FVector::Dist(TB.GetLocation(), Hand));
			const FVector Away = FVector(0.f, -20.f, -18.f) * IK.ShoulderBack;
			float S = 1.f;
			while (S > 0.f && FVector::Dist(TA.GetLocation() + Away * S, Hand) > Reach) { S -= 0.1f; }
			if (S > 0.f)
			{
				TA.AddToTranslation(Away * S);
				TB.AddToTranslation(Away * S);
				TC.AddToTranslation(Away * S);
				const FQuat Rot = TC.GetRotation();
				AnimationCore::SolveTwoBoneIK(TA, TB, TC, TB.GetLocation() + FVector(0.f, 0.f, -12.f), Hand, false, 1.0, 1.0);
				TC.SetRotation(Rot);
				// (And slimmer up there: what is left of the sleeve's open end stays under the picture's edge.)
				TA.SetScale3D(TA.GetScale3D() * FMath::Lerp(1.f, 0.45f, IK.ShoulderBack));
				TArray<FBoneTransform> Set = { FBoneTransform(A, TA), FBoneTransform(B, TB), FBoneTransform(C, TC) };
				CS.SafeSetCSBoneTransforms(Set);
			}
		}
	}
	// The support hand comes back along the handguard when the arm cannot reach its place (a long gun held out).
	FZSHandWrap LeftWrap = G.LeftWrap;
	{
		const FCompactPoseBoneIndex A = Find(TEXT("upperarm_l")), B = Find(TEXT("lowerarm_l")), C = Find(TEXT("hand_l"));
		if (LeftW > 0.001f && G.LeftSlideMax > 0.1f && LeftWrap.Alpha > 0.5f && A.GetInt() != INDEX_NONE && B.GetInt() != INDEX_NONE && C.GetInt() != INDEX_NONE)
		{
			const FVector Sh = CS.GetComponentSpaceTransform(A).GetLocation(), El = CS.GetComponentSpaceTransform(B).GetLocation();
			const float Reach = 0.99f * float(FVector::Dist(Sh, El) + FVector::Dist(El, CS.GetComponentSpaceTransform(C).GetLocation()));
			FVector Back = -LeftWrap.Axis.GetSafeNormal();
			if (FVector::DotProduct(Back, GunXf.GetUnitAxis(EAxis::X)) > 0.f) { Back = -Back; }
			float S = 0.f;
			while (S < G.LeftSlideMax && FVector::Dist(Sh, G.Left + Back * S) > Reach) { S += 0.5f; }
			G.Left += Back * S;
			LeftWrap.Point += Back * S;
		}
	}
	G.bThumbsForward = false;   // (the first-person clips have their own thumbs)
	const FZSBodyHandIK Given = G;
	const bool bFit = LeftW > 0.5f && LeftWrap.Alpha > 0.5f && G.LeftFit != 0;
	if (bFit) { ZSHandGrip::PlaceLeft(G, LeftWrap, LeftFit); } else { LeftFit = ZSHandGrip::FFit(); }
	Solve(TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), G.Left, LeftW);
	if (bFit)
	{
		if (const FCompactPoseBoneIndex E = Find(TEXT("lowerarm_l")); E.GetInt() != INDEX_NONE) { ZSHandGrip::EaseLeft(Given, LeftWrap, CS.GetComponentSpaceTransform(E).GetLocation(), FMath::Min(ProxyDelta, 0.1f), LeftFit); }
	}
	ZSHandGrip::Apply(CS, G, LeftWrap);
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(CS, Output.Pose);
}

void UZSFPAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	HandIK.Alpha = FMath::FInterpTo(HandIK.Alpha, HandIKTarget, DeltaSeconds, 10.f);
	HandIK.GripAlpha = FMath::FInterpTo(HandIK.GripAlpha, HandIK.bGrip ? GripTarget : 0.f, DeltaSeconds, 14.f);

	HandIK.ShoulderBack = FMath::FInterpTo(HandIK.ShoulderBack, ActionAnim && !ActionAnim->IsValidAdditive() && ActionAnim->GetPlayLength() > 1.f ? 1.f : 0.f, DeltaSeconds, 8.f);

	IdleTime += DeltaSeconds;
	WalkTime += DeltaSeconds * FMath::Clamp(Speed01, 0.6f, 1.3f);
	SprintTime += DeltaSeconds;

	if (ActionAnim)
	{
		const float Previous = ActionTime;
		ActionTime += DeltaSeconds * ActionRate;
		UpdateMagCues();
		if (!bActionEnding)
		{
			FireSounds(Previous, ActionTime);
		}

		const float Remaining = (ActionAnim->GetPlayLength() - ActionTime) / ActionRate;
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
		bCueHideMain = bCueShowReserve = false;
	}
}

void UZSFPAnimInstance::GatherLayers(FZSAnimLayerArray& Out) const
{
	// A full-pose action replaces the base while it plays; an additive one rides on top of it.
	const bool bAdditiveAction = ActionAnim && ActionAnim->IsValidAdditive();
	const float Base = bAdditiveAction ? 1.f : 1.f - ActionWeight;
	const float Move = FMath::Clamp(Speed01, 0.f, 1.f);
	const float Hip = (1.f - ADSAlpha);
	const float NotSprint = 1.f - SprintAlpha;

	AddLayer(Out, Idle, IdleTime, Base * Hip * NotSprint * (1.f - Move), true);
	AddLayer(Out, Walk, WalkTime, Base * Hip * NotSprint * Move, true);
	AddLayer(Out, Sprint, SprintTime, Base * Hip * SprintAlpha, true);
	AddLayer(Out, AimIdle, IdleTime, Base * ADSAlpha * (1.f - Move), true);
	AddLayer(Out, AimWalk, WalkTime, Base * ADSAlpha * Move, true);
	AddLayer(Out, ActionAnim, ActionTime, ActionWeight, false);
}
