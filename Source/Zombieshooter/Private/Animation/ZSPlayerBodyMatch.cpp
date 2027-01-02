#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "Animation/ZSMotionMatch.h"
#include "Zombieshooter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

// Round 9 (motion-r9): the soldiers' legs by motion matching, on the shared body. The matcher (ZSMotionMatch.cpp) says
// which clip and when; here it is turned on and off over the old legs, and its feet are held to the ground. Everything
// above - the straight back, the lean, the aim, the hands on the gun, hits, deaths, prone - works on top as it did.

static TAutoConsoleVariable<FString> CVarZSMMPlant(TEXT("zs.Soldier.MMPlant"), TEXT("20 40"),
	TEXT("Motion matching: a foot that is down stays where it came down until the clip lifts it, or it is this far (cm) or this much turned (degrees) from the clip's own place - then it steps there. 0 = the feet as the clip has them."));

float UZSPlayerBodyAnimInstance::GetMatchWeight() const
{
	return MatchState.Weight * (1.f - ProneW) * (1.f - AirAlpha) * (Input.bMatchCrouch ? 1.f : 1.f - CrouchAlpha) * (1.f - GetDeathWeight())
		* (Action.Clip != INDEX_NONE && Action.bFullBody ? 1.f - FMath::Clamp(Action.Weight, 0.f, 1.f) : 1.f);
}

float UZSPlayerBodyAnimInstance::GetMatchShare() const
{
	// (Not while he stands in the rifle set's own aiming stance: it has the chest turned already.)
	const ZSMotionMatch::FClip* C = ZSMotionMatch::GetClip(MatchState.Clip);
	return !C || (Input.bUpright && C->Kind == ZSMotionMatch::EKind::Idle && (C->Stance == ZSMotionMatch::EStance::StandAim || C->Stance == ZSMotionMatch::EStance::CrouchAim)) ? 0.f : MatchState.Weight;
}

FString UZSPlayerBodyAnimInstance::GetMatchText() const
{
	const ZSMotionMatch::FClip* C = ZSMotionMatch::GetClip(MatchState.Clip);
	return FString::Printf(TEXT("%s at %.1f s, weight %.2f, upright %.2f, aim %.2f, idle %.1f s"), C ? *C->Name : TEXT("no clip"), MatchState.Time, MatchState.Weight, UprightW, Input.AimAlpha, IdleTime);
}

void UZSPlayerBodyAnimInstance::UpdateMatch(float Dt, float Speed, bool bAir)
{
	const bool bWant = Input.bMotionMatch && !Input.bPlayerMotion && !bAir && ProneMode == 0 && !Input.bSliding && !Input.bMantling && !DeathClip && !PoseClip
		&& (Input.bMatchCrouch || !Input.bCrouched) && ZSMotionMatch::Prepare();
	if (!bWant)
	{
		// (Out over a fifth of a second, the clip playing on under the blend.)
		MatchState.Weight = FMath::Max(0.f, MatchState.Weight - Dt / 0.2f);
		if (MatchState.Weight <= 0.f)
		{
			MatchState.Clip = INDEX_NONE;
			MatchState.Warp = 0.f;
			MatchState.Stride = 1.f;
			return;
		}
	}
	else if (MatchState.Clip == INDEX_NONE)
	{
		if (USkeletalMeshComponent* Mesh = GetSkelMeshComponent(); Mesh && Mesh->GetSkeletalMeshAsset())
		{
			ZSMotionMatch::AllowOn(Mesh->GetSkeletalMeshAsset()->GetSkeleton());
		}
		MatchState.NextSearch = 0.f;
	}
	ZSMotionMatch::FQuery Q;
	const bool bCrouch = Input.bCrouched && Input.bMatchCrouch;
	// (A little give, so a gun half way up does not flick him between the two sets.)
	const ZSMotionMatch::FClip* Now = ZSMotionMatch::GetClip(MatchState.Clip);
	const bool bWasAim = Now && (Now->Stance == ZSMotionMatch::EStance::StandAim || Now->Stance == ZSMotionMatch::EStance::CrouchAim);
	const bool bAim = Input.AimAlpha > (bWasAim ? 0.35f : 0.55f);
	Q.Stance = bCrouch ? (bAim ? ZSMotionMatch::EStance::CrouchAim : ZSMotionMatch::EStance::CrouchEasy) : (bAim ? ZSMotionMatch::EStance::StandAim : ZSMotionMatch::EStance::StandEasy);
	Q.Vel = FVector2f(static_cast<float>(Input.LocalVelocity.X), static_cast<float>(Input.LocalVelocity.Y));
	for (int32 i = 0; i < ZSMotionMatch::TrajNum; ++i)
	{
		Q.Pos[i] = Input.TrajPos[i];
		Q.Yaw[i] = Input.TrajYaw[i];
	}
	const int32 Last = ZSMotionMatch::TrajNum - 1;
	Q.bStill = Speed < 15.f && Q.Pos[Last].Size() < 8.f && FMath::Abs(Q.Yaw[Last]) < 15.f;
	ZSMotionMatch::Update(MatchState, Q, Dt, Input.YawRate, Input.bMatchNear);
	if (bWant && MatchState.Clip != INDEX_NONE)
	{
		MatchState.Weight = FMath::Min(1.f, MatchState.Weight + Dt / 0.25f);
	}
	LegYaw = MatchState.Warp * GetMatchWeight();
}

