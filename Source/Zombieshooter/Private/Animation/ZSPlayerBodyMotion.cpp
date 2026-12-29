// Round 5 (motion-r5, 20-21 Dec): the player's omni movement on the body's code-driven pose - the orientation warp (one
// 8-way clip at a time, the legs turned the rest of the way to where he goes, the spine turning it back out), turn in
// place on the rifle set's own turn clips, distance-matched starts and the plant-and-pivot. The owner: "the movement, the
// omni movement, all animations, all motion capture ... realistic and genuine motion for the military guys."
//
// Everything here is the mission's player only (FZSBodyAnimInput::bPlayerMotion); the NPC soldiers share the anim
// instance and keep the blends they had. Every part has its own CVar, so the old behaviour is one console line away.

#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "UObject/ObjectKey.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<float> CVarZSM5Warp(TEXT("zs.Anim.Warp"), 30.f,
	TEXT("Player, moving: the legs play one of the eight direction clips at a time and are turned the rest of the way to where he really goes, at most this many degrees; the spine turns it back out, so the chest and the gun stay on the aim (orientation warping). 0 = the old blend of the two nearest clips (their feet crossed and slid between them)."));
static TAutoConsoleVariable<float> CVarZSM5DirTime(TEXT("zs.Anim.DirTime"), 0.14f,
	TEXT("Player: seconds the legs take to change from one direction clip to the next (a spring; with zs.Anim.Warp)."));
static TAutoConsoleVariable<float> CVarZSM5DirHyst(TEXT("zs.Anim.DirHyst"), 8.f,
	TEXT("Player: degrees past the half-way line between two direction clips before the legs change clip (so they do not flicker between two)."));
static TAutoConsoleVariable<int32> CVarZSM5TurnInPlace(TEXT("zs.Anim.TurnInPlace"), 1,
	TEXT("Player, standing (or crouched) still: 1 = the feet stay planted while the body turns with the aim, and once it is far enough round they step round with the rifle set's own 90 / 180 degree turn clips; 0 = the old turning loop played on the spot (he spun)."));
static TAutoConsoleVariable<FString> CVarZSM5TurnAt(TEXT("zs.Anim.TurnAt"), TEXT("70 100"),
	TEXT("Turn in place: the feet step round once the body is this many degrees off them; the twist is never more than the second number (past it the feet are dragged round)."));
static TAutoConsoleVariable<float> CVarZSM5TurnRate(TEXT("zs.Anim.TurnRate"), 1.2f,
	TEXT("Turn in place: how fast the turn clips play (1 = as recorded; faster still while the aim keeps swinging)."));
static TAutoConsoleVariable<FString> CVarZSM5TurnSettle(TEXT("zs.Anim.TurnSettle"), TEXT("40 1.2"),
	TEXT("Turn in place: feet left more than A degrees off the body for B seconds square up with a step (a soldier re-sets his stance)."));
static TAutoConsoleVariable<int32> CVarZSM5Starts(TEXT("zs.Anim.Starts"), 1,
	TEXT("Player: 1 = setting off from standing plays the rifle set's start steps (forward, back, left, right, or the sprint's), matched to the ground the capsule has covered, then hands over to the loop on the same foot; 0 = the loops from the first frame."));
static TAutoConsoleVariable<int32> CVarZSM5Pivots(TEXT("zs.Anim.Pivots"), 1,
	TEXT("Player, at a jog or a sprint, not aiming: 1 = a sharp change of direction plants a foot and pivots (the run turns of MovementAnimsetPro, matched to how far the body has turned); 0 = the loops swing round."));
static TAutoConsoleVariable<float> CVarZSM5PivotAngle(TEXT("zs.Anim.PivotAngle"), 120.f,
	TEXT("The plant-and-pivot: the least angle (degrees) between the stick and the way he is going."));
static TAutoConsoleVariable<float> CVarZSM5MotionLog(TEXT("zs.Anim.MotionLog"), 0.f,
	TEXT("Tests: every this many seconds, log what the player's legs are doing (the warp, the feet off the body, the turn, start, pivot and stop clips); 0 = off."));
static TAutoConsoleVariable<float> CVarZSM5Bounce(TEXT("zs.Anim.Bounce"), 0.6f,
	TEXT("Player, on the move: the share of the run's up-and-down the chest, head and gun keep (the hips and legs keep all of it): lower = a heavier, level carriage. 1 = as the clips (before 21 Dec)."));
static TAutoConsoleVariable<float> CVarZSM5CrouchStride(TEXT("zs.Anim.CrouchStride"), 1.3f,
	TEXT("Player, crouch walking: the strides drawn this much longer (the feet carried further fore and aft by the leg IK) and played that much slower, at the same ground speed - fewer, longer steps, a trained crouch walk rather than a scamper (1 = the clip as made, 3.5 steps a second at full crouch speed)."));
static TAutoConsoleVariable<int32> CVarZSM5Crouch8(TEXT("zs.Anim.Crouch8"), 1,
	TEXT("Player, crouched: 1 = the rifle set's eight crouch directions (with the warp) - a low, square, trained walk; 0 = the four, blended."));

namespace ZSMotion5
{
	const TCHAR* Rifle = TEXT("/Game/RifleAnimsetPro/Animations/");

	UAnimSequence* Load(const FString& Path)
	{
		return LoadObject<UAnimSequence>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	UAnimSequence* LoadMotionRifle(const TCHAR* Name)
	{
		return Load(FString::Printf(TEXT("%s%s.%s"), Rifle, Name, *FPaths::GetBaseFilename(Name)));
	}

	FVector2D Parse2(const FString& S, const FVector2D& Default)
	{
		TArray<FString> Parts;
		S.Replace(TEXT(","), TEXT(" ")).Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts);
		FVector2D Out = Default;
		if (Parts.Num() > 0) { Out.X = FCString::Atof(*Parts[0]); }
		if (Parts.Num() > 1) { Out.Y = FCString::Atof(*Parts[1]); }
		return Out;
	}

