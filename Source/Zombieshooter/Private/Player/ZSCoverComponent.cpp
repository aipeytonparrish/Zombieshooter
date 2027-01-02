#include "Player/ZSCoverComponent.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSCameraComponent.h"
#include "Movement/ZSMovementComponent.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Weapons/ZSWeaponBase.h"
#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Engine/World.h"
#include "Engine/Canvas.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "HAL/IConsoleManager.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<int32> CVarCoverFirstPerson(TEXT("zs.Cover.RaidFirstPerson"), 0,
	TEXT("Missions in first person: the crouch button pins him to a wall in reach (1, as it was from the third-person game) or only crouches (0)."));
static TAutoConsoleVariable<float> CVarCoverBackToWall(TEXT("zs.Cover.BackToWall"), 1.f,
	TEXT("Cover stance: 1 = side-on with the back to the wall, looking along it (the classic cover-shooter stance); 0 = square to the wall."));
static TAutoConsoleVariable<float> CVarCoverBackAngle(TEXT("zs.Cover.BackAngle"), 32.f,
	TEXT("Cover: how far the body turns its back to the wall from looking straight along it (degrees; 0 = along the wall, 90 = back flat to it)."));
static TAutoConsoleVariable<float> CVarCoverWallLean(TEXT("zs.Cover.WallLean"), 9.f,
	TEXT("Cover: degrees the spine leans into the wall while settled (the shoulder pressed to it)."));
static TAutoConsoleVariable<float> CVarCoverTurnSpeed(TEXT("zs.Cover.TurnSpeed"), 6.f,
	TEXT("Cover: how quickly the body turns to face along the wall (higher = snappier; 8 before 20 Dec)."));
// Round 4 (20 Dec), the owner: "getting behind cover ... very smooth going into cover and out of cover".
static TAutoConsoleVariable<int32> CVarCoverSmooth(TEXT("zs.Cover.Smooth"), 1,
	TEXT("Cover: 1 = into cover on an eased path - from where he is at the speed he was going, slowing to rest on the wall (the crouch on the way in), a soft step off it on the way out and an eased step out round an edge; 0 = the old straight run in at 900 cm/s and stop dead."));
static TAutoConsoleVariable<float> CVarCoverEnterSpeed(TEXT("zs.Cover.EnterSpeed"), 430.f,
	TEXT("Cover: the slowest pace into cover (cm/s); from a run he keeps his own speed and slows onto the wall."));
static TAutoConsoleVariable<float> CVarCoverThump(TEXT("zs.Cover.Thump"), 0.35f,
	TEXT("Cover: how much of the old jolt the camera takes as he meets the wall (1 = as before 20 Dec, 0 = none)."));
static TAutoConsoleVariable<float> CVarCoverExitPush(TEXT("zs.Cover.ExitPush"), 150.f,
	TEXT("Cover: the push off the wall leaving it (cm/s; it brakes away to a short step)."));
static TAutoConsoleVariable<float> CVarCoverPeekTime(TEXT("zs.Cover.PeekTime"), 0.12f,
	TEXT("Cover: the step out round a high cover's edge and back, eased over about this many seconds (0 = the old straight 520 cm/s)."));
static TAutoConsoleVariable<float> CVarCoverPopSpeed(TEXT("zs.Cover.PopSpeed"), 8.f,
	TEXT("Cover: how quickly he rises over low cover or leans out to aim, and back (12 before 20 Dec: about 0.19 s; 8 is about 0.29 s, the Division 2 pace)."));
static TAutoConsoleVariable<float> CVarCoverSprintReach(TEXT("zs.Cover.SprintReach"), 380.f,
	TEXT("Cover: how far ahead (cm) a wall is taken at a run (480 before 20 Dec: almost 5 m of automatic travel; below 0 = the component's SprintReach)."));
static TAutoConsoleVariable<float> CVarCoverC2CRange(TEXT("zs.Cover.C2CRange"), 1000.f,
	TEXT("Cover to cover: how far (cm) the next cover can be - the cover button held in cover with the camera on it runs him there and into it (0 = off)."));
// Round 5 (motion-r5, 21 Dec).
static TAutoConsoleVariable<float> CVarCoverC2CMarker(TEXT("zs.Cover.C2CMarker"), 1.f,
	TEXT("Cover to cover: settled in cover, a small diamond on the cover the cover button would run him to (and while he runs there); the number is its size (0 = off)."));
static TAutoConsoleVariable<float> CVarCoverCorner(TEXT("zs.Cover.Corner"), 0.6f,
	TEXT("Cover: at the end of a face, pushing on round it for zs.Cover.CornerHold seconds takes him round the corner onto the next face in this many seconds (0 = off: the end is an edge, as before)."));
static TAutoConsoleVariable<float> CVarCoverCornerHold(TEXT("zs.Cover.CornerHold"), 0.3f,
	TEXT("Cover: seconds of pushing into a corner before he goes round it."));

namespace
{
	FVector Flat(const FVector& V) { return FVector(V.X, V.Y, 0.f); }
}

UZSCoverComponent::UZSCoverComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UZSCoverComponent::BeginPlay()
{
	Super::BeginPlay();
}

AZSPlayerCharacter* UZSCoverComponent::GetChar() const
{
	return Cast<AZSPlayerCharacter>(GetOwner());
}

float UZSCoverComponent::FeetZ() const
{
	const AZSPlayerCharacter* C = GetChar();
	return C ? C->GetActorLocation().Z - C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.f;
}

bool UZSCoverComponent::WallAt(const FVector& Origin, const FVector& IntoWall, float Distance, FHitResult& OutHit) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSCover), false, GetOwner());
	if (const AZSPlayerCharacter* C = GetChar())
	{
		if (const UZSWeaponComponent* WC = C->GetWeaponComponent(); WC && WC->GetCurrentWeapon())
		{
			Params.AddIgnoredActor(WC->GetCurrentWeapon());
		}
	}
	// Zombies (or their ragdolls) between you and the wall are looked through, not taken for the wall or its edge.
	for (int32 Try = 0; Try < 4; ++Try)
	{
		if (!GetWorld()->LineTraceSingleByChannel(OutHit, Origin, Origin + IntoWall * Distance, ECC_Pawn, Params))
		{
			return false;
		}
		const AActor* A = OutHit.GetActor();
		if (!A || !(A->IsA<APawn>() || (A->GetOwner() && A->GetOwner()->IsA<APawn>())))
		{
			break;
		}
		Params.AddIgnoredActor(A);
	}
	// Walls only: not slopes or floors.
	return OutHit.bBlockingHit && !Cast<APawn>(OutHit.GetActor()) && FMath::Abs(OutHit.ImpactNormal.Z) < 0.35f;
}