void FZSBodyAnimProxy::PlantFeet(FCSPose<FCompactPose>& CS, FVector (&FootAt)[2], FQuat (&FootTurn)[2])
{
	const FBoneContainer& Bones = CS.GetPose().GetBoneContainer();
	const FReferenceSkeleton& Ref = Bones.GetReferenceSkeleton();
	// (Parsed again only when the setting changes: every near man asks each frame, on several threads.)
	static thread_local FString LastText = TEXT("?");
	static thread_local float MaxOff = 20.f, MaxTurn = 40.f;
	if (const FString Text = CVarZSMMPlant.GetValueOnAnyThread(); Text != LastText)
	{
		LastText = Text;
		TArray<FString> P;
		Text.Replace(TEXT(","), TEXT(" ")).ParseIntoArrayWS(P);
		MaxOff = P.Num() > 0 ? FCString::Atof(*P[0]) : 20.f;
		MaxTurn = P.Num() > 1 ? FCString::Atof(*P[1]) : 40.f;
	}
	const FTransform& World = GetComponentTransform();
	const float Dt = FMath::Min(ProxyDelta, 0.1f);
	static const FName FootNames[2] = { TEXT("foot_l"), TEXT("foot_r") }, BallNames[2] = { TEXT("ball_l"), TEXT("ball_r") };
	for (int32 i = 0; i < 2; ++i)
	{
		FPlant& L = Plants[i];
		const int32 FootMesh = Ref.FindBoneIndex(FootNames[i]), BallMesh = Ref.FindBoneIndex(BallNames[i]);
		const FCompactPoseBoneIndex F = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(FootMesh));
		const FCompactPoseBoneIndex B = BallMesh == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(BallMesh));
		if (F.GetInt() == INDEX_NONE)
		{
			continue;
		}
		// Held by the ball of the foot, so the heel still comes up off the ground as he rolls over it.
		const FVector FootWas = CS.GetComponentSpaceTransform(F).GetLocation();
		const FVector Toe = B.GetInt() == INDEX_NONE ? FVector(0.f, 12.f, 0.f) : CS.GetComponentSpaceTransform(B).GetLocation() - FootWas;
		const FVector At = World.TransformPosition(FootAt[i] + Toe);
		const FVector ToeW = World.TransformVectorNoScale(Toe);
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(ToeW.Y), static_cast<float>(ToeW.X)));
		const bool bDown = bPlant && MaxOff > 0.f && (MatchFeet & (1 << i)) != 0 && ProxyDelta < 0.25f;
		if (bDown && !L.bDown && L.Step >= 1.f && L.Off.SizeSquared2D() < FMath::Square(6.f))
		{
			// (Where it is shown now, with what is left of the last hold.)
			L.bDown = true;
			L.At = At + L.Off;
			L.Yaw = Yaw + L.YawOff;
		}
		if (L.bDown)
		{
			FVector Off = L.At - At;
			Off.Z = 0.f;
			const float YawOff = FMath::FindDeltaAngleDegrees(Yaw, L.Yaw);
			// (One foot at a time: while the other is on its way this one holds on a little longer.)
			const float Give = Plants[1 - i].Step < 1.f ? 1.6f : 1.f;
			if (!bDown || Off.SizeSquared() > FMath::Square(MaxOff * Give) || FMath::Abs(YawOff) > MaxTurn * Give)
			{
				L.bDown = false;
				if (bDown && Off.SizeSquared() < FMath::Square(80.f))
				{
					// He has turned or shifted too far over it: it is picked up and put down again under him, not dragged.
					L.Step = 0.f;
					L.StepFrom = L.At;   // (in the world: the pose itself may be on its way elsewhere, as when he drops to a knee)
					L.StepYaw = L.Yaw;
				}
			}
			else
			{
				L.Off = Off;
				L.YawOff = YawOff;
			}
		}
		float StepLift = 0.f;
		if (L.Step < 1.f)
		{
			L.Step = bPlant ? FMath::Min(1.f, L.Step + Dt / 0.26f) : 1.f;
			const float K = 1.f - FMath::SmoothStep(0.1f, 0.9f, L.Step);
			L.Off = (L.StepFrom - At) * K;
			L.Off.Z = 0.f;
			L.YawOff = FMath::FindDeltaAngleDegrees(Yaw, L.StepYaw) * K;
			// (Up at once and down gently: lifted as slowly as it came down it scraped along for its first frames, seen most in turns. 1 Jan.)
			StepLift = FMath::Sin(FMath::Sqrt(L.Step) * UE_PI) * FMath::Clamp(static_cast<float>(FVector::Dist2D(L.StepFrom, At)) * 0.3f + 2.f, 4.f, 7.f);
		}
		else if (!L.bDown)
		{
			// Let go: back to the clip's own place, off the ground a little if that is any way.
			const float K = FMath::Exp(-Dt / 0.07f);
			L.Off *= K;
			L.YawOff *= K;
		}
		// A foot that travels clears the ground: many of the clips bring it through or set it down so low that on these bodies
		// the sole scraped along (31 Dec, seen by the body check). The faster it goes, up to three centimetres of daylight;
		// a runner's at once, as it leaves the ground (1 Jan: a frame or two late, it dragged).
		const FVector Shown = At + L.Off;
		const float Went = Dt > 0.001f && !L.Shown.IsZero() ? static_cast<float>(FVector::Dist2D(Shown, L.Shown)) / Dt : 0.f;
		L.Pace = Went < 1500.f ? FMath::FInterpTo(L.Pace, Went, Dt, Went > L.Pace ? 90.f : 40.f) : 0.f;
		L.Shown = Shown;
		if (L.Rest < 0.f) { L.Rest = 0.f; FTransform X = FTransform::Identity; for (int32 b = BallMesh; b != INDEX_NONE; b = Ref.GetParentIndex(b)) { X = X * Ref.GetRefBonePose()[b]; } L.Rest = static_cast<float>(X.GetLocation().Z); }
		const float Over = static_cast<float>((FootAt[i] + Toe).Z) - L.Rest;
		const float Clear = bPlant && !L.bDown ? FMath::Max(0.f, 3.f + 2.f * FMath::Clamp((L.Pace - 200.f) / 200.f, 0.f, 1.f) - Over) * FMath::Clamp((L.Pace - 25.f) / 50.f, 0.f, 1.f) : 0.f;
		L.Lift = FMath::Max(FMath::FInterpTo(L.Lift, FMath::Min(Clear, 6.f + FMath::Clamp(-Over, 0.f, 8.f)), Dt, Clear > L.Lift ? (L.Pace > 200.f ? 120.f : 45.f) : 18.f), StepLift);
		// (And never into the ground, however the pose is changing.)
		// (A step is lifted from the ground, not from where the pose has the foot: dropping to a knee it has it centimetres under,
		// and all of the lift went into bringing it up to the surface, along which it then scraped. 1 Jan, from a trace.)
		const float Out = FMath::Min(-Over - 0.5f, 14.f);
		const float Up = bPlant ? FMath::Max3(L.Lift, Out, FMath::Max(Out, 0.f) + StepLift) : L.Lift;
		if (L.Off.SizeSquared2D() < 0.01f && FMath::Abs(L.YawOff) < 0.1f && Up < 0.05f)
		{
			continue;
		}
		const FQuat Spin(FVector::ZAxisVector, FMath::DegreesToRadians(L.YawOff));
		FootTurn[i] = Spin;   // (the mesh stands upright: the same turn in its own space)
		FootAt[i] += World.InverseTransformVector(L.Off) + Toe - Spin.RotateVector(Toe) + FVector(0.f, 0.f, Up);
	}
}
