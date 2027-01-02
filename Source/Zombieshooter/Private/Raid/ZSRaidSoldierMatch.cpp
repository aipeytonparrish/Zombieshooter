#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidTerrain.h"
#include "Zombieshooter.h"
#include "Animation/ZSMotionMatch.h"
#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "AIController.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "Weapons/ZSWeaponBase.h"

// Round 9 (motion-r9): the soldiers' side of the motion matching (ZSMotionMatch.h) - where each man is about to go, and
// starts and stops with a man's weight in them - and the test course it is measured on.

static TAutoConsoleVariable<int32> CVarSoldierMatch(TEXT("zs.Soldier.MotionMatch"), 1,
	TEXT("Round 9: 1 = the soldiers' legs (your squad, the infantry, the Reich) by motion matching over the Rifle Locomotion Pro clips: starts, stops, pivots and turns with weight in them, the feet planted. 0 = the round 5 legs exactly. Needs zs.Soldier.Motion 1."));
static TAutoConsoleVariable<int32> CVarSoldierMatchCrouch(TEXT("zs.Soldier.MMCrouch"), 1,
	TEXT("Motion matching crouched too (1: the feet slide half as far), or the rifle set's crouch as before (0)."));
static TAutoConsoleVariable<FString> CVarSoldierMatchMove(TEXT("zs.Soldier.MMMove"), TEXT("800 900"),
	TEXT("Motion matching: how hard a soldier speeds up and slows down (cm/s per second), so the starting and stopping steps have time to be taken. Without it: 1400, and a stop within a tenth of a second."));
static TAutoConsoleVariable<FString> CVarSoldierMatchNear(TEXT("zs.Soldier.MMNear"), TEXT("4500 30"),
	TEXT("Motion matching: out to this far from the camera (cm), and for this many men at most, the feet are planted and the match looked for ten times a second; the rest are matched a third as often, feet as the clip has them."));

static FVector2D ZSMatchPair(const TAutoConsoleVariable<FString>& Var, const FVector2D& Default)
{
	TArray<FString> P;
	Var.GetValueOnGameThread().Replace(TEXT(","), TEXT(" ")).Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(P);
	return FVector2D(P.Num() > 0 ? FCString::Atof(*P[0]) : Default.X, P.Num() > 1 ? FCString::Atof(*P[1]) : Default.Y);
}

void AZSRaidSoldier::KeepMomentum(float Dt)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	const float Was = MatchVel.Size2D();
	// (Only a dead stop from a real speed: a slow-down or a slide along a wall is his own.)
	if (Was > 60.f && Move->IsMovingOnGround() && GetWorld()->GetTimeSeconds() >= StaggerUntil && Move->Velocity.Size2D() < Was * 0.3f)
	{
		const float Brake = Move->BrakingDecelerationWalking * (bIsCrouched ? 2.f : 1.f);
		const FVector V = MatchVel.GetSafeNormal2D() * FMath::Max(Was - Brake * Dt, 0.f);
		Move->Velocity = FVector(V.X, V.Y, Move->Velocity.Z);
	}
	MatchVel = Move->Velocity;
}

bool AZSRaidSoldier::MatchesCrouch()
{
	return CVarSoldierMatchCrouch.GetValueOnGameThread() != 0;
}

