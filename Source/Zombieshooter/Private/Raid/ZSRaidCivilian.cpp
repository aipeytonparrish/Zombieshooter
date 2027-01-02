#include "Raid/ZSRaidCivilian.h"
#include "Core/ZSCost.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "TwoBoneIK.h"
#include "Zombieshooter.h"
#include "Combat/ZSHealthComponent.h"
#include "Combat/ZSBloodSubsystem.h"
#include "Core/ZSCharacterCatalog.h"
#include "Core/ZSGearCatalog.h"
#include "Profile/ZSProfileTypes.h"
#include "Weapons/ZSWeaponTypes.h"
#include "Weapons/ZSWeaponBase.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<float> CVarRaidCivilianHealth(TEXT("zs.Raid.CivilianHealth"), 60.f,
	TEXT("Raid: a civilian's health (a rifle round is 30 to 40 of it)."));

namespace
{
	const TCHAR* const MovePath = TEXT("/Game/MovementAnimsetPro/Animations/InPlace/");

	float Pace()
	{
		static IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Raid.Pace"));
		return FMath::Clamp(Var ? Var->GetFloat() : 1.f, 0.5f, 1.5f);
	}
}

namespace
{
	/** Where a stick lies in a hand: across the roots of the fingers, close in to the palm (further off it, the hoe went into his shirt). The same sum on both threads. */
	FVector InPalm(const FVector& Hand, const FVector& Mid, const FVector& Index, const FVector& Pinky, const FVector& Thumb)
	{
		const FVector Along = (Mid - Hand).GetSafeNormal();
		FVector N = FVector::CrossProduct(Index - Pinky, Along).GetSafeNormal();
		if (FVector::DotProduct(Thumb - (Hand + Mid) * 0.5f, N) < 0.f) { N = -N; }   // (the thumb is always to the palm's side)
		return Hand * 0.15f + Mid * 0.85f + N * 1.0f;
	}

	/** The villagers' poses, with the fingers closed round the hoe's shaft or the elder's stick. */
	struct FZSCivilianAnimProxy : public FZSLayeredAnimProxy
	{
		explicit FZSCivilianAnimProxy(UAnimInstance* Instance) : FZSLayeredAnimProxy(Instance) {}
		int32 Job = 0;
		float Weight = 0.f;
		float Ear = 0.f, Eyes = 0.f;

