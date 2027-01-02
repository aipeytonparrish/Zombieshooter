// The body standard, in the game: see ZSBodyStandard.h and Docs/BodyStandard.md.
#include "Animation/ZSBodyStandard.h"

#include "Animation/ZSMotionMatch.h"
#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Raid/ZSRaidCivilian.h"
#include "Raid/ZSRaidSoldier.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<int32> CVarZSBodyTrace(TEXT("zs.Body.Trace"), 0, TEXT("Dev: 1 = every frame of every man's feet goes in the log (FEET lines), to see why a foot slides."));
static TAutoConsoleVariable<int32> CVarZSBodyWatch(TEXT("zs.Body.Watch"), -1, TEXT("The body watcher (Docs/BodyStandard.md): 1 on, 0 off, -1 on in automated runs only (-ZSNoSave)."));

namespace
{
	const FName RootName(TEXT("root")), PelvisName(TEXT("pelvis"));
	// (How far each may be out before it is a fault, cm and degrees.)
	constexpr float FloatMost = 5.f, SinkMost = 9.f, HandMost = 3.f, HipsLeast = 0.7f, SlideMost = 45.f, SlideMostRun = 65.f /* (the toe is already moving as it leaves the ground) */, LeanMost = 55.f, LeanMostRun = 44.f, FingerMost = 1.5f, WindowTime = 1.25f;
	// (The hips, on a man who goes on as he goes: a run tips them 9 degrees to and fro, a walk 3; a clip started over and over tipped them 46. And no layer may fold him at the belt much more than his clip does.)
	constexpr float TipMost = 22.f, FoldMost = 9.f;
}

bool ZSBody::HasRoot(const FReferenceSkeleton& Bones)
{
	return Bones.GetNum() > 0 && Bones.GetBoneName(0) != PelvisName;
}

float ZSBody::RestHeight(const USkeletalMesh* Mesh, FName Bone)
{
	if (!Mesh) { return 0.f; }
	const FReferenceSkeleton& R = Mesh->GetRefSkeleton();
	FTransform T = FTransform::Identity;
	for (int32 i = R.FindBoneIndex(Bone); i != INDEX_NONE; i = R.GetParentIndex(i)) { T = T * R.GetRefBonePose()[i]; }
	return static_cast<float>(T.GetTranslation().Z);
}

FString ZSBody::Judge(const USkeletalMesh* Mesh)
{
	if (!Mesh) { return TEXT("no body"); }
	const FReferenceSkeleton& R = Mesh->GetRefSkeleton();
	TArray<FString> Bad;
	if (R.GetNum() == 0) { return TEXT("no bones"); }
	if (R.GetBoneName(0) != RootName) { Bad.Add(FString::Printf(TEXT("NO ROOT: the first bone is %s"), *R.GetBoneName(0).ToString())); }
	else
	{
		const FTransform& T = R.GetRefBonePose()[0];
		if (T.GetTranslation().Size() > 0.1 || FMath::RadiansToDegrees(T.GetRotation().GetAngle()) > 0.1 || !T.GetScale3D().Equals(FVector::OneVector, 0.001)) { Bad.Add(TEXT("the root is not at the ground point, unturned and at scale 1")); }
	}
	static const TCHAR* Need[][2] = { { TEXT("pelvis"), TEXT("root") }, { TEXT("spine_01"), TEXT("pelvis") }, { TEXT("spine_02"), TEXT("spine_01") }, { TEXT("spine_03"), TEXT("spine_02") }, { TEXT("neck_01"), TEXT("spine_03") }, { TEXT("head"), TEXT("neck_01") },
		{ TEXT("clavicle_l"), TEXT("spine_03") }, { TEXT("upperarm_l"), TEXT("clavicle_l") }, { TEXT("lowerarm_l"), TEXT("upperarm_l") }, { TEXT("hand_l"), TEXT("lowerarm_l") },
		{ TEXT("clavicle_r"), TEXT("spine_03") }, { TEXT("upperarm_r"), TEXT("clavicle_r") }, { TEXT("lowerarm_r"), TEXT("upperarm_r") }, { TEXT("hand_r"), TEXT("lowerarm_r") },
		{ TEXT("thigh_l"), TEXT("pelvis") }, { TEXT("calf_l"), TEXT("thigh_l") }, { TEXT("foot_l"), TEXT("calf_l") }, { TEXT("ball_l"), TEXT("foot_l") },
		{ TEXT("thigh_r"), TEXT("pelvis") }, { TEXT("calf_r"), TEXT("thigh_r") }, { TEXT("foot_r"), TEXT("calf_r") }, { TEXT("ball_r"), TEXT("foot_r") } };
	for (const auto& N : Need)
	{
		const int32 i = R.FindBoneIndex(N[0]);
		if (i == INDEX_NONE) { Bad.Add(FString::Printf(TEXT("missing %s"), N[0])); continue; }
		const int32 Up = R.GetParentIndex(i);
		if (Up == INDEX_NONE || R.GetBoneName(Up) != FName(N[1])) { Bad.Add(FString::Printf(TEXT("%s does not hang from %s"), N[0], N[1])); }
	}
	return FString::Join(Bad, TEXT("; "));
}

