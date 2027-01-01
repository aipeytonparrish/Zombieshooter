#include "Seal/ZSSealHold.h"
#include "Components/SkeletalMeshComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Weapons/ZSWeaponBase.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<int32> CVarSealHold(TEXT("zs.Seal.Hold"), 1,
	TEXT("SEAL raid: 1 = each gun carried its own way when nobody is aiming it (ZSSealHoldTable.inl): the rifles across the chest, the machine guns at the waist, a pistol in both hands. 0 = every gun held out in front of him the same way."));
static TAutoConsoleVariable<FString> CVarSealHoldFollow(TEXT("zs.Seal.HoldFollow"), TEXT("0.8:0.6:8"),
	TEXT("SEAL raid: how much a carried gun turns with his chest (0 = not at all, 1 = fixed to it), how much it tips with his lean, and the lean (degrees) that counts as upright."));

namespace
{
	// The pistol grip from between his collarbones (cm forward, right, up, on a 58.3 cm arm) and the gun's pitch, yaw, roll.
	struct FPose { float V[6]; };
	struct FRow
	{
		const TCHAR* Gun;
		float ElbowBack;          // 0..1, the firing elbow behind the ribs (a gun at the waist)
		FPose Stand[ZSSealHold::Options];
		FPose Run[ZSSealHold::Options];
	};
	const FRow HoldRows[] = {
#include "Seal/ZSSealHoldTable.inl"
	};

	TMap<FString, FPose> Tuned;

	const FRow* RowOf(const AZSWeaponBase* W)
	{
		if (!W || CVarSealHold.GetValueOnGameThread() == 0) { return nullptr; }
		static TMap<FName, const FRow*> Rows;
		if (Rows.Num() == 0) { for (const FRow& R : HoldRows) { Rows.Add(FName(R.Gun), &R); } }
		const FRow* const* R = Rows.Find(W->ItemId);
		return R ? *R : nullptr;
	}

	// Which way each gun is carried in the game: the owner's own picks from the approval page, 31 Dec (0 = A, 1 = B, 2 = C; standing, running,
	// and running with a grip under the barrel). The guns they have not seen yet go as their nearest neighbour does.
	struct FPick { const TCHAR* Gun; int32 Stand, Run, RunGrip; };
	const FPick Picks[] = {
		{ TEXT("SF_CQB"), 2, 1, 1 }, { TEXT("SF_M4"), 2, 1, 2 }, { TEXT("SF_416"), 2, 2, 1 }, { TEXT("SF_SCAR"), 2, 2, 2 }, { TEXT("SF_PDW"), 2, 2, 2 }, { TEXT("SF_SHOT"), 2, 1, 1 },
		{ TEXT("SF_DMR"), 2, 2, 2 }, { TEXT("SF_BOLT"), 2, 2, 2 }, { TEXT("SF_LMG"), 1, 2, 2 }, { TEXT("SF_MK48"), 1, 2, 2 }, { TEXT("SF_PISTOL"), 0, 0, 0 }, { TEXT("SF_COMPACT"), 0, 0, 0 },
		{ TEXT("SF_AK"), 2, 2, 2 }, { TEXT("SF_SVD"), 2, 2, 2 }, { TEXT("SF_PKM"), 2, 0, 0 }, { TEXT("SF_RPG"), 2, 2, 2 },
		{ TEXT("SF_SMG"), 2, 1, 1 }, { TEXT("SF_BLK"), 2, 1, 1 }, { TEXT("SF_AR10"), 2, 2, 1 }, { TEXT("SF_AUTO"), 2, 1, 1 }, { TEXT("SF_AKS"), 2, 2, 2 }, { TEXT("SF_LONG"), 2, 2, 2 },
		{ TEXT("SF_SPR"), 2, 2, 2 }, { TEXT("SF_EBR"), 2, 2, 2 }, { TEXT("SF_FIFTY"), 2, 2, 2 }, { TEXT("SF_MG60"), 1, 2, 2 }, { TEXT("SF_P45"), 0, 0, 0 }, { TEXT("SF_P1911"), 0, 0, 0 } };