		/** The right arm bent to the telephone: the hand beside the head, or up before the chest, the palm turned to him. */
		void HoldPhone(FPoseContext& Output) const
		{
			const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
			const FReferenceSkeleton& Ref = Bones.GetReferenceSkeleton();
			FCSPose<FCompactPose> CS;
			CS.InitPose(Output.Pose);
			auto Find = [&](const TCHAR* Name)
			{
				const int32 I = Ref.FindBoneIndex(FName(Name));
				return I == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(I));
			};
			const FCompactPoseBoneIndex A = Find(TEXT("upperarm_r")), B = Find(TEXT("lowerarm_r")), H = Find(TEXT("hand_r")), M = Find(TEXT("middle_01_r")), I1 = Find(TEXT("index_01_r")), P1 = Find(TEXT("pinky_01_r")),
				T2 = Find(TEXT("thumb_02_r")), Hd = Find(TEXT("head")), Nk = Find(TEXT("neck_01")), SL = Find(TEXT("upperarm_l"));
			for (const FCompactPoseBoneIndex X : { A, B, H, M, I1, P1, T2, Hd, Nk, SL }) { if (X.GetInt() == INDEX_NONE) { return; } }
			auto At = [&CS](FCompactPoseBoneIndex X) { return CS.GetComponentSpaceTransform(X).GetLocation(); };
			const FVector Head = At(Hd), Right = FVector::VectorPlaneProject(At(A) - At(SL), FVector::UpVector).GetSafeNormal(), Up = FVector::UpVector, Fwd = FVector::CrossProduct(Right, Up).GetSafeNormal();
			const float W = FMath::Clamp(Ear + Eyes, 0.f, 1.f), K = Ear / FMath::Max(Ear + Eyes, 0.001f);
			// (Where the middle of the palm goes, which way the fingers point, and which way the palm looks.)
			const FVector Palm = FMath::Lerp(Head + Fwd * 27.0 + Right * 4.0 - Up * 24.0, Head + Right * 10.5 + Up * 3.0 + Fwd * 3.5, double(K));
			const FVector Fingers = FMath::Lerp(Up * 0.9 + Fwd * 0.35 - Right * 0.25, Up * 0.9 - Fwd * 0.38, double(K)).GetSafeNormal();
			FVector Faces = FMath::Lerp(-Fwd + Up * 0.35, -Right - Fwd * 0.12, double(K));
			Faces = FVector::VectorPlaneProject(Faces, Fingers).GetSafeNormal();
			FTransform TA = CS.GetComponentSpaceTransform(A), TB = CS.GetComponentSpaceTransform(B), TH = CS.GetComponentSpaceTransform(H);
			const FVector Along = (At(M) - TH.GetLocation()).GetSafeNormal();
			FVector Out = FVector::VectorPlaneProject(FVector::CrossProduct(At(I1) - At(P1), Along), Along).GetSafeNormal();
			if (((At(T2) - (TH.GetLocation() + At(M)) * 0.5) | Out) < 0.0) { Out = -Out; }
			const FQuat Turn = FRotationMatrix::MakeFromXZ(Fingers, Faces).ToQuat() * FRotationMatrix::MakeFromXZ(Along, Out).ToQuat().Inverse();
			const FQuat Want = Turn * TH.GetRotation();
			const double Reach = FVector::Dist(At(M), TH.GetLocation());
			const FVector Goal = FMath::Lerp(TH.GetLocation(), Palm - Fingers * Reach * 0.75, double(W)), Elbow = TA.GetLocation() - Up * 30.0 + Right * 16.0 + Fwd * 12.0;
			AnimationCore::SolveTwoBoneIK(TA, TB, TH, Elbow, Goal, false, 1.0, 1.0);
			TH.SetRotation(FQuat::Slerp(CS.GetComponentSpaceTransform(H).GetRotation(), Want, W));
			TArray<FBoneTransform> New;
			New.Emplace(A, TA); New.Emplace(B, TB); New.Emplace(H, TH);
			New.Sort(FCompareBoneTransformIndex());
			CS.SafeSetCSBoneTransforms(New);
			FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Output.Pose);
		}

		float ArmsDown = 0.f;

		/** Each arm turned down about the line she faces along, until it hangs nine degrees from upright (the crowd's clips have the same: ZSCrowdBake). */
		void LetArmsDown(FPoseContext& Output) const
		{
			const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
			const FReferenceSkeleton& Ref = Bones.GetReferenceSkeleton();
			FCSPose<FCompactPose> CS;
			CS.InitPose(Output.Pose);
			auto Find = [&](const TCHAR* Name)
			{
				const int32 I = Ref.FindBoneIndex(FName(Name));
				return I == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(I));
			};
			const FCompactPoseBoneIndex UL = Find(TEXT("upperarm_l")), UR = Find(TEXT("upperarm_r")), HL = Find(TEXT("hand_l")), HR = Find(TEXT("hand_r"));
			for (const FCompactPoseBoneIndex X : { UL, UR, HL, HR }) { if (X.GetInt() == INDEX_NONE) { return; } }
			const FVector SL = CS.GetComponentSpaceTransform(UL).GetLocation(), SR = CS.GetComponentSpaceTransform(UR).GetLocation();
			const FVector Across = FVector::VectorPlaneProject(SL - SR, FVector::UpVector).GetSafeNormal();
			TArray<FBoneTransform> New;
			auto Turned = [&](FCompactPoseBoneIndex Upper, FCompactPoseBoneIndex Hand, const FVector& Out)
			{
				FTransform T = CS.GetComponentSpaceTransform(Upper);
				const FVector Arm = CS.GetComponentSpaceTransform(Hand).GetLocation() - T.GetLocation();
				const double Angle = FMath::RadiansToDegrees(FMath::Atan2(Arm | Out, -Arm.Z));
				const double Turn = FMath::Clamp(Angle - 9.0, 0.0, 25.0) * ArmsDown;
				T.SetRotation(FQuat(FVector::CrossProduct(Out, -FVector::UpVector).GetSafeNormal(), FMath::DegreesToRadians(Turn)) * T.GetRotation());
				New.Emplace(Upper, T);
			};
			Turned(UL, HL, Across);
			Turned(UR, HR, -Across);
			New.Sort(FCompareBoneTransformIndex());
			CS.SafeSetCSBoneTransforms(New);
			FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Output.Pose);
		}

		virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override
		{
			FZSLayeredAnimProxy::PreUpdate(InAnimInstance, DeltaSeconds);
			const UZSCivilianAnimInstance* Me = CastChecked<UZSCivilianAnimInstance>(InAnimInstance);
			Job = Me->GetJob();
			Weight = FMath::SmoothStep(0.4f, 0.8f, Me->JobWeight());
			ArmsDown = Me->ArmsDownWeight();
			Ear = Me->IsDying() ? 0.f : Me->PhoneAtEar;
			Eyes = Me->IsDying() ? 0.f : Me->PhoneAtEyes;
		}

		virtual void PostBlend(FPoseContext& Output) override
		{
			if (ArmsDown > 0.01f) { LetArmsDown(Output); }
			if (Ear + Eyes > 0.01f) { HoldPhone(Output); return; }
			const bool bHoe = Job == int32(EZSCivJob::Hoe), bStick = Job == int32(EZSCivJob::Elder);
			if (Weight < 0.01f || !(bHoe || bStick)) { return; }
			const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
			const FReferenceSkeleton& Ref = Bones.GetReferenceSkeleton();
			FCSPose<FCompactPose> CS;
			CS.InitPose(Output.Pose);
			bool bOk = true;
			auto At = [&](const TCHAR* Name, const TCHAR* Side)
			{
				const int32 I = Ref.FindBoneIndex(FName(*FString::Printf(TEXT("%s_%s"), Name, Side)));
				const FCompactPoseBoneIndex C = I == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(I));
				if (C.GetInt() == INDEX_NONE) { bOk = false; return FVector::ZeroVector; }
				return CS.GetComponentSpaceTransform(C).GetLocation();
			};
			auto Palm = [&](const TCHAR* Side) { return InPalm(At(TEXT("hand"), Side), At(TEXT("middle_01"), Side), At(TEXT("index_01"), Side), At(TEXT("pinky_01"), Side), At(TEXT("thumb_02"), Side)); };
			const FVector R = Palm(TEXT("r")), L = bHoe ? Palm(TEXT("l")) : FVector::ZeroVector;
			const FVector Axis = bHoe ? (R - L).GetSafeNormal() : FVector::UpVector;
			if (!bOk || Axis.IsNearlyZero()) { return; }
			FZSBodyHandIK IK;
			IK.bHasGun = true;
			IK.RightFingers = IK.RightPalm = IK.LeftFingers = IK.LeftPalm = FVector::ZeroVector;   // (the hands stay turned as filmed)
			IK.RightAlpha = Weight; IK.LeftAlpha = bHoe ? Weight : 0.f;
			IK.bFist = true;
			auto Bar = [&](const FVector& P)
			{
				FZSHandWrap W;
				W.Point = P; W.Axis = Axis;
				W.Across = FVector::CrossProduct(Axis, FMath::Abs(Axis.Z) > 0.9f ? FVector::ForwardVector : FVector::UpVector).GetSafeNormal();
				W.A = W.B = 1.5f; W.Alpha = 1.f;
				return W;
			};
			IK.RightWrap = Bar(R); IK.LeftWrap = Bar(L);
			ZSHandGrip::Apply(CS, IK, IK.LeftWrap);
			FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Output.Pose);
		}
	};
}

FAnimInstanceProxy* UZSCivilianAnimInstance::CreateAnimInstanceProxy()
{
	return new FZSCivilianAnimProxy(this);
}

// ---- The body ---------------------------------------------------------------------------------------------------

UAnimSequence* UZSCivilianAnimInstance::Load(const TCHAR* Path) const
{
	UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	// (Each pack ships its own copy of the mannequin skeleton: same bone names, so its clips play on this body.)
	const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	USkeleton* Mine = Mesh && Mesh->GetSkeletalMeshAsset() ? Mesh->GetSkeletalMeshAsset()->GetSkeleton() : nullptr;
	USkeleton* Theirs = Clip ? Clip->GetSkeleton() : nullptr;
	if (Mine && Theirs && Mine != Theirs && !Mine->GetCompatibleSkeletons().Contains(TSoftObjectPtr<USkeleton>(Theirs)))
	{
		Mine->AddCompatibleSkeleton(Theirs);
	}
	return Clip;
}