void UZSBodyWatch::Fault(const ACharacter* Who, const USkeletalMeshComponent* Body, const FString& Doing, const TCHAR* What, float Number)
{
	++Faults;
	int32& N = Wrong.FindOrAdd(FString::Printf(TEXT("%s, %s"), What, *Doing));
	++N;
	if (N <= 4 && Told < 120)
	{
		++Told;
		const UZSPlayerBodyAnimInstance* An = Cast<UZSPlayerBodyAnimInstance>(Body->GetAnimInstance());
		UE_LOG(LogZS, Warning, TEXT("BODY WRONG: %s (%s), %s: %s %.1f; going %.0f cm/s; %s; on %s at %s."), *Who->GetName(), *GetNameSafe(Body->GetSkeletalMeshAsset()), *Doing, What, Number, Pace, An ? *An->GetMatchText() : TEXT("-"), *Floor.ToString(), *Who->GetActorLocation().ToCompactString());
	}
}

void UZSBodyWatch::Close(const ACharacter* Who, const USkeletalMeshComponent* Body, FPerson& P)
{
	Pace = P.Speed / FMath::Max(P.Looks, 1);
	Floor = P.On;
	const FString Doing = P.Doing;
	if (P.Time >= WindowTime * 0.8f && P.Looks >= 12)
	{
		++Windows;
		const bool bMoves = Doing.Contains(TEXT("walking")) || Doing.Contains(TEXT("running")), bOwnMove = Doing.Contains(TEXT("own move"));
		if (P.LowAny > FloatMost) { Fault(Who, Body, Doing, TEXT("floats, cm over the ground"), P.LowAny); }
		if (P.HighFoot < -SinkMost) { Fault(Who, Body, Doing, TEXT("sunk in the ground, cm"), -P.HighFoot); }
		if (bMoves && !bOwnMove && P.HipsHigh - P.HipsLow < HipsLeast) { Fault(Who, Body, Doing, TEXT("hips do not move as he goes, cm"), P.HipsHigh - P.HipsLow); }
		if (!bOwnMove && P.HandR / P.Looks > HandMost) { Fault(Who, Body, Doing, TEXT("right hand off the gun, cm"), P.HandR / P.Looks); }
		if (!bOwnMove && P.HandL / P.Looks > HandMost) { Fault(Who, Body, Doing, TEXT("left hand off the gun, cm"), P.HandL / P.Looks); }
		if (!bOwnMove && P.Finger / P.Looks > FingerMost) { Fault(Who, Body, Doing, TEXT("finger off the trigger, cm"), P.Finger / P.Looks); }
		// (On the run: 30 degrees or so is what a man at a hard run has. Some of ours ran at 51 until round 9 and the old limit let it pass.)
		if (!bOwnMove && P.Lean / P.Looks > (Doing.Contains(TEXT("running")) ? LeanMostRun : LeanMost)) { Fault(Who, Body, Doing, TEXT("back bent over, degrees"), P.Lean / P.Looks); }
		const float Mean = P.Speed / P.Looks;
		if (bMoves && !bOwnMove && Mean > 100.f && P.SpeedLow > Mean * 0.85f && P.SpeedHigh < Mean * 1.15f && P.Turned < 25.f)
		{
			// (More than the film's own step tips them: that is what our layers add. And never more than half as much again as the limit, whatever the film does.)
			if (const float Tip = P.TipHigh - P.TipLow; Tip > TipMost * 1.5f || (Tip > TipMost && Tip > P.ClipHigh - P.ClipLow + 5.f)) { Fault(Who, Body, Doing, TEXT("hips tip to and fro as he goes steadily, degrees"), P.TipHigh - P.TipLow); }
			if (P.Fold / P.Looks > FoldMost) { Fault(Who, Body, Doing, TEXT("folds at the belt more than his clip, degrees"), P.Fold / P.Looks); }
		}
		if (P.SlideTime > 0.25f)
		{
			FVector2f& S = Slides.FindOrAdd(Doing);
			S += FVector2f(P.Slide, P.SlideTime);
			if (bOwnMove && Doing.Contains(TEXT("running")) && P.Slide / P.SlideTime > 90.f) { UE_LOG(LogZS, Log, TEXT("BODY NOTE: %s, %s: foot slides %.0f cm a second over %.2f s; going %.0f."), *Who->GetName(), *Doing, P.Slide / P.SlideTime, P.SlideTime, Who->GetVelocity().Size2D()); }
			if (!bOwnMove && P.Slide / P.SlideTime > (Doing.Contains(TEXT("running")) ? SlideMostRun : SlideMost)) { Fault(Who, Body, Doing, TEXT("planted foot slides, cm a second"), P.Slide / P.SlideTime); }
		}
	}
	P = FPerson();
	Pace = 0.f;
}

