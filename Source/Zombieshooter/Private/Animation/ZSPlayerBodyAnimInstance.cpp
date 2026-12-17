#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "BonePose.h"
#include "TwoBoneIK.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Zombieshooter.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarZSBodyGrip(TEXT("zs.BodyGrip"), 1,
	TEXT("Third-person hands on the gun: 1 = palms turned to the grip and fingers wrapped round it, 0 = the clip's own hands."));
static TAutoConsoleVariable<float> CVarZSGripCurlSign(TEXT("zs.GripCurlSign"), 1.f, TEXT("Debug: finger curl direction (1 or -1)."));
static TAutoConsoleVariable<int32> CVarZSGripFlip(TEXT("zs.GripFlip"), 0, TEXT("Debug: flip the computed palm side of the hand frame."));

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
	// Eight directions, clockwise from forward ("45" clips move forward-diagonally, "135" back-diagonally).
	for (const TCHAR* N : { TEXT("InPlace/Rifle_WalkFwdLoop"), TEXT("InPlace/Rifle_StrafeRight45Loop"), TEXT("InPlace/Rifle_StrafeRightLoop"),
		TEXT("InPlace/Rifle_StrafeRight135Loop"), TEXT("InPlace/Rifle_WalkBwdLoop"), TEXT("InPlace/Rifle_StrafeLeft135Loop"),
		TEXT("InPlace/Rifle_StrafeLeftLoop"), TEXT("InPlace/Rifle_StrafeLeft45Loop") })
	{
		Walk.Add(LoadRifle(N));
	}
	for (const TCHAR* N : { TEXT("InPlace/Rifle_RunFwdLoop"), TEXT("InPlace/Rifle_StrafeRun45RightLoop"), TEXT("InPlace/Rifle_StrafeRunRightLoop"),
		TEXT("InPlace/Rifle_StrafeRun135RightLoop"), TEXT("InPlace/Rifle_RunBwdLoop"), TEXT("InPlace/Rifle_StrafeRun135LeftLoop"),
		TEXT("InPlace/Rifle_StrafeRunLeftLoop"), TEXT("InPlace/Rifle_StrafeRun45LeftLoop") })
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
	JumpStart = LoadRifle(TEXT("InPlace/Rifle_Jump_Platformer_Start"));
	TurnLeft = LoadRifle(TEXT("InPlace/Rifle_TurnL_90Loop"));
	TurnRight = LoadRifle(TEXT("InPlace/Rifle_TurnR_90Loop"));
	ShootLoop = LoadRifle(TEXT("InPlace/Rifle_ShootLoop_Additive"));   // a full pose despite the name: layered on the upper body
	AimUp = LoadRifle(TEXT("AimOffsets/Aim_U"));
	AimDown = LoadRifle(TEXT("AimOffsets/Aim_D"));
	CrouchAimUp = LoadRifle(TEXT("AimOffsets/Rifle_Crouch_AimAdditive_CU"));
	CrouchAimDown = LoadRifle(TEXT("AimOffsets/Rifle_Crouch_AimAdditive_CD"));
	// Order matches EAction.
	for (const TCHAR* N : { TEXT("InPlace/Rifle_Reload_2"), TEXT("InPlace/Rifle_Melee_Hard"), TEXT("InPlace/Rifle_Hit_C_1"), TEXT("InPlace/Rifle_Hit_L_1"),
		TEXT("InPlace/Rifle_Hit_R_1"), TEXT("InPlace/EquipRifle"), TEXT("InPlace/Rifle_Vault_1m"), TEXT("InPlace/HolsterRifle"),
		TEXT("InPlace/Rifle_Jump_Platformer_Land"), TEXT("InPlace/Rifle_OpenDoor"), TEXT("InPlace/Rifle_Climb_1m"), TEXT("InPlace/Rifle_Hit_L_2") })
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
	Action.bFullBody = InAction == EAction::Vault || InAction == EAction::Land || InAction == EAction::Climb;
}