void AZSRaidSoldier::UpdateMatchInput(FZSBodyAnimInput& In)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	// (Asked first, so the clips load while he still rides in: they were not ready for the first steps off the helicopter.)
	const bool bReady = CVarSoldierMatch.GetValueOnGameThread() != 0 && ZSMotionMatch::Prepare();
	const bool bOn = bReady && MotionOn() && MenuPose == 0 && !bRiding;
	// (The settings read once a frame for all of them.)
	static uint64 Frame = 0;
	static FVector2D Weight(800.0, 900.0), Near(4500.0, 30.0);
	static int32 NearUsed = 0;
	static FVector Eye = FVector::ZeroVector;
	if (Frame != GFrameCounter)
	{
		Frame = GFrameCounter;
		Weight = ZSMatchPair(CVarSoldierMatchMove, FVector2D(800.0, 900.0));
		Near = ZSMatchPair(CVarSoldierMatchNear, FVector2D(4500.0, 30.0));
		NearUsed = 0;
		if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0)) { Eye = Cam->GetCameraLocation(); }
	}
	if (bOn != bMatchMoves)
	{
		bMatchMoves = bOn;
		if (bOn)
		{
			MoveWas[0] = Move->MaxAcceleration;
			MoveWas[1] = Move->BrakingDecelerationWalking;
			Move->bUseSeparateBrakingFriction = true;
			Move->BrakingFriction = 0.f;
			// (The body after his own tick, so its feet are planted by where he stands this frame, not the last.)
			GetMesh()->PrimaryComponentTick.AddPrerequisite(this, PrimaryActorTick);
		}
		else
		{
			Move->MaxAcceleration = MoveWas[0];
			Move->BrakingDecelerationWalking = MoveWas[1];
			Move->bUseSeparateBrakingFriction = false;
			GetMesh()->PrimaryComponentTick.RemovePrerequisite(this, PrimaryActorTick);
		}
	}
	if (!bOn)
	{
		return;
	}
	Move->MaxAcceleration = FMath::Clamp(static_cast<float>(Weight.X), 200.f, 4000.f);
	Move->BrakingDecelerationWalking = FMath::Clamp(static_cast<float>(Weight.Y), 200.f, 4000.f);
	In.bMotionMatch = true;
	In.bMatchCrouch = CVarSoldierMatchCrouch.GetValueOnGameThread() != 0;
	In.bMatchNear = GetMesh()->WasRecentlyRendered(0.3f) && FVector::DistSquared(Eye, GetActorLocation()) < FMath::Square(Near.X) && NearUsed < static_cast<int32>(Near.Y);
	NearUsed += In.bMatchNear ? 1 : 0;

	if (DevRun > 0.f)
	{
		// (Running on the spot for a picture: the feet are not held to the ground.)
		In.bMatchNear = false;
		for (int32 i = 0; i < ZSMotionMatch::TrajNum; ++i)
		{
			In.TrajPos[i] = FVector2f(DevRun * ZSMotionMatch::TrajTimes[i], 0.f);
			In.TrajYaw[i] = 0.f;
		}
		return;
	}

	// Ahead in tenths of a second: along his path at the speed he may go, slowing for its end; or knocked back; or to a
	// stop. The turn at the rate he is turning now, toward where he is going to face.
	const AAIController* AI = Cast<AAIController>(GetController());
	const UPathFollowingComponent* Follow = AI ? AI->GetPathFollowingComponent() : nullptr;
	const FNavPathSharedPtr Path = Follow && Follow->GetStatus() == EPathFollowingStatus::Moving ? Follow->GetPath() : nullptr;
	const TArray<FNavPathPoint>* Points = Path.IsValid() && Path->IsValid() ? &Path->GetPathPoints() : nullptr;
	int32 Next = Points ? static_cast<int32>(Follow->GetNextPathIndex()) : 0;
	const bool bStaggering = GetWorld()->GetTimeSeconds() < StaggerUntil;
	const float Top = bIsCrouched ? Move->MaxWalkSpeedCrouched : Move->MaxWalkSpeed;
	const FVector2D Start(GetActorLocation());
	FVector2D P = Start, V(GetVelocity());
	const float Yaw0 = GetActorRotation().Yaw;
	float Yaw = Yaw0;
	const float Radius = Follow ? FMath::Max(Follow->GetAcceptanceRadius(), 0.f) : 0.f;
	const bool bFaceWay = V.SizeSquared() > FMath::Square(40.0) && FMath::Abs(FMath::FindDeltaAngleDegrees(DesiredYaw, FMath::RadiansToDegrees(FMath::Atan2(V.Y, V.X)))) < 3.0;
	// (Into the end of his path he slows on his own feet, not past it. No faster than he can still pull up from.)
	const auto Arrive = [&](const FVector2D& From, int32 Index) -> double
	{
		return Points && Index == Points->Num() - 1 ? FMath::Sqrt(2.0 * Weight.Y * FMath::Max(FVector2D::Distance(From, FVector2D((*Points)[Index].Location)) - Radius, 0.0)) + 35.0 : 1.e6;
	};
	if (const double Most = Arrive(Start, Next); !bStaggering && V.Size() > Most)
	{
		V = V.GetSafeNormal() * Most;
		Move->Velocity = FVector(V.X, V.Y, Move->Velocity.Z);
		MatchVel = Move->Velocity;
	}
	int32 Out = 0;
	constexpr float Step = 0.1f;
	for (int32 i = 1; Out < ZSMotionMatch::TrajNum; ++i)
	{
		FVector2D Want = FVector2D::ZeroVector;
		if (bStaggering)
		{
			Want = FVector2D(StaggerDir) * 120.0;
		}
		else if (Points)
		{
			while (Points->IsValidIndex(Next) && FVector2D::DistSquared(P, FVector2D((*Points)[Next].Location)) < FMath::Square(Next == Points->Num() - 1 ? FMath::Max(Radius, 10.f) : 35.f))
			{
				++Next;
			}
			if (Points->IsValidIndex(Next))
			{
				Want = (FVector2D((*Points)[Next].Location) - P).GetSafeNormal() * FMath::Min(static_cast<double>(Top), Arrive(P, Next));
			}
		}
		const bool bSlow = Want.SizeSquared() < V.SizeSquared() * 0.9;
		const FVector2D Change = Want - V;
		V += Change.GetSafeNormal() * FMath::Min(Change.Size(), static_cast<double>((bSlow ? Weight.Y : Weight.X) * Step));
		P += V * Step;
		if (FaceRate > 0.f)
		{
			const float To = bFaceWay && V.SizeSquared() > FMath::Square(40.0) ? static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(V.Y, V.X))) : DesiredYaw;
			Yaw = FMath::FixedTurn(Yaw, To, FaceRate * Step);
		}
		if (FMath::IsNearlyEqual(i * Step, ZSMotionMatch::TrajTimes[Out], 0.01f))
		{
			const FVector2D L = (P - Start).GetRotated(-Yaw0);
			In.TrajPos[Out] = FVector2f(L);
			In.TrajYaw[Out] = FMath::FindDeltaAngleDegrees(Yaw0, Yaw);
			++Out;
		}
	}
}