void UZSCivilianAnimInstance::LoadClips()
{
	if (Walk || bClipsTried)
	{
		return;
	}
	bClipsTried = true;
	auto Move = [this](const TCHAR* Name) { return Load(*FString::Printf(TEXT("%s%s.%s"), MovePath, Name, Name)); };
	for (const TCHAR* N : { TEXT("Idle"), TEXT("Idle2"), TEXT("Idle3"), TEXT("Idle5") })
	{
		if (UAnimSequence* A = Move(N))
		{
			Idles.Add(A);
		}
	}
	Walk = Move(TEXT("WalkFwdLoop"));
	Run = Move(TEXT("RunFwdLoop"));
	Cower = Move(TEXT("Crouch_Idle"));
	if (AZSRaidTerrain::IsSealTheatre())
	{
		// (Filmed for the SEAL raid: crouched, both hands over the head, shaking.)
		if (UAnimSequence* A = Load(TEXT("/Game/ZS_Imported/Animations/Seal/A_ZS_Seal_CivCower.A_ZS_Seal_CivCower"))) { Cower = A; }
		// (Every other one stands with his hands up instead.)
		if (FMath::RandBool())
		{
			if (UAnimSequence* A = Load(TEXT("/Game/ZS_Imported/Animations/Seal/A_ZS_Seal_CivHandsUp.A_ZS_Seal_CivHandsUp"))) { Cower = A; bHandsUp = true; }
		}
		// (Running from the shooting, bent low with his arms over his head: most of them, not all.)
		if (FMath::FRand() < 0.7f)
		{
			if (UAnimSequence* A = Load(TEXT("/Game/ZS_Imported/Animations/Seal/A_ZS_Seal_CivFlee.A_ZS_Seal_CivFlee"))) { Run = A; RunPace = 261.f; }
		}
	}
	IdleT = FMath::FRandRange(0.f, 4.f);
}

void UZSCivilianAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	if (const USkeletalMeshComponent* Mesh = GetSkelMeshComponent(); Mesh && Mesh->GetSkeletalMeshAsset())
	{
		ZSBodyProportions::Keep(Mesh->GetSkeletalMeshAsset()->GetSkeleton());
	}
	LoadClips();
}

float UZSCivilianAnimInstance::PlayDeath(bool bForward)
{
	// (Measured from the pelvis at each clip's end: Death_1 ends face down and Death_2 on his back - they were the other
	// way round here, so a civilian shot from the front fell toward the shooter.)
	static const TCHAR* Back[] = {
		TEXT("/Game/MovementAnimsetPro/Animations/InPlace/Death_2.Death_2"),
		TEXT("/Game/Mocap_Zombie/Animation/UE4/InPlace/HitReactions/AS_UE4_IP_DieFallBack_01.AS_UE4_IP_DieFallBack_01"),
		TEXT("/Game/Mocap_Zombie/Animation/UE4/InPlace/HitReactions/AS_UE4_IP_DieFallBack_02.AS_UE4_IP_DieFallBack_02") };
	static const TCHAR* Front[] = {
		TEXT("/Game/MovementAnimsetPro/Animations/InPlace/Death_1.Death_1"),
		TEXT("/Game/Mocap_Zombie/Animation/UE4/InPlace/HitReactions/AS_UE4_IP_DieFallForward_01.AS_UE4_IP_DieFallForward_01") };
	const int32 N = bForward ? UE_ARRAY_COUNT(Front) : UE_ARRAY_COUNT(Back);
	const int32 First = FMath::RandRange(0, N - 1);
	for (int32 k = 0; k < N; ++k)
	{
		UAnimSequence* Clip = Load(bForward ? Front[(First + k) % N] : Back[(First + k) % N]);
		if (Clip && Clip->GetPlayLength() > 0.f)
		{
			Death = Clip;
			DeathT = 0.f;
			return Clip->GetPlayLength();
		}
	}
	return 0.f;
}

void UZSCivilianAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	LoadClips();
	if (Death)
	{
		DeathT = FMath::Min(DeathT + DeltaSeconds, Death->GetPlayLength() - 0.01f);
		DeathW = FMath::FInterpTo(DeathW, 1.f, DeltaSeconds, 12.f);
		return;
	}
	// Walking at a stroll, running when there is shooting: the clips' own pace, stretched a little to the speed.
	const float WantRun = FMath::SmoothStep(210.f, 320.f, Speed);
	const float WantWalk = FMath::SmoothStep(8.f, 70.f, Speed) * (1.f - WantRun);
	const float WantCower = bCower && Speed < 60.f ? 1.f : 0.f;
	const float WantIdle = FMath::Max(0.f, 1.f - WantRun - WantWalk) * (1.f - WantCower);
	const float Rate = 6.f;
	IdleW = FMath::FInterpTo(IdleW, WantIdle, DeltaSeconds, Rate);
	WalkW = FMath::FInterpTo(WalkW, WantWalk, DeltaSeconds, Rate);
	RunW = FMath::FInterpTo(RunW, WantRun, DeltaSeconds, Rate);
	CowerW = FMath::FInterpTo(CowerW, WantCower, DeltaSeconds, 4.f);
	IdleT += DeltaSeconds;
	if (bHandsUp && Cower)
	{
		// (Up once, then held: the middle of the clip there and back, so the hands never drop at a loop's seam.)
		const float Len = Cower->GetPlayLength(), From = Len * 0.45f, To = Len * 0.8f;
		CowerT = WantCower > 0.f ? CowerT + DeltaSeconds * CowerDir : 0.f;
		if (CowerT > To) { CowerDir = -1.f; }
		else if (CowerT < From) { CowerDir = 1.f; }
	}
	else
	{
		CowerT += DeltaSeconds;
	}
	WalkT += DeltaSeconds * FMath::Clamp(Speed / 174.f, 0.5f, 1.4f);      // (Tools/Body/clip_pace.py measured both)
	RunT += DeltaSeconds * FMath::Clamp(Speed / RunPace, 0.75f, RunPace < 300.f ? 1.6f : 1.25f);
}

void UZSCivilianAnimInstance::GatherLayers(FZSAnimLayerArray& Out) const
{
	if (Death)
	{
		// (The last living pose under the fall's first moment, so he does not snap into it.)
		if (DeathW < 0.999f && Idles.Num() > 0)
		{
			AddLayer(Out, Idles[0], IdleT, 1.f - DeathW, true);
		}
		AddLayer(Out, Death, DeathT, FMath::Max(DeathW, 0.001f), false);
		return;
	}
	if (JobSeq)
	{
		const float At = UprightLong > 0.f ? UprightFrom + UprightLong * (0.5f - 0.5f * FMath::Cos(IdleT * UE_PI / UprightLong)) : IdleT;
		AddLayer(Out, JobSeq, At, IdleW, true);
	}
	else if (Idles.Num() > 0)
	{
		AddLayer(Out, Idles[((IdleVariant % Idles.Num()) + Idles.Num()) % Idles.Num()], IdleT, IdleW, true);
	}
	AddLayer(Out, Walk, WalkT, WalkW, true);
	AddLayer(Out, Run, RunT, RunW, true);
	AddLayer(Out, Cower, CowerT, CowerW, true);
}

