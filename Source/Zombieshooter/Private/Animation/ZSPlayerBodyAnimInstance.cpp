#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "BonePose.h"
#include "TwoBoneIK.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Zombieshooter.h"

namespace
{
	const TCHAR* RiflePath = TEXT("/Game/RifleAnimsetPro/Animations/");
	const TCHAR* RifleSkeleton = TEXT("/Game/RifleAnimsetPro/UE4_Mannequin/Mesh/UE4_Mannequin_Skeleton.UE4_Mannequin_Skeleton");

	UAnimSequence* LoadRifle(const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("%s%s.%s"), RiflePath, Name, *FPaths::GetBaseFilename(Name));
		return LoadObject<UAnimSequence>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	// Stride per loop cycle (cm) the clips were authored at: playback is locked to the real ground speed so feet don't slide.
	constexpr float WalkStride = 165.f;
	constexpr float RunStride = 245.f;
	constexpr float SprintStride = 390.f;
	constexpr float CrouchStride = 125.f;
}

void UZSPlayerBodyAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	LoadClips();
}

void UZSPlayerBodyAnimInstance::LoadClips()
{
	if (Idle)
	{
		return;
	}
	// The survivors ship their own copies of the UE4 mannequin skeleton: same bone names, so the rifle set plays on them.
	if (const USkeletalMeshComponent* Mesh = GetSkelMeshComponent(); Mesh && Mesh->GetSkeletalMeshAsset())
	{
		USkeleton* Mine = Mesh->GetSkeletalMeshAsset()->GetSkeleton();
		USkeleton* Rifle = LoadObject<USkeleton>(nullptr, RifleSkeleton, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Mine && Rifle && Mine != Rifle && !Mine->GetCompatibleSkeletons().Contains(TSoftObjectPtr<USkeleton>(Rifle)))
		{
			Mine->AddCompatibleSkeleton(Rifle);
		}
	}
	Idle = LoadRifle(TEXT("InPlace/Rifle_Idle"));
	if (!Idle)
	{
		return;
	}
	IdleLowered = LoadRifle(TEXT("InPlace/Rifle_Idle_GunDown"));
	{
		static bool bLogged = false;
		if (!bLogged)
		{
			bLogged = true;
			const USkeletalMeshComponent* M = GetSkelMeshComponent();
			const IAnimationDataModel* Model = Idle->GetDataModel();
			UE_LOG(LogZS, Log, TEXT("Player body: %s, finger bone %d, idle finger track %d"), M && M->GetSkeletalMeshAsset() ? *M->GetSkeletalMeshAsset()->GetName() : TEXT("?"),
				M ? M->GetBoneIndex(TEXT("index_02_r")) : -2, Model ? (Model->IsValidBoneTrackName(TEXT("index_02_r")) ? 1 : 0) : -1);
		}
	}
	for (const TCHAR* N : { TEXT("InPlace/Rifle_WalkFwdLoop"), TEXT("InPlace/Rifle_WalkBwdLoop"), TEXT("InPlace/Rifle_StrafeLeftLoop"), TEXT("InPlace/Rifle_StrafeRightLoop") })
	{
		Walk.Add(LoadRifle(N));
	}
	for (const TCHAR* N : { TEXT("InPlace/Rifle_RunFwdLoop"), TEXT("InPlace/Rifle_RunBwdLoop"), TEXT("InPlace/Rifle_StrafeRunLeftLoop"), TEXT("InPlace/Rifle_StrafeRunRightLoop") })
	{
		Run.Add(LoadRifle(N));
	}
	Sprint = LoadRifle(TEXT("InPlace/Rifle_SprintLoop"));
	CrouchIdle = LoadRifle(TEXT("InPlace/Rifle_CrouchLoop"));
	for (const TCHAR* N : { TEXT("InPlace/Rifle_Crouch_WalkFwd"), TEXT("InPlace/Rifle_Crouch_WalkBwd"), TEXT("InPlace/Rifle_Crouch_WalkLt"), TEXT("InPlace/Rifle_Crouch_WalkRt") })
	{
		CrouchWalk.Add(LoadRifle(N));
	}
	Falling = LoadRifle(TEXT("InPlace/Rifle_FallingLoop"));
	AimUp = LoadRifle(TEXT("AimOffsets/Aim_U"));
	AimDown = LoadRifle(TEXT("AimOffsets/Aim_D"));
	CrouchAimUp = LoadRifle(TEXT("AimOffsets/Rifle_Crouch_AimAdditive_CU"));
	CrouchAimDown = LoadRifle(TEXT("AimOffsets/Rifle_Crouch_AimAdditive_CD"));
	// Order matches EAction.
	for (const TCHAR* N : { TEXT("InPlace/Rifle_Reload_2"), TEXT("InPlace/Rifle_Melee_Hard"), TEXT("InPlace/Rifle_Hit_C_1"), TEXT("InPlace/Rifle_Hit_L_1"),
		TEXT("InPlace/Rifle_Hit_R_1"), TEXT("InPlace/EquipRifle"), TEXT("InPlace/Rifle_Vault_1m") })
	{
		ActionClips.Add(LoadRifle(N));
	}
}