	/** Parse2 of a CVar read every frame: split again only when the string changes. */
	struct FParse2Cache
	{
		FString Last = TEXT("?");
		FVector2D Value = FVector2D::ZeroVector;
	};
	FVector2D Parse2Cached(const FString& S, const FVector2D& Default, FParse2Cache& Cache)
	{
		if (!S.Equals(Cache.Last, ESearchCase::CaseSensitive))
		{
			Cache.Last = S;
			Cache.Value = Parse2(S, Default);
		}
		return Cache.Value;
	}

	/** A signed yaw curve as a rising share of its whole turn (0 .. 1). */
	TArray<float> Share(const TArray<float>& Yaw)
	{
		TArray<float> Out;
		const float Total = Yaw.Num() ? FMath::Abs(Yaw.Last()) : 0.f;
		float Best = 0.f;
		for (const float Y : Yaw)
		{
			Best = FMath::Max(Best, Total > 1.f ? FMath::Abs(Y) / Total : 0.f);
			Out.Add(FMath::Min(Best, 1.f));
		}
		return Out;
	}

	float At(const TArray<float>& Curve, float U)
	{
		if (Curve.Num() < 2)
		{
			return 0.f;
		}
		const float X = FMath::Clamp(U, 0.f, 1.f) * (Curve.Num() - 1);
		const int32 I = FMath::Clamp(FMath::FloorToInt(X), 0, Curve.Num() - 2);
		return FMath::Lerp(Curve[I], Curve[I + 1], X - I);
	}

	void AddCompatible(USkeletalMeshComponent* Mesh, const UAnimSequence* Clip)
	{
		USkeleton* Mine = Mesh && Mesh->GetSkeletalMeshAsset() ? Mesh->GetSkeletalMeshAsset()->GetSkeleton() : nullptr;
		USkeleton* Theirs = Clip ? Clip->GetSkeleton() : nullptr;
		if (Mine && Theirs && Theirs != Mine && !Mine->GetCompatibleSkeletons().Contains(TSoftObjectPtr<USkeleton>(Theirs)))
		{
			Mine->AddCompatibleSkeleton(Theirs);
		}
	}

	constexpr int32 Samples = 41;
}

void UZSPlayerBodyAnimInstance::LoadMotionClips()
{
	if (!TurnClips.IsEmpty())
	{
		return;
	}
	using namespace ZSMotion5;
	static bool bLogged = false;   // (once a run: every soldier's body loads the same clips)
	// Turn in place: the rifle set's root-motion turns (their root carries the turn; played with it locked, the turn is
	// put back on the legs as the yaw they stand off the body by).
	for (const TCHAR* N : { TEXT("RootMotion/Rifle_TurnL_90"), TEXT("RootMotion/Rifle_TurnR_90"), TEXT("RootMotion/Rifle_TurnL_180"), TEXT("RootMotion/Rifle_TurnR_180"),
		TEXT("RootMotion/Rifle_Crouch_TurnL90"), TEXT("RootMotion/Rifle_Crouch_TurnR90") })
	{
		UAnimSequence* Clip = LoadMotionRifle(N);
		TurnClips.Add(Clip);
		TurnYawCurve.Add(RootYaw(Clip, Samples));
		if (Clip && !bLogged)
		{
			UE_LOG(LogZS, Log, TEXT("Turn clip %s: %.2f s, the root turns %.0f degrees."), *Clip->GetName(), Clip->GetPlayLength(), TurnYawCurve.Last().Num() ? TurnYawCurve.Last().Last() : 0.f);
		}
	}
	// Starts: forward, back, left, right and the sprint's (root motion: their roots say how far each step has carried him).
	for (const TCHAR* N : { TEXT("RootMotion/Rifle_WalkFwdStart"), TEXT("RootMotion/Rifle_WalkBwdStart"), TEXT("RootMotion/Rifle_StrafeLeftStart"),
		TEXT("RootMotion/Rifle_StrafeRightStart"), TEXT("RootMotion/Rifle_SprintStart"),
		TEXT("RootMotion/Rifle_WalkFwdStart90_L"), TEXT("RootMotion/Rifle_WalkFwdStart90_R"), TEXT("RootMotion/Rifle_WalkFwdStart180_L"), TEXT("RootMotion/Rifle_WalkFwdStart180_R") })
	{
		UAnimSequence* Clip = LoadMotionRifle(N);
		StartClips.Add(Clip);
		StartYawCurve.Add(RootYaw(Clip, Samples));   // (round 5: the turn-starts are played to how far the body has turned)
		const TArray<float> Travel = RootTravel(Clip, 48);
		StartTravel.Add(Travel);
		// (Hand over to the loop where the clip has reached nine tenths of the pace it ends at.)
		float Hand = Travel.Num() ? Travel.Last() : 0.f;
		if (Clip && Travel.Num() > 8)
		{
			const float Dt = Clip->GetPlayLength() / (Travel.Num() - 1);
			const int32 Q = Travel.Num() / 4;
			const float EndSpeed = (Travel.Last() - Travel[Travel.Num() - 1 - Q]) / FMath::Max(Dt * Q, 0.01f);
			for (int32 i = 1; i < Travel.Num(); ++i)
			{
				if ((Travel[i] - Travel[i - 1]) / Dt >= 0.9f * EndSpeed)
				{
					Hand = Travel[i];
					break;
				}
			}
		}
		StartHandoff.Add(Hand);
		if (Clip && !bLogged)
		{
			UE_LOG(LogZS, Log, TEXT("Start clip %s: %.2f s, the root covers %.0f cm, up to its pace by %.0f cm, turns %.0f degrees."), *Clip->GetName(), Clip->GetPlayLength(), Travel.Num() ? Travel.Last() : 0.f, Hand,
				StartYawCurve.Last().Num() ? StartYawCurve.Last().Last() : 0.f);
		}
	}
	// The plant-and-pivot: MovementAnimsetPro's run turns (same mannequin, its own copy of the skeleton; the rifle idle's
	// upper body goes over them so the gun stays up).
	USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	for (const TCHAR* N : { TEXT("RunFwdTurn180_L_LU"), TEXT("RunFwdTurn180_L_RU"), TEXT("RunFwdTurn180_R_LU"), TEXT("RunFwdTurn180_R_RU") })
	{
		UAnimSequence* Clip = Load(FString::Printf(TEXT("/Game/MovementAnimsetPro/Animations/RootMotion/%s.%s"), N, N));
		AddCompatible(Mesh, Clip);
		PivotClips.Add(Clip);
		PivotYawCurve.Add(RootYaw(Clip, Samples));
		if (Clip && !bLogged)
		{
			const TArray<float> S = Share(PivotYawCurve.Last());
			UE_LOG(LogZS, Log, TEXT("Pivot clip %s: %.2f s, the root turns %.0f degrees (from %.0f%% to %.0f%% of it), covers %.0f cm."), *Clip->GetName(), Clip->GetPlayLength(),
				PivotYawCurve.Last().Num() ? PivotYawCurve.Last().Last() : 0.f, 100.f * TimeAtValue(S, 0.05f, 1.f), 100.f * TimeAtValue(S, 0.95f, 1.f), RootTravel(Clip, 48).Num() ? RootTravel(Clip, 48).Last() : 0.f);
		}
	}
	// Crouched: all eight directions (F, FR, R, BR, B, BL, L, FL - the pack spells one "Leftt").
	for (const TCHAR* N : { TEXT("InPlace/Rifle_Crouch_WalkFwd"), TEXT("InPlace/Rifle_Crouch_StrafeRight45"), TEXT("InPlace/Rifle_Crouch_WalkRt"),
		TEXT("InPlace/Rifle_Crouch_StrafeRight135"), TEXT("InPlace/Rifle_Crouch_WalkBwd"), TEXT("InPlace/Rifle_Crouch_StrafeLeft135"),
		TEXT("InPlace/Rifle_Crouch_WalkLt"), TEXT("InPlace/Rifle_Crouch_StrafeLeftt45") })
	{
		Crouch8.Add(LoadMotionRifle(N));
	}
	bLogged = true;
}