// ---- The man ----------------------------------------------------------------------------------------------------

FLinearColor AZSRaidCivilian::ShadeOf(int32 i)
{
	// (As made; a cooler, darker cloth; a sandier one.)
	static const FLinearColor Shade[Shades] = { FLinearColor(1.f, 1.f, 1.f), FLinearColor(0.66f, 0.72f, 0.84f), FLinearColor(1.02f, 0.82f, 0.62f) };
	return Shade[FMath::Abs(i) % Shades];
}

void AZSRaidCivilian::Tint(USkinnedMeshComponent* On, const FLinearColor& Shade)
{
	for (int32 i = 0; On && i < On->GetNumMaterials(); ++i)
	{
		UMaterialInterface* Was = On->GetMaterial(i);
		FLinearColor Had = FLinearColor::White;
		if (!Was || !Was->GetVectorParameterValue(FMaterialParameterInfo(TEXT("Tint")), Had)) { continue; }
		if (UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Was, On)) { M->SetVectorParameterValue(TEXT("Tint"), Had * Shade); On->SetMaterial(i, M); }
	}
}

AZSRaidCivilian::AZSRaidCivilian()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;

	// Bullets meet the body, not the capsule (the fighters' recipe).
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->InitCapsuleSize(34.f, 90.f);
	Capsule->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

	USkeletalMeshComponent* Body = GetMesh();
	Body->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -90.f), FRotator(0.f, -90.f, 0.f));
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetCollisionObjectType(ECC_PhysicsBody);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Block);
	Body->SetGenerateOverlapEvents(false);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;

	Health = CreateDefaultSubobject<UZSHealthComponent>(TEXT("Health"));

	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	bUseControllerRotationYaw = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 300.f, 0.f);
	Move->MaxWalkSpeed = 120.f;
	Move->MaxAcceleration = 900.f;
	Move->BrakingDecelerationWalking = 1200.f;
	Move->bUseRVOAvoidance = true;
	Move->AvoidanceConsiderationRadius = 200.f;
	Move->AvoidanceWeight = 0.6f;
}

void AZSRaidCivilian::BeginPlay()
{
	Health->MaxHealth = FMath::Max(1.f, CVarRaidCivilianHealth.GetValueOnGameThread());
	Super::BeginPlay();
	Raid = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>();
	Dress();
	Health->OnDamaged.AddDynamic(this, &AZSRaidCivilian::HandleDamaged);
	Health->OnDeath.AddDynamic(this, &AZSRaidCivilian::HandleDeath);
	if (Home.IsNearlyZero())
	{
		Home = GetActorLocation();
	}
	WantYaw = HomeYaw;
	NextStroll = FMath::FRandRange(3.f, 12.f);
	StateTime = GetWorld()->GetTimeSeconds();
	if (BodyAnim)
	{
		BodyAnim->IdleVariant = FMath::RandRange(0, 3);
		if (Job != EZSCivJob::None && !BodyAnim->SetJob(static_cast<int32>(Job))) { Job = EZSCivJob::None; }
	}
}

void UZSCivilianAnimInstance::SitUpright()
{
	// (The sitting clip bends right down to look at his boots: at the wheel of a car he drove with his head under the dash. 1 Jan 2027.)
	const USkeleton* Skel = JobSeq ? JobSeq->GetSkeleton() : nullptr;
	if (!Skel) { return; }
	const FReferenceSkeleton& Ref = Skel->GetReferenceSkeleton();
	const int32 Head = Ref.FindBoneIndex(TEXT("head"));
	const float Long = JobSeq->GetPlayLength(), Step = 0.1f, Want = FMath::Min(2.f, Long * 0.5f);
	if (Head == INDEX_NONE || Long < 1.f) { return; }
	TArray<double> High;
	for (float T = 0.f; T < Long; T += Step)
	{
		FTransform Whole;
		for (int32 b = Head; b != INDEX_NONE; b = Ref.GetParentIndex(b))
		{
			FTransform L;
			JobSeq->GetBoneTransform(L, FSkeletonPoseBoneIndex(b), FAnimExtractContext(static_cast<double>(T)), false);
			Whole = Whole * L;
		}
		High.Add(Whole.GetLocation().Z);
	}
	const int32 Few = FMath::FloorToInt32(Want / Step);
	double Best = -1e9;
	for (int32 i = 0; i + Few < High.Num(); ++i)
	{
		double Low = High[i];
		for (int32 k = 1; k <= Few; ++k) { Low = FMath::Min(Low, High[i + k]); }
		if (Low > Best) { Best = Low; UprightFrom = i * Step; UprightLong = Few * Step; }
	}
	UE_LOG(LogZS, Log, TEXT("A driver sits as he does from %.1f s to %.1f s of %.1f (his head never under %.0f cm; the clip goes down to %.0f)."), UprightFrom, UprightFrom + UprightLong, Long, Best, High.Num() ? FMath::Min(High) : 0.0);
}

bool UZSCivilianAnimInstance::SetJob(int32 Job)
{
	UprightLong = 0.f;
	static const TCHAR* Clips[] = { nullptr, TEXT("CivTea"), TEXT("CivTalk"), TEXT("CivHoe"), TEXT("CivStall"), TEXT("CivKnead"), TEXT("CivElder"), TEXT("HeloSit") };
	JobSeq = Job > 0 && Job < UE_ARRAY_COUNT(Clips) ? Load(*FString::Printf(TEXT("/Game/ZS_Imported/Animations/Seal/A_ZS_Seal_%s.A_ZS_Seal_%s"), Clips[Job], Clips[Job])) : nullptr;
	JobId = JobSeq ? Job : 0;
	return JobSeq != nullptr;
}