void UZSPlayerBodyAnimInstance::PlayAction(EAction InAction, float Duration)
{
	const int32 Index = static_cast<int32>(InAction);
	if (!ActionClips.IsValidIndex(Index) || !ActionClips[Index])
	{
		return;
	}
	const UAnimSequence* Clip = ActionClips[Index];
	if (Action.Clip != Index)
	{
		Action.Weight = FMath::Min(Action.Weight, 0.4f);
	}
	Action.Clip = Index;
	Action.Time = 0.f;
	Action.Rate = Duration > 0.f ? Clip->GetPlayLength() / Duration : 1.f;
	Action.bEnding = false;
	Action.bFullBody = InAction == EAction::Vault;
}

bool UZSPlayerBodyAnimInstance::IsPlayingAction(EAction InAction) const
{
	return Action.Clip == static_cast<int32>(InAction) && !Action.bEnding;
}

void UZSPlayerBodyAnimInstance::StopActions()
{
	Action.bEnding = true;
}

void UZSPlayerBodyAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	if (!Idle)
	{
		return;
	}
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);
	IdleTime += Dt;

	const FVector2D V(Input.LocalVelocity.X, Input.LocalVelocity.Y);
	const float Speed = V.Size();
	const bool bAir = Input.bFalling && !Input.bWallRunning;
	AirAlpha = FMath::FInterpTo(AirAlpha, bAir ? 1.f : 0.f, Dt, bAir ? 6.f : 14.f);
	CrouchAlpha = FMath::FInterpTo(CrouchAlpha, (Input.bCrouched || Input.bSliding || Input.bLowCover) ? 1.f : 0.f, Dt, 9.f);
	SprintAlpha = FMath::FInterpTo(SprintAlpha, (Input.bSprinting || Input.bWallRunning) ? 1.f : 0.f, Dt, 8.f);
	LoweredAlpha = FMath::FInterpTo(LoweredAlpha, Input.bHighCover && Input.AimAlpha < 0.5f ? 1.f : 0.f, Dt, 6.f);
	const float MoveTarget = (Input.bSliding ? 0.f : FMath::GetMappedRangeValueClamped(FVector2D(20.f, 90.f), FVector2D(0.f, 1.f), Speed));
	MoveAlpha = FMath::FInterpTo(MoveAlpha, MoveTarget, Dt, 10.f);
	RunAlpha = FMath::FInterpTo(RunAlpha, FMath::GetMappedRangeValueClamped(FVector2D(200.f, 430.f), FVector2D(0.f, 1.f), Speed), Dt, 8.f);

	// Direction: squared cos / sin so the four weights always sum to one.
	if (Speed > 20.f)
	{
		const float Angle = FMath::Atan2(V.Y, V.X);
		const float C = FMath::Cos(Angle), S = FMath::Sin(Angle);
		const float Target[4] = { C > 0.f ? C * C : 0.f, C < 0.f ? C * C : 0.f, S < 0.f ? S * S : 0.f, S > 0.f ? S * S : 0.f };
		for (int32 i = 0; i < 4; ++i)
		{
			DirWeights[i] = FMath::FInterpTo(DirWeights[i], Target[i], Dt, 10.f);
		}
	}

	// One stride phase for every loop, advanced by real ground speed.
	const float Stride = FMath::Lerp(FMath::Lerp(FMath::Lerp(WalkStride, RunStride, RunAlpha), SprintStride, SprintAlpha), CrouchStride, CrouchAlpha);
	StridePhase += Dt * FMath::Max(Speed, 0.f) / FMath::Max(Stride, 10.f);
	StridePhase = FMath::Fmod(StridePhase, 1000.f);

	if (Action.Clip != INDEX_NONE)
	{
		const UAnimSequence* Clip = ActionClips.IsValidIndex(Action.Clip) ? ActionClips[Action.Clip].Get() : nullptr;
		if (!Clip)
		{
			Action = FActionState();
		}
		else
		{
			Action.Time += Dt * Action.Rate;
			const float BlendOut = 0.2f;
			if (!Action.bEnding && (Clip->GetPlayLength() - Action.Time) / FMath::Max(Action.Rate, 0.01f) <= BlendOut)
			{
				Action.bEnding = true;
			}
			Action.Weight = Action.bEnding ? FMath::Max(0.f, Action.Weight - Dt / BlendOut) : FMath::Min(1.f, Action.Weight + Dt / 0.12f);
			if (Action.bEnding && Action.Weight <= 0.f)
			{
				Action = FActionState();
			}
		}
	}
}