bool UZSCoverComponent::ProbeCover(const FVector& Origin, const FVector& Dir, float Distance, FVector& OutPoint, FVector& OutNormal, float& OutTopZ, bool& bOutLow) const
{
	const float Feet = FeetZ();
	const FVector D = Flat(Dir).GetSafeNormal();
	if (D.IsNearlyZero())
	{
		return false;
	}
	FHitResult Base;
	if (!WallAt(FVector(Origin.X, Origin.Y, Feet + 55.f), D, Distance, Base))
	{
		return false;
	}
	const FVector N = Flat(Base.ImpactNormal).GetSafeNormal();
	if (FVector::DotProduct(N, -D) < 0.45f)
	{
		return false;   // a wall we'd only graze
	}
	const FVector Into = -N;
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Into);
	auto HitsAt = [&](float Height, float Lateral)
	{
		FHitResult H;
		const FVector From = FVector(Base.ImpactPoint.X, Base.ImpactPoint.Y, Feet + Height) + N * 45.f + Right * Lateral;
		return WallAt(From, Into, 70.f, H);
	};
	// Tall and wide enough to hide behind (not a pole, not a kerb).
	if (!HitsAt(80.f, 0.f) || !HitsAt(55.f, -26.f) || !HitsAt(55.f, 26.f))
	{
		return false;
	}
	// Anything reaching HighCoverMin is too tall to shoot over: high cover (stand, step out at the edges).
	bOutLow = !HitsAt(HighCoverMin, 0.f);
	OutTopZ = Feet + 250.f;
	if (bOutLow)
	{
		// Find the top surface just behind the face.
		FHitResult Top;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSCoverTop), false, GetOwner());
		const FVector Above = FVector(Base.ImpactPoint.X, Base.ImpactPoint.Y, Feet + HighCoverMin + 20.f) + Into * 10.f;
		OutTopZ = GetWorld()->LineTraceSingleByChannel(Top, Above, FVector(Above.X, Above.Y, Feet + 20.f), ECC_Pawn, Params) ? Top.ImpactPoint.Z : Feet + 100.f;
		if (OutTopZ - Feet < MinCoverHeight)
		{
			return false;
		}
	}
	OutPoint = Base.ImpactPoint;
	OutNormal = N;
	return true;
}

bool UZSCoverComponent::TryEnterCover(const FVector& PreferredDir)
{
	AZSPlayerCharacter* C = GetChar();
	UZSMovementComponent* Move = C ? C->GetZSMovement() : nullptr;
	if (!C || !Move || State != EZSCoverState::None || !Move->IsMovingOnGround() || Move->IsMantling() || Move->IsRollScripted())
	{
		return false;
	}
	// (In first person the button beside a wall did not crouch: it drew him to the wall, from nearly four metres off at a run, and stood him up against it.)
	if (C->IsRaid() && C->IsFirstPerson() && CVarCoverFirstPerson.GetValueOnGameThread() == 0) { return false; }
	FVector Dir = Flat(PreferredDir).GetSafeNormal();
	if (Dir.IsNearlyZero() && C->GetController())
	{
		Dir = FRotator(0.f, C->GetController()->GetControlRotation().Yaw, 0.f).Vector();
	}
	const bool bFast = Move->IsSprinting() || Move->IsSliding() || Move->Velocity.Size2D() > Move->JogSpeed * 0.9f;
	const float RunReach = CVarCoverSprintReach.GetValueOnGameThread() >= 0.f ? CVarCoverSprintReach.GetValueOnGameThread() : SprintReach;
	const float Dist = (bFast ? RunReach : Reach) + C->GetCapsuleComponent()->GetScaledCapsuleRadius();

	FVector Point = FVector::ZeroVector, Normal = FVector::ForwardVector;
	float TopZ = 0.f;
	bool bIsLow = true;
	bool bFound = false;
	// Straight ahead first, then a little either side (cover a few degrees off the stick still counts).
	for (const float Yaw : { 0.f, -22.f, 22.f, -40.f, 40.f })
	{
		if (bFast && FMath::Abs(Yaw) > 30.f)
		{
			continue;   // at a run only cover you're heading for counts (a slide past a wall stays a slide)
		}
		if (ProbeCover(C->GetActorLocation(), FRotator(0.f, Yaw, 0.f).RotateVector(Dir), Dist, Point, Normal, TopZ, bIsLow))
		{
			bFound = true;
			break;
		}
	}
	if (!bFound)
	{
		return false;
	}
	bLow = bIsLow;
	WallNormal = Normal;
	CoverTopZ = TopZ;
	const float Radius = C->GetCapsuleComponent()->GetScaledCapsuleRadius();
	EnterTarget = FVector(Point.X, Point.Y, C->GetActorLocation().Z) + Normal * (Radius + 3.f);
	EnterSpeedNow = FMath::Max(EnterSpeed, Move->Velocity.Size2D() * 1.05f);
	// Round 4: the eased way in - a curve from where he is to the wall that starts at the speed he was already going toward
	// it and ends at rest against it, over a time set by the distance (zs.Cover.EnterSpeed the slowest pace).
	{
		const FVector Way = Flat(EnterTarget - C->GetActorLocation());
		const float WayLen = Way.Size();
		const float V0 = WayLen > 1.f ? FMath::Max(0.f, static_cast<float>(FVector::DotProduct(Flat(Move->Velocity), Way / WayLen))) : 0.f;
		const float Pace = FMath::Max(FMath::Max(CVarCoverEnterSpeed.GetValueOnGameThread(), 100.f), V0);
		// (An eased curve averages about two thirds of its top speed: the time is stretched to match.)
		EnterDur = FMath::Clamp(WayLen / Pace * 1.4f, 0.18f, 0.75f);
		EnterM0 = WayLen > 1.f ? FMath::Clamp(V0 * EnterDur / WayLen, 0.f, 2.5f) : 0.f;
		EnterStart = C->GetActorLocation();
		EnterT = 0.f;
		// (He turns to look along the wall on the way in, not once he is on it.)
		const FVector Right = FVector::CrossProduct(FVector::UpVector, -Normal);
		const FVector Look = C->GetController() ? C->GetController()->GetControlRotation().Vector() : C->GetActorForwardVector();
		FaceSide = FVector::DotProduct(Look, Right) >= 0.f ? 1.f : -1.f;
	}
	bC2C = false;
	bCornerPath = false;
	StepOutVel = 0.f;
	State = EZSCoverState::Entering;
	StepOut = 0.f;
	PopAlpha = 0.f;
	AwayTime = 0.f;
	C->CancelSprint();
	if (Move->IsSliding())
	{
		Move->HandleCrouchPressed(true);   // ends the slide; we're taking over
	}
	Move->StopMovementImmediately();
	UE_LOG(LogZS, Log, TEXT("Cover: entering %s cover %.0f cm away (top %.0f cm)"), bLow ? TEXT("low") : TEXT("high"),
		FVector::Dist2D(C->GetActorLocation(), EnterTarget), CoverTopZ - FeetZ());
	return true;
}