void AZSRaidCivilian::TickTool()
{
	USkeletalMeshComponent* Body = GetMesh();
	if (Job == EZSCivJob::None || Job == EZSCivJob::Talk || Job == EZSCivJob::Stall || !BodyAnim || !Body) { return; }
	const bool bShow = BodyAnim->JobWeight() > 0.6f;
	if (Tool.Num() == 0)
	{
		if (!bShow) { return; }
		auto Shape = [this](const TCHAR* Which, const FVector& Size, const FLinearColor& Colour)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Which, Which)));
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); C->SetUsingAbsoluteScale(true);
			C->SetupAttachment(GetMesh());
			C->RegisterComponent();
			C->SetWorldScale3D(Size);
			if (UMaterialInstanceDynamic* M = C->CreateDynamicMaterialInstance(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"))))
			{
				M->SetVectorParameterValue(TEXT("Color"), Colour);
			}
			Tool.Add(C);
		};
		if (Job == EZSCivJob::Tea)
		{
			Shape(TEXT("Cylinder"), FVector(0.052f, 0.052f, 0.075f), FLinearColor(0.16f, 0.045f, 0.012f));   // (tea, up to the rim)
			Shape(TEXT("Cylinder"), FVector(0.056f, 0.056f, 0.012f), FLinearColor(0.55f, 0.5f, 0.42f));
		}
		else if (Job == EZSCivJob::Knead)
		{
			Shape(TEXT("Cylinder"), FVector(0.46f, 0.46f, 0.035f), FLinearColor(0.23f, 0.13f, 0.06f));   // (the board)
			Shape(TEXT("Sphere"), FVector(0.24f, 0.2f, 0.09f), FLinearColor(0.62f, 0.5f, 0.34f));        // (the dough on it)
		}
		else if (Job == EZSCivJob::Elder)
		{
			Shape(TEXT("Cylinder"), FVector(0.028f, 0.028f, 1.f), FLinearColor(0.12f, 0.065f, 0.03f));
			Shape(TEXT("Sphere"), FVector(0.05f, 0.05f, 0.045f), FLinearColor(0.1f, 0.05f, 0.025f));
		}
		else
		{
			Shape(TEXT("Cylinder"), FVector(0.034f, 0.034f, 1.45f), FLinearColor(0.2f, 0.12f, 0.06f));
			Shape(TEXT("Cube"), FVector(0.012f, 0.15f, 0.17f), FLinearColor(0.09f, 0.085f, 0.08f));
		}
	}
	for (UStaticMeshComponent* C : Tool) { C->SetVisibility(bShow); }
	if (!bShow) { return; }
	auto Palm = [Body, this](const TCHAR* Side)
	{
		auto At = [Body, Side](const TCHAR* Name) { return Body->GetBoneLocation(FName(*FString::Printf(TEXT("%s_%s"), Name, Side))); };
		if (Job == EZSCivJob::Hoe || Job == EZSCivJob::Elder) { return InPalm(At(TEXT("hand")), At(TEXT("middle_01")), At(TEXT("index_01")), At(TEXT("pinky_01")), At(TEXT("thumb_02"))); }
		const FVector H = Body->GetBoneLocation(FName(*FString::Printf(TEXT("hand_%s"), Side))), K = Body->GetBoneLocation(FName(*FString::Printf(TEXT("middle_01_%s"), Side)));
		const FVector T = Body->GetBoneLocation(FName(*FString::Printf(TEXT("thumb_02_%s"), Side)));
		return K * 0.55f + T * 0.35f + H * 0.1f;
	};
	if (Job == EZSCivJob::Tea)
	{
		// (Held between the thumb and the fingers, upright unless he drinks: tipped with the forearm.)
		const FVector At = Palm(TEXT("r")), Mouth = Body->GetBoneLocation(TEXT("head")) + FVector(0.f, 0.f, 4.f);
		const float Near = 1.f - FMath::SmoothStep(16.f, 34.f, float(FVector::Dist(At, Mouth)));
		const FVector Up = (FVector::UpVector + (Mouth - At).GetSafeNormal2D() * 0.55f * Near).GetSafeNormal();
		const FQuat Q = FQuat::FindBetweenNormals(FVector::UpVector, Up);
		Tool[0]->SetWorldLocationAndRotation(At + Up * 1.5f, Q);
		Tool[1]->SetWorldLocationAndRotation(At - Up * 2.2f, Q);
		return;
	}
	const float Floor = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (Job == EZSCivJob::Knead)
	{
		// (The board lies still in front of her knees; the dough goes with her hands, pushed out and drawn back.)
		const FVector Hands = (Palm(TEXT("l")) + Palm(TEXT("r"))) * 0.5f;
		const FVector Out = Hands + GetActorForwardVector() * 9.f;
		if (ToolAt.IsZero()) { ToolAt = FVector(Out.X, Out.Y, Floor); }
		ToolAt = FMath::VInterpTo(ToolAt, FVector(Out.X, Out.Y, Floor), GetWorld()->GetDeltaSeconds(), 0.4f);
		const float High = FMath::Clamp(Hands.Z - Floor - 7.f, 4.f, 26.f);   // (a low block, its top under her hands)
		Tool[0]->SetWorldLocationAndRotation(FVector(ToolAt.X, ToolAt.Y, Floor + High * 0.5f), FQuat::Identity);
		Tool[0]->SetWorldScale3D(FVector(0.38f, 0.38f, High * 0.01f));
		Tool[1]->SetWorldLocationAndRotation(FVector(Hands.X * 0.7f + ToolAt.X * 0.3f, Hands.Y * 0.7f + ToolAt.Y * 0.3f, Floor + High + 2.5f), GetActorQuat());
		return;
	}
	if (Job == EZSCivJob::Elder)
	{
		// (Its foot stays where he planted it; the top is under his right hand, which never leaves it.)
		const FVector Top = Palm(TEXT("r"));
		if (ToolAt.IsZero() || FVector::Dist2D(ToolAt, Top) > 32.f) { const FVector P = Top + GetActorForwardVector() * 7.f; ToolAt = FVector(P.X, P.Y, Floor); }
		const FVector Along = Top + FVector(0.f, 0.f, 2.f) - ToolAt;
		Tool[0]->SetWorldLocationAndRotation(ToolAt + Along * 0.5f, FQuat::FindBetweenNormals(FVector::UpVector, Along.GetSafeNormal()));
		Tool[0]->SetWorldScale3D(FVector(0.028f, 0.028f, Along.Size() * 0.01f));
		Tool[1]->SetWorldLocation(ToolAt + Along);
		return;
	}
	// The hoe: along the line through both fists, the blade at the end nearer the ground.
	const FVector A = Palm(TEXT("l")), B = Palm(TEXT("r"));
	const FVector Low = A.Z < B.Z ? A : B, High = A.Z < B.Z ? B : A;
	const FVector Down = (Low - High).GetSafeNormal();
	if (Down.IsNearlyZero()) { return; }
	const FQuat Q = FQuat::FindBetweenNormals(FVector::UpVector, -Down);
	const FVector Foot = High + Down * 130.f;
	const FVector Side = FVector::CrossProduct(Down, FVector::UpVector).GetSafeNormal();
	Tool[0]->SetWorldLocationAndRotation(Foot - Down * 72.5f, Q);
	const FVector Blade = (FVector::DownVector - Down * 0.35f * FVector::DotProduct(Down, FVector::DownVector)).GetSafeNormal();
	Tool[1]->SetWorldLocationAndRotation(Foot + Blade * 7.f, FRotationMatrix::MakeFromZY(-Blade, Side).ToQuat());
}