	int32 OptionOf(const AZSWeaponBase* W, bool bRun)
	{
		if (W->HoldOption >= 0) { return W->HoldOption; }
		static TMap<FName, const FPick*> Of;
		if (Of.Num() == 0) { for (const FPick& P : Picks) { Of.Add(FName(P.Gun), &P); } }
		const FPick* const* P = Of.Find(W->ItemId);
		return !P ? 0 : !bRun ? (*P)->Stand : W->HasForegrip() ? (*P)->RunGrip : (*P)->Run;
	}

	FPose PoseOf(const FRow& Row, int32 Option, bool bRun)
	{
		Option = FMath::Clamp(Option, 0, ZSSealHold::Options - 1);
		if (Tuned.Num() > 0)
		{
			if (const FPose* P = Tuned.Find(FString::Printf(TEXT("%s %c %s"), Row.Gun, TCHAR('A' + Option), bRun ? TEXT("run") : TEXT("stand")))) { return *P; }
		}
		return bRun ? Row.Run[Option] : Row.Stand[Option];
	}

	/** Where the pistol grip goes and how the gun lies, in the body's facing, from between the collarbones. */
	struct FChest
	{
		FVector Mid = FVector::ZeroVector;   // world
		FQuat Turn = FQuat::Identity;        // of the chest, in the body's facing
		float Arm = 1.f;
		bool bOk = false;
	};

	FChest ChestOf(const USkeletalMeshComponent* Body, float BodyYawDeg)
	{
		FChest C;
		static const FName ClL(TEXT("clavicle_l")), ClR(TEXT("clavicle_r")), UpR(TEXT("upperarm_r")), LoR(TEXT("lowerarm_r")), HaR(TEXT("hand_r")), Neck(TEXT("neck_01")), Spine(TEXT("spine_03"));
		for (const FName B : { ClL, ClR, UpR, LoR, HaR, Neck, Spine }) { if (!Body || !Body->DoesSocketExist(B)) { return C; } }
		const FQuat Facing = FRotator(0.f, BodyYawDeg, 0.f).Quaternion();
		const FVector L = Body->GetSocketLocation(ClL), R = Body->GetSocketLocation(ClR);
		C.Mid = (L + R) * 0.5f;
		float F[3] = { 0.8f, 0.6f, 8.f };
		{
			static FString Last;
			static float Read[3] = { 0.8f, 0.6f, 8.f };
			const FString S = CVarSealHoldFollow.GetValueOnGameThread();
			if (S != Last)
			{
				Last = S;
				TArray<FString> P;
				S.Replace(TEXT("_"), TEXT(":")).ParseIntoArray(P, TEXT(":"));
				for (int32 i = 0; i < 3 && i < P.Num(); ++i) { Read[i] = FCString::Atof(*P[i]); }
			}
			for (int32 i = 0; i < 3; ++i) { F[i] = Read[i]; }
		}
		const FVector Side = Facing.UnrotateVector(R - L).GetSafeNormal();
		const FVector Up = Facing.UnrotateVector(Body->GetSocketLocation(Neck) - Body->GetSocketLocation(Spine)).GetSafeNormal();
		const float Yaw = FMath::Clamp(float(FMath::RadiansToDegrees(FMath::Atan2(-Side.X, Side.Y))), -45.f, 45.f) * F[0];
		const float Lean = FMath::Clamp(float(FMath::RadiansToDegrees(FMath::Atan2(Up.X, Up.Z))) - F[2], -20.f, 35.f) * F[1];
		C.Turn = FRotator(-Lean, Yaw, 0.f).Quaternion();
		const float Len = float(FVector::Dist(Body->GetSocketLocation(UpR), Body->GetSocketLocation(LoR)) + FVector::Dist(Body->GetSocketLocation(LoR), Body->GetSocketLocation(HaR)));
		C.Arm = FMath::Clamp(Len / 58.3f, 0.8f, 1.4f);
		C.bOk = true;
		return C;
	}