float UZSCoverComponent::GetFacingYaw() const
{
	const float Style = FMath::Clamp(CVarCoverBackToWall.GetValueOnGameThread(), 0.f, 1.f);
	const FVector Into = -WallNormal;
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Into);
	float Deg = FMath::Clamp(CVarCoverBackAngle.GetValueOnGameThread(), 0.f, 90.f);
	// (With the camera on the side he looks to - facing the wall and the shoulder swapped, say - turning his back to the
	// wall turned him to face the lens. Then he looks straight along the wall, his shoulder pressed to it, instead: a
	// profile. Measured against the wall's own line, not his facing, so it does not rock between the two.)
	if (const APawn* P = Cast<APawn>(GetOwner()))
	{
		if (const APlayerController* PC = Cast<APlayerController>(P->GetController()); PC && PC->PlayerCameraManager)
		{
			const FVector ToCam = Flat(PC->PlayerCameraManager->GetCameraLocation() - P->GetActorLocation()).GetSafeNormal();
			const float CamOnFacingSide = FVector::DotProduct(Right * FaceSide, ToCam);
			Deg = FMath::Lerp(Deg, -8.f, FMath::Clamp((CamOnFacingSide + 0.05f) / 0.3f, 0.f, 1.f));
		}
	}
	const float A = FMath::DegreesToRadians(Deg);
	const FVector Along = (Right * FaceSide * FMath::Cos(A) + WallNormal * FMath::Sin(A)).GetSafeNormal();
	// (Style 0: facing the wall, as before; 1: side-on, back to it.)
	const FVector Face = Style >= 0.999f ? Along : (Style <= 0.001f ? Into : FMath::Lerp(Into, Along, Style).GetSafeNormal());
	return Face.Rotation().Yaw;
}

float UZSCoverComponent::GetWallLean() const
{
	if (State != EZSCoverState::InCover || PopAlpha > 0.3f || bBlindFire || CVarCoverBackToWall.GetValueOnGameThread() < 0.5f)
	{
		return 0.f;
	}
	// Facing along the wall's right, the wall is on the body's left: lean left into it (and the other way round).
	return -FaceSide * FMath::Clamp(CVarCoverWallLean.GetValueOnGameThread(), 0.f, 25.f) * (1.f - PopAlpha);
}

void UZSCoverComponent::Settle()
{
	AZSPlayerCharacter* C = GetChar();
	State = EZSCoverState::InCover;
	const bool bSmooth = CVarCoverSmooth.GetValueOnGameThread() != 0;
	// Face along the wall: toward an edge if there is one close, else the side the camera is already looking. (Smooth:
	// chosen on the way in, so the turn is already under way.)
	if (!bSmooth)
	{
		const FVector Into = -WallNormal;
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Into);
		const FVector Look = C->GetController() ? C->GetController()->GetControlRotation().Vector() : C->GetActorForwardVector();
		FaceSide = FVector::DotProduct(Look, Right) >= 0.f ? 1.f : -1.f;
	}
	SetCrouched(bLow);
	if (UZSMovementComponent* Move = C->GetZSMovement())
	{
		Move->StopMovementImmediately();
		Move->SetCoverSpeedScale(AlongWallSpeedScale);
	}
	// (Round 5: round a corner he stays on the cover - no thump into it.)
	CornerVel = FVector::ZeroVector;
	if (bCornerPath)
	{
		bCornerPath = false;
		return;
	}
	// Thump into the wall (smooth: a touch of it - the owner wants the camera still).
	if (UZSCameraComponent* Cam = C->GetFirstPersonCamera())
	{
		Cam->AddShotPunch((EnterSpeedNow > 1000.f ? 0.9f : 0.5f) * (bSmooth ? FMath::Clamp(CVarCoverThump.GetValueOnGameThread(), 0.f, 1.f) : 1.f));
	}
	if (APlayerController* PC = Cast<APlayerController>(C->GetController()))
	{
		PC->PlayDynamicForceFeedback(EnterSpeedNow > 1000.f ? 0.6f : 0.35f, 0.12f, true, true, true, true);
	}
	static TWeakObjectPtr<USoundBase> Thud;
	if (!Thud.IsValid())
	{
		Thud = LoadObject<USoundBase>(nullptr, TEXT("/Game/InfimaGames/TacticalFPSAnimations/Common/Audio/Melee/A_TFA_Melee_Impact_Cue.A_TFA_Melee_Impact_Cue"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (Thud.IsValid())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Thud.Get(), C->GetActorLocation() - WallNormal * 40.f, 0.45f, 0.7f);
	}
}

void UZSCoverComponent::ForceReset()
{
	if (State == EZSCoverState::Vaulting)
	{
		State = EZSCoverState::None;
		if (AZSPlayerCharacter* C = GetChar(); C && C->GetZSMovement() && C->GetZSMovement()->MovementMode == MOVE_Flying)
		{
			C->GetZSMovement()->SetMovementMode(MOVE_Falling);
		}
		return;
	}
	bC2C = false;
	bNoExitPush = true;   // (no step off the wall: a death or a teleport)
	ExitCover();
	bNoExitPush = false;
}

void UZSCoverComponent::ExitCover()
{
	if (State == EZSCoverState::None || State == EZSCoverState::Vaulting)
	{
		return;
	}
	AZSPlayerCharacter* C = GetChar();
	State = EZSCoverState::None;
	PopAlpha = 0.f;
	bCornerPath = false;
	CornerVel = FVector::ZeroVector;
	CornerHold = 0.f;
	bCornerLatch = false;
	StepOut = 0.f;
	StepOutVel = 0.f;
	bBlindFire = false;
	if (C)
	{
		SetCrouched(false);
		if (UZSMovementComponent* Move = C->GetZSMovement())
		{
			Move->SetCoverSpeedScale(1.f);
			// (Smooth: a soft step off the wall, braked away by the weight, rather than standing up glued to it.)
			if (CVarCoverSmooth.GetValueOnGameThread() != 0 && !bNoExitPush && Move->IsMovingOnGround() && !Move->IsRollScripted())
			{
				Move->Velocity += WallNormal * FMath::Clamp(CVarCoverExitPush.GetValueOnGameThread(), 0.f, 400.f);
			}
		}
	}
}

void UZSCoverComponent::SetCrouched(bool bCrouch)
{
	AZSPlayerCharacter* C = GetChar();
	if (!C)
	{
		return;
	}
	if (bCrouch && !C->bIsCrouched)
	{
		C->Crouch();
	}
	else if (!bCrouch && (C->bIsCrouched || (C->GetCharacterMovement() && C->GetCharacterMovement()->bWantsToCrouch)))
	{
		C->UnCrouch();
	}
}

void UZSCoverComponent::HandleMoveInput(const FVector& WorldInput)
{
	MoveIntent = Flat(WorldInput);
}