TArray<float> UZSPlayerBodyAnimInstance::RootYaw(const UAnimSequence* Clip, int32 Samples)
{
	TArray<float> Out;
	if (!Clip || Samples < 2 || Clip->GetPlayLength() <= 0.f)
	{
		return Out;
	}
	static TMap<TPair<FObjectKey, int32>, TArray<float>> Cache;
	const TPair<FObjectKey, int32> Key(FObjectKey(Clip), Samples);
	if (const TArray<float>* Found = Cache.Find(Key))
	{
		return *Found;
	}
	const double Len = Clip->GetPlayLength();
	const FQuat Q0 = Clip->ExtractRootTrackTransform(FAnimExtractContext(0.0), nullptr).GetRotation();
	float Prev = 0.f, Acc = 0.f;
	for (int32 i = 0; i < Samples; ++i)
	{
		// (The turn about up since the start, unwound across the samples: + = to the right, as the actor's yaw.)
		const FQuat Q = Clip->ExtractRootTrackTransform(FAnimExtractContext(Len * i / (Samples - 1)), nullptr).GetRotation() * Q0.Inverse();
		const float Yaw = FMath::RadiansToDegrees(2.f * FMath::Atan2(Q.Z, Q.W));
		Acc += FMath::FindDeltaAngleDegrees(Prev, Yaw);
		Prev = Yaw;
		Out.Add(Acc);
	}
	Cache.Add(Key, Out);
	return Out;
}

TArray<float> UZSPlayerBodyAnimInstance::FootLead(const UAnimSequence* Clip, int32 Samples)
{
	TArray<float> Out;
	const USkeleton* Skel = Clip ? Clip->GetSkeleton() : nullptr;
	if (!Skel || Samples < 2 || Clip->GetPlayLength() <= 0.f)
	{
		return Out;
	}
	static TMap<TPair<FObjectKey, int32>, TArray<float>> Cache;
	const TPair<FObjectKey, int32> Key(FObjectKey(Clip), Samples);
	if (const TArray<float>* Found = Cache.Find(Key))
	{
		return *Found;
	}
	const FReferenceSkeleton& Ref = Skel->GetReferenceSkeleton();
	const int32 L = Ref.FindBoneIndex(TEXT("foot_l")), R = Ref.FindBoneIndex(TEXT("foot_r"));
	if (L == INDEX_NONE || R == INDEX_NONE)
	{
		Cache.Add(Key, Out);
		return Out;
	}
	const double Len = Clip->GetPlayLength();
	for (int32 s = 0; s < Samples; ++s)
	{
		const FAnimExtractContext Ctx(Len * s / (Samples - 1));
		auto CS = [&](int32 Bone)
		{
			FTransform X = FTransform::Identity;
			for (int32 i = Bone; i != INDEX_NONE; i = Ref.GetParentIndex(i))
			{
				FTransform Local;
				Clip->GetBoneTransform(Local, FSkeletonPoseBoneIndex(i), Ctx, false);
				X = X * Local;
			}
			return X.GetLocation();
		};
		// (The mannequin faces +Y in its own space.)
		Out.Add(static_cast<float>(CS(L).Y - CS(R).Y));
	}
	Cache.Add(Key, Out);
	return Out;
}

