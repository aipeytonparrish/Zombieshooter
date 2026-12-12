#include "Player/ZSCoverComponent.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSCameraComponent.h"
#include "Movement/ZSMovementComponent.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Weapons/ZSWeaponBase.h"
#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Engine/World.h"
#include "Zombieshooter.h"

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
	if (!C || !Move || State != EZSCoverState::None || !Move->IsMovingOnGround() || Move->IsMantling())
	{
		return false;
	}
	FVector Dir = Flat(PreferredDir).GetSafeNormal();
	if (Dir.IsNearlyZero() && C->GetController())
	{
		Dir = FRotator(0.f, C->GetController()->GetControlRotation().Yaw, 0.f).Vector();
	}
	const bool bFast = Move->IsSprinting() || Move->IsSliding() || Move->Velocity.Size2D() > Move->JogSpeed * 0.9f;
	const float Dist = (bFast ? SprintReach : Reach) + C->GetCapsuleComponent()->GetScaledCapsuleRadius();

	FVector Point, Normal;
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

void UZSCoverComponent::Settle()
{
	AZSPlayerCharacter* C = GetChar();
	State = EZSCoverState::InCover;
	SetCrouched(bLow);
	if (UZSMovementComponent* Move = C->GetZSMovement())
	{
		Move->StopMovementImmediately();
		Move->SetCoverSpeedScale(AlongWallSpeedScale);
	}
	// Thump into the wall.
	if (UZSCameraComponent* Cam = C->GetFirstPersonCamera())
	{
		Cam->AddShotPunch(EnterSpeedNow > 1000.f ? 0.9f : 0.5f);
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
	ExitCover();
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
	StepOut = 0.f;
	bBlindFire = false;
	if (C)
	{
		SetCrouched(false);
		if (UZSMovementComponent* Move = C->GetZSMovement())
		{
			Move->SetCoverSpeedScale(1.f);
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
		break;
	}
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
	bAtRightEdge = !WallAt(Chest - Right * StepOut + Right * (Radius + 16.f), Into, Probe + 10.f, Tmp);
	bAtLeftEdge = !WallAt(Chest - Right * StepOut - Right * (Radius + 16.f), Into, Probe + 10.f, Tmp);
	if (bAtRightEdge != bAtLeftEdge)
	{
		EdgeSide = bAtRightEdge ? 1.f : -1.f;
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
	PopAlpha = FMath::FInterpTo(PopAlpha, bAim ? 1.f : 0.f, DeltaTime, 12.f);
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
	if (!FMath::IsNearlyEqual(StepOut, WantStep, 0.5f))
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
	const FVector Input = MoveIntent;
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