bool UZSCoverComponent::TryVault()
{
	AZSPlayerCharacter* C = GetChar();
	if (!C || State != EZSCoverState::InCover || !bLow)
	{
		return false;
	}
	const float Radius = C->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float Half = C->GetDefaultHalfHeight();   // standing height on landing (low cover is vaulted from a crouch)
	const float Feet = FeetZ();
	const FVector Into = -WallNormal;
	const FVector Front = Flat(C->GetActorLocation()) + Into * (Radius + 3.f) + FVector(0.f, 0.f, Feet + 50.f);

	// Far face of the cover: trace back toward us from beyond it.
	FHitResult Back;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSVault), false, C);
	// Only thin cover: the far face must be within MaxThickness of the near one (else this could reach through to the far
	// side of something behind it).
	const float MaxThickness = 110.f;
	const FVector Beyond = Front + Into * MaxThickness;
	if (!GetWorld()->LineTraceSingleByChannel(Back, Beyond, Front, ECC_Pawn, Params) || Cast<APawn>(Back.GetActor()) || Back.bStartPenetrating)
	{
		return false;   // thicker than a vault (or nothing there)
	}
	FVector Land = Back.ImpactPoint + Into * (Radius + 40.f);
	FHitResult Floor;
	if (!GetWorld()->LineTraceSingleByChannel(Floor, FVector(Land.X, Land.Y, CoverTopZ + 60.f), FVector(Land.X, Land.Y, Feet - 160.f), ECC_Pawn, Params))
	{
		return false;
	}
	Land.Z = Floor.ImpactPoint.Z + Half + 3.f;
	if (GetWorld()->OverlapBlockingTestByChannel(Land, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius, Half), Params))
	{
		return false;   // no room on the far side
	}
	// The path itself: up over the top and across must be clear (no overhang, nothing beyond the cover in the way).
	{
		const FCollisionShape Body = FCollisionShape::MakeCapsule(Radius - 4.f, Half - 4.f);
		const float OverZ = FMath::Max(CoverTopZ + Half + 6.f, Land.Z);
		const FVector Start = C->GetActorLocation();
		const FVector Up(Start.X, Start.Y, FMath::Max(Start.Z, OverZ));
		const FVector Across(Land.X, Land.Y, OverZ);
		FHitResult Block;
		if (GetWorld()->SweepSingleByChannel(Block, FVector(Start.X, Start.Y, Start.Z + Half), Up, FQuat::Identity, ECC_Pawn, Body, Params) ||
			GetWorld()->SweepSingleByChannel(Block, Up, Across, FQuat::Identity, ECC_Pawn, Body, Params) ||
			GetWorld()->SweepSingleByChannel(Block, Across, Land, FQuat::Identity, ECC_Pawn, Body, Params))
		{
			if (!Cast<APawn>(Block.GetActor()))
			{
				return false;
			}
		}
	}

	ExitCover();
	UZSMovementComponent* Move = C->GetZSMovement();
	C->UnCrouch();
	Move->StopMovementImmediately();
	Move->SetMovementMode(MOVE_Flying);
	State = EZSCoverState::Vaulting;
	VaultStart = C->GetActorLocation();
	VaultEnd = Land;
	VaultPeakZ = FMath::Max(CoverTopZ + Half * 0.75f, FMath::Max(VaultStart.Z, VaultEnd.Z) + 25.f);
	VaultTimeLeft = VaultTime;
	if (UZSPlayerBodyAnimInstance* Body = C->GetBodyAnim())
	{
		Body->PlayAction(UZSPlayerBodyAnimInstance::EAction::Vault, VaultTime + 0.15f);
	}
	if (APlayerController* PC = Cast<APlayerController>(C->GetController()))
	{
		PC->PlayDynamicForceFeedback(0.35f, 0.1f, true, true, true, true);
	}
	UE_LOG(LogZS, Log, TEXT("Cover: vault %.0f cm over a %.0f cm wall"), FVector::Dist2D(VaultStart, VaultEnd), CoverTopZ - Feet);
	return true;
}

void UZSCoverComponent::UpdateVault(float DeltaTime)
{
	AZSPlayerCharacter* C = GetChar();
	VaultTimeLeft -= DeltaTime;
	const float T = FMath::Clamp(1.f - VaultTimeLeft / FMath::Max(VaultTime, 0.05f), 0.f, 1.f);
	const float E = FMath::InterpEaseInOut(0.f, 1.f, T, 1.6f);
	FVector P = FMath::Lerp(VaultStart, VaultEnd, E);
	// Up over the top, then down: a parabola through the peak at mid-vault.
	const float Lin = FMath::Lerp(VaultStart.Z, VaultEnd.Z, E);
	P.Z = Lin + (VaultPeakZ - FMath::Lerp(VaultStart.Z, VaultEnd.Z, 0.5f)) * 4.f * E * (1.f - E);
	C->SetActorLocation(P, false, nullptr, ETeleportType::None);
	if (T >= 1.f)
	{
		State = EZSCoverState::None;
		if (UZSMovementComponent* Move = C->GetZSMovement())
		{
			Move->SetMovementMode(MOVE_Falling);
			Move->Velocity = Flat(VaultEnd - VaultStart).GetSafeNormal() * 420.f;
		}
	}
}

void UZSCoverComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AZSPlayerCharacter* C = GetChar();
	if (!C || DeltaTime <= 0.f)
	{
		return;
	}
	switch (State)
	{
	case EZSCoverState::Vaulting:
		UpdateVault(DeltaTime);
		break;

	case EZSCoverState::Entering:
	{
		const FVector Loc = C->GetActorLocation();
		if (CVarCoverSmooth.GetValueOnGameThread() != 0)
		{
			// Round 4: along the eased curve - a cubic from where he was (at the speed he had toward the wall) to rest on it.
			EnterT += DeltaTime;
			const float U = FMath::Clamp(EnterT / FMath::Max(EnterDur, 0.01f), 0.f, 1.f);
			const float P = EnterM0 * (U * U * U - 2.f * U * U + U) + (3.f * U * U - 2.f * U * U * U);
			// (Round 5, round a corner: the same easing along a curve bent round a point off the corner.)
			const FVector Want = bCornerPath ? (EnterStart * FMath::Square(1.f - P) + EnterVia * (2.f * P * (1.f - P)) + EnterTarget * FMath::Square(P))
				: EnterStart + (EnterTarget - EnterStart) * P;
			FHitResult Hit;
			C->SetActorLocation(FVector(Want.X, Want.Y, Loc.Z), true, &Hit);
			if (bCornerPath)
			{
				// (The legs step it: the body is given the curve's own speed.)
				CornerVel = DeltaTime > KINDA_SMALL_NUMBER ? Flat(C->GetActorLocation() - Loc) / DeltaTime : FVector::ZeroVector;
			}
			// (Low cover: down into the crouch on the way in, not once there.)
			if (bLow && U > 0.35f)
			{
				SetCrouched(true);
			}
			if (U >= 1.f || (Hit.bBlockingHit && (!bCornerPath || U > 0.8f)))
			{
				Settle();
			}
			break;
		}
		const FVector Delta = Flat(EnterTarget - Loc);
		const float Step = EnterSpeedNow * DeltaTime;
		if (Delta.Size() <= Step + 1.f)
		{
			C->SetActorLocation(FVector(EnterTarget.X, EnterTarget.Y, Loc.Z), true);
			Settle();
			break;
		}
		FHitResult Hit;
		C->SetActorLocation(Loc + Delta.GetSafeNormal() * Step, true, &Hit);
		if (Hit.bBlockingHit)
		{
			Settle();   // something in the way: that's our cover now
		}
		break;
	}

	case EZSCoverState::InCover:
		UpdateInCover(DeltaTime);
		break;

	default:
	{
		if (bC2C)
		{
			UpdateCoverToCover(DeltaTime);
		}
		// Out of cover: is there a wall to take, where you are heading or looking? (The prompt; five times a second.)
		ReachProbeTimer -= DeltaTime;
		if (ReachProbeTimer <= 0.f)
		{
			ReachProbeTimer = 0.2f;
			bCoverInReach = false;
			const UZSMovementComponent* Move = C->GetZSMovement();
			if (State == EZSCoverState::None && Move && Move->IsMovingOnGround() && (!C->IsFirstPerson() || (C->IsRaid() && CVarCoverFirstPerson.GetValueOnGameThread() != 0)))
			{
				FVector Dir = C->GetVelocity().GetSafeNormal2D();
				if (Dir.IsNearlyZero() && C->GetController())
				{
					Dir = FRotator(0.f, C->GetController()->GetControlRotation().Yaw, 0.f).Vector();
				}
				FVector P, N;
				float Top;
				bool bIsLow;
				bCoverInReach = ProbeCover(C->GetActorLocation(), Dir, Reach + C->GetCapsuleComponent()->GetScaledCapsuleRadius(), P, N, Top, bIsLow);
			}
		}
		break;
	}
	}
	// (Round 5: the cover-to-cover marker fades in on a cover in view, and stays on the one he is running to.)
	const bool bMark = bC2C || (State == EZSCoverState::InCover && bC2CPreview && PopAlpha < 0.5f);
	if (!bMark && State != EZSCoverState::InCover)
	{
		bC2CPreview = false;
	}
	C2CMarkAlpha = FMath::FInterpConstantTo(C2CMarkAlpha, bMark ? 1.f : 0.f, DeltaTime, bMark ? 6.f : 4.f);
	MoveIntent = FVector::ZeroVector;
}