void AZSRaidCivilian::Dress()
{
	USkeletalMeshComponent* Body = GetMesh();
	USkeletalMesh* Plain = AZSRaidTerrain::IsSealTheatre() ? nullptr : ZSCharacterCatalog::LoadBody(ZSCharacterCatalog::ModularBody);
	if (!Plain && !AZSRaidTerrain::IsSealTheatre())
	{
		return;
	}
	if (AZSRaidTerrain::IsSealTheatre())
	{
		// (The Afghan village's own people, made for it: nothing to put on them.)
		static const int32 People[] = { ZSCharacterCatalog::VillagerBody, ZSCharacterCatalog::VillagerBody + 1, ZSCharacterCatalog::VillagerMoreBody, ZSCharacterCatalog::VillagerMoreBody + 1, ZSCharacterCatalog::VillagerMoreBody + 2 };
		// (100 on: the hospital's - a doctor, a nurse, a man and a woman who are ill; 200 on: that city's own people.)
		USkeletalMesh* Villager = ZSCharacterCatalog::LoadBody(Look >= 200 ? ZSCharacterCatalog::GulfBody + (Look - 200) % ZSCharacterCatalog::GulfBodies : Look >= 100 ? ZSCharacterCatalog::HospDoctor + FMath::Min(Look - 100, 3) : People[FMath::Abs(Look) % UE_ARRAY_COUNT(People)]);
		if (!Villager) { Villager = ZSCharacterCatalog::LoadBody(ZSCharacterCatalog::VillagerBody + (Look & 1)); }
		if (Villager)
		{
			Body->SetSkeletalMeshAsset(Villager);
			Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
			Body->SetAnimInstanceClass(UZSCivilianAnimInstance::StaticClass());
			BodyAnim = Cast<UZSCivilianAnimInstance>(Body->GetAnimInstance());
			if (BodyAnim) { BodyAnim->bArmsDown = IsWoman(); }
			if (Cloth != FLinearColor::White) { Tint(Body, Cloth); }
			return;
		}
	}
	Body->SetSkeletalMeshAsset(Plain);
	// Plain clothes, no pouches, no rifle, no radio: rust and drab work clothes, head cloths.
	FZSCharacterLook L;
	L.Body = ZSCharacterCatalog::ModularBody;
	switch (((Look % 4) + 4) % 4)
	{
	case 0:  L.Top = TEXT("TOP_HOODIE_2"); L.Legs = TEXT("LEGS_PANTS_2"); L.Face = TEXT("FACE_SHEMAGH"); break;
	case 1:  L.Top = TEXT("TOP_HOODIE_2"); L.Legs = TEXT("LEGS_PANTS_3"); L.Head = TEXT("HEAD_HOOD_OLIVE"); break;
	case 2:  L.Legs = TEXT("LEGS_PANTS_2"); L.Face = TEXT("FACE_WRAP_SAND"); break;
	default: L.Top = TEXT("TOP_HOODIE_2"); L.Legs = TEXT("LEGS_PANTS_2"); break;
	}
	ZSGearCatalog::ApplyOutfit(Body, L);
	auto BoltOn = [](FName Id) { const ZSGearCatalog::FGear* G = ZSGearCatalog::Find(Id); return G && !G->bModularOnly ? Id : NAME_None; };
	ZSGearCatalog::ApplyToBody(this, Body, BoltOn(L.Face), BoltOn(L.Head), Clothes);
	Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	Body->SetAnimInstanceClass(UZSCivilianAnimInstance::StaticClass());
	BodyAnim = Cast<UZSCivilianAnimInstance>(Body->GetAnimInstance());
	if (BodyAnim) { BodyAnim->bArmsDown = IsWoman(); }
	for (UStaticMeshComponent* C : Clothes)
	{
		if (C)
		{
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
}

bool AZSRaidCivilian::IsWoman() const
{
	const USkeletalMesh* M = GetMesh() ? GetMesh()->GetSkeletalMeshAsset() : nullptr;
	const FString N = M ? M->GetName() : FString();
	return N.Contains(TEXT("Woman")) || N.Contains(TEXT("Nurse")) || N.Contains(TEXT("PatientF"));
}

FVector AZSRaidCivilian::GetChestLocation() const
{
	const bool bLow = State == EZSCivState::Cower && !(BodyAnim && BodyAnim->HandsUp());
	return GetActorLocation() + FVector(0.f, 0.f, bLow ? -10.f : 40.f);
}

void AZSRaidCivilian::SetState(EZSCivState NewState)
{
	if (State == NewState || State == EZSCivState::Dead)
	{
		return;
	}
	State = NewState;
	StateTime = GetWorld()->GetTimeSeconds();
	if (BodyAnim)
	{
		BodyAnim->bCower = NewState == EZSCivState::Cower;
	}
}

bool AZSRaidCivilian::MoveTo(const FVector& Where, float Speed)
{
	AAIController* AI = Cast<AAIController>(GetController());
	if (!AI)
	{
		return false;
	}
	GetCharacterMovement()->MaxWalkSpeed = Speed;
	const EPathFollowingRequestResult::Type R = AI->MoveToLocation(Where, 45.f, false, true, true, false, nullptr, true);
	bMoving = R == EPathFollowingRequestResult::RequestSuccessful;
	MoveGoal = Where;
	return R != EPathFollowingRequestResult::Failed;
}

void AZSRaidCivilian::StopMoving()
{
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
	}
	bMoving = false;
}

void AZSRaidCivilian::HearShooting(const FVector& Where)
{
	if (bCaptive)
	{
		if (FVector::Dist(Where, GetActorLocation()) < 3500.f) { FearAt = GetWorld()->GetTimeSeconds(); }
		return;
	}
	if (State == EZSCivState::Dead || State == EZSCivState::Cower || State == EZSCivState::Flee)
	{
		return;
	}
	const float D = FVector::Dist(Where, GetActorLocation());
	if (D > 9000.f)
	{
		return;
	}
	FearFrom = Where;
	// Close by: he drops where he stands. Further off: he runs for the door.
	if (D < 900.f || Shelter.IsNearlyZero() || !MoveTo(Shelter, 330.f * Pace()))
	{
		StopMoving();
		SetState(EZSCivState::Cower);
		return;
	}
	SetState(EZSCivState::Flee);
}

void AZSRaidCivilian::GetLow()
{
	if (bCaptive || State == EZSCivState::Dead || State == EZSCivState::Cower || State == EZSCivState::Follow) { return; }
	StopMoving();
	SetState(EZSCivState::Cower);
}

void AZSRaidCivilian::Tick(float DeltaSeconds)
{
	const FZSCost Cost(TEXT("a villager"));
	Super::Tick(DeltaSeconds);
	if (State == EZSCivState::Dead)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const float Since = float(Now - StateTime);
	const AAIController* AI = Cast<AAIController>(GetController());
	const bool bArrived = !AI || AI->GetMoveStatus() == EPathFollowingStatus::Idle;
	if (BodyAnim)
	{
		BodyAnim->Speed = GetVelocity().Size2D();
		TickTool();
		// (His capsule stands on the high side of a slope and left him a few centimetres in the air: down, or up, to the ground his own feet are over.)
		if (GetMesh()->WasRecentlyRendered(0.3f) && GetCharacterMovement()->IsMovingOnGround())
		{
			const float Base = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			float Off = 0.f;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSCivFeet), false, this);
			for (const FName Bone : { FName(TEXT("ball_l")), FName(TEXT("ball_r")) })
			{
				const FVector F = GetMesh()->GetBoneLocation(Bone);
				FHitResult Hit;
				if (GetWorld()->LineTraceSingleByObjectType(Hit, FVector(F.X, F.Y, Base + 45.f), FVector(F.X, F.Y, Base - 45.f), FCollisionObjectQueryParams(ECC_WorldStatic), Q) && !Hit.bStartPenetrating && !(Hit.GetComponent() && Hit.GetComponent()->CanCharacterStepUpOn == ECB_No)) { Off += 0.5f * FMath::Clamp(static_cast<float>(Hit.ImpactPoint.Z) - Base, -20.f, 30.f); }
			}
			FVector Rel = GetMesh()->GetRelativeLocation();
			Rel.Z = FMath::FInterpTo(static_cast<float>(Rel.Z), static_cast<float>(GetBaseTranslationOffset().Z) + Off, DeltaSeconds, 8.f);
			GetMesh()->SetRelativeLocation(Rel);
		}
	}
	switch (State)
	{
	case EZSCivState::Idle:
	{
		// Standing about: back to his own spot and his own way of facing, then off for a walk now and then.
		const FRotator R = GetActorRotation();
		if (FMath::Abs(FMath::FindDeltaAngleDegrees(R.Yaw, WantYaw)) > 2.f && GetVelocity().Size2D() < 10.f)
		{
			SetActorRotation(FRotator(0.f, FMath::FixedTurn(R.Yaw, WantYaw, 90.f * DeltaSeconds), 0.f));
		}
		if (!bStays && StrollPoints.Num() > 0 && Since > NextStroll)
		{
			const FVector To = StrollPoints[FMath::RandRange(0, StrollPoints.Num() - 1)];
			if (MoveTo(To, 115.f * Pace()))
			{
				SetState(EZSCivState::Stroll);
			}
			else
			{
				NextStroll = Since + 6.f;
			}
		}
		break;
	}
	case EZSCivState::Stroll:
		if (bArrived || Since > 40.f)
		{
			StopMoving();
			SetState(EZSCivState::Idle);
			WantYaw = GetActorRotation().Yaw + FMath::FRandRange(-60.f, 60.f);
			NextStroll = FMath::FRandRange(5.f, 16.f);
			if (BodyAnim)
			{
				BodyAnim->IdleVariant = FMath::RandRange(0, 3);
			}
		}
		break;
	case EZSCivState::Flee:
		if (bArrived || Since > 25.f)
		{
			StopMoving();
			SetState(EZSCivState::Cower);
			// (Back to the shooting.)
			WantYaw = (GetActorLocation() - FearFrom).Rotation().Yaw;
		}
		break;
	case EZSCivState::Follow:
		TickFollow(Now, bArrived);
		break;
	case EZSCivState::Cower:
	{
		const FRotator R = GetActorRotation();
		SetActorRotation(FRotator(0.f, FMath::FixedTurn(R.Yaw, WantYaw, 120.f * DeltaSeconds), 0.f));
		break;
	}
	default:
		break;
	}
}