void UZSBodyWatch::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* W = GetWorld();
	// (The matched leg clips are asked for here, from the first menu on: by the time he steps off the helicopter they are in.)
	const bool bLegs = ZSMotionMatch::Prepare();
	const int32 Mode = CVarZSBodyWatch.GetValueOnGameThread();
	static const bool bAutomated = FParse::Param(FCommandLine::Get(), TEXT("ZSNoSave"));
	if (!W || Mode == 0 || (Mode < 0 && !bAutomated) || DeltaTime <= 0.f || DeltaTime > 0.1f || W->GetTimeSeconds() < 5.f || (!bLegs && W->GetTimeSeconds() < 40.f)) { return; }
	const APlayerController* PC = W->GetFirstPlayerController();
	FVector Eye; FRotator Look;
	if (!PC) { return; }
	PC->GetPlayerViewPoint(Eye, Look);
	for (TActorIterator<ACharacter> It(W); It; ++It)
	{
		const ACharacter* Who = *It;
		const USkeletalMeshComponent* Body = Who->GetMesh();
		const USkeletalMesh* Mesh = Body ? Body->GetSkeletalMeshAsset() : nullptr;
		if (!Mesh || Who == PC->GetPawn()) { continue; }
		const int32 Pelvis = Body->GetBoneIndex(PelvisName);
		const AZSRaidSoldier* Man = Cast<AZSRaidSoldier>(Who);
		const AZSRaidCivilian* Villager = Cast<AZSRaidCivilian>(Who);
		if (Pelvis == INDEX_NONE || (!Man && !Villager)) { continue; }
		if (!Judged.Contains(Mesh))
		{
			Judged.Add(Mesh);
			if (const FString Bad = ZSBody::Judge(Mesh); !Bad.IsEmpty())
			{
				++BadBodies;
				UE_LOG(LogZS, Error, TEXT("BODY WRONG: the body %s breaks the standard (Docs/BodyStandard.md): %s."), *Mesh->GetName(), *Bad);
			}
		}
		const UCharacterMovementComponent* Move = Who->GetCharacterMovement();
		const bool bLook = Body->WasRecentlyRendered(0.1f) && !Body->IsSimulatingPhysics() && FVector::DistSquared(Eye, Who->GetActorLocation()) < FMath::Square(4500.f) && Move && Move->IsMovingOnGround() && !Who->GetAttachParentActor()
			&& (Man ? Man->IsAlive() && !Man->IsDown() && !Man->IsRiding() : Villager->IsAlive());
		FPerson& P = People.FindOrAdd(Who);
		if (!bLook) { P = FPerson(); continue; }
		const UZSPlayerBodyAnimInstance* An = Cast<UZSPlayerBodyAnimInstance>(Body->GetAnimInstance());
		// (On the spot for the pictures: his feet go back under him at that pace, and that is right.)
		const float OnSpot = Man ? Man->GetHoldRun() : 0.f, Speed = OnSpot > 0.f ? OnSpot : static_cast<float>(Who->GetVelocity().Size2D());
		const bool bOwn = Man ? Man->IsInOwnMove() : !An;
		const FString Doing = FString::Printf(TEXT("%s%s%s%s"), Man ? TEXT("") : TEXT("villager "), Who->bIsCrouched ? TEXT("crouched ") : TEXT(""), Speed > 260.f ? TEXT("running") : Speed > 40.f ? TEXT("walking") : TEXT("still"), bOwn ? TEXT(" (own move)") : TEXT(""));
		if (P.Doing != Doing || P.Time >= WindowTime) { Close(Who, Body, P); P.Doing = Doing; }
		// (The ground right under him, not the capsule's foot: on a slope or a step the two differ. The feet stand where they stand on the body at rest.)
		const float Ground = static_cast<float>(Who->GetActorLocation().Z) - Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const float RestBall = ZSBody::RestHeight(Mesh, TEXT("ball_l")) * static_cast<float>(Body->GetComponentScale().Z), RestCalf = 9.f, RestHip = 16.f;
		const FVector Ball[2] = { Body->GetBoneLocation(TEXT("ball_l")), Body->GetBoneLocation(TEXT("ball_r")) };
		// (The real ground under each foot: on a slope, a step or a rock it is not where his capsule stands.)
		float Under[2] = { Ground, Ground };
		FCollisionQueryParams Ask(SCENE_QUERY_STAT(ZSBodyWatch), false, Who);
		for (int32 i = 0; i < 2; ++i)
		{
			FHitResult Hit;
			const FVector A(Ball[i].X, Ball[i].Y, Ground);
			if (W->LineTraceSingleByObjectType(Hit, A + FVector(0.f, 0.f, 45.f), A - FVector(0.f, 0.f, 60.f), FCollisionObjectQueryParams(ECC_WorldStatic), Ask) && !Hit.bStartPenetrating && !(Hit.GetComponent() && Hit.GetComponent()->CanCharacterStepUpOn == ECB_No)) { Under[i] = static_cast<float>(Hit.ImpactPoint.Z); if (const UStaticMeshComponent* C = Cast<UStaticMeshComponent>(Hit.GetComponent())) { P.On = GetFNameSafe(C->GetStaticMesh()); } }
		}
		const float H[2] = { static_cast<float>(Ball[0].Z) - Under[0] - RestBall, static_cast<float>(Ball[1].Z) - Under[1] - RestBall }, Low = FMath::Min(H[0], H[1]);
		const float Hips = static_cast<float>(Body->GetBoneLocation(PelvisName).Z) - Ground, Knee = FMath::Min(static_cast<float>(Body->GetBoneLocation(TEXT("calf_l")).Z), static_cast<float>(Body->GetBoneLocation(TEXT("calf_r")).Z)) - Ground - RestCalf;
		// (Dev: every frame of everybody's feet, to see why a foot slides: zs.Body.Trace 1.)
		if (An && CVarZSBodyTrace.GetValueOnGameThread() != 0)
		{
			const ZSMotionMatch::FState& M = An->GetMatch();
			const ZSMotionMatch::FClip* C = ZSMotionMatch::GetClip(M.Clip);
			const FVector At = Who->GetActorLocation(), V = Who->GetVelocity();
			UE_LOG(LogZS, Log, TEXT("FEET,%s,%.4f,%.4f,%.1f,%.1f,%s,%.3f,%.2f,%.2f,%.1f,%.2f,%d,%d,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f"), *Who->GetName(), W->GetTimeSeconds(), DeltaTime, V.X, V.Y, C ? *C->Name : TEXT("none"), M.Time, M.PlayRate, M.Stride, M.Warp, M.Weight, M.Feet, M.bNear ? 1 : 0, M.Serial,
				Ball[0].X, Ball[0].Y, H[0], Ball[1].X, Ball[1].Y, H[1], At.X, At.Y);
		}
		if (An && CVarZSBodyTrace.GetValueOnGameThread() != 0)
		{
			const ZSMotionMatch::FClip* C = ZSMotionMatch::GetClip(An->GetMatch().Clip);
			FString Line = FString::Printf(TEXT("HIPS,%s,%.3f,%.0f,%s"), *Who->GetName(), W->GetTimeSeconds(), Speed, C ? *C->Name : TEXT("none"));
			for (const bool bShown : { false, true })
			{
				const FZSHipPose G = An->GetHipPose(bShown);
				Line += FString::Printf(TEXT(",%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f"), G.Pitch, G.Roll, G.Yaw, G.ChestPitch, G.ChestRoll, G.ChestYaw, G.At.X, G.At.Y, G.At.Z);
			}
			UE_LOG(LogZS, Log, TEXT("%s"), *Line);
		}
		if (An)
		{
			const FZSHipPose Clip = An->GetHipPose(false), Shown = An->GetHipPose(true);
			P.TipLow = FMath::Min(P.TipLow, Shown.Pitch);
			P.TipHigh = FMath::Max(P.TipHigh, Shown.Pitch);
			P.ClipLow = FMath::Min(P.ClipLow, Clip.Pitch);
			P.ClipHigh = FMath::Max(P.ClipHigh, Clip.Pitch);
			P.Fold += (Shown.ChestPitch - Shown.Pitch) - (Clip.ChestPitch - Clip.Pitch);
			P.SpeedLow = FMath::Min(P.SpeedLow, Speed);
			P.SpeedHigh = FMath::Max(P.SpeedHigh, Speed);
			const float Face = static_cast<float>(Who->GetActorRotation().Yaw);
			P.Turned += P.Looks > 0 ? FMath::Abs(FMath::FindDeltaAngleDegrees(P.FaceWas, Face)) : 0.f;
			P.FaceWas = Face;
		}
		P.LowFoot = FMath::Min(P.LowFoot, Low);
		P.LowAny = FMath::Min(P.LowAny, FMath::Min3(Low, Knee, Hips - RestHip));
		P.HighFoot = FMath::Max(P.HighFoot, Low);
		P.HipsLow = FMath::Min(P.HipsLow, Hips);
		P.HipsHigh = FMath::Max(P.HipsHigh, Hips);
		if (P.bFoot)
		{
			for (int32 i = 0; i < 2; ++i)
			{
				// (Planted: the lower foot, down on the ground.)
				// (A foot that goes faster than the body is on its way through to the next step; one that is dragged goes no faster than he does.)
				const bool bSwings = Speed > 30.f && FVector::Dist2D(Ball[i], P.Foot[i]) / DeltaTime > Speed + 20.f;
				if (OnSpot <= 0.f && !bSwings && H[i] == Low && Low < 1.5f) { P.Slide += static_cast<float>(FVector::Dist2D(Ball[i], P.Foot[i])); P.SlideTime += DeltaTime; }
			}
		}
		P.Foot[0] = Ball[0];
		P.Foot[1] = Ball[1];
		P.bFoot = true;
		if (Man && An && Man->GetGun() && !Man->IsReloading()) { P.HandR += FMath::Max(0.f, An->GetRightGripGap()); P.HandL += FMath::Max(0.f, An->GetLeftGripGap()); P.Finger += FMath::Max(0.f, An->GetTriggerGap()); }
		P.Speed += Speed;
		const FVector Up = (Body->GetBoneLocation(TEXT("neck_01")) - Body->GetBoneLocation(PelvisName)).GetSafeNormal();
		P.Lean += FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(static_cast<float>(Up.Z), -1.f, 1.f)));
		P.Time += DeltaTime;
		++P.Looks;
	}
	if (W->GetTimeSeconds() > NextSum) { NextSum = W->GetTimeSeconds() + 60.0; Sum(false); }
}