void UZSCoverComponent::UpdateInCover(float DeltaTime)
{
	AZSPlayerCharacter* C = GetChar();
	UZSMovementComponent* Move = C->GetZSMovement();
	if (!Move || !Move->IsMovingOnGround())
	{
		ExitCover();
		return;
	}
	const float Radius = C->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float Feet = FeetZ();
	const FVector Loc = C->GetActorLocation();
	const FVector Into = -WallNormal;
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Into);
	const FVector Chest = FVector(Loc.X, Loc.Y, Feet + 55.f);
	const float Probe = Radius + 50.f;

	// ---- Wall contact (follows curved / angled walls; stepped out round an edge it's allowed to lose it) ----
	FHitResult Wall;
	const bool bWall = WallAt(Chest - Right * StepOut, Into, Probe, Wall);
	if (bWall)
	{
		const FVector N = Flat(Wall.ImpactNormal).GetSafeNormal();
		WallNormal = FMath::VInterpNormalRotationTo(WallNormal, N, DeltaTime, 360.f).GetSafeNormal();
		const float Gap = FVector::Dist2D(Wall.ImpactPoint, Chest - Right * StepOut) - Radius - 3.f;
		if (FMath::Abs(StepOut) < 5.f && Gap > 4.f)
		{
			C->SetActorLocation(Loc + Into * FMath::Min(Gap, 400.f * DeltaTime), true);
		}
	}
	else if (FMath::Abs(StepOut) < 5.f)
	{
		ExitCover();
		return;
	}

	// ---- Edges ----
	FHitResult Tmp;
	const bool bWasAtEdge = bAtRightEdge || bAtLeftEdge;
	bAtRightEdge = !WallAt(Chest - Right * StepOut + Right * (Radius + 16.f), Into, Probe + 10.f, Tmp);
	bAtLeftEdge = !WallAt(Chest - Right * StepOut - Right * (Radius + 16.f), Into, Probe + 10.f, Tmp);
	if (bAtRightEdge != bAtLeftEdge)
	{
		EdgeSide = bAtRightEdge ? 1.f : -1.f;
		if (!bWasAtEdge && MoveIntent.IsNearlyZero())
		{
			FaceSide = EdgeSide;   // settled next to an edge: look round it
		}
	}

	// ---- Round 5: where cover to cover would take him now (the HUD's marker), ten times a second ----
	C2CPreviewTimer -= DeltaTime;
	if (C2CPreviewTimer <= 0.f)
	{
		C2CPreviewTimer = 0.1f;
		FVector T, Mark, Via;
		bool bL = false, bV = false;
		bC2CPreview = CVarCoverC2CMarker.GetValueOnGameThread() > 0.f && PopAlpha < 0.5f && FindCoverToCover(T, Mark, bL, bV, Via, false);
		if (bC2CPreview)
		{
			// (Eased toward a new cover rather than jumping, unless it is far from the last.)
			C2CMark = FVector::Dist(Mark, C2CMark) > 300.f || C2CMarkAlpha < 0.05f ? Mark : FMath::Lerp(C2CMark, Mark, 0.6f);
		}
	}

	// ---- Height can change along a wall (sandbags next to a truck) ----
	ReprobeTimer -= DeltaTime;
	if (ReprobeTimer <= 0.f && FMath::Abs(StepOut) < 5.f)
	{
		ReprobeTimer = 0.15f;
		FVector P, N;
		float Top;
		bool bNowLow;
		if (ProbeCover(Loc, Into, Probe, P, N, Top, bNowLow))
		{
			bLow = bNowLow;
			CoverTopZ = Top;
		}
	}

	// ---- Aim / blind fire ----
	const UZSWeaponComponent* WC = C->GetWeaponComponent();
	const bool bTrigger = WC && WC->IsTriggerHeld();
	// First person: pulling the trigger pops you up / out too (blind fire from the eye would only hit the cover).
	const bool bFP = C->IsFirstPerson();
	const bool bAim = WC && WC->GetCurrentWeapon() && (WC->IsADSHeld() || (bFP && bTrigger));
	bBlindFire = !bFP && bTrigger && !bAim && (bLow || IsAtEdge());
	PopAlpha = FMath::FInterpTo(PopAlpha, bAim ? 1.f : 0.f, DeltaTime, CVarCoverSmooth.GetValueOnGameThread() != 0 ? FMath::Clamp(CVarCoverPopSpeed.GetValueOnGameThread(), 2.f, 30.f) : 12.f);
	if (bLow)
	{
		SetCrouched(!bAim);   // pop up over the top to aim
	}
	else
	{
		SetCrouched(false);
	}
	// High cover: aiming at an edge steps out round it, and back in on release.
	const float WantStep = (!bLow && bAim && (IsAtEdge() || FMath::Abs(StepOut) > 5.f)) ? EdgeSide * StepOutDistance : 0.f;
	const float PeekTime = FMath::Clamp(CVarCoverPeekTime.GetValueOnGameThread(), 0.f, 0.6f);
	if (CVarCoverSmooth.GetValueOnGameThread() != 0 && PeekTime > 0.01f && (!FMath::IsNearlyEqual(StepOut, WantStep, 0.5f) || FMath::Abs(StepOutVel) > 5.f))
	{
		// Round 4: eased out round the edge and back in (a critically damped spring: no start or stop with a jolt).
		float S = StepOut, SV = StepOutVel;
		// (In short steps: the spring's approximation holds below half its time, and a long frame still covers its time.)
		for (float Left = FMath::Min(DeltaTime, 0.5f); Left > KINDA_SMALL_NUMBER; Left -= PeekTime * 0.45f)
		{
			FMath::CriticallyDampedSmoothing(S, SV, WantStep, 0.f, FMath::Min(Left, PeekTime * 0.45f), PeekTime);
		}
		const float Delta = S - StepOut;
		FHitResult Hit;
		C->SetActorLocation(C->GetActorLocation() + Right * Delta, true, &Hit);
		StepOut += Hit.bBlockingHit ? Delta * Hit.Time : Delta;
		StepOutVel = Hit.bBlockingHit ? 0.f : SV;
		if (Hit.bBlockingHit && WantStep == 0.f)
		{
			StepOut = 0.f;
		}
		if (FMath::IsNearlyEqual(StepOut, WantStep, 0.5f) && FMath::Abs(StepOutVel) < 5.f)
		{
			StepOutVel = 0.f;
		}
	}
	else if (!FMath::IsNearlyEqual(StepOut, WantStep, 0.5f))
	{
		const float Delta = FMath::Clamp(WantStep - StepOut, -520.f * DeltaTime, 520.f * DeltaTime);
		FHitResult Hit;
		C->SetActorLocation(C->GetActorLocation() + Right * Delta, true, &Hit);
		StepOut += Hit.bBlockingHit ? Delta * Hit.Time : Delta;
		if (Hit.bBlockingHit)
		{
			StepOut = WantStep == 0.f ? 0.f : StepOut;
		}
	}

	// ---- Moving along the wall; pushing away leaves ----
	// (Round 5: just round a corner, the stick held as it was is ignored until let go or moved more than 45 degrees.)
	if (bCornerLatch && (MoveIntent.SizeSquared() < 0.04f || FVector::DotProduct(MoveIntent.GetSafeNormal(), CornerLatchDir) < 0.7f))
	{
		bCornerLatch = false;
	}
	const FVector Input = bCornerLatch ? FVector::ZeroVector : MoveIntent;
	if (Input.SizeSquared() > 0.04f && FMath::Abs(StepOut) < 5.f)
	{
		const FVector In = Input.GetClampedToMaxSize(1.f);
		const float Away = FVector::DotProduct(In, WallNormal);
		const float Along = FVector::DotProduct(In, Right);
		if (Away > 0.6f && FMath::Abs(Along) < 0.55f)
		{
			AwayTime += DeltaTime;
			if (AwayTime > 0.22f)
			{
				ExitCover();
				return;
			}
		}
		else
		{
			AwayTime = 0.f;
		}
		const bool bBlocked = (Along > 0.f && bAtRightEdge) || (Along < 0.f && bAtLeftEdge);
		if (FMath::Abs(Along) > 0.2f)
		{
			FaceSide = FMath::Sign(Along);   // (turns to look the way he is moving, even against an edge)
		}
		// (Round 5: held on into the edge, he goes round the corner, if the cover has one - zs.Cover.Corner.)
		CornerHold = bBlocked && FMath::Abs(Along) > 0.5f && PopAlpha < 0.3f ? CornerHold + DeltaTime : 0.f;
		if (CornerHold > FMath::Clamp(CVarCoverCornerHold.GetValueOnGameThread(), 0.f, 2.f) && TryCornerTurn(FMath::Sign(Along)))
		{
			return;
		}
		if (CornerHold > 1.5f)
		{
			CornerHold = -10.f;   // (no corner there: not tried again every frame while he leans on the edge)
		}
		if (FMath::Abs(Along) > 0.2f && !bBlocked)
		{
			C->AddMovementInput(Right * FMath::Sign(Along), FMath::Abs(Along));
		}
	}
	else
	{
		AwayTime = 0.f;
	}
}