float UZSPlayerBodyAnimInstance::TimeAtValue(const TArray<float>& Curve, float Value, float Length)
{
	if (Curve.Num() < 2)
	{
		return 0.f;
	}
	int32 i = 0;
	while (i < Curve.Num() && Curve[i] < Value)
	{
		++i;
	}
	if (i >= Curve.Num())
	{
		return Length;
	}
	float Frac = static_cast<float>(i);
	if (i > 0)
	{
		const float A0 = Curve[i - 1], A1 = Curve[i];
		Frac = (i - 1) + FMath::Clamp((Value - A0) / FMath::Max(A1 - A0, 0.0001f), 0.f, 1.f);
	}
	return Length * Frac / (Curve.Num() - 1);
}

float UZSPlayerBodyAnimInstance::MatchFootPhase(const UAnimSequence* Loop, float Lead, float Slope)
{
	const TArray<float> C = FootLead(Loop, 33);
	if (C.Num() < 8)
	{
		return 0.f;
	}
	const int32 N = C.Num() - 1;   // (the last sample is the first again)
	float Best = TNumericLimits<float>::Max();
	int32 BestI = 0;
	for (int32 i = 0; i < N; ++i)
	{
		const float S = C[(i + 1) % N] - C[(i + N - 1) % N];
		const float Cost = FMath::Abs(C[i] - Lead) + ((S >= 0.f) == (Slope >= 0.f) ? 0.f : 1000.f);
		if (Cost < Best)
		{
			Best = Cost;
			BestI = i;
		}
	}
	return static_cast<float>(BestI) / N;
}

bool UZSPlayerBodyAnimInstance::WarpOn() const
{
	return Input.bPlayerMotion && CVarZSM5Warp.GetValueOnGameThread() > 0.f;
}

bool UZSPlayerBodyAnimInstance::TurnInPlaceOn() const
{
	return Input.bPlayerMotion && CVarZSM5TurnInPlace.GetValueOnGameThread() != 0 && TurnClips.Num() == 6 && TurnClips[0] && TurnClips[1];
}

bool UZSPlayerBodyAnimInstance::LegsFree(bool bAir) const
{
	return !bAir && !Input.bSliding && !Input.bMantling && !Input.bInCover && ProneMode == 0 && !DeathClip && !PoseClip
		&& !(Action.Clip != INDEX_NONE && Action.bFullBody);
}

void UZSPlayerBodyAnimInstance::UpdateDirection(float Dt, const FVector2D& V, float Speed)
{
	// One clip at a time, the legs turned the rest of the way: the clip the way is nearest to (held a few degrees past
	// the half-way line), its weight on a short spring, and the leg yaw the weighted mean of each clip's own warp - in the
	// steady state exactly the way he goes off the clip's, during a change of clip the old blend for a moment.
	const float MaxWarp = FMath::Clamp(CVarZSM5Warp.GetValueOnGameThread(), 0.f, 45.f);
	float Want = 0.f;
	if (Speed > 20.f)
	{
		const float Deg = FMath::RadiansToDegrees(FMath::Atan2(V.Y, V.X));
		const float Hyst = FMath::Clamp(CVarZSM5DirHyst.GetValueOnGameThread(), 0.f, 20.f);
		if (FMath::Abs(FMath::FindDeltaAngleDegrees(DirSector * 45.f, Deg)) > 22.5f + Hyst)
		{
			DirSector = ((FMath::RoundToInt(Deg / 45.f) % 8) + 8) % 8;
		}
		const float A = 1.f - FMath::Exp(-Dt / FMath::Max(CVarZSM5DirTime.GetValueOnGameThread(), 0.01f));
		float Sum = 0.f, W = 0.f;
		for (int32 i = 0; i < 8; ++i)
		{
			Dir8[i] += ((i == DirSector ? 1.f : 0.f) - Dir8[i]) * A;
			Sum += Dir8[i];
			W += Dir8[i] * FMath::FindDeltaAngleDegrees(i * 45.f, Deg);
		}
		Want = Sum > 0.01f ? W / Sum : 0.f;
		// (The sprint has one clip, straight ahead: all of the way off it, within a little more.)
		Want = FMath::Lerp(Want, Deg, SprintAlpha);
		Want = FMath::Clamp(Want, -MaxWarp * (1.f + 0.5f * SprintAlpha), MaxWarp * (1.f + 0.5f * SprintAlpha));
	}
	// (The stop's and the start's steps are made straight: the warp goes with the loops' share.)
	// (Nor in cover, a roll, a vault or the air: those poses have the legs.)
	if (Speed > 20.f)
	{
		StrideDirNow = V / Speed;
	}
	const float Share = LegsFree(Input.bFalling) ? MoveAlpha * (1.f - StopW) * (1.f - StartW) * (1.f - PivotW) : 0.f;
	WarpYaw = FMath::FInterpTo(WarpYaw, Want * Share, Dt, 12.f);
}