// ---- The test course (dev) ------------------------------------------------------------------------------------------

/** Men taken off their thinking and run through the same steps - start, jog, stop; strafe aiming, pivot, stop; walk up and
 *  back aiming; turn about at a run; turn on the spot - by the same path following as in a fight, with their feet's slide
 *  measured: how far the ball of a foot travels over the ground while it is down. */
static TAutoConsoleVariable<int32> CVarCourseView(TEXT("zs.Soldier.CourseView"), 0, TEXT("Dev: the test course's camera: 0 beside him, 1 behind, 2 in front."));

struct FZSSoldierCourse
{
	struct FFoot { bool bDown = false; FVector Last = FVector::ZeroVector; float Slid = 0.f; float For = 0.f; };
	struct FMan { TWeakObjectPtr<AZSRaidSoldier> Who; FVector At = FVector::ZeroVector; int32 Phase = -1; FFoot Feet[2]; float BallRef = 3.f; };
	struct FTally { int32 Steps = 0; float Slid = 0.f, Worst = 0.f, Down = 0.f, Time = 0.f; };
	struct FPhase { const TCHAR* Name; float From; float X, Y; float Speed; float Aim; float Face; };   // (Face: degrees off the course's way; 999 = the way he goes)

	static constexpr float Length = 27.f;
	static const FPhase Phases[], Steady[];
	static const FPhase* List();
	static constexpr int32 PhaseNum = 10;