bool UZSCoverComponent::TryCoverToCover()
{
	// Round 4: cover to cover - the cover the camera looks at, within zs.Cover.C2CRange, run to and taken (the move a
	// cover shooter is built round). (Round 5: the search is FindCoverToCover, shared with the HUD's marker.)
	AZSPlayerCharacter* C = GetChar();
	UZSMovementComponent* Move = C ? C->GetZSMovement() : nullptr;
	FVector Target, Mark, Via;
	bool bIsLow = false, bVia = false;
	if (!C || !Move || !FindCoverToCover(Target, Mark, bIsLow, bVia, Via, true))
	{
		return false;
	}
	C2CTarget = Target;
	bC2CVia = bVia;
	C2CVia = Via;
	C2CMark = Mark;
	C2CDir = Flat(C2CTarget - C->GetActorLocation()).GetSafeNormal();
	C2CTime = 0.f;
	ExitCover();
	bC2C = true;
	Move->SetSprintInput(true);
	UE_LOG(LogZS, Log, TEXT("Cover to cover: %s cover %.0f cm away."), bIsLow ? TEXT("low") : TEXT("high"), FVector::Dist2D(C->GetActorLocation(), C2CTarget));
	return true;
}

bool UZSCoverComponent::FindCoverToCover(FVector& OutTarget, FVector& OutMark, bool& bOutLow, bool& bOutVia, FVector& OutVia, bool bLog) const
{
	// Not straight back into this wall; the next cover must be a good step away, and the way there clear for his body
	// (not through this wall's end).
	AZSPlayerCharacter* C = GetChar();
	const UZSMovementComponent* Move = C ? C->GetZSMovement() : nullptr;
	const float Range = CVarCoverC2CRange.GetValueOnGameThread();
	if (!C || !Move || Range < 200.f || State != EZSCoverState::InCover || !C->GetController())
	{
		return false;
	}
	const FVector Look = FRotator(0.f, C->GetController()->GetControlRotation().Yaw, 0.f).Vector();
	if (FVector::DotProduct(Look, WallNormal) < -0.85f)
	{
		return false;
	}
	FVector P, N;
	float Top;
	bool bIsLow;
	// (From a little off this wall, so the probe does not find it again.)
	const FVector From = C->GetActorLocation() + WallNormal * 30.f;
	if (!ProbeCover(From, Look, Range, P, N, Top, bIsLow) || FVector::Dist2D(P, C->GetActorLocation()) < 180.f)
	{
		return false;
	}
	const float Radius = C->GetCapsuleComponent()->GetScaledCapsuleRadius();
	OutTarget = FVector(P.X, P.Y, C->GetActorLocation().Z) + N * (Radius + 25.f);
	OutMark = FVector(P.X, P.Y, FMath::Min(Top, FeetZ() + 120.f)) + N * 4.f;
	bOutLow = bIsLow;
	bOutVia = false;
	OutVia = FVector::ZeroVector;
	{
		const float HalfH = C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector Start = C->GetActorLocation() + FVector(0.f, 0.f, HalfH * 0.25f);
		const FVector End(OutTarget.X, OutTarget.Y, Start.Z);
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSCoverToCover), false, C);
		FCollisionObjectQueryParams Objects;
		Objects.AddObjectTypesToQuery(ECC_WorldStatic);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		const FCollisionShape Body = FCollisionShape::MakeCapsule(Radius * 0.9f, HalfH * 0.7f);
		auto Clear = [&](const FVector& A, const FVector& B) { return !GetWorld()->SweepTestByObjectType(A, B, FQuat::Identity, Objects, Body, Q); };
		if (!Clear(Start, End))
		{
			// Blocked - most often by this cover's own end: round it first. Along the wall toward the target's side to
			// where it stops, then on past by a body's width, and from there the straight run.
			const FVector Into = -WallNormal;
			const FVector Right = FVector::CrossProduct(FVector::UpVector, Into);
			const float Side = FVector::DotProduct(End - Start, Right) >= 0.f ? 1.f : -1.f;
			const FVector Chest(Start.X, Start.Y, FeetZ() + 55.f);
			float EdgeAt = -1.f;
			FHitResult Tmp;
			for (float D = 20.f; D <= 400.f; D += 20.f)
			{
				if (!WallAt(Chest + Right * Side * D, Into, Radius + 50.f, Tmp))
				{
					EdgeAt = D;
					break;
				}
			}
			const FVector Via = Start + Right * Side * (EdgeAt + Radius + 25.f);
			if (EdgeAt < 0.f || !Clear(Start, Via) || !Clear(Via, End))
			{
				if (bLog)
				{
					UE_LOG(LogZS, Log, TEXT("Cover to cover: the way to the cover %.0f cm off is blocked."), FVector::Dist2D(Start, End));
				}
				return false;
			}
			bOutVia = true;
			OutVia = FVector(Via.X, Via.Y, C->GetActorLocation().Z);
		}
	}
	return true;
}