void UZSPlayerBodyAnimInstance::GatherLayers(FZSAnimLayerArray& Out) const
{
	if (!Idle)
	{
		return;
	}
	const float FullAction = (Action.Clip != INDEX_NONE && Action.bFullBody) ? Action.Weight : 0.f;
	const float Base = 1.f - FullAction;
	const float Ground = Base * (1.f - AirAlpha);
	const float Stand = Ground * (1.f - CrouchAlpha);
	const float Crouch = Ground * CrouchAlpha;
	auto Loop = [this](const UAnimSequence* A) { return A ? FMath::Frac(StridePhase) * A->GetPlayLength() : 0.f; };

	// Standing.
	const float StandIdle = Stand * (1.f - MoveAlpha);
	AddLayer(Out, Idle, IdleTime, StandIdle * (1.f - LoweredAlpha), true);
	AddLayer(Out, IdleLowered, IdleTime, StandIdle * LoweredAlpha, true);
	const float StandMove = Stand * MoveAlpha * (1.f - SprintAlpha);
	for (int32 i = 0; i < 4; ++i)
	{
		if (Walk.IsValidIndex(i)) { AddLayer(Out, Walk[i], Loop(Walk[i]), StandMove * (1.f - RunAlpha) * DirWeights[i], true); }
		if (Run.IsValidIndex(i)) { AddLayer(Out, Run[i], Loop(Run[i]), StandMove * RunAlpha * DirWeights[i], true); }
	}
	AddLayer(Out, Sprint, Loop(Sprint), Stand * MoveAlpha * SprintAlpha, true);

	// Crouched (also low cover and slides).
	AddLayer(Out, CrouchIdle, IdleTime, Crouch * (1.f - MoveAlpha), true);
	for (int32 i = 0; i < 4; ++i)
	{
		if (CrouchWalk.IsValidIndex(i)) { AddLayer(Out, CrouchWalk[i], Loop(CrouchWalk[i]), Crouch * MoveAlpha * DirWeights[i], true); }
	}
	AddLayer(Out, Falling, IdleTime, Base * AirAlpha, true);

	// Actions.
	if (Action.Clip != INDEX_NONE && ActionClips.IsValidIndex(Action.Clip))
	{
		if (Action.bFullBody)
		{
			AddLayer(Out, ActionClips[Action.Clip], Action.Time, FullAction, false);
		}
		else
		{
			static const float UpperScale[] = { 0.55f, 0.85f, 0.6f, 0.6f, 0.6f, 0.5f, 1.f };
			AddLayer(Out, ActionClips[Action.Clip], Action.Time, Action.Weight * UpperScale[FMath::Clamp(Action.Clip, 0, 6)], false, true);
		}
	}

	// Aim pitch (mesh-space additives), not while sprinting or mid-vault.
	const float Pitch = FMath::Clamp(Input.AimPitch / 90.f, -1.f, 1.f);
	const float AimW = (1.f - SprintAlpha) * Base * (1.f - AirAlpha * 0.5f);
	AddLayer(Out, AimUp, 0.f, AimW * (1.f - CrouchAlpha) * FMath::Max(Pitch, 0.f), false);
	AddLayer(Out, AimDown, 0.f, AimW * (1.f - CrouchAlpha) * FMath::Max(-Pitch, 0.f), false);
	AddLayer(Out, CrouchAimUp, 0.f, AimW * CrouchAlpha * FMath::Max(Pitch, 0.f), false);
	AddLayer(Out, CrouchAimDown, 0.f, AimW * CrouchAlpha * FMath::Max(-Pitch, 0.f), false);
}