	TArray<FMan> Men;
	FTally Tally[PhaseNum];
	TWeakObjectPtr<UWorld> World;
	TWeakObjectPtr<ACameraActor> Cam;
	FVector Origin = FVector::ZeroVector;
	float Way = 0.f;
	double Began = 0.0;
	double Frames = 0.0, FrameTime = 0.0, WorstFrame = 0.0;
	bool bOn = false;
	bool bCrouch = false;
	TArray<TWeakObjectPtr<AZSRaidSoldier>> Hidden;   // (the others out of a close picture)
};
const FZSSoldierCourse::FPhase FZSSoldierCourse::Phases[] = {
	{ TEXT("jog and stop"), 1.f, 800.f, 0.f, 340.f, 0.f, 999.f },
	{ TEXT("strafe right aiming"), 5.5f, 800.f, 500.f, 230.f, 1.f, 0.f },
	{ TEXT("pivot to the left"), 7.4f, 800.f, 0.f, 230.f, 1.f, 0.f },
	{ TEXT("walk back aiming"), 11.f, 500.f, 0.f, 150.f, 1.f, 0.f },
	{ TEXT("walk up aiming"), 14.f, 800.f, 0.f, 150.f, 1.f, 0.f },
	{ TEXT("about and jog"), 17.f, 0.f, 0.f, 340.f, 0.f, 999.f },
	{ TEXT("pivot at a run"), 18.8f, 700.f, 0.f, 340.f, 0.f, 999.f },
	{ TEXT("turn right on the spot"), 22.5f, 700.f, 0.f, 150.f, 1.f, 90.f },
	{ TEXT("turn left about"), 24.5f, 700.f, 0.f, 150.f, 1.f, -80.f },
	{ TEXT("end"), 27.f, 700.f, 0.f, 150.f, 0.f, -80.f } };
// (Gun low, the way he goes: a walk, a jog, a run and a walk again, long enough to see how he carries himself.)
const FZSSoldierCourse::FPhase FZSSoldierCourse::Steady[] = {
	{ TEXT("walk"), 1.0f, 700.0f, 0.f, 150.0f, 0.0f, 999.0f },
	{ TEXT("about and jog"), 6.0f, -400.0f, 0.f, 300.0f, 0.0f, 999.0f },
	{ TEXT("about and run"), 10.0f, 900.0f, 0.f, 400.0f, 0.0f, 999.0f },
	{ TEXT("about and walk"), 14.0f, 300.0f, 0.f, 150.0f, 0.0f, 999.0f },
	{ TEXT("walk aiming"), 18.0f, 800.0f, 0.f, 150.0f, 1.0f, 0.0f },
	{ TEXT("strafe aiming"), 21.0f, 800.0f, 0.f, 150.0f, 1.0f, 90.0f },
	{ TEXT("stop"), 22.5f, 800.0f, 0.f, 150.0f, 0.0f, 0.0f },
	{ TEXT("stand"), 23.0f, 800.0f, 0.f, 150.0f, 0.0f, 0.0f },
	{ TEXT("stand 2"), 24.0f, 800.0f, 0.f, 150.0f, 0.0f, 0.0f },
	{ TEXT("end"), 25.0f, 800.0f, 0.f, 150.0f, 0.0f, 0.0f } };
static TAutoConsoleVariable<int32> CVarCourseSteady(TEXT("zs.Soldier.CourseSteady"), 0, TEXT("Dev: 1 = the test course is a long steady walk, jog and run with the gun low, instead of starts and stops."));
const FZSSoldierCourse::FPhase* FZSSoldierCourse::List() { return CVarCourseSteady.GetValueOnGameThread() != 0 ? Steady : Phases; }
static FZSSoldierCourse GCourse;