void UZSPlayerBodyAnimInstance::UpdateTurnInPlace(float Dt, float Speed, bool bAir)
{
	if (!Input.bPlayerMotion)
	{
		TurnOffset = 0.f;
		TurnClip = INDEX_NONE;
		TurnW = 0.f;
		bHaveActorYaw = false;
		return;
	}
	// (Tests: zs.Anim.MotionLog N logs what the legs are doing every N seconds.)
	if (const float Every = CVarZSM5MotionLog.GetValueOnGameThread(); Every > 0.f)
	{
		MotionLogT += Dt;
		if (MotionLogT >= Every)
		{
			MotionLogT = 0.f;
			UE_LOG(LogZS, Log, TEXT("Motion: speed %.0f, %s"), FVector2D(Input.LocalVelocity.X, Input.LocalVelocity.Y).Size(), *GetMotionDebug());
		}
	}
	const AActor* Owner = GetOwningActor();
	const float Yaw = Owner ? Owner->GetActorRotation().Yaw : 0.f;
	float DYaw = bHaveActorYaw ? FMath::FindDeltaAngleDegrees(LastActorYaw, Yaw) : 0.f;
	LastActorYaw = Yaw;
	bHaveActorYaw = true;
	if (FMath::Abs(DYaw) > 75.f)
	{
		// (More than any turn makes in one frame: a teleport, or a respawn - the feet go with the body.)
		DYaw = 0.f;
		TurnOffset = 0.f;
		bTurnEnding |= TurnClip != INDEX_NONE;
	}
	ActorYawRate = Dt > KINDA_SMALL_NUMBER ? DYaw / Dt : 0.f;
	static ZSMotion5::FParse2Cache TurnAtCache, SettleCache;
	const FVector2D TurnAt = ZSMotion5::Parse2Cached(CVarZSM5TurnAt.GetValueOnGameThread(), FVector2D(70.f, 100.f), TurnAtCache);
	const FVector2D Settle = ZSMotion5::Parse2Cached(CVarZSM5TurnSettle.GetValueOnGameThread(), FVector2D(40.f, 1.2f), SettleCache);
	const bool bStill = TurnInPlaceOn() && Speed < 45.f && Input.LocalStick.SizeSquared() < 0.04f && LegsFree(bAir)
		&& StartClip == INDEX_NONE && PivotClip == INDEX_NONE && StopW < 0.3f && SlideW < 0.05f;
	const float Rate = FMath::Clamp(CVarZSM5TurnRate.GetValueOnGameThread(), 0.3f, 3.f) * FMath::Clamp(FMath::Abs(ActorYawRate) / 150.f, 1.f, 1.8f);
	if (!bStill)
	{
		// Moving, or something else has the legs: the feet go where the body goes (the start and the warp take over).
		TurnOffset = FMath::FInterpTo(TurnOffset, 0.f, Dt, 10.f);
		bTurnEnding |= TurnClip != INDEX_NONE;
		TurnSettle = 0.f;
	}
	else if (TurnClip != INDEX_NONE && !bTurnEnding)
	{
		// A step round under way: the feet follow the clip's own turn from where they stood to where the body is now.
		const UAnimSequence* Clip = TurnClips[TurnClip];
		const float Len = Clip ? FMath::Max(Clip->GetPlayLength(), 0.1f) : 0.1f;
		TurnT = FMath::Min(TurnT + Dt * Rate, Len);
		const float Done = ZSMotion5::At(ZSMotion5::Share(TurnYawCurve[TurnClip]), TurnT / Len);
		TurnOffset = (1.f - Done) * FMath::FindDeltaAngleDegrees(Yaw, TurnFeetFrom);
		if (Done >= 0.995f || Len - TurnT < 0.15f)
		{
			bTurnEnding = true;   // (the rest of the clip - the settle - plays out as it fades)
		}
	}
	else
	{
		// The feet stay where they are planted while the body turns away from them.
		TurnOffset = FMath::Clamp(TurnOffset - DYaw, -TurnAt.Y, TurnAt.Y);
		TurnSettle = FMath::Abs(TurnOffset) > Settle.X ? TurnSettle + Dt : 0.f;
		// (A brisk turn steps sooner: the feet go as soon as the body is clearly going round.)
		const float Trigger = FMath::Abs(ActorYawRate) > 120.f ? TurnAt.X * 0.6f : TurnAt.X;
		if (FMath::Abs(TurnOffset) > Trigger || TurnSettle > Settle.Y)
		{
			// The feet have to turn this way (+ = right), in the pose's own (unmirrored) sense: the clip that turns so.
			const float Need = -TurnOffset * MirrorSign();
			const bool bCrouch = CrouchAlpha > 0.5f && TurnClips[4] && TurnClips[5];
			// (The 180s by where the feet are heading - the twist is clamped at TurnAt's second number, so a brisk long
			// turn is read from the body's turn rate, 0.3 s ahead.)
			const float Heading = FMath::Abs(TurnOffset - ActorYawRate * 0.3f);
			const int32 Base = bCrouch ? 4 : (Heading > 130.f && TurnClips[2] && TurnClips[3] ? 2 : 0);
			int32 Pick = Base;
			for (int32 k = Base; k <= Base + 1; ++k)
			{
				if (TurnYawCurve.IsValidIndex(k) && TurnYawCurve[k].Num() && (TurnYawCurve[k].Last() > 0.f) == (Need > 0.f))
				{
					Pick = k;
				}
			}
			if (TurnClips.IsValidIndex(Pick) && TurnClips[Pick])
			{
				if (TurnClip != INDEX_NONE)
				{
					RequestPoseBlend(0.2f);   // (from the last turn's settle into the next)
				}
				TurnClip = Pick;
				TurnT = 0.f;
				bTurnEnding = false;
				bTurnCrouch = bCrouch;
				TurnFeetFrom = Yaw + TurnOffset;
				UE_LOG(LogZS, Log, TEXT("Turn in place: %s, the feet %.0f degrees off the body (body turning %.0f deg/s)%s."), *TurnClips[Pick]->GetName(), TurnOffset, ActorYawRate,
					TurnSettle > Settle.Y ? TEXT(", squaring up") : TEXT(""));
				TurnSettle = 0.f;
			}
		}
	}
	if (TurnClip != INDEX_NONE && bTurnEnding)
	{
		const UAnimSequence* Clip = TurnClips.IsValidIndex(TurnClip) ? TurnClips[TurnClip].Get() : nullptr;
		TurnT = Clip ? FMath::Min(TurnT + Dt * Rate, Clip->GetPlayLength()) : 0.f;
	}
	TurnW = (TurnClip != INDEX_NONE && !bTurnEnding) ? FMath::Min(1.f, TurnW + Dt / 0.12f) : FMath::Max(0.f, TurnW - Dt / 0.25f);
	if (bTurnEnding && TurnW <= 0.f)
	{
		TurnClip = INDEX_NONE;
		TurnT = 0.f;
		bTurnEnding = false;
	}
	if (!TurnInPlaceOn())
	{
		TurnOffset = 0.f;
	}
}