void UZSBodyWatch::Sum(bool bEnd)
{
	if (Windows == 0)
	{
		if (bEnd && Judged.Num() > 0) { UE_LOG(LogZS, Log, TEXT("BODY CHECK: nobody was near enough to be looked at (45 m); %d bodies, %d break the standard (end)."), Judged.Num(), BadBodies); }
		return;
	}
	Wrong.ValueSort([](int32 A, int32 B) { return A > B; });
	FString Text, Slid;
	for (const TPair<FString, int32>& W : Wrong) { Text += FString::Printf(TEXT(" [%s: %d]"), *W.Key, W.Value); }
	for (const TPair<FString, FVector2f>& S : Slides) { Slid += FString::Printf(TEXT(" %s %.0f"), *S.Key, S.Value.X / FMath::Max(S.Value.Y, 0.01f)); }
	const float Share = 100.f * Faults / FMath::Max(Windows, 1);
	UE_LOG(LogZS, Log, TEXT("BODY CHECK %s%s: %d looks at people, %d wrong (%.1f%%), %d bodies of %d break the standard;%s; planted feet slide, cm a second:%s."), BadBodies == 0 && Share <= 2.f ? TEXT("PASS") : TEXT("FAIL"), bEnd ? TEXT(" (end)") : TEXT(""),
		Windows, Faults, Share, BadBodies, Judged.Num(), Text.IsEmpty() ? TEXT(" nothing") : *Text, *Slid);
}

void UZSBodyWatch::Deinitialize()
{
	Sum(true);
	Super::Deinitialize();
}