void AZSRaidSoldier::StartCourse(const TArray<FString>& Args, UWorld* World)
{
	// zs.Soldier.Course N [1 = crouched]: N men from in front of you; 0 = off.
	const int32 N = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 1;
	for (FZSSoldierCourse::FMan& M : GCourse.Men)
	{
		if (AZSRaidSoldier* S = M.Who.Get()) { S->bOnCourse = false; }
	}
	GCourse.Men.Reset();
	GCourse.bOn = false;
	for (const TWeakObjectPtr<AZSRaidSoldier>& H : GCourse.Hidden)
	{
		if (H.IsValid()) { H->SetActorHiddenInGame(false); if (H->Gun) { H->Gun->SetActorHiddenInGame(false); } }
	}
	GCourse.Hidden.Reset();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	UNavigationSystemV1* Nav = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
	if (N <= 0 || !Me || !Nav)
	{
		if (GCourse.Cam.IsValid()) { GCourse.Cam->Destroy(); }
		if (PC && Me) { PC->SetViewTarget(PC->GetPawn()); }
		return;
	}
	static bool bBound = false;
	if (!bBound)
	{
		bBound = true;
		FWorldDelegates::OnWorldPostActorTick.AddLambda([](UWorld* W, ELevelTick, float Dt) { AZSRaidSoldier::MeasureCourse(W, Dt); });
	}
	GCourse.World = World;
	GCourse.Way = Me->GetActorRotation().Yaw;
	const FRotator Way(0.f, GCourse.Way, 0.f);
	GCourse.Origin = Me->GetActorLocation() + Way.RotateVector(FVector(250.f, 0.f, 0.f));
	TArray<AZSRaidSoldier*> All;
	const AZSGameMode_Raid* Mode = World->GetAuthGameMode<AZSGameMode_Raid>();
	for (TActorIterator<AZSRaidSoldier> It(World); It; ++It)
	{
		if (It->IsFit() && !It->bRiding && It->MenuPose == 0) { All.Add(*It); }
	}
	// (Your squad first and by name, so before and after are the same men; then the nearest.)
	All.Sort([Mode, Me](const AZSRaidSoldier& A, const AZSRaidSoldier& B)
	{
		const int32 IA = Mode ? Mode->GetSquad().IndexOfByKey(&A) : INDEX_NONE, IB = Mode ? Mode->GetSquad().IndexOfByKey(&B) : INDEX_NONE;
		if (IA != IB) { return static_cast<uint32>(IA) < static_cast<uint32>(IB); }
		return FVector::DistSquared(A.GetActorLocation(), Me->GetActorLocation()) < FVector::DistSquared(B.GetActorLocation(), Me->GetActorLocation());
	});
	const int32 Side = FMath::Max(FMath::CeilToInt(FMath::Sqrt(static_cast<float>(N))), 1);
	for (int32 i = 0; i < All.Num() && GCourse.Men.Num() < N; ++i)
	{
		AZSRaidSoldier* S = All[i];
		const int32 K = GCourse.Men.Num();
		FVector At = GCourse.Origin + Way.RotateVector(FVector(-170.f * (K / Side), (N > 1 ? 170.f : 0.f) * (K % Side - (Side - 1) * 0.5f), 0.f));
		FNavLocation On;
		if (Nav->ProjectPointToNavigation(At, On, FVector(120.f, 120.f, 300.f))) { At = On.Location; }
		S->StopMoving();
		S->UnCrouch();
		S->SetActorLocation(At + FVector(0.f, 0.f, 95.f), false, nullptr, ETeleportType::TeleportPhysics);
		S->SetActorRotation(Way);
		S->bOnCourse = true;
		S->bDucked = S->bInCover = S->bRushing = false;
		S->State = EZSRaidState::Guard;
		FZSSoldierCourse::FMan& M = GCourse.Men.AddDefaulted_GetRef();
		M.Who = S;
		M.At = At;
		if (const USkeletalMesh* Mesh = S->GetMesh()->GetSkeletalMeshAsset())
		{
			const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
			FTransform X = FTransform::Identity;
			for (int32 b = Ref.FindBoneIndex(TEXT("ball_l")); b != INDEX_NONE; b = Ref.GetParentIndex(b)) { X = X * Ref.GetRefBonePose()[b]; }
			M.BallRef = static_cast<float>(X.GetLocation().Z * S->GetMesh()->GetComponentScale().Z);
		}
	}
	for (AZSRaidSoldier* S : All)
	{
		if (N <= 4 && !S->bOnCourse && !S->IsHidden())
		{
			S->SetActorHiddenInGame(true);
			if (S->Gun) { S->Gun->SetActorHiddenInGame(true); }
			GCourse.Hidden.Add(S);
		}
	}
	for (FZSSoldierCourse::FTally& T : GCourse.Tally) { T = FZSSoldierCourse::FTally(); }
	GCourse.Began = World->GetTimeSeconds();
	GCourse.Frames = GCourse.FrameTime = GCourse.WorstFrame = 0.0;
	GCourse.bOn = true;
	GCourse.bCrouch = Args.Num() > 1 && FCString::Atoi(*Args[1]) != 0;
	double Ms; int32 Searches;
	ZSMotionMatch::TakeCost(Ms, Searches);
	UE_LOG(LogZS, Log, TEXT("Course: %d men (%s first), motion match %d, crouch %d, at %s facing %.0f."), GCourse.Men.Num(), GCourse.Men.Num() ? *GCourse.Men[0].Who->CallSign.ToString() : TEXT("none"),
		CVarSoldierMatch.GetValueOnGameThread(), CVarSoldierMatchCrouch.GetValueOnGameThread(), *GCourse.Origin.ToCompactString(), GCourse.Way);
}