void UZSPlayerBodyAnimInstance::UpdateStart(float Dt, const FVector2D& V, float Speed, bool bAir)
{
	const bool bCan = Input.bPlayerMotion && CVarZSM5Starts.GetValueOnGameThread() != 0 && StartClips.Num() >= 5 && LegsFree(bAir) && CrouchAlpha < 0.3f;
	const FVector2D Stick(Input.LocalStick.X, Input.LocalStick.Y * MirrorSign());
	const float Push = Stick.Size();
	if (StartClip == INDEX_NONE && bCan && bWasStillForStart && Push > 0.3f && Speed < 80.f)
	{
		const float A = FMath::RadiansToDegrees(FMath::Atan2(Stick.Y, Stick.X));
		int32 Dir = FMath::Abs(A) <= 50.f ? 0 : (FMath::Abs(A) >= 130.f ? 1 : (A < 0.f ? 2 : 3));
		// (Not aiming, the body turns to the stick and sets off forward; the sprint has its own push. The stick well off
		// his facing: he turns as he sets off, on the rifle set's 90 / 180 turn-starts - the clip that turns that way.)
		bool bTurnStart = false;
		if (Input.AimAlpha < 0.5f)
		{
			Dir = 0;
			if (FMath::Abs(A) > 60.f && !Input.bSprinting && StartClips.Num() >= 9 && StartYawCurve.Num() >= 9)
			{
				const int32 Base = FMath::Abs(A) > 130.f ? 7 : 5;
				for (int32 k = Base; k <= Base + 1; ++k)
				{
					if (StartClips[k] && StartYawCurve[k].Num() && (StartYawCurve[k].Last() > 0.f) == (A > 0.f))
					{
						Dir = k;
						bTurnStart = true;
					}
				}
			}
		}
		if (Dir == 0 && Input.bSprinting && StartClips[4])
		{
			Dir = 4;
		}
		if (StartClips.IsValidIndex(Dir) && StartClips[Dir])
		{
			StartClip = Dir;
			StartT = 0.f;
			StartDist = 0.f;
			bStartEnding = false;
			StartStick = Stick;
			bStartTurn = bTurnStart;
			StartTurnFrom = GetOwningActor() ? GetOwningActor()->GetActorRotation().Yaw : 0.f;
			StartTurnTotal = A * MirrorSign();   // (the body's own turn, in the world's sense)
			if (TurnClip != INDEX_NONE)
			{
				RequestPoseBlend(0.15f);
			}
			UE_LOG(LogZS, Log, TEXT("Start: %s (stick at %.0f degrees, aim %.2f)."), *StartClips[Dir]->GetName(), A, Input.AimAlpha);
		}
	}
	bWasStillForStart = Speed < 30.f && Push < 0.2f;
	if (StartClip == INDEX_NONE)
	{
		StartW = 0.f;
		return;
	}
	const UAnimSequence* Clip = StartClips.IsValidIndex(StartClip) ? StartClips[StartClip].Get() : nullptr;
	const float Len = Clip ? Clip->GetPlayLength() : 0.f;
	StartDist += Speed * Dt;
	// (Let go, or the stick swung right round while aiming: the stop or the loops take it.)
	const bool bSwung = Input.AimAlpha >= 0.5f && Push > 0.3f && FVector2D::DotProduct(Stick.GetSafeNormal(), StartStick.GetSafeNormal()) < 0.5f;
	const bool bAbort = !bCan || Push < 0.2f || bSwung || Len <= 0.f;
	if (!bStartEnding && bAbort)
	{
		bStartEnding = true;
	}
	if (!bStartEnding)
	{
		// Distance matched: the clip is where its root has covered the ground the capsule has (never back; at most 2.5
		// times real time, at least 0.4 times while he is held up).
		const TArray<float>& R = StartTravel[StartClip];
		float Want = StartT + Dt;
		if (R.Num() > 2 && R.Last() > 10.f)
		{
			Want = FMath::Clamp(TimeAtValue(R, StartDist, Len), StartT + Dt * 0.4f, StartT + Dt * 2.5f);
		}
		// (A turn-start is played to how far the body has turned instead, as the pivot is; once round, at its own pace.)
		bool bTurned = true;
		float TurnedAt = 0.f;
		if (bStartTurn && StartYawCurve.IsValidIndex(StartClip))
		{
			const float Yaw = GetOwningActor() ? GetOwningActor()->GetActorRotation().Yaw : 0.f;
			const float Done = FMath::Clamp(FMath::FindDeltaAngleDegrees(StartTurnFrom, Yaw) / (FMath::Abs(StartTurnTotal) > 1.f ? StartTurnTotal : 1.f), 0.f, 1.f);
			const TArray<float> S = ZSMotion5::Share(StartYawCurve[StartClip]);
			TurnedAt = TimeAtValue(S, 0.97f, Len);
			bTurned = Done >= 0.97f;
			Want = bTurned ? FMath::Max(StartT + Dt, TurnedAt) : FMath::Clamp(TimeAtValue(S, Done, Len), StartT + Dt * 0.4f, StartT + Dt * 2.5f);
		}
		StartT = FMath::Min(Want, Len);
		if ((bTurned && StartDist >= StartHandoff[StartClip]) || Len - StartT < 0.3f || (bStartTurn && bTurned && StartT >= TurnedAt + 0.2f))
		{
			bStartEnding = true;
			// The loop takes over on the same foot: its phase where the feet stand as the start's do now.
			const TArray<float> Lead = FootLead(Clip, 33);
			const UAnimSequence* LoopClip = StartClip == 4 ? Sprint.Get() : (RunAlpha > 0.5f ? (Run.IsValidIndex(DirSector) ? Run[DirSector].Get() : nullptr) : (Walk.IsValidIndex(DirSector) ? Walk[DirSector].Get() : nullptr));
			if (LoopClip && Lead.Num() > 4)
			{
				const float U = StartT / FMath::Max(Len, 0.01f);
				const float L0 = ZSMotion5::At(Lead, U), L1 = ZSMotion5::At(Lead, FMath::Min(U + 0.05f, 1.f)), Lm = ZSMotion5::At(Lead, FMath::Max(U - 0.05f, 0.f));
				const float Phase = MatchFootPhase(LoopClip, L0, L1 - Lm);
				StridePhase = FMath::FloorToFloat(StridePhase) + Phase;
				UE_LOG(LogZS, Log, TEXT("Start: hand over at %.0f cm, %.2f s in (foot lead %.0f cm), the loop %s from phase %.2f."), StartDist, StartT, L0, *LoopClip->GetName(), Phase);
			}
		}
	}
	else
	{
		StartT = FMath::Min(StartT + Dt, Len);
	}
	const float Out = bAbort ? 0.12f : 0.25f;
	StartW = bStartEnding ? FMath::Max(0.f, StartW - Dt / Out) : FMath::Min(1.f, StartW + Dt / 0.06f);
	if (bStartEnding && StartW <= 0.f)
	{
		StartClip = INDEX_NONE;
		StartT = 0.f;
	}
}