float UZSPlayerBodyAnimInstance::GetLeftHandFree() const
{
	return Action.Clip == static_cast<int32>(EAction::Interact) ? Action.Weight : 0.f;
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

	// Direction: squared cos / sin so the four crouch weights always sum to one; the standing set blends the two nearest
	// of eight clips.
	if (Speed > 20.f)
	{
		const float Angle = FMath::Atan2(V.Y, V.X);
		const float C = FMath::Cos(Angle), S = FMath::Sin(Angle);
		const float Target[4] = { C > 0.f ? C * C : 0.f, C < 0.f ? C * C : 0.f, S < 0.f ? S * S : 0.f, S > 0.f ? S * S : 0.f };
		const float Alpha = FMath::Clamp(Dt * 10.f, 0.f, 1.f);
		for (int32 i = 0; i < 4; ++i)
		{
			DirWeights[i] += (Target[i] - DirWeights[i]) * Alpha;
		}
		float Sector = FMath::RadiansToDegrees(Angle) / 45.f;   // 0 forward, +2 right, -2 left, +-4 back
		Sector = FMath::Fmod(Sector + 8.f, 8.f);
		const int32 I0 = FMath::FloorToInt(Sector) % 8;
		const int32 I1 = (I0 + 1) % 8;
		const float T = Sector - FMath::FloorToFloat(Sector);
		for (int32 i = 0; i < 8; ++i)
		{
			const float Want = (i == I0 ? 1.f - T : 0.f) + (i == I1 ? T : 0.f);
			Dir8[i] += (Want - Dir8[i]) * Alpha;
		}
	}

	// Stepping turn in place when the body swings round while standing still.
	const bool bCanTurn = !bAir && CrouchAlpha < 0.5f && Speed < 60.f && FMath::Abs(Input.YawRate) > 35.f;
	TurnAlpha = FMath::FInterpTo(TurnAlpha, bCanTurn ? FMath::Clamp(FMath::Abs(Input.YawRate) / 110.f, 0.f, 1.f) : 0.f, Dt, bCanTurn ? 10.f : 5.f);
	if (FMath::Abs(Input.YawRate) > 35.f)
	{
		TurnSide = Input.YawRate > 0.f ? 1.f : -1.f;
	}
	TurnPhase = FMath::Fmod(TurnPhase + Dt * FMath::Min(FMath::Abs(Input.YawRate) / 90.f, 1.8f), 1000.f);

	// Air: the jump's take-off pose first, then the falling loop; a heavy landing from standing plays the landing.
	if (bAir)
	{
		AirTime += Dt;
	}
	else
	{
		if (bWasAir && AirTime > 0.55f && Speed < 140.f && Action.Clip == INDEX_NONE)
		{
			PlayAction(EAction::Land, 0.5f);
		}
		AirTime = 0.f;
	}
	bWasAir = bAir;
	if (Action.Clip == static_cast<int32>(EAction::Land) && !Action.bEnding && Speed > 160.f)
	{
		Action.bEnding = true;   // moving off: the legs go back to the run
	}
	if (Input.bMantling && Action.Clip != static_cast<int32>(EAction::Climb))
	{
		PlayAction(EAction::Climb, 0.75f);
	}
	else if (!Input.bMantling && Action.Clip == static_cast<int32>(EAction::Climb) && !Action.bEnding)
	{
		Action.bEnding = true;
	}

	// Shoulder recoil while firing.
	FireAlpha = FMath::FInterpTo(FireAlpha, Input.FireAlpha, Dt, Input.FireAlpha > FireAlpha ? 30.f : 8.f);
	FireTime += Dt;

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
			Action.Time = FMath::Min(Action.Time + Dt * Action.Rate, Clip->GetPlayLength());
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
	const float StandStill = Stand * (1.f - MoveAlpha);
	const float Turn = (TurnLeft && TurnRight) ? TurnAlpha : 0.f;
	const float StandIdle = StandStill * (1.f - Turn);
	AddLayer(Out, Idle, IdleTime, StandIdle * (1.f - LoweredAlpha), true);
	AddLayer(Out, IdleLowered, IdleTime, StandIdle * LoweredAlpha, true);
	if (Turn > 0.f)
	{
		const UAnimSequence* TurnClip = TurnSide > 0.f ? TurnRight.Get() : TurnLeft.Get();
		AddLayer(Out, TurnClip, FMath::Frac(TurnPhase) * TurnClip->GetPlayLength(), StandStill * Turn, true);
	}
	const float StandMove = Stand * MoveAlpha * (1.f - SprintAlpha);
	for (int32 i = 0; i < 8; ++i)
	{
		if (Walk.IsValidIndex(i)) { AddLayer(Out, Walk[i], Loop(Walk[i]), StandMove * (1.f - RunAlpha) * Dir8[i], true); }
		if (Run.IsValidIndex(i)) { AddLayer(Out, Run[i], Loop(Run[i]), StandMove * RunAlpha * Dir8[i], true); }
	}
	AddLayer(Out, Sprint, Loop(Sprint), Stand * MoveAlpha * SprintAlpha, true);

	// Crouched (also low cover and slides).
	AddLayer(Out, CrouchIdle, IdleTime, Crouch * (1.f - MoveAlpha), true);
	for (int32 i = 0; i < 4; ++i)
	{
		if (CrouchWalk.IsValidIndex(i)) { AddLayer(Out, CrouchWalk[i], Loop(CrouchWalk[i]), Crouch * MoveAlpha * DirWeights[i], true); }
	}
	// Take-off pose for the first part of a jump, then the falling loop.
	const float TakeOff = JumpStart ? FMath::Clamp(1.f - (AirTime - 0.3f) / 0.25f, 0.f, 1.f) : 0.f;
	if (TakeOff > 0.f)
	{
		AddLayer(Out, JumpStart, FMath::Min(JumpStart->GetPlayLength() * 0.4f + AirTime, JumpStart->GetPlayLength()), Base * AirAlpha * TakeOff, false);
	}
	AddLayer(Out, Falling, IdleTime, Base * AirAlpha * (1.f - TakeOff), true);

	// Firing: the mocap shoot loop on the upper body (the gun's own kick is procedural).
	if (ShootLoop && FireAlpha > 0.01f)
	{
		AddLayer(Out, ShootLoop, FMath::Fmod(FireTime, ShootLoop->GetPlayLength()), Base * FireAlpha * 0.45f * (1.f - SprintAlpha), true, true);
	}

	// Actions.
	if (Action.Clip != INDEX_NONE && ActionClips.IsValidIndex(Action.Clip))
	{
		if (Action.bFullBody)
		{
			AddLayer(Out, ActionClips[Action.Clip], Action.Time, FullAction, false);
		}
		else
		{
			// Reload, Melee, HitFront, HitLeft, HitRight, Equip, Vault, Holster, Land, Interact, Climb, HitHeavy.
			static const float UpperScale[] = { 0.55f, 0.85f, 0.6f, 0.6f, 0.6f, 0.5f, 1.f, 0.5f, 1.f, 0.8f, 1.f, 0.7f };
			static_assert(UE_ARRAY_COUNT(UpperScale) == static_cast<int32>(EAction::Count), "one scale per action");
			AddLayer(Out, ActionClips[Action.Clip], Action.Time, Action.Weight * UpperScale[FMath::Clamp(Action.Clip, 0, UE_ARRAY_COUNT(UpperScale) - 1)], false, true);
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
		IK.Lean = Body->GetLean();
	}
}

void FZSBodyAnimProxy::PostBlend(FPoseContext& Output)
{
	const bool bLean = FMath::Abs(IK.Lean) >= 0.05f;
	if (IK.RightAlpha <= 0.001f && IK.LeftAlpha <= 0.001f && !bLean)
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

	if (bLean)
	{
		// Lean: roll the spine about the body's forward axis, a third at each of three joints, so the head, shoulders
		// and gun go out to the side while the hips and feet stay where they are. (The mesh faces +Y in its own
		// space; a positive turn about +Y carries "up" toward the body's left, hence the minus.)
		const FQuat Step(FVector::YAxisVector, -FMath::DegreesToRadians(IK.Lean / 3.f));
		for (const TCHAR* Name : { TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03") })
		{
			const FCompactPoseBoneIndex B = Find(Name);
			if (B.GetInt() == INDEX_NONE)
			{
				continue;
			}
			FTransform T = CS.GetComponentSpaceTransform(B);
			T.SetRotation(Step * T.GetRotation());
			TArray<FBoneTransform> Set = { FBoneTransform(B, T) };
			CS.SafeSetCSBoneTransforms(Set);
		}
	}

	auto Solve = [&CS, &Find](const TCHAR* Upper, const TCHAR* Lower, const TCHAR* Hand, const FVector& Target, float Alpha)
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
		TArray<FBoneTransform> Set = { FBoneTransform(A, TA), FBoneTransform(B, TB), FBoneTransform(C, TC) };
		CS.SafeSetCSBoneTransforms(Set);
	};
	Solve(TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), IK.Right, IK.RightAlpha);
	Solve(TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), IK.Left, IK.LeftAlpha);

	if (IK.bHasGun && CVarZSBodyGrip.GetValueOnAnyThread() != 0)
	{
		const float CurlSign = CVarZSGripCurlSign.GetValueOnAnyThread() < 0.f ? -1.f : 1.f;
		const bool bFlip = CVarZSGripFlip.GetValueOnAnyThread() != 0;
		// Hand grip: turn the palm onto the gun (the weapon's grip frame), then wrap the fingers round it. The clip's own
		// fingers hold an imaginary rifle at the clip's hand angle, so they are replaced, not added to.
		auto Grip = [&](bool bRight, const FVector& FingersCS, const FVector& PalmCS, const FVector& Curl, float Alpha)
		{
			if (Alpha <= 0.01f)
			{
				return;
			}
			const TCHAR* Side = bRight ? TEXT("r") : TEXT("l");
			auto B = [&](const TCHAR* Base) { return Find(*FString::Printf(TEXT("%s_%s"), Base, Side)); };
			const FCompactPoseBoneIndex Hand = B(TEXT("hand")), Mid = B(TEXT("middle_01")), Idx = B(TEXT("index_01")), Pky = B(TEXT("pinky_01"));
			if (Hand.GetInt() == INDEX_NONE || Mid.GetInt() == INDEX_NONE || Idx.GetInt() == INDEX_NONE || Pky.GetInt() == INDEX_NONE)
			{
				return;
			}
			// A bone's reference-pose transform hung under a given hand transform.
			auto UnderHand = [&](FCompactPoseBoneIndex Bone, const FTransform& HandXf)
			{
				TArray<FCompactPoseBoneIndex, TInlineAllocator<4>> Path;
				for (FCompactPoseBoneIndex I = Bone; I.GetInt() != INDEX_NONE && I != Hand && Path.Num() < 4; I = Bones.GetParentBoneIndex(I))
				{
					Path.Add(I);
				}
				FTransform X = HandXf;
				for (int32 k = Path.Num() - 1; k >= 0; --k)
				{
					X = Bones.GetRefPoseTransform(Path[k]) * X;
				}
				return X;
			};
			// The hand's own frame: X = wrist -> knuckles, Z = the way the palm faces.
			auto FrameOf = [&](const FTransform& HandXf)
			{
				const FVector H = HandXf.GetLocation();
				const FVector F = (UnderHand(Mid, HandXf).GetLocation() - H).GetSafeNormal();
				const FVector Across = (UnderHand(Idx, HandXf).GetLocation() - UnderHand(Pky, HandXf).GetLocation()).GetSafeNormal();
				// Checked on screen: on these survivors (index - pinky) x (wrist -> knuckles) comes out of the palm on both
				// hands (the weapon grip frames use the same rule, so any convention error cancels out for rig-read grips).
				FVector N = bFlip ? FVector::CrossProduct(F, Across) : FVector::CrossProduct(Across, F);
				return FRotationMatrix::MakeFromXZ(F, N).ToQuat();
			};

			FTransform HandXf = CS.GetComponentSpaceTransform(Hand);
			const FVector Fd = FingersCS.GetSafeNormal();
			const FVector Nd = (PalmCS - Fd * FVector::DotProduct(PalmCS, Fd)).GetSafeNormal();
			if (!Fd.IsNearlyZero() && !Nd.IsNearlyZero())
			{
				const FQuat Desired = FRotationMatrix::MakeFromXZ(Fd, Nd).ToQuat();
				const FQuat Gripped = (Desired * FrameOf(HandXf).Inverse() * HandXf.GetRotation()).GetNormalized();
				HandXf.SetRotation(FQuat::Slerp(HandXf.GetRotation(), Gripped, FMath::Clamp(Alpha, 0.f, 1.f)).GetNormalized());
				TArray<FBoneTransform> HandSet = { FBoneTransform(Hand, HandXf) };
				CS.SafeSetCSBoneTransforms(HandSet);
			}
			const FVector PalmN = FrameOf(HandXf).GetAxisZ();

			TArray<FBoneTransform> FingerSet;
			for (const TCHAR* Finger : { TEXT("thumb"), TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") })
			{
				const bool bThumb = Finger[0] == TEXT('t');
				const bool bIndex = Finger[0] == TEXT('i');
				// A positive turn about (finger x palm) bends the finger toward the palm (checked on screen).
				const float C = (bThumb ? Curl.Z : (bIndex ? Curl.Y : Curl.X)) * Alpha * CurlSign;
				FCompactPoseBoneIndex Chain[3];
				int32 Count = 0;
				for (int32 j = 1; j <= 3; ++j)
				{
					const FCompactPoseBoneIndex Bone = B(*FString::Printf(TEXT("%s_0%d"), Finger, j));
					if (Bone.GetInt() == INDEX_NONE)
					{
						break;
					}
					Chain[Count++] = Bone;
				}
				if (Count == 0)
				{
					continue;
				}
				const FCompactPoseBoneIndex Root = Bones.GetParentBoneIndex(Chain[0]);
				FTransform Parent = Root == Hand ? HandXf : UnderHand(Root, HandXf);
				for (int32 j = 0; j < Count; ++j)
				{
					// Straighten toward the reference pose, then curl round the grip.
					const FTransform AnimLocal = CS.GetLocalSpaceTransform(Chain[j]);
					const FTransform& RefLocal = Bones.GetRefPoseTransform(Chain[j]);
					FTransform Local = AnimLocal;
					Local.SetRotation(FQuat::Slerp(AnimLocal.GetRotation(), RefLocal.GetRotation(), FMath::Clamp(Alpha, 0.f, 1.f)).GetNormalized());
					FTransform X = Local * Parent;
					const FVector P = X.GetLocation();
					const FVector Dir = (j + 1 < Count ? (Bones.GetRefPoseTransform(Chain[j + 1]) * X).GetLocation() - P : P - Parent.GetLocation()).GetSafeNormal();
					const FVector Axis = FVector::CrossProduct(Dir, PalmN).GetSafeNormal();
					if (!Axis.IsNearlyZero())
					{
						const float JointCurl = bThumb ? C * (j == 0 ? 0.4f : 1.f) : C * (j == 2 ? 0.8f : 1.f);
						X.SetRotation((FQuat(Axis, FMath::DegreesToRadians(JointCurl)) * X.GetRotation()).GetNormalized());
					}
					FingerSet.Add(FBoneTransform(Chain[j], X));
					Parent = X;
				}
			}
			if (FingerSet.Num() > 0)
			{
				FingerSet.Sort(FCompareBoneTransformIndex());
				CS.SafeSetCSBoneTransforms(FingerSet);
			}
		};
		Grip(true, IK.RightFingers, IK.RightPalm, IK.RightCurl, IK.RightAlpha);
		Grip(false, IK.LeftFingers, IK.LeftPalm, IK.LeftCurl, IK.LeftAlpha);
	}
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(CS, Output.Pose);
}