float AZSRaidCivilian::TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (State == EZSCivState::Dead)
	{
		return 0.f;   // (a body: rounds into it count for nothing more)
	}
	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& Point = static_cast<const FPointDamageEvent&>(DamageEvent);
		LastHitLocation = Point.HitInfo.ImpactPoint;
		LastHitDirection = Point.ShotDirection.GetSafeNormal();
	}
	else
	{
		LastHitLocation = GetChestLocation();
		LastHitDirection = DamageCauser ? (GetActorLocation() - DamageCauser->GetActorLocation()).GetSafeNormal() : -GetActorForwardVector();
	}
	// (He cannot keep his own head down as you do: a stray that was not meant for him costs him a third.)
	if (bCaptive && !(EventInstigator && EventInstigator->IsPlayerController())) { Damage *= 0.33f; }
	// (A round of his that strays wounds, and the team shouts; it kills only once he has been told and goes on. Not a knife, nor a grenade.)
	if (!bCaptive && EventInstigator && EventInstigator->IsPlayerController() && Cast<AZSWeaponBase>(DamageCauser) && Raid.IsValid() && Health && !Raid->IsQuarry(this))
	{
		const APawn* Who = EventInstigator->GetPawn();
		const float Off = Who ? FVector::Dist(Who->GetActorLocation(), GetActorLocation()) : 0.f;
		UE_LOG(LogZS, Log, TEXT("Raid: a round of yours meets a bystander at %.0f m%s."), Off / 100.f, State == EZSCivState::Cower ? TEXT(", low on the ground") : TEXT(""));
		if (Off > 230.f && Raid->MayStillWarn()) { Damage = FMath::Min(Damage, FMath::Max(1.f, Health->GetHealth() - 5.f)); if (Health->GetHealth() <= 6.f) { Damage = 0.01f; } }
	}
	return Super::TakeDamage(Damage, DamageEvent, EventInstigator, DamageCauser);
}

void AZSRaidCivilian::Hold()
{
	bCaptive = true;
	Health->MaxHealth = 180.f;
	Health->Heal(180.f);
	SetState(EZSCivState::Cower);
}

void AZSRaidCivilian::Free(AActor* Who)
{
	if (State == EZSCivState::Dead) { return; }
	Lead = Who;
	SetState(EZSCivState::Follow);
}