void UZSPlayerBodyAnimInstance::UpdatePivot(float Dt, const FVector2D& V, float Speed, bool bAir)
{
	PivotCool = FMath::Max(0.f, PivotCool - Dt);
	const AActor* Owner = GetOwningActor();
	const float Yaw = Owner ? Owner->GetActorRotation().Yaw : 0.f;
	const bool bCan = Input.bPlayerMotion && CVarZSM5Pivots.GetValueOnGameThread() != 0 && PivotClips.Num() == 4 && LegsFree(bAir) && CrouchAlpha < 0.3f
		&& Input.AimAlpha < 0.5f && StartClip == INDEX_NONE;
	const FVector2D Stick(Input.LocalStick.X, Input.LocalStick.Y * MirrorSign());
	if (PivotClip == INDEX_NONE && bCan && PivotCool <= 0.f && Speed > 220.f && Stick.Size() > 0.5f)
	{
		// The stick against the way he is going: plant and turn.
		const float VelDeg = FMath::RadiansToDegrees(FMath::Atan2(V.Y, V.X));
		const float StickDeg = FMath::RadiansToDegrees(FMath::Atan2(Stick.Y, Stick.X));
		const float Turn = FMath::FindDeltaAngleDegrees(VelDeg, StickDeg);   // (+ = to his right, in the pose's sense)
		if (FMath::Abs(Turn) > FMath::Clamp(CVarZSM5PivotAngle.GetValueOnGameThread(), 60.f, 179.f))
		{
			const bool bLeftUp = FMath::Frac(StridePhase) < 0.5f;
			int32 Pick = INDEX_NONE;
			// (By the clip's own turn, whatever its name says: the two that turn this way, by the foot that is up.)
			TArray<int32> Way;
			for (int32 k = 0; k < 4; ++k)
			{
				if (PivotClips[k] && PivotYawCurve[k].Num() && (PivotYawCurve[k].Last() > 0.f) == (Turn > 0.f))
				{
					Way.Add(k);
				}
			}
			if (Way.Num() == 2)
			{
				Pick = bLeftUp ? Way[0] : Way[1];
			}
			else if (Way.Num() == 1)
			{
				Pick = Way[0];
			}
			if (Pick != INDEX_NONE)
			{
				const UAnimSequence* Clip = PivotClips[Pick];
				const TArray<float> S = ZSMotion5::Share(PivotYawCurve[Pick]);
				PivotClip = Pick;
				// (From just before the plant: the run-in of the clip is the loop's.)
				PivotT = FMath::Max(0.f, TimeAtValue(S, 0.03f, Clip->GetPlayLength()) - 0.12f);
				PivotFrom = Yaw;
				PivotTurn = Turn * MirrorSign();
				bPivotEnding = false;
				UE_LOG(LogZS, Log, TEXT("Pivot: %s at %.0f cm/s, the stick %.0f degrees off the way he goes."), *Clip->GetName(), Speed, Turn);
			}
		}
	}
	if (PivotClip == INDEX_NONE)
	{
		PivotW = 0.f;
		return;
	}
	const UAnimSequence* Clip = PivotClips.IsValidIndex(PivotClip) ? PivotClips[PivotClip].Get() : nullptr;
	const float Len = Clip ? Clip->GetPlayLength() : 0.f;
	const bool bAbort = !Input.bPlayerMotion || !LegsFree(bAir) || Input.AimAlpha >= 0.5f || Len <= 0.f || (Speed < 30.f && Stick.Size() < 0.2f);
	if (!bPivotEnding && bAbort)
	{
		bPivotEnding = true;
	}
	if (!bPivotEnding)
	{
		// Rotation matched: the clip is where its own turn has got as far as the body has (never back; at least half
		// real time, so a body held up still finishes; at most three times).
		const float Done = FMath::Clamp(FMath::FindDeltaAngleDegrees(PivotFrom, Yaw) / (FMath::Abs(PivotTurn) > 1.f ? PivotTurn : 1.f), 0.f, 1.f);
		const TArray<float> S = ZSMotion5::Share(PivotYawCurve[PivotClip]);
		const float Match = TimeAtValue(S, Done, Len);
		PivotT = FMath::Min(FMath::Clamp(Match, PivotT + Dt * 0.5f, PivotT + Dt * 3.f), Len);
		if ((Done > 0.97f && PivotT >= TimeAtValue(S, 0.97f, Len)) || Len - PivotT < 0.3f)
		{
			bPivotEnding = true;   // (the push out of it hands over to the run)
		}
	}
	else
	{
		PivotT = FMath::Min(PivotT + Dt, Len);
	}
	const float Out = bAbort ? 0.12f : 0.28f;
	PivotW = bPivotEnding ? FMath::Max(0.f, PivotW - Dt / Out) : FMath::Min(1.f, PivotW + Dt / 0.08f);
	if (bPivotEnding && PivotW <= 0.f)
	{
		PivotClip = INDEX_NONE;
		PivotT = 0.f;
		PivotCool = 0.3f;
	}
}