FAnimInstanceProxy* UZSPlayerBodyAnimInstance::CreateAnimInstanceProxy()
{
	return new FZSBodyAnimProxy(this);
}

void FZSBodyAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FZSLayeredAnimProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	if (const UZSPlayerBodyAnimInstance* Body = Cast<UZSPlayerBodyAnimInstance>(InAnimInstance))
	{
		IK = Body->GetHandIK();
	}
}

void FZSBodyAnimProxy::PostBlend(FPoseContext& Output)
{
	if (IK.RightAlpha <= 0.001f && IK.LeftAlpha <= 0.001f)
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

	FCSPose<FCompactPose> CS;
	CS.InitPose(Output.Pose);

	// Rotation that takes the animation's (imaginary) rifle onto the real gun: the animated rifle runs from the right
	// hand to the left, upright in the body's frame.
	FQuat GripDelta = FQuat::Identity;
	{
		const FCompactPoseBoneIndex HR = Find(TEXT("hand_r")), HL = Find(TEXT("hand_l"));
		if (IK.bHasGun && HR.GetInt() != INDEX_NONE && HL.GetInt() != INDEX_NONE)
		{
			FVector AnimFwd = CS.GetComponentSpaceTransform(HL).GetLocation() - CS.GetComponentSpaceTransform(HR).GetLocation();
			if (AnimFwd.SizeSquared() < 15.f * 15.f)
			{
				AnimFwd = FVector(0.f, 1.f, 0.f);   // UE4 mannequin faces +Y in component space
			}
			const FQuat AnimFrame = FRotationMatrix::MakeFromXZ(AnimFwd.GetSafeNormal(), FVector::UpVector).ToQuat();
			const FQuat GunFrame = FRotationMatrix::MakeFromXZ(IK.Gun.GetAxisX(), IK.Gun.GetAxisZ()).ToQuat();
			GripDelta = GunFrame * AnimFrame.Inverse();
		}
	}
	auto Solve = [&CS, &Find, &GripDelta](const TCHAR* Upper, const TCHAR* Lower, const TCHAR* Hand, const FVector& Target, float Alpha)
	{
		const FCompactPoseBoneIndex A = Find(Upper), B = Find(Lower), C = Find(Hand);
		if (Alpha <= 0.001f || A.GetInt() == INDEX_NONE || B.GetInt() == INDEX_NONE || C.GetInt() == INDEX_NONE)
		{
			return;
		}
		FTransform TA = CS.GetComponentSpaceTransform(A);
		FTransform TB = CS.GetComponentSpaceTransform(B);
		FTransform TC = CS.GetComponentSpaceTransform(C);
		const FVector Effector = FMath::Lerp(TC.GetLocation(), Target, FMath::Clamp(Alpha, 0.f, 1.f));
		// Elbow keeps the side the animation put it on, nudged down so it never flips up.
		const FVector Hint = TB.GetLocation() + FVector(0.f, 0.f, -12.f);
		AnimationCore::SolveTwoBoneIK(TA, TB, TC, Hint, Effector, false, 1.0, 1.0);
		TC.SetRotation(FQuat::Slerp(TC.GetRotation(), (GripDelta * TC.GetRotation()).GetNormalized(), FMath::Clamp(Alpha, 0.f, 1.f)));
		TArray<FBoneTransform> Set = { FBoneTransform(A, TA), FBoneTransform(B, TB), FBoneTransform(C, TC) };
		CS.SafeSetCSBoneTransforms(Set);
	};
	Solve(TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), IK.Right, IK.RightAlpha);
	Solve(TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), IK.Left, IK.LeftAlpha);
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(CS, Output.Pose);
}