void AZSRaidCivilian::RideIn(AActor* Craft, const FVector& At, float Yaw, bool bDrives)
{
	if (!Craft || State == EZSCivState::Dead) { return; }
	StopMoving();
	// (Sat on the bench like the team, and at once: he stood in the cabin with his hands up, through the man on the bench.)
	if (BodyAnim) { BodyAnim->SetJob(7); if (bDrives) { BodyAnim->SitUpright(); } BodyAnim->bCower = false; BodyAnim->Speed = 0.f; BodyAnim->SettleNow(); }
	SetCanBeDamaged(false);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetActorTickEnabled(false);
	AttachToActor(Craft, FAttachmentTransformRules::KeepWorldTransform);
	SetActorRelativeLocation(At + FVector(0.f, 0.f, GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
	SetActorRelativeRotation(FRotator(0.f, Yaw, 0.f));
}

void AZSRaidCivilian::TickFollow(double Now, bool bArrived)
{
	const AActor* Who = Lead.Get();
	if (!Who) { return; }
	const FVector To = Who->GetActorLocation() - GetActorLocation();
	const float D = To.Size2D();
	const bool bNear = D < 270.f && FMath::Abs(To.Z) < 170.f;
	if (BodyAnim)
	{
		// (Low when his man is low, or when there is shooting about; up again to move.)
		const ACharacter* Man = Cast<ACharacter>(Who);
		BodyAnim->bCower = GetVelocity().Size2D() < 25.f && bNear && ((Man && Man->bIsCrouched) || Now - FearAt < 2.5);
	}
	if (bNear)
	{
		if (bMoving) { StopMoving(); }
		const FRotator R = GetActorRotation();
		SetActorRotation(FRotator(0.f, FMath::FixedTurn(R.Yaw, To.Rotation().Yaw, 140.f * GetWorld()->GetDeltaSeconds()), 0.f));
		return;
	}
	if (Now < NextStep) { return; }
	NextStep = Now + 0.45;
	MoveTo(Who->GetActorLocation() - To.GetSafeNormal2D() * 170.f, D > 750.f ? 520.f : D > 420.f ? 370.f : 230.f);
}

void AZSRaidCivilian::HandleDamaged(UZSHealthComponent* HealthComp, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	if (UZSBloodSubsystem* Blood = GetWorld()->GetSubsystem<UZSBloodSubsystem>())
	{
		Blood->SpawnHitBlood(LastHitLocation, LastHitDirection, 0.8f);
	}
	if (HealthComp && (HealthComp->IsDead() || HealthComp->GetHealth() <= 0.f))
	{
		return;   // (HandleDeath has it: the health is told of the damage before it marks him dead)
	}
	if (bCaptive)
	{
		// (On his feet still, or nobody gets him out; only your own round is on your record.)
		FearAt = GetWorld()->GetTimeSeconds();
		if (Raid.IsValid() && InstigatedBy && InstigatedBy->IsPlayerController()) { Raid->CivilianHurt(this, InstigatedBy, false); }
		return;
	}
	// Hurt: down where he is, and the team leader hears about it.
	StopMoving();
	FearFrom = GetActorLocation() - LastHitDirection * 1000.f;
	WantYaw = LastHitDirection.Rotation().Yaw;
	SetState(EZSCivState::Cower);
	if (Raid.IsValid())
	{
		Raid->CivilianHurt(this, InstigatedBy, false);
	}
}

void AZSRaidCivilian::GoLimp()
{
	USkeletalMeshComponent* Body = GetMesh();
	if (!Body || !Body->GetPhysicsAsset() || Body->IsAnySimulatingPhysics())
	{
		return;
	}
	Body->SetCollisionProfileName(FName(TEXT("Ragdoll")));
	Body->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Body->SetAllBodiesSimulatePhysics(true);
	Body->SetSimulatePhysics(true);
	Body->SetAllBodiesPhysicsBlendWeight(1.f);
	Body->bBlendPhysics = true;
	for (FBodyInstance* BI : Body->Bodies)
	{
		if (BI)
		{
			BI->LinearDamping = 0.5f;
			BI->AngularDamping = 3.f;
			BI->UpdateDampingProperties();
		}
	}
	Body->SetAllPhysicsLinearVelocity(FVector::ZeroVector);
	StillFor = 0.f;
	GetWorldTimerManager().SetTimer(RestTimer, this, &AZSRaidCivilian::CheckRest, 0.5f, true, 2.f);
}

void AZSRaidCivilian::CheckRest()
{
	// Asleep once the body has lain still for a second (one sliding down a slope keeps going), at the latest 15 s on;
	// then the pose is no longer worked out every frame.
	USkeletalMeshComponent* Body = GetMesh();
	const FName PB = Body && Body->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE ? FName(TEXT("pelvis")) : FName(TEXT("spine_01"));
	StillFor = Body && Body->GetPhysicsLinearVelocity(PB).SizeSquared() < FMath::Square(6.f) ? StillFor + 0.5f : 0.f;
	if (!Body || StillFor >= 1.f || GetWorld()->GetTimeSeconds() - StateTime > 15.0)
	{
		GetWorldTimerManager().ClearTimer(RestTimer);
		if (Body)
		{
			Body->PutAllRigidBodiesToSleep();
			Body->bPauseAnims = true;
		}
	}
}

void AZSRaidCivilian::HandleDeath(UZSHealthComponent* HealthComp, AController* Killer, AActor* DamageCauser)
{
	if (State == EZSCivState::Dead)
	{
		return;
	}
	StopMoving();
	State = EZSCivState::Dead;
	StateTime = GetWorld()->GetTimeSeconds();
	if (AController* Brain = GetController())
	{
		Brain->UnPossess();
		Brain->Destroy();
	}
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Ignore);   // (rounds go on past a body)
	SetActorTickEnabled(false);
	// (What was in the hands falls with them: the hoe stayed in the air, the glass beside it.)
	for (UStaticMeshComponent* C : Tool)
	{
		if (!C || !C->IsVisible()) { continue; }
		C->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
		C->SetCollisionProfileName(TEXT("PhysicsActor"));
		C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		C->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		C->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Ignore);
		C->SetSimulatePhysics(true);
	}
	// He falls the way the round was going: shot from behind, on his face.
	const bool bForward = FVector::DotProduct(LastHitDirection.GetSafeNormal2D(), GetActorForwardVector()) > 0.3f;
	float Fall = 0.f;
	if (BodyAnim)
	{
		BodyAnim->bCower = false;
		Fall = BodyAnim->PlayDeath(bForward);
	}
	// (Refreshing bones too: killed off screen, the body went limp from the last living pose drawn, not the fall's end.)
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	// At the end of the fall the body goes limp and lies on the ground as it is (a held last frame floated over a slope
	// or sank into a doorstep), with no speed of its own; with no fall to play, at once.
	GetWorldTimerManager().SetTimer(LimpTimer, this, &AZSRaidCivilian::GoLimp, Fall > 0.f ? FMath::Max(Fall - 0.1f, 0.2f) : 0.05f, false);
	UE_LOG(LogZS, Log, TEXT("Raid: civilian %s killed (by %s)."), *GetName(), Killer ? *Killer->GetName() : TEXT("nobody"));
	if (Raid.IsValid())
	{
		Raid->CivilianHurt(this, Killer, true);
	}
}