static FAutoConsoleCommandWithWorldAndArgs CmdSoldierCourse(TEXT("zs.Soldier.Course"),
	TEXT("Dev: N men in front of you (a second number 1: crouched) run the motion test course (27 s: start, jog, stop, strafe, pivot, walk back and up, turn about, turn on the spot) with a camera beside them; the feet's slide and the frame time are logged at the end. 0 = off."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&AZSRaidSoldier::StartCourse));

bool AZSRaidSoldier::TickCourse(float Dt)
{
	FZSSoldierCourse::FMan* M = GCourse.bOn ? GCourse.Men.FindByPredicate([this](const FZSSoldierCourse::FMan& X) { return X.Who.Get() == this; }) : nullptr;
	if (!M)
	{
		bOnCourse = false;
		return false;
	}
	const float T = static_cast<float>(GetWorld()->GetTimeSeconds() - GCourse.Began);
	if (GCourse.bCrouch && !bIsCrouched)
	{
		Crouch();
	}
	int32 Phase = -1;
	for (int32 i = 0; i < FZSSoldierCourse::PhaseNum; ++i) { Phase = T >= FZSSoldierCourse::List()[i].From ? i : Phase; }
	const FRotator Way(0.f, GCourse.Way, 0.f);
	float Face = 0.f;
	CourseAim = 0.f;
	if (Phase >= 0)
	{
		const FZSSoldierCourse::FPhase& P = FZSSoldierCourse::List()[Phase];
		CourseAim = P.Aim;
		Face = P.Face;
		GetCharacterMovement()->MaxWalkSpeed = P.Speed;
		if (Phase != M->Phase)
		{
			M->Phase = Phase;
			if (AAIController* AI = Cast<AAIController>(GetController()))
			{
				AI->MoveToLocation(M->At + Way.RotateVector(FVector(P.X, P.Y, 0.f)), 15.f, false, true, true, true);
			}
		}
	}
	const FVector Vel = GetVelocity();
	const bool bGoes = Vel.SizeSquared2D() > FMath::Square(40.f);
	DesiredYaw = Face > 900.f ? (bGoes ? Vel.Rotation().Yaw : GetActorRotation().Yaw) : GCourse.Way + Face;
	// (The turning of UpdateFacing: at a run, on the move, on the spot.)
	const float Rate = Vel.Size2D() > 250.f ? 330.f : (bMatchMoves && Vel.Size2D() < 60.f ? 190.f : 240.f);
	FaceRate = FMath::Abs(FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, DesiredYaw)) > 0.5f ? Rate : 0.f;
	SetActorRotation(FRotator(0.f, FMath::FixedTurn(GetActorRotation().Yaw, DesiredYaw, Rate * Dt), 0.f));
	UpdateGunAndAnim(Dt);
	return true;
}

