#include "Seal/ZSCrowdBake.h"
#include "Animation/AnimCurveTypes.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AttributesRuntime.h"
#include "Animation/Skeleton.h"
#include "Animation/ZSBodyStandard.h"
#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "BoneContainer.h"
#include "BonePose.h"
#include "Engine/SkeletalMesh.h"
#include "Zombieshooter.h"
#if WITH_EDITOR
#include "Animation/AnimData/IAnimationDataController.h"
#endif

bool UZSCrowdBake::BakeClip(USkeletalMesh* Body, UAnimSequence* From, UAnimSequence* Into, int32 Fps, float ArmsOut)
{
#if WITH_EDITOR
	USkeleton* Mine = Body ? Body->GetSkeleton() : nullptr;
	USkeleton* Theirs = From ? From->GetSkeleton() : nullptr;
	if (!Mine || !Theirs || !Into || Fps < 1) { return false; }
	// (As the game does it, in memory only: neither skeleton is saved.)
	if (Theirs != Mine) { Mine->AddCompatibleSkeleton(Theirs); }
	ZSBodyProportions::Keep(Mine);
	const FReferenceSkeleton& Ref = Body->GetRefSkeleton();
	const int32 Bones = Ref.GetRawBoneNum();
	TArray<FBoneIndexType> All;
	for (int32 i = 0; i < Bones; ++i) { All.Add(FBoneIndexType(i)); }
	const FBoneContainer Box(All, UE::Anim::FCurveFilterSettings(), *Body);
	const int32 Frames = FMath::Max(1, FMath::RoundToInt32(From->GetPlayLength() * Fps));
	TArray<TArray<FVector>> Pos, Size;
	TArray<TArray<FQuat>> Rot;
	Pos.SetNum(Bones); Size.SetNum(Bones); Rot.SetNum(Bones);
	for (int32 F = 0; F <= Frames; ++F)
	{
		FMemMark Mark(FMemStack::Get());
		FCompactPose Pose;
		Pose.SetBoneContainer(&Box);
		FBlendedCurve Curve;
		Curve.InitFrom(Box);
		UE::Anim::FStackAttributeContainer Attributes;
		FAnimationPoseData Data(Pose, Curve, Attributes);
		From->GetAnimationPose(Data, FAnimExtractContext(double(From->GetPlayLength()) * F / Frames));
		for (int32 i = 0; i < Bones; ++i)
		{
			const FTransform& T = Pose[Box.MakeCompactPoseIndex(FMeshPoseBoneIndex(i))];
			FQuat Q = T.GetRotation().GetNormalized();
			if (F > 0) { Q.EnforceShortestArcWith(Rot[i].Last()); }
			Pos[i].Add(T.GetTranslation()); Rot[i].Add(Q); Size[i].Add(T.GetScale3D());
		}
	}
	// The live people's feet are set on the ground every frame; a baked clip has to have it in it. What stands lowest (the ball of a foot, a knee,
	// the seat) is measured in every frame, and the hips are lifted or let down by one amount for the whole clip.
	const int32 Hips = Ref.FindBoneIndex(TEXT("pelvis"));
	const TPair<FName, float> Low[] = { { TEXT("ball_l"), ZSBody::RestHeight(Body, TEXT("ball_l")) }, { TEXT("ball_r"), ZSBody::RestHeight(Body, TEXT("ball_r")) }, { TEXT("calf_l"), 9.f }, { TEXT("calf_r"), 9.f }, { TEXT("pelvis"), 16.f } };
	TArray<double> Gap;
	auto World = [&](int32 Bone, int32 F)
	{
		FTransform T = FTransform::Identity;
		for (int32 i = Bone; i != INDEX_NONE; i = Ref.GetParentIndex(i)) { T = T * FTransform(Rot[i][F], Pos[i][F], Size[i][F]); }
		return T;
	};
	for (int32 F = 0; F <= Frames && Hips != INDEX_NONE; ++F)
	{
		double Least = 1.e9;
		for (const TPair<FName, float>& B : Low) { if (const int32 i = Ref.FindBoneIndex(B.Key); i != INDEX_NONE) { Least = FMath::Min(Least, World(i, F).GetTranslation().Z - B.Value); } }
		Gap.Add(Least);
	}
	// A walk filmed on a broad man leaves a slight woman's hands a foot from her sides: both arms are let down, by one angle for the whole clip, until
	// they hang at ArmsOut degrees from upright.
	for (const TCHAR* Side : { TEXT("_l"), TEXT("_r") })
	{
		const int32 Upper = Ref.FindBoneIndex(FName(FString(TEXT("upperarm")) + Side)), Hand = Ref.FindBoneIndex(FName(FString(TEXT("hand")) + Side));
		if (ArmsOut <= 0.f || Upper == INDEX_NONE || Hand == INDEX_NONE || Hips == INDEX_NONE) { continue; }
		double Sum = 0.0, Out = 1.0;
		for (int32 F = 0; F <= Frames; ++F)
		{
			const FVector From0 = World(Upper, F).GetTranslation(), Arm = World(Hand, F).GetTranslation() - From0;
			Out = From0.X >= World(Hips, F).GetTranslation().X ? 1.0 : -1.0;
			Sum += FMath::RadiansToDegrees(FMath::Atan2(Out * Arm.X, -Arm.Z));
		}
		const double Mean = Sum / (Frames + 1), Turn = FMath::Clamp(Mean - ArmsOut, 0.0, 25.0);
		const FQuat Down(FVector::YAxisVector, FMath::DegreesToRadians(Out * Turn));
		for (int32 F = 0; F <= Frames; ++F)
		{
			const FQuat Over = World(Ref.GetParentIndex(Upper), F).GetRotation();
			Rot[Upper][F] = (Over.Inverse() * Down * Over * Rot[Upper][F]).GetNormalized();
			if (F > 0) { Rot[Upper][F].EnforceShortestArcWith(Rot[Upper][F - 1]); }
		}
		UE_LOG(LogZS, Warning, TEXT("Crowd: %s on %s: arm%s hung %.1f degrees out, let down by %.1f."), *From->GetName(), *Body->GetName(), Side, Mean, Turn);
	}
	if (Gap.Num() > 0)
	{
		Gap.Sort();
		const double Lift = -Gap[Gap.Num() / 5];      // (a run is off the ground half the time: not the middle one)
		const int32 Over = Ref.GetParentIndex(Hips);
		for (int32 F = 0; F <= Frames; ++F)
		{
			const FTransform Parent = Over != INDEX_NONE ? World(Over, F) : FTransform::Identity;
			Pos[Hips][F] += Parent.InverseTransformVector(FVector(0.0, 0.0, Lift));
		}
		UE_LOG(LogZS, Warning, TEXT("Crowd: %s on %s: hips moved %.1f cm so that he stands on the ground."), *From->GetName(), *Body->GetName(), Lift);
	}
	// The crowd's code on the graphics card multiplies the hips' place by this body's hip height over the skeleton's own, whatever the clip says it was
	// made on. The clip is this body's already, so it is divided by the same first: without that their feet were 5 to 20 cm in the ground.
	if (Hips != INDEX_NONE && Mine->GetBoneTranslationRetargetingMode(Mine->GetReferenceSkeleton().FindBoneIndex(TEXT("pelvis"))) == EBoneTranslationRetargetingMode::AnimationScaled)
	{
		const double Ours = Ref.GetRawRefBonePose()[Hips].GetTranslation().Size();
		const double Skel = Mine->GetReferenceSkeleton().GetRawRefBonePose()[Mine->GetReferenceSkeleton().FindBoneIndex(TEXT("pelvis"))].GetTranslation().Size();
		if (Ours > 1.0 && Skel > 1.0) { for (FVector& P : Pos[Hips]) { P *= Skel / Ours; } }
	}
	Into->SetSkeleton(Mine);
	IAnimationDataController& C = Into->GetController();
	C.OpenBracket(FText::FromString(TEXT("Crowd")), false);
	C.InitializeModel();
	C.SetFrameRate(FFrameRate(Fps, 1), false);
	C.SetNumberOfFrames(FFrameNumber(Frames), false);
	for (int32 i = 0; i < Bones; ++i)
	{
		const FName Name = Ref.GetBoneName(i);
		C.AddBoneCurve(Name, false);
		C.SetBoneTrackKeys(Name, Pos[i], Rot[i], Size[i], false);
	}
	C.NotifyPopulated();
	C.CloseBracket(false);
	Into->SetRetargetSourceAsset(nullptr);      // (the skeleton's own hip height is what the scaling above answers)
	Into->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}