	/** The gun (its own space to the body's facing, from Chest.Mid) for one row. */
	FTransform GunFrom(const AZSWeaponBase* W, const FChest& Chest, const FPose& P, const FVector& Grip, float Crouch)
	{
		const FQuat Q = Chest.Turn * FRotator(P.V[3], P.V[4], P.V[5]).Quaternion();
		// (Crouched, the knees come up under it: a little higher and closer.)
		const FVector At = Chest.Turn.RotateVector((FVector(P.V[0], P.V[1], P.V[2]) + FVector(-1.f, 0.f, 4.f) * FMath::Clamp(Crouch, 0.f, 1.f)) * Chest.Arm);
		return FTransform(Q, At - Q.RotateVector(Grip));
	}
}

bool ZSSealHold::Has(const AZSWeaponBase* W) { return RowOf(W) != nullptr; }

bool ZSSealHold::Carry(const AZSWeaponBase* W, const USkeletalMeshComponent* Body, float BodyYawDeg, float Crouch, float (&LR)[6], float (&SP)[6])
{
	const FRow* Row = RowOf(W);
	FZSGripHold R, L;
	if (!Row || !Body || !Body->DoesSocketExist(TEXT("head")) || !W->MakeHolds(R, L)) { return false; }
	const FChest Chest = ChestOf(Body, BodyYawDeg);
	if (!Chest.bOk) { return false; }
	const FVector FromHead = FRotator(0.f, BodyYawDeg, 0.f).UnrotateVector(Chest.Mid - Body->GetSocketLocation(TEXT("head")));
	for (int32 i = 0; i < 2; ++i)
	{
		const FTransform G = GunFrom(W, Chest, PoseOf(*Row, OptionOf(W, i == 1), i == 1), R.Point, Crouch);
		const FVector Cheek = FromHead + G.TransformPosition(W->TPEyeAnchor);
		const FRotator Rot = G.Rotator();
		float (&Out)[6] = i == 1 ? SP : LR;
		Out[0] = Cheek.X; Out[1] = Cheek.Y; Out[2] = Cheek.Z;
		Out[3] = Rot.Pitch; Out[4] = Rot.Yaw; Out[5] = Rot.Roll;
	}
	return true;
}

bool ZSSealHold::Place(const AZSWeaponBase* W, const USkeletalMeshComponent* Body, float BodyYawDeg, FTransform& OutWeaponToWorld)
{
	const FRow* Row = RowOf(W);
	FZSGripHold R, L;
	if (!Row || !W->MakeHolds(R, L)) { return false; }
	const FChest Chest = ChestOf(Body, BodyYawDeg);
	if (!Chest.bOk) { return false; }
	const FQuat Facing = FRotator(0.f, BodyYawDeg, 0.f).Quaternion();
	const FTransform G = GunFrom(W, Chest, PoseOf(*Row, OptionOf(W, false), false), R.Point, 0.f);
	OutWeaponToWorld = FTransform(Facing * G.GetRotation(), Chest.Mid + Facing.RotateVector(G.GetLocation()));
	Stance(W, 0.f, 0.f);
	return true;
}

bool ZSSealHold::Stance(const AZSWeaponBase* W, float Aim, float Sprint)
{
	const FRow* Row = RowOf(W);
	if (!Row) { return false; }
	W->HoldElbowBack = Row->ElbowBack * (1.f - FMath::Clamp(Aim, 0.f, 1.f));
	return true;
}

void ZSSealHold::ReadTuning()
{
	Tuned.Reset();
#if !UE_BUILD_SHIPPING
	TArray<FString> Lines;
	if (!FFileHelper::LoadFileToStringArray(Lines, *(FPaths::ProjectSavedDir() / TEXT("HoldTune.txt")))) { return; }
	for (const FString& Line : Lines)
	{
		TArray<FString> P;
		Line.ParseIntoArrayWS(P);
		if (P.Num() < 9) { continue; }
		FPose Pose;
		for (int32 i = 0; i < 6; ++i) { Pose.V[i] = FCString::Atof(*P[3 + i]); }
		Tuned.Add(P[0] + TEXT(" ") + P[1] + TEXT(" ") + P[2], Pose);
	}
	UE_LOG(LogZS, Log, TEXT("Holds: %d rows being tried from Saved/HoldTune.txt."), Tuned.Num());
#endif
}