void AZSRaidSoldier::MeasureCourse(UWorld* World, float Dt)
{
	if (!GCourse.bOn || World != GCourse.World.Get() || Dt <= 0.f)
	{
		return;
	}
	const float T = static_cast<float>(World->GetTimeSeconds() - GCourse.Began);
	GCourse.Frames += 1.0;
	GCourse.FrameTime += Dt;
	GCourse.WorstFrame = FMath::Max(GCourse.WorstFrame, static_cast<double>(Dt));
	for (FZSSoldierCourse::FMan& M : GCourse.Men)
	{
		AZSRaidSoldier* S = M.Who.Get();
		if (!S || !S->bOnCourse || M.Phase < 0) { continue; }
		FZSSoldierCourse::FTally& Tally = GCourse.Tally[M.Phase];
		Tally.Time += Dt;
		float OffL = 0.f, OffR = 0.f, Pelvis = 0.f;
		if (S->BodyAnim) { S->BodyAnim->GetFeet(OffL, OffR, Pelvis); }
		for (int32 f = 0; f < 2; ++f)
		{
			const FVector At = S->GetMesh()->GetBoneLocation(f == 0 ? FName(TEXT("ball_l")) : FName(TEXT("ball_r")));
			FZSSoldierCourse::FFoot& F = M.Feet[f];
			// (Low, and not overtaking the body: a foot swinging through low over the ground is not a foot that slides.)
			const FVector Go = S->GetVelocity().GetSafeNormal2D();
			const bool bSwings = S->GetVelocity().Size2D() > 30.f && FVector::DotProduct((At - F.Last) / Dt - S->GetVelocity(), Go) > 20.f;
			const bool bDown = !bSwings && At.Z - S->GetFeetLocation().Z - (f == 0 ? OffL : OffR) < M.BallRef + 2.f;
			if (bDown && F.bDown)
			{
				F.Slid += static_cast<float>(FVector::Dist2D(At, F.Last));
				F.For += Dt;
				Tally.Down += Dt;
			}
			if (!bDown && F.bDown && F.For > 0.08f)
			{
				++Tally.Steps;
				Tally.Slid += F.Slid;
				Tally.Worst = FMath::Max(Tally.Worst, F.Slid);
			}
			if (!bDown || !F.bDown) { F.Slid = F.For = 0.f; }
			F.bDown = bDown;
			F.Last = At;
		}
	}
	// The camera beside the first man, square to the course, his whole body in it; or back and up for a crowd.
	AZSRaidSoldier* One = GCourse.Men.Num() ? GCourse.Men[0].Who.Get() : nullptr;
	APlayerController* PC = World->GetFirstPlayerController();
	if (One && PC)
	{
		const bool bCrowd = GCourse.Men.Num() > 4;
		const FRotator Way(0.f, GCourse.Way, 0.f);
		const FVector Feet = bCrowd ? GCourse.Origin + Way.RotateVector(FVector(250.f, 0.f, -90.f)) : One->GetFeetLocation();
		const FVector From = Feet + Way.RotateVector(bCrowd ? FVector(900.f, 1000.f, 420.f) : FVector(CVarCourseView.GetValueOnGameThread() == 1 ? -400.f : CVarCourseView.GetValueOnGameThread() == 2 ? 420.f : 20.f, CVarCourseView.GetValueOnGameThread() == 0 ? 400.f : 60.f, 110.f));
		const FTransform At((Feet + FVector(0.f, 0.f, 92.f) - From).Rotation(), From);
		if (!GCourse.Cam.IsValid())
		{
			GCourse.Cam = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), At);
			if (GCourse.Cam.IsValid()) { GCourse.Cam->GetCameraComponent()->SetFieldOfView(55.f); }
		}
		if (GCourse.Cam.IsValid())
		{
			GCourse.Cam->SetActorTransform(At);
			if (PC->GetViewTarget() != GCourse.Cam.Get()) { PC->SetViewTarget(GCourse.Cam.Get()); }
			if (PC->PlayerCameraManager) { PC->PlayerCameraManager->UpdateCamera(0.f); }   // (this frame's place: a picture's hitch would leave him out of it)
		}
		static double NextLog = 0.0;
		if (One->BodyAnim && World->GetTimeSeconds() > NextLog)
		{
			NextLog = World->GetTimeSeconds() + 0.25;
			const ZSMotionMatch::FState& Mm = One->BodyAnim->GetMatch();
			const ZSMotionMatch::FClip* C = ZSMotionMatch::GetClip(Mm.Clip);
			UE_LOG(LogZS, Log, TEXT("Course %.2f: %.0f cm/s, turned %.0f, %s at %.2f, weight %.2f, rate %.2f, stride %.2f, warp %.0f, feet %d, changes %d; hands %.1f %.1f cm off."), T, One->GetVelocity().Size2D(),
				FMath::FindDeltaAngleDegrees(GCourse.Way, static_cast<float>(One->GetActorRotation().Yaw)), C ? *C->Name : TEXT("old legs"), Mm.Time, Mm.Weight, Mm.PlayRate, Mm.Stride, Mm.Warp, Mm.Feet, Mm.Serial,
				One->BodyAnim->GetRightGripGap(), One->BodyAnim->GetLeftGripGap());
		}
	}
	if (T >= FZSSoldierCourse::Length + 0.5f)
	{
		double Ms; int32 Searches;
		ZSMotionMatch::TakeCost(Ms, Searches);
		FZSSoldierCourse::FTally Sum;
		for (int32 i = 0; i < FZSSoldierCourse::PhaseNum - 1; ++i)
		{
			const FZSSoldierCourse::FTally& P = GCourse.Tally[i];
			UE_LOG(LogZS, Log, TEXT("Course result: %s - %d steps, %.1f cm slid a step (worst %.1f), %.1f cm/s of slide while down, a foot down %.0f%% of the time."), FZSSoldierCourse::List()[i].Name, P.Steps,
				P.Slid / FMath::Max(P.Steps, 1), P.Worst, P.Slid / FMath::Max(P.Down, 0.01f), 50.f * P.Down / FMath::Max(P.Time, 0.01f));
			Sum.Steps += P.Steps; Sum.Slid += P.Slid; Sum.Down += P.Down; Sum.Time += P.Time; Sum.Worst = FMath::Max(Sum.Worst, P.Worst);
		}
		UE_LOG(LogZS, Log, TEXT("Course result: ALL, motion match %d, %d men - %d steps, %.1f cm slid a step (worst %.1f), %.1f cm/s; %.2f ms a frame (worst %.1f), the matcher %.3f ms a frame, %d searches."), CVarSoldierMatch.GetValueOnGameThread(),
			GCourse.Men.Num(), Sum.Steps, Sum.Slid / FMath::Max(Sum.Steps, 1), Sum.Worst, Sum.Slid / FMath::Max(Sum.Down, 0.01f), GCourse.FrameTime * 1000.0 / FMath::Max(GCourse.Frames, 1.0), GCourse.WorstFrame * 1000.0,
			Ms / FMath::Max(GCourse.Frames, 1.0), Searches);
		GCourse.bOn = false;   // (the men go back to their own thinking on their next tick; the camera stays till the next course or 0)
	}
}