void UZSCoverComponent::DrawCoverToCoverMarker(UCanvas* Canvas, float Scale) const
{
	// Round 5: a small diamond on the cover the cover button would take him to (and while he runs there) - the Division 2
	// study's cover-to-cover line, cut down to a mark: the camera on a cover says where he will go before he goes.
	const float Show = CVarCoverC2CMarker.GetValueOnGameThread();
	const APawn* P = Cast<APawn>(GetOwner());
	const APlayerController* PC = P ? Cast<APlayerController>(P->GetController()) : nullptr;
	if (!Canvas || !PC || Show <= 0.f || C2CMarkAlpha <= 0.02f)
	{
		return;
	}
	FVector2D At;
	if (!PC->ProjectWorldLocationToScreen(C2CMark, At, true))
	{
		return;
	}
	const float S = 8.f * Scale * FMath::Clamp(Show, 0.5f, 2.f);
	const float T = FMath::Max(1.5f, 2.f * Scale);
	const FLinearColor Bone(0.93f, 0.89f, 0.78f, 0.85f * C2CMarkAlpha);
	const FLinearColor Shade(0.f, 0.f, 0.f, 0.45f * C2CMarkAlpha);
	const FVector2D Up(0.f, -S), Dn(0.f, S), Lf(-S, 0.f), Rt(S, 0.f);
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		// (A dark outline first, then the mark: it reads on sand and on sky alike.)
		const FVector2D O = Pass == 0 ? FVector2D(1.f, 1.f) * Scale : FVector2D::ZeroVector;
		const FLinearColor Col = Pass == 0 ? Shade : Bone;
		Canvas->K2_DrawLine(At + O + Up, At + O + Rt, T, Col);
		Canvas->K2_DrawLine(At + O + Rt, At + O + Dn, T, Col);
		Canvas->K2_DrawLine(At + O + Dn, At + O + Lf, T, Col);
		Canvas->K2_DrawLine(At + O + Lf, At + O + Up, T, Col);
		// (Under it, a short tick down to the ground side: "there".)
		Canvas->K2_DrawLine(At + O + Dn * 1.5f, At + O + Dn * 2.4f, T, Col);
	}
}

bool UZSCoverComponent::TryCornerTurn(float Side)
{
	// Round 5: at the end of this face, pushing on round it - onto the cover's next face, round the corner on a curve
	// (the eased way in, bent round a control point off the corner), still low behind low cover. The Division 2 study:
	// about 0.6 s; a thin wall's end (no face round it) stays an edge.
	AZSPlayerCharacter* C = GetChar();
	UZSMovementComponent* Move = C ? C->GetZSMovement() : nullptr;
	const float Time = CVarCoverCorner.GetValueOnGameThread();
	if (!C || !Move || Time <= 0.f || State != EZSCoverState::InCover || FMath::Abs(StepOut) > 5.f || CVarCoverSmooth.GetValueOnGameThread() == 0)
	{
		return false;
	}
	const float Radius = C->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float HalfH = C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Loc = C->GetActorLocation();
	const FVector Into = -WallNormal;
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Into);
	const FVector Chest(Loc.X, Loc.Y, FeetZ() + 55.f);
	FHitResult Tmp;
	// Where this face ends (from the body's middle).
	float EdgeAt = -1.f;
	for (float D = 0.f; D <= Radius + 40.f; D += 6.f)
	{
		if (!WallAt(Chest + Right * Side * D, Into, Radius + 50.f, Tmp))
		{
			EdgeAt = D;
			break;
		}
	}
	if (EdgeAt < 0.f)
	{
		return false;
	}
	// The wall's own line here, and the corner on it.
	FHitResult Here;
	if (!WallAt(Chest, Into, Radius + 50.f, Here))
	{
		return false;
	}
	const FVector Corner = FVector(Here.ImpactPoint.X, Here.ImpactPoint.Y, Chest.Z) + Right * Side * EdgeAt;
	// The next face: from past the corner, a little way along the cover's depth, back toward it.
	const FVector Past = Corner + Right * Side * (Radius + 30.f) + Into * (Radius + 20.f);
	FHitResult Face;
	if (!WallAt(Past, -Right * Side, Radius + 70.f, Face))
	{
		return false;
	}
	const FVector FaceN = Flat(Face.ImpactNormal).GetSafeNormal();
	if (FVector::DotProduct(FaceN, Right * Side) < 0.75f)
	{
		return false;   // (not a square corner: a slanted end stays an edge)
	}
	const FVector Target = FVector(Face.ImpactPoint.X, Face.ImpactPoint.Y, Loc.Z) + FaceN * (Radius + 3.f);
	// (The control point off the corner, far enough out that the curve clears it with the body's width.)
	const FVector Via = FVector(Corner.X, Corner.Y, Loc.Z) + (Right * Side + WallNormal) * (Radius + 30.f);
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSCoverCorner), false, C);
		FCollisionObjectQueryParams Objects;
		Objects.AddObjectTypesToQuery(ECC_WorldStatic);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		const FCollisionShape Body = FCollisionShape::MakeCapsule(Radius * 0.85f, HalfH * 0.6f);
		const FVector Lift(0.f, 0.f, HalfH * 0.3f);
		const FVector Mid1 = (Loc + Via) * 0.5f, Mid2 = (Via + Target) * 0.5f;
		if (GetWorld()->SweepTestByObjectType(Loc + Lift, Mid1 + Lift, FQuat::Identity, Objects, Body, Q)
			|| GetWorld()->SweepTestByObjectType(Mid1 + Lift, Mid2 + Lift, FQuat::Identity, Objects, Body, Q)
			|| GetWorld()->SweepTestByObjectType(Mid2 + Lift, Target + Lift, FQuat::Identity, Objects, Body, Q))
		{
			UE_LOG(LogZS, Log, TEXT("Cover corner: the way round is blocked."));
			return false;
		}
	}
	// Onto the next face: the eased way in, bent round the corner, looking on the way he goes.
	FVector P2, N2;
	float Top2;
	bool bLow2;
	if (ProbeCover(Target, -FaceN, Radius + 50.f, P2, N2, Top2, bLow2))
	{
		bLow = bLow2;
		CoverTopZ = Top2;
	}
	const FVector OldInto = Into;
	WallNormal = FaceN;
	const FVector NewRight = FVector::CrossProduct(FVector::UpVector, -FaceN);
	FaceSide = FVector::DotProduct(OldInto, NewRight) >= 0.f ? 1.f : -1.f;
	EnterStart = Loc;
	EnterTarget = Target;
	EnterVia = Via;
	bCornerPath = true;
	EnterT = 0.f;
	EnterDur = FMath::Clamp(Time, 0.2f, 1.5f);
	EnterM0 = 0.f;
	EnterSpeedNow = 0.f;
	StepOut = 0.f;
	StepOutVel = 0.f;
	PopAlpha = 0.f;
	AwayTime = 0.f;
	CornerHold = 0.f;
	bCornerLatch = !MoveIntent.IsNearlyZero();
	CornerLatchDir = MoveIntent.GetSafeNormal();
	State = EZSCoverState::Entering;
	Move->StopMovementImmediately();
	UE_LOG(LogZS, Log, TEXT("Cover corner: round the %s end onto the next face (%s cover), %.2f s."), Side > 0.f ? TEXT("right") : TEXT("left"), bLow ? TEXT("low") : TEXT("high"), EnterDur);
	return true;
}