float UZSPlayerBodyAnimInstance::GatherMotionLayers(FZSAnimLayerArray& Out, float StandAfterStop) const
{
	float Left = StandAfterStop;
	auto Locked = [&Out](const UAnimSequence* Clip, float Time, float Weight)
	{
		const int32 Before = Out.Num();
		AddLayer(Out, Clip, Time, Weight, false);
		if (Out.Num() > Before)
		{
			Out.Last().bLockRoot = true;   // (the capsule does the travelling; the turn is the legs' yaw)
		}
	};
	if (StartClip != INDEX_NONE && StartClips.IsValidIndex(StartClip) && StartW > 0.f)
	{
		const float W = Left * StartW;
		Locked(StartClips[StartClip], StartT, W);
		Left -= W;
	}
	if (PivotClip != INDEX_NONE && PivotClips.IsValidIndex(PivotClip) && PivotW > 0.f)
	{
		const float W = Left * PivotW;
		Locked(PivotClips[PivotClip], PivotT, W);
		// (The run turn is made without a gun: the rifle idle's upper body over it.)
		AddLayer(Out, Idle, IdleTime, W * 0.85f, true, true);
		Left -= W;
	}
	return Left;
}

FString UZSPlayerBodyAnimInstance::GetMotionDebug() const
{
	return FString::Printf(TEXT("legs %.0f (warp %.0f, feet off %.0f), dir clip %d, turn %s %.2f, start %s %.2f, pivot %s %.2f, stop %.2f"),
		LegYaw, WarpYaw, TurnOffset, DirSector,
		TurnClip != INDEX_NONE && TurnClips.IsValidIndex(TurnClip) && TurnClips[TurnClip] ? *TurnClips[TurnClip]->GetName() : TEXT("-"), TurnW,
		StartClip != INDEX_NONE && StartClips.IsValidIndex(StartClip) && StartClips[StartClip] ? *StartClips[StartClip]->GetName() : TEXT("-"), StartW,
		PivotClip != INDEX_NONE && PivotClips.IsValidIndex(PivotClip) && PivotClips[PivotClip] ? *PivotClips[PivotClip]->GetName() : TEXT("-"), PivotW, StopW);
}

float UZSPlayerBodyAnimInstance::GetBounceKeep() const
{
	// Round 5: the run's bob in the upper body (zs.Anim.Bounce) - the player on his feet and moving; stood still, rolling,
	// in cover or crouched (the crouch walk has little) it is the clip's own.
	if (!Input.bPlayerMotion || !LegsFree(Input.bFalling) || IsRolling())
	{
		return 1.f;
	}
	const float Keep = FMath::Clamp(CVarZSM5Bounce.GetValueOnGameThread(), 0.f, 1.f);
	return FMath::Lerp(1.f, Keep, FMath::Clamp(MoveAlpha, 0.f, 1.f) * (1.f - CrouchAlpha));
}

float UZSPlayerBodyAnimInstance::GetCrouchStrideScale() const
{
	// (With the warp only: the way he goes is measured there. And only while the feet IK lengthens the strides - the same
	// test as GetStrideWarp - so the playback is never slowed without them: in cover the shuffle plays at its own pace.)
	return WarpOn() && LegsFree(Input.bFalling) && !IsRolling() ? FMath::Clamp(CVarZSM5CrouchStride.GetValueOnGameThread(), 1.f, 1.6f) : 1.f;
}

void UZSPlayerBodyAnimInstance::GetStrideWarp(float& OutK, FVector2D& OutDir) const
{
	// Round 5: the crouch walk's longer strides (the playback is slowed by the same share in UpdateAnim's stride).
	OutDir = StrideDirNow;
	OutK = 1.f;
	if (Input.bPlayerMotion && LegsFree(Input.bFalling) && !IsRolling())
	{
		OutK = FMath::Lerp(1.f, GetCrouchStrideScale(), FMath::Clamp(CrouchAlpha, 0.f, 1.f) * FMath::Clamp(MoveAlpha, 0.f, 1.f));
	}
}