void UZSCoverComponent::UpdateCoverToCover(float DeltaTime)
{
	AZSPlayerCharacter* C = GetChar();
	UZSMovementComponent* Move = C ? C->GetZSMovement() : nullptr;
	C2CTime += DeltaTime;
	const FVector To = C ? Flat(C2CTarget - C->GetActorLocation()) : FVector::ZeroVector;
	const float Dist = To.Size();
	// (Given up if it takes too long, he leaves the ground, rolls, or is steered well away from it.)
	const bool bSteeredOff = C2CTime > 0.3f && Move && Move->Velocity.Size2D() > 100.f && !bC2CVia && FVector::DotProduct(Move->Velocity.GetSafeNormal2D(), To.GetSafeNormal()) < -0.2f;
	if (!C || !Move || !Move->IsMovingOnGround() || Move->IsRollScripted() || C2CTime > 4.f || bSteeredOff)
	{
		bC2C = false;
		if (C) { C->CancelSprint(); }
		return;
	}
	// Close enough: into it, from the run (the eased way in takes the speed on).
	if (Dist < 140.f)
	{
		bC2C = false;
		C->CancelSprint();
		TryEnterCover(To.GetSafeNormal());
		return;
	}
	// (Round the end of the cover he left first, if that is the way.)
	if (bC2CVia)
	{
		const FVector ToVia = Flat(C2CVia - C->GetActorLocation());
		if (ToVia.Size() > 50.f)
		{
			C->AddMovementInput(ToVia.GetSafeNormal(), 1.f);
			return;
		}
		bC2CVia = false;
	}
	C->AddMovementInput(To / Dist, 1.f);
}

// Round 5 (motion-r5), tests: "zs.Dev.CoverBox [1 = high]" - a box of cover 1.1 m ahead, 1.2 m deep, its right end 40 cm
// right of his centre line (a corner to go round: zs.Cover.Corner), and a second box 5 m to his right (the cover-to-cover
// marker, with the view turned toward it). Plain engine cubes; nothing is saved.
static FAutoConsoleCommandWithWorldAndArgs GZSDevCoverBox(TEXT("zs.Dev.CoverBox"),
	TEXT("Tests: two boxes of cover by the player - one ahead with a corner to go round, one off to the right (1 = high cover)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		APawn* P = PC ? PC->GetPawn() : nullptr;
		const UCapsuleComponent* Cap = P ? P->FindComponentByClass<UCapsuleComponent>() : nullptr;
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!P || !Cap || !Cube)
		{
			return;
		}
		const float H = Args.Num() > 0 && FCString::Atoi(*Args[0]) != 0 ? 220.f : 105.f;
		const FRotator Yaw(0.f, PC->GetControlRotation().Yaw, 0.f);
		const FVector Fwd = Yaw.Vector(), Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
		const FVector Feet = P->GetActorLocation() - FVector(0.f, 0.f, Cap->GetScaledCapsuleHalfHeight());
		auto Box = [&](const FVector& Base, const FVector& Size)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Base + FVector(0.f, 0.f, Size.Z * 0.5f - 10.f), Yaw, Params))
			{
				A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
				A->GetStaticMeshComponent()->SetStaticMesh(Cube);
				A->SetActorScale3D(Size / 100.f);
			}
		};
		Box(Feet + Fwd * (110.f + 60.f) + Right * (40.f - 120.f), FVector(120.f, 240.f, H + 10.f));
		Box(Feet + Fwd * 120.f + Right * 520.f, FVector(160.f, 160.f, H + 10.f));
		UE_LOG(LogZS, Log, TEXT("Dev: cover boxes (%.0f cm) ahead and to the right."), H);
	}));

// Round 5 (motion-r5), tests: "zs.Dev.Stairs [rise cm = 17] [steps = 6]" - a flight of steps 1.5 m ahead (30 cm treads,
// 2 m wide), a 2 m landing, and steps down the far side, all in a line the way the view faces: one walk goes up and
// down (the feet IK and zs.Move.StepSmooth). Plain engine cubes; nothing is saved.
static FAutoConsoleCommandWithWorldAndArgs GZSDevStairs(TEXT("zs.Dev.Stairs"),
	TEXT("Tests: a flight of steps up, a landing and steps down, ahead of the player ([rise cm = 17] [steps = 6])."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		APawn* P = PC ? PC->GetPawn() : nullptr;
		const UCapsuleComponent* Cap = P ? P->FindComponentByClass<UCapsuleComponent>() : nullptr;
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!P || !Cap || !Cube)
		{
			return;
		}
		const float Rise = FMath::Clamp(Args.Num() > 0 ? FCString::Atof(*Args[0]) : 17.f, 5.f, 40.f);
		const int32 N = FMath::Clamp(Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 6, 1, 20);
		const float Tread = 30.f, Width = 200.f, Start = 150.f, Landing = 200.f;
		const FRotator Yaw(0.f, PC->GetControlRotation().Yaw, 0.f);
		const FVector Fwd = Yaw.Vector();
		const FVector Feet = P->GetActorLocation() - FVector(0.f, 0.f, Cap->GetScaledCapsuleHalfHeight());
		auto Box = [&](float Along, float Depth, float Height)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FVector Size(Depth, Width, Height + 10.f);
			if (AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Feet + Fwd * Along + FVector(0.f, 0.f, Size.Z * 0.5f - 10.f), Yaw, Params))
			{
				A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
				A->GetStaticMeshComponent()->SetStaticMesh(Cube);
				A->SetActorScale3D(Size / 100.f);
			}
		};
		for (int32 i = 0; i < N; ++i)
		{
			Box(Start + Tread * (i + 0.5f), Tread, Rise * (i + 1));
		}
		Box(Start + Tread * N + Landing * 0.5f, Landing, Rise * N);
		for (int32 i = 0; i < N - 1; ++i)
		{
			Box(Start + Tread * N + Landing + Tread * (i + 0.5f), Tread, Rise * (N - 1 - i));
		}
		UE_LOG(LogZS, Log, TEXT("Dev: stairs, %d steps of %.0f cm up and down, %.0f cm ahead."), N, Rise, Start);
	}));
