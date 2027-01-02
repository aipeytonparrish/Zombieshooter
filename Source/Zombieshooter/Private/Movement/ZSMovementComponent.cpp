#include "Movement/ZSMovementComponent.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"
#include "Zombieshooter.h"
#include "NavigationSystem.h"
#include "NavigationData.h"
#include "Rounds/ZSGameMode_Survival.h"

static TAutoConsoleVariable<float> CVarZSPace(TEXT("zs.Pace"), 0.8f,
	TEXT("Overall game pace: player and zombie speeds and spawn rate (1 = the old pace; takes effect on the next level load)."));

float ZSGamePace()
{
	return FMath::Clamp(CVarZSPace.GetValueOnGameThread(), 0.4f, 1.5f);
}

// Round 4 (20 Dec), the owner: "more weight ... more mature and masculine"; "roll a little further and it should last a
// little longer". All read live, so a test can set the old values (A) and the new (B) in one run.
static TAutoConsoleVariable<float> CVarMoveWeight(TEXT("zs.Move.Weight"), 1.f,
	TEXT("Mission: 1 = the heavier ground movement - starts, stops and changes of direction each take their time (zs.Move.StartTime, StopTime, TurnTime, SprintBuild); 0 = the engine's quick model, as before 20 Dec."));
static TAutoConsoleVariable<float> CVarMoveStartTime(TEXT("zs.Move.StartTime"), 0.34f,
	TEXT("Mission: seconds from standing to a full jog (0.1 before 20 Dec)."));
static TAutoConsoleVariable<float> CVarMoveSprintBuild(TEXT("zs.Move.SprintBuild"), 0.45f,
	TEXT("Mission: seconds from a jog up to a full sprint."));
static TAutoConsoleVariable<float> CVarMoveStopTime(TEXT("zs.Move.StopTime"), 0.3f,
	TEXT("Mission: seconds from a full jog to standing once the stick is let go (about 0.07 before 20 Dec: he stopped dead)."));
static TAutoConsoleVariable<float> CVarMoveTurnTime(TEXT("zs.Move.TurnTime"), 0.22f,
	TEXT("Mission: how quickly a jog bends to a new direction - the time the sideways push takes to reach jog speed (lower = sharper turns)."));
static TAutoConsoleVariable<int32> CVarRollLegacy(TEXT("zs.Roll.Legacy"), 0,
	TEXT("1 = the old dodge: a 0.16 s dash of about 1.9 m with the roll animation playing on after it; 0 = the roll carries him along the roll clip's own travel for its whole length (zs.Roll.Time, zs.Roll.Distance)."));
static TAutoConsoleVariable<float> CVarRollDistance(TEXT("zs.Roll.Distance"), 360.f,
	TEXT("The roll's ground covered (cm), over zs.Roll.Time (the old dash covered about 190-220; the roll clips' own roots cover 362, so at 360 the hands and feet stay put)."));
static TAutoConsoleVariable<float> CVarRollSteer(TEXT("zs.Roll.Steer"), 40.f,
	TEXT("Degrees a second the stick can bend a roll while it lasts (0 = a straight line)."));
static TAutoConsoleVariable<float> CVarRollRecover(TEXT("zs.Roll.Recover"), 0.8f,
	TEXT("The share of the roll after which the stick has him again (the rest of the get-up blends into the run)."));
static TAutoConsoleVariable<int32> CVarRollUseClip(TEXT("zs.Roll.UseClip"), 1,
	TEXT("1 = the roll's speed follows the roll clip's own root travel (hands and feet stay put on the ground); 0 = a smooth push-off-and-ease curve."));
// Round 5 (motion-r5, 21 Dec): the sprint's directions and the plant on a reversal - the mission's player.
static TAutoConsoleVariable<float> CVarMoveSprintSide(TEXT("zs.Move.SprintSide"), 0.85f,
	TEXT("Mission: the sprint's speed with the stick out to the side of the body (0.9 before 21 Dec; the Division 2 study's 0.85)."));
static TAutoConsoleVariable<float> CVarMoveSprintBack(TEXT("zs.Move.SprintBack"), 0.f,
	TEXT("Mission: the sprint's speed with the stick behind the body; 0 = no backward sprint, it falls to the jog (0.65 before 21 Dec)."));
static TAutoConsoleVariable<FString> CVarMovePivot(TEXT("zs.Move.Pivot"), TEXT("120 1.7"),
	TEXT("Mission: the plant on a sharp change of direction - with the stick more than A degrees off the way he is going, he brakes B times as hard as a stop (a short dip in speed, then he drives out the new way; 1 = as a stop, as before 21 Dec)."));
static TAutoConsoleVariable<float> CVarMoveStepSmooth(TEXT("zs.Move.StepSmooth"), 0.1f,
	TEXT("The player: a step up or down (stairs, rubble, a kerb) the capsule takes in one frame, the body takes over this long (s): the body is held where it was and eased after (0 = off: the body pops with the capsule, as before 21 Dec)."));

namespace ZSMovement
{
	static FVector Flatten(const FVector& V)
	{
		return FVector(V.X, V.Y, 0.f);
	}

	static const TCHAR* ModeName(EZSCustomMovementMode Mode)
	{
		switch (Mode)
		{
		case EZSCustomMovementMode::Slide:   return TEXT("Slide");
		case EZSCustomMovementMode::WallRun: return TEXT("WallRun");
		case EZSCustomMovementMode::Mantle:  return TEXT("Mantle");
		default:                             return TEXT("Custom");
		}
	}
}

UZSMovementComponent::UZSMovementComponent()
{
	// Base character tuning for a fast, responsive FPS.
	NavAgentProps.bCanCrouch = true;
	NavAgentProps.bCanJump = true;
	bCanWalkOffLedgesWhenCrouching = true;
	bOrientRotationToMovement = false;

	MaxWalkSpeed = JogSpeed;
	MaxWalkSpeedCrouched = CrouchSpeed;
	MaxAcceleration = 3200.f;
	BrakingDecelerationWalking = 2800.f;
	GroundFriction = 8.f;
	BrakingDecelerationFalling = 0.f;
	FallingLateralFriction = 0.f;
	AirControl = ZSAirControl;
	AirControlBoostMultiplier = 1.f;
	AirControlBoostVelocityThreshold = 0.f;

	GravityScale = 1.5f;
	JumpZVelocity = 650.f;
	MaxStepHeight = 45.f;
	SetWalkableFloorAngle(46.f);

	SetCrouchedHalfHeight(52.f);
	PerchRadiusThreshold = 0.f;
}

void UZSMovementComponent::InitializeComponent()
{
	Super::InitializeComponent();
	// Everything that moves the player scales with the game's pace (owner: the game felt ~20% too fast).
	const float Pace = ZSGamePace();
	JogSpeed *= Pace;
	SprintSpeed *= Pace;
	CrouchSpeed *= Pace;
	SlideMinEnterSpeed *= Pace;
	SlideMinSpeed *= Pace;
	SlideEnterBoost *= Pace;
	SlideMaxSpeed *= Pace;
	SlideSteerAcceleration *= Pace;
	DiveSpeed *= Pace;
	DashSpeed *= Pace;
	DashExitSpeed *= Pace;
	SlideHopBoost *= Pace;
	MantleExitSpeed *= Pace;
	WallRunSpeed *= Pace;
	DoubleJumpZVelocity *= FMath::Sqrt(Pace);
	// Reach top speed over the same time as before (a slower top speed with the old push felt twitchy).
	MaxAcceleration *= Pace;
	SprintAcceleration *= Pace;
	JumpZVelocity *= FMath::Sqrt(Pace);   // a gentler hop, still clears a curb
	AirControl = ZSAirControl;
	MaxWalkSpeed = JogSpeed;
	MaxWalkSpeedCrouched = CrouchSpeed;
	AirDashesRemaining = MaxAirDashes;
}

void UZSMovementComponent::ApplyRaidAgility(float Amount)
{
	// Multiplies the speeds in place, so once only.
	if (!ensure(!bRaidAgilityApplied))
	{
		return;
	}
	bRaidAgilityApplied = true;
	const float A = FMath::Clamp(Amount, 0.f, 2.f);
	JogSpeed *= 1.f + 0.08f * A;
	SprintSpeed *= 1.f + 0.06f * A;
	CrouchSpeed *= 1.f + 0.2f * A;
	MaxAcceleration *= 1.f + 0.3f * A;
	SprintAcceleration *= 1.f + 0.25f * A;
	BrakingDecelerationWalking *= 1.f + 0.2f * A;
	MaxWalkSpeed = JogSpeed;
	MaxWalkSpeedCrouched = CrouchSpeed;
}

void UZSMovementComponent::ApplyRaidPace(float Pace)
{
	// (Speeds only: starts, stops and turns stay as quick as the agility made them. Slower, not heavier.)
	const float P = FMath::Clamp(Pace, 0.5f, 1.5f);
	JogSpeed *= P;
	SprintSpeed *= P;
	CrouchSpeed *= P;
	// (The slide with them: a mission's sprint topped out at 501 cm/s under the 520 a slide needed to start, and the
	// sprint slide never happened at all.)
	SlideMinEnterSpeed *= P;
	SlideMinSpeed *= P;
	SlideEnterBoost *= P;
	SlideMaxSpeed *= P;
	MaxWalkSpeed = JogSpeed;
	MaxWalkSpeedCrouched = CrouchSpeed;
}

// =============================================================================================
// Queries
// =============================================================================================

bool UZSMovementComponent::IsCustomMode(EZSCustomMovementMode Mode) const
{
	return MovementMode == MOVE_Custom && CustomMovementMode == static_cast<uint8>(Mode);
}

bool UZSMovementComponent::IsSprinting() const
{
	return bWantsToSprint
		&& MovementMode == MOVE_Walking
		&& !IsCrouching()
		&& (SprintMaxAngle >= 179.f ? !GetInputDirection2D().IsNearlyZero() : IsMovingForward(SprintMaxAngle));
}

bool UZSMovementComponent::TryTacticalSprint()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	const double Now = World->GetTimeSeconds();
	if (!IsSprinting() || Now < TacSprintReadyAt || Exertion > 0.9f || Now < HitSlowUntil || Now < GrabbedUntil)
	{
		return false;
	}
	TacSprintUntil = Now + TacSprintTime;
	TacSprintReadyAt = TacSprintUntil + TacSprintCooldown;
	UE_LOG(LogZS, Log, TEXT("Tactical sprint: %.0f -> %.0f cm/s for %.1f s (exertion %.2f)"), SprintSpeed, SprintSpeed * TacSprintScale, TacSprintTime, Exertion);
	return true;
}

bool UZSMovementComponent::IsTacSprinting() const
{
	const UWorld* World = GetWorld();
	// (Standing with the key down, or leaning on a wall, is not a tactical sprint: the burst ends.)
	return World && World->GetTimeSeconds() < TacSprintUntil && bWantsToSprint && !IsCrouching() && Velocity.SizeSquared2D() > FMath::Square(150.f);
}

float UZSMovementComponent::GetTacSprintReady() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 1.f;
	}
	const double Now = World->GetTimeSeconds();
	if (Now < TacSprintUntil) { return 0.f; }
	return FMath::Clamp(1.f - float((TacSprintReadyAt - Now) / FMath::Max(TacSprintCooldown, 0.1f)), 0.f, 1.f);
}

bool UZSMovementComponent::IsMovingForward(float MaxAngleDeg) const
{
	if (!UpdatedComponent)
	{
		return false;
	}
	const FVector Input = ZSMovement::Flatten(Acceleration).GetSafeNormal();
	if (Input.IsNearlyZero())
	{
		return false;
	}
	const FVector Forward = ZSMovement::Flatten(UpdatedComponent->GetForwardVector()).GetSafeNormal();
	return FVector::DotProduct(Input, Forward) >= FMath::Cos(FMath::DegreesToRadians(MaxAngleDeg));
}

FVector UZSMovementComponent::GetInputDirection2D() const
{
	return ZSMovement::Flatten(Acceleration).GetSafeNormal();
}

float UZSMovementComponent::GetWorldTime() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.f;
}

float UZSMovementComponent::GetCapsuleRadius() const
{
	return CharacterOwner ? CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius() : 34.f;
}

float UZSMovementComponent::GetCapsuleHalfHeight() const
{
	return CharacterOwner ? CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.f;
}

bool UZSMovementComponent::CanCoyoteJump() const
{
	return IsFalling() && !bLeftGroundByJumping && TimeSinceLeftGround <= CoyoteTime;
}

FString UZSMovementComponent::GetDebugStateString() const
{
	FString Mode;
	switch (MovementMode)
	{
	case MOVE_Walking: Mode = IsCrouching() ? TEXT("Crouch") : (IsSprinting() ? TEXT("Sprint") : TEXT("Walk")); break;
	case MOVE_Falling: Mode = TEXT("Air"); break;
	case MOVE_Custom:  Mode = ZSMovement::ModeName(static_cast<EZSCustomMovementMode>(CustomMovementMode)); break;
	default:           Mode = TEXT("Other"); break;
	}

	const int32 Jumps = CharacterOwner ? CharacterOwner->JumpCurrentCount : 0;
	const int32 MaxJumps = CharacterOwner ? CharacterOwner->JumpMaxCount : 0;

	return FString::Printf(TEXT("%s%s | %4.0f cm/s (vz %4.0f) | jumps %d/%d | dash cd %.1fs air %d"),
		*Mode,
		IsDashing() ? TEXT(" +Dash") : TEXT(""),
		Velocity.Size2D(), Velocity.Z,
		Jumps, MaxJumps,
		DashCooldownRemaining, AirDashesRemaining);
}

// =============================================================================================
// Speeds
// =============================================================================================

float UZSMovementComponent::GetMaxSpeed() const
{
	if (IsDashing())
	{
		return DashSpeed;
	}

	switch (MovementMode)
	{
	case MOVE_Walking:
	case MOVE_NavWalking:
		if (IsCrouching() && bProneMove)
		{
			static IConsoleVariable* ProneSpeed = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Prone.Speed"));
			return bProneHeld ? 0.f : (ProneSpeed ? ProneSpeed->GetFloat() : 60.f) * GetHitSlow();
		}
		if (IsCrouching())
		{
			return CrouchSpeed * ExternalSpeedScale * CoverSpeedScale * AimMoveScale * GetHitSlow();
		}
		if (IsSprinting())
		{
			// Omni-sprint: full speed ahead, a little less sideways, less again backwards. (Round 5, the mission's player:
			// zs.Move.SprintSide / zs.Move.SprintBack; a back of 0 = no backward sprint, it falls to the jog.)
			const FVector Input = GetInputDirection2D();
			const float F = UpdatedComponent ? FVector::DotProduct(Input, ZSMovement::Flatten(UpdatedComponent->GetForwardVector()).GetSafeNormal()) : 1.f;
			float Side = SprintSideScale, Back = SprintBackScale;
			if (bRaidAgilityApplied)
			{
				Side = FMath::Clamp(CVarMoveSprintSide.GetValueOnGameThread(), 0.3f, 1.f);
				const float BackCVar = CVarMoveSprintBack.GetValueOnGameThread();
				Back = BackCVar > 0.f ? FMath::Clamp(BackCVar, 0.3f, 1.f) : JogSpeed / FMath::Max(SprintSpeed, 1.f);
			}
			const float Scale = F >= 0.64f ? 1.f : (F >= 0.f ? FMath::Lerp(Side, 1.f, F / 0.64f) : FMath::Lerp(Side, Back, -F));
			return SprintSpeed * Scale * ExternalSpeedScale * GetHitSlow() * (IsTacSprinting() ? TacSprintScale : 1.f);
		}
		return JogSpeed * ExternalSpeedScale * CoverSpeedScale * AimMoveScale * GetHitSlow();

	case MOVE_Falling:
		return JogSpeed * GetHitSlow();

	case MOVE_Custom:
		switch (static_cast<EZSCustomMovementMode>(CustomMovementMode))
		{
		case EZSCustomMovementMode::Slide:   return SlideMaxSpeed;
		case EZSCustomMovementMode::WallRun: return WallRunSpeed;
		case EZSCustomMovementMode::Mantle:  return MantleExitSpeed;
		default: break;
		}
		break;

	default:
		break;
	}
	return Super::GetMaxSpeed();
}

float UZSMovementComponent::GetMaxAcceleration() const
{
	return IsSprinting() ? SprintAcceleration : Super::GetMaxAcceleration();
}

bool UZSMovementComponent::UsesWeight() const
{
	// (Only the mission's player: ApplyRaidAgility runs for him alone.)
	return bRaidAgilityApplied && CVarMoveWeight.GetValueOnGameThread() > 0.f;
}

float UZSMovementComponent::PredictStopDistance() const
{
	const float V = Velocity.Size2D();
	if (UsesWeight())
	{
		const float StopRate = FMath::Max(JogSpeed, 50.f) / FMath::Clamp(CVarMoveStopTime.GetValueOnGameThread(), 0.03f, 2.f);
		return V * V / (2.f * StopRate);
	}
	// (The engine's braking: the deceleration and the friction together, near enough.)
	const float Decel = FMath::Max(BrakingDecelerationWalking + GroundFriction * BrakingFrictionFactor * V * 0.5f, 1.f);
	return V * V / (2.f * Decel);
}

void UZSMovementComponent::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	if (IsRollScripted())
	{
		return;   // (the roll sets the velocity itself, in TickDash)
	}
	if (!UsesWeight() || MovementMode != MOVE_Walking || bFluid || HasAnimRootMotion() || DeltaTime < MIN_TICK_TIME || IsDashing())
	{
		Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
		return;
	}
	// The weight: the speed along the way he is going rises at the start rate (jog to sprint at the build rate) and falls
	// at the stop rate; the push sideways that bends the path is limited too. A start, a stop and a turn each take their
	// time, the way a man carrying kit moves, instead of the engine's near-instant changes.
	const float Jog = FMath::Max(JogSpeed, 50.f);
	const float StartRate = Jog / FMath::Clamp(CVarMoveStartTime.GetValueOnGameThread(), 0.03f, 2.f);
	const float StopRate = Jog / FMath::Clamp(CVarMoveStopTime.GetValueOnGameThread(), 0.03f, 2.f);
	const float TurnRate = Jog / FMath::Clamp(CVarMoveTurnTime.GetValueOnGameThread(), 0.03f, 2.f);
	const float BuildRate = FMath::Max(SprintSpeed - Jog, 50.f) / FMath::Clamp(CVarMoveSprintBuild.GetValueOnGameThread(), 0.03f, 3.f);
	const FVector In = FVector(Acceleration.X, Acceleration.Y, 0.f).GetSafeNormal();
	const float MaxInput = In.IsNearlyZero() ? 0.f : FMath::Max(GetMaxSpeed() * AnalogInputModifier, GetMinAnalogSpeed());
	const FVector Desired = In * MaxInput;
	FVector V(Velocity.X, Velocity.Y, 0.f);
	const float Speed = V.Size();
	if (Speed < 1.f)
	{
		V += (Desired - V).GetClampedToMaxSize(StartRate * DeltaTime);
	}
	else
	{
		const FVector Dir = V / Speed;
		const float DesAlong = FVector::DotProduct(Desired, Dir);
		const FVector DesAcross = Desired - Dir * DesAlong;
		// (Round 5: the stick sharply against the way he goes at a run - he plants a foot and brakes harder than a stop,
		// zs.Move.Pivot: a short dip, then the drive out the new way.)
		float Brake = StopRate;
		if (MaxInput > 0.f && Speed > 200.f)
		{
			// (Split again only when the string changes: this runs every substep.)
			static FString PivotLast = TEXT("?");
			static TArray<FString> P;
			const FString PivotNow = CVarMovePivot.GetValueOnGameThread();
			if (!PivotNow.Equals(PivotLast, ESearchCase::CaseSensitive))
			{
				PivotLast = PivotNow;
				P.Reset();
				PivotNow.ParseIntoArrayWS(P);
			}
			const float PivotDeg = P.Num() > 0 ? FMath::Clamp(FCString::Atof(*P[0]), 60.f, 179.f) : 120.f;
			const float PivotK = P.Num() > 1 ? FMath::Clamp(FCString::Atof(*P[1]), 1.f, 5.f) : 1.7f;
			if (FVector::DotProduct(In, Dir) < FMath::Cos(FMath::DegreesToRadians(PivotDeg)))
			{
				Brake *= PivotK;
			}
		}
		const float Along = DesAlong > Speed
			? FMath::Min(DesAlong, Speed + (Speed < Jog ? StartRate : BuildRate) * DeltaTime)
			: FMath::Max(DesAlong, Speed - Brake * DeltaTime);
		V = Dir * Along + DesAcross.GetClampedToMaxSize(TurnRate * DeltaTime);
		// (A turn bends the path; it never adds speed.)
		V = V.GetClampedToMaxSize(FMath::Max(Speed, MaxInput));
	}
	Velocity.X = V.X;
	Velocity.Y = V.Y;
}

void UZSMovementComponent::SetRollProfile(int32 Dir, const TArray<float>& Cumulative)
{
	if (Dir < 0 || Dir > 3 || Cumulative.Num() < 4)
	{
		return;
	}
	TArray<float>& P = RollProfiles[Dir];
	P = Cumulative;
	// (Rising from 0 to 1, whatever the clip did - a step back at the start would run the capsule backwards.)
	float Prev = 0.f;
	for (float& S : P)
	{
		S = FMath::Clamp(FMath::Max(S, Prev), 0.f, 1.f);
		Prev = S;
	}
	P[0] = 0.f;
	P.Last() = 1.f;
}

float UZSMovementComponent::RollShareAt(float U) const
{
	U = FMath::Clamp(U, 0.f, 1.f);
	const TArray<float>& P = RollProfiles[FMath::Clamp(RollDir, 0, 3)];
	if (CVarRollUseClip.GetValueOnGameThread() != 0 && P.Num() >= 4)
	{
		const float X = U * (P.Num() - 1);
		const int32 I = FMath::Clamp(FMath::FloorToInt(X), 0, P.Num() - 2);
		return FMath::Lerp(P[I], P[I + 1], X - I);
	}
	// Push off, carry, ease out: the speed is (1 + 2u - 3u^2) times the mean - the mean at once, a third more a third of
	// the way in, nothing at the end.
	return U + U * U - U * U * U;
}

float UZSMovementComponent::GetMaxBrakingDeceleration() const
{
	if (IsDashing() || MovementMode == MOVE_Custom)
	{
		return 0.f;
	}
	return Super::GetMaxBrakingDeceleration();
}

bool UZSMovementComponent::IsMovingOnGround() const
{
	// Sliding counts as grounded so crouch, jump and floor logic treat it like walking.
	return Super::IsMovingOnGround() || IsSliding();
}

bool UZSMovementComponent::CanCrouchInCurrentState() const
{
	if (!CanEverCrouch() || !UpdatedComponent || UpdatedComponent->IsSimulatingPhysics())
	{
		return false;
	}
	return IsFalling() || IsMovingOnGround() || IsMantling();
}

// =============================================================================================
// Jumping (ground jump, coyote jump, double jump, slide-hop, wall jump, mantle-on-jump)
// =============================================================================================

bool UZSMovementComponent::CanAttemptJump() const
{
	// Unlike the engine default, crouching does not block jumping: you stand up as you jump.
	return IsJumpAllowed() && !IsMantling() && (IsMovingOnGround() || IsFalling() || IsWallRunning());
}

bool UZSMovementComponent::DoJump(bool bReplayingMoves, float DeltaTime)
{
	if (!CharacterOwner)
	{
		return false;
	}

	// A jump press in front of a climbable ledge mantles instead (even if jumps are used up).
	if (!bReplayingMoves && TryStartMantle())
	{
		return false;
	}

	if (!CharacterOwner->CanJump())
	{
		return false;
	}

	if (IsWallRunning())
	{
		// Wall jump: push away from the wall, keep running speed along it, bias toward stick input.
		const FVector Along = ZSMovement::Flatten(Velocity).GetSafeNormal();
		const float AlongSpeed = FMath::Max(Velocity.Size2D(), WallRunSpeed * 0.8f);
		FVector NewVelocity = Along * AlongSpeed + WallRunNormal * WallJumpOffSpeed;

		const FVector InputDir = GetInputDirection2D();
		if (!InputDir.IsNearlyZero())
		{
			const float Speed2D = NewVelocity.Size2D();
			NewVelocity = FMath::Lerp(NewVelocity, InputDir * Speed2D, 0.35f);
		}
		NewVelocity.Z = WallJumpUpSpeed;
		Velocity = NewVelocity;

		bLeftGroundByJumping = true;
		ExitWallRun();
		return true;
	}

	const bool bGroundJump = IsMovingOnGround() || CanCoyoteJump();

	if (IsSliding())
	{
		// Slide-hop: keep all slide momentum and add a little.
		const FVector Dir = ZSMovement::Flatten(Velocity).GetSafeNormal();
		Velocity += Dir * SlideHopBoost;
		const float Speed2D = FMath::Min(Velocity.Size2D(), SlideMaxSpeed);
		Velocity = Dir * Speed2D + FVector::UpVector * Velocity.Z;
	}

	if (bGroundJump)
	{
		Velocity.Z = FMath::Max<FVector::FReal>(Velocity.Z, JumpZVelocity);
	}
	else
	{
		// Double jump: fresh upward speed and partial redirect toward the stick direction.
		const FVector InputDir = GetInputDirection2D();
		if (!InputDir.IsNearlyZero())
		{
			const float Speed2D = FMath::Max(Velocity.Size2D(), JogSpeed * 0.75f);
			const FVector Current = ZSMovement::Flatten(Velocity);
			const FVector Target = InputDir * Speed2D;
			const FVector Blended = FMath::Lerp(Current, Target, DoubleJumpRedirect);
			Velocity.X = Blended.X;
			Velocity.Y = Blended.Y;
		}
		Velocity.Z = DoubleJumpZVelocity;
		OnDoubleJump.Broadcast();
	}

	// Jumping always stands you up (unless the ceiling prevents it).
	bWantsToCrouch = false;
	bWantsToSlide = false;
	bLeftGroundByJumping = true;
	SetMovementMode(MOVE_Falling);
	return true;
}

// =============================================================================================
// Crouch / slide input
// =============================================================================================

void UZSMovementComponent::HandleCrouchPressed(bool bToggleMode)
{
	if (IsSliding())
	{
		// Pressing crouch during a slide cancels it and stands up.
		bWantsToCrouch = false;
		bWantsToSlide = false;
		return;
	}

	const bool bFastEnough = GetHorizontalSpeed() >= SlideMinEnterSpeed;

	if (IsMovingOnGround() && bFastEnough)
	{
		bWantsToSlide = true;
		return;
	}

	// Only out of a real jump (not a knife lunge or a ledge drop), and not again for 1.5 s (no dive-slide-dive chains).
	const bool bJumped = CharacterOwner && CharacterOwner->JumpCurrentCount > 0;
	const double DiveNow = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	// (Not in the missions: out of a jump he flew seven metres a second, half as fast again as he can run.)
	if (!bRaidAgilityApplied && IsFalling() && !bDiving && bJumped && DiveNow >= NextDiveTime && GetHorizontalSpeed() >= SprintSpeed * 0.75f &&
		TimeSinceLeftGround < 0.45f && Velocity.Z > -150.f)
	{
		NextDiveTime = DiveNow + 1.5;
		// Dive: just jumped out of a sprint and hit crouch -> thrown flat in the move direction, landing in a slide.
		// Steers at most partway off the run's direction (no diving backwards out of a forward sprint).
		const FVector RunDir = ZSMovement::Flatten(Velocity).GetSafeNormal();
		FVector Dir = GetInputDirection2D();
		Dir = (Dir.IsNearlyZero() || FVector::DotProduct(Dir, RunDir) < 0.f) ? RunDir : (Dir + RunDir).GetSafeNormal();
		const float Horizontal = DiveSpeed;
		Velocity = Dir * Horizontal + FVector(0.f, 0.f, FMath::Max(Velocity.Z, 0.f) * 0.3f + DiveLift);
		bDiving = true;
		bWantsToSlide = true;
		bWantsToSprint = false;
		return;
	}

	if (IsFalling() && bFastEnough)
	{
		// Queue a slide for the moment we land (press again to cancel the queue).
		bWantsToSlide = !bWantsToSlide;
		return;
	}

	bCrouchHeld = true;
	bWantsToCrouch = bToggleMode ? !bWantsToCrouch : true;
	if (bWantsToCrouch)
	{
		bWantsToSprint = false;
	}
}

void UZSMovementComponent::HandleCrouchReleased(bool bToggleMode)
{
	bCrouchHeld = false;
	if (!bToggleMode && IsSliding())
	{
		// Apex-style: a tap is a full slide. Letting go only means "stand up when it ends".
		bStandAfterSlide = true;
		return;
	}
	if (!bToggleMode)
	{
		bWantsToCrouch = false;
		bWantsToSlide = false;
	}
}

void UZSMovementComponent::Crouch(bool bClientSimulation)
{
	bLastCrouchMaintainedBase = bCrouchMaintainsBaseLocation;
	Super::Crouch(bClientSimulation);
}

void UZSMovementComponent::UnCrouch(bool bClientSimulation)
{
	bLastCrouchMaintainedBase = bCrouchMaintainsBaseLocation;
	Super::UnCrouch(bClientSimulation);
}

// =============================================================================================
// Per-update state machine
// =============================================================================================

void UZSMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	// Exertion: sprinting winds you (a tactical sprint three times as fast); walking gets the breath back slowly,
	// standing or crouching quickly. Dropping out of the sprint ends a tactical sprint for good.
	{
		const bool bSprint = IsSprinting();
		const bool bTac = bSprint && IsTacSprinting();
		// (A jump does not end it; letting go of sprint, crouching or sliding does.)
		if (TacSprintUntil > 0.0 && GetWorld() && GetWorld()->GetTimeSeconds() < TacSprintUntil && !IsTacSprinting())
		{
			TacSprintReadyAt -= TacSprintUntil - GetWorld()->GetTimeSeconds();   // the unused part of the burst comes off the cooldown
			TacSprintUntil = 0.0;
		}
		const float Speed2 = Velocity.SizeSquared2D();
		const bool bResting = Speed2 < FMath::Square(120.f) || IsCrouching();
		const bool bRunning = bSprint && Speed2 > FMath::Square(JogSpeed * 0.8f);   // legs actually turning over: not leaning on a wall
		// (In the air it neither costs nor recovers: hopping is not a rest.)
		const float Rate = bRunning ? (bTac ? 0.2f : 0.065f) : (IsSliding() || IsDashing() ? 0.1f : (MovementMode == MOVE_Falling ? 0.f : (bResting ? -0.2f : -0.1f)));
		Exertion = FMath::Clamp(Exertion + Rate * DeltaSeconds, 0.f, 1.f);
	}

	// Timers
	SlideBoostCooldownRemaining = FMath::Max(0.f, SlideBoostCooldownRemaining - DeltaSeconds);
	DashCooldownRemaining = FMath::Max(0.f, DashCooldownRemaining - DeltaSeconds);
	TimeSinceLeftGround = IsMovingOnGround() ? 0.f : TimeSinceLeftGround + DeltaSeconds;

	// Slide start (from sprint on the ground)
	if (bWantsToSlide)
	{
		if (IsMovingOnGround() && !IsSliding())
		{
			if (CanSlide())
			{
				EnterSlide();
			}
			bWantsToSlide = false;
		}
		else if (!IsFalling())
		{
			bWantsToSlide = false;
		}
	}

	// Slide cancel (crouch pressed again / released in hold mode / jumped)
	if (IsSliding() && !bWantsToCrouch)
	{
		ExitSlide(true);
	}

	// Dash
	if (bWantsToDash)
	{
		TryStartDash();
		bWantsToDash = false;
	}
	TickDash(DeltaSeconds);

	// Auto-mantle while airborne and pushing into a ledge
	if (bAutoMantleInAir && IsFalling() && !IsDashing() && IsMovingForward(45.f))
	{
		TryStartMantle();
	}

	// Wall-run start
	if (IsFalling() && !IsDashing())
	{
		TryStartWallRun();
	}

	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);
	// (Round 5: where the capsule stands before this move, and the floor's slope - see UpdateCharacterStateAfterMovement.)
	if (UpdatedComponent)
	{
		StepPrevLoc = UpdatedComponent->GetComponentLocation();
		bStepPrevWalking = MovementMode == MOVE_Walking && CurrentFloor.IsWalkableFloor();
		StepPrevFloorN = CurrentFloor.HitResult.ImpactNormal;
	}
}

void UZSMovementComponent::UpdateCharacterStateAfterMovement(float DeltaSeconds)
{
	UpdateStepSmoothing(DeltaSeconds);
	Super::UpdateCharacterStateAfterMovement(DeltaSeconds);

	// Drop stale sprint intent when it can't apply (e.g. crouched); toggle-sprint is re-requested by input.
	if (bWantsToSprint && IsCrouching() && !IsSliding())
	{
		bWantsToSprint = false;
	}
}

void UZSMovementComponent::UpdateStepSmoothing(float DeltaSeconds)
{
	// Round 5 (motion-r5): stairs, rubble, kerbs. The capsule takes a step up (or the floor snap down) in one frame; the
	// body is held where it was and eased after it, and the feet IK plants each foot on the step under it (it measures
	// from the body). Only the height the floor's own slope does not explain counts, so slopes and ramps are not lagged.
	// The player only (zs.Move.StepSmooth; 0 = the body pops with the capsule, as before).
	ACharacter* Owner = CharacterOwner;
	USkeletalMeshComponent* Mesh = Owner ? Owner->GetMesh() : nullptr;
	const float Tau = CVarMoveStepSmooth.GetValueOnGameThread();
	const bool bOn = Tau > 0.001f && Mesh && UpdatedComponent && Owner->IsPlayerControlled() && DeltaSeconds > 0.f;
	const float Was = StepSmoothZ;
	// (A base that moves - a lift, a deck - carries him: that is not a step. Mobility alone does not say: the test cubes
	// are Movable and stand still.)
	const UPrimitiveComponent* StepBase = GetMovementBase();
	const FVector StepBaseLoc = StepBase ? StepBase->GetComponentLocation() : FVector::ZeroVector;
	const bool bBaseMoving = StepBase && StepLastBase.Get() == StepBase && !StepBaseLoc.Equals(StepLastBaseLoc, 0.1f);
	StepLastBase = StepBase;
	StepLastBaseLoc = StepBaseLoc;
	if (!bOn)
	{
		StepSmoothZ = 0.f;
	}
	else
	{
		if (bStepPrevWalking && MovementMode == MOVE_Walking && CurrentFloor.IsWalkableFloor() && !bBaseMoving)
		{
			const FVector D = UpdatedComponent->GetComponentLocation() - StepPrevLoc;
			const FVector& N = StepPrevFloorN;
			const float Expected = N.Z > 0.5f ? -(N.X * D.X + N.Y * D.Y) / N.Z : 0.f;
			const float Jump = D.Z - Expected;
			if (FMath::Abs(Jump) > 1.f && D.SizeSquared2D() < FMath::Square(FMath::Max(150.f, 3.f * GetMaxSpeed() * DeltaSeconds)))
			{
				StepSmoothZ = FMath::Clamp(StepSmoothZ - Jump, -40.f, 40.f);
			}
		}
		StepSmoothZ *= FMath::Exp(-DeltaSeconds / FMath::Clamp(Tau, 0.02f, 0.5f));
		if (FMath::Abs(StepSmoothZ) < 0.05f)
		{
			StepSmoothZ = 0.f;
		}
	}
	if (Mesh && (StepSmoothZ != 0.f || Was != 0.f))
	{
		Mesh->SetRelativeLocation(Owner->GetBaseTranslationOffset() + FVector(0.f, 0.f, StepSmoothZ));
	}
}

void UZSMovementComponent::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);
	if (MovementMode != MOVE_Falling)
	{
		bDiving = false;
	}

	const bool bLeftCustom = PreviousMovementMode == MOVE_Custom
		&& (MovementMode != MOVE_Custom || CustomMovementMode != PreviousCustomMode);
	if (bLeftCustom)
	{
		const EZSCustomMovementMode OldMode = static_cast<EZSCustomMovementMode>(PreviousCustomMode);
		if (OldMode == EZSCustomMovementMode::WallRun)
		{
			WallRunSide = EZSWallSide::None;
		}
		OnCustomModeEnded.Broadcast(OldMode);
	}

	if (MovementMode == MOVE_Custom && (PreviousMovementMode != MOVE_Custom || PreviousCustomMode != CustomMovementMode))
	{
		OnCustomModeStarted.Broadcast(static_cast<EZSCustomMovementMode>(CustomMovementMode));
	}

	if (MovementMode == MOVE_Walking)
	{
		AirDashesRemaining = MaxAirDashes;
		LastWallRunNormal = FVector::ZeroVector;
		bLeftGroundByJumping = false;
	}

	if (IsWallRunning())
	{
		AirDashesRemaining = MaxAirDashes;
	}

	const bool bWasGrounded = PreviousMovementMode == MOVE_Walking
		|| (PreviousMovementMode == MOVE_Custom && PreviousCustomMode == static_cast<uint8>(EZSCustomMovementMode::Slide));
	if (MovementMode == MOVE_Falling && bWasGrounded)
	{
		TimeSinceLeftGround = 0.f;
		bLeftGroundByJumping = CharacterOwner && CharacterOwner->bPressedJump;
	}
}

void UZSMovementComponent::SetPostLandedPhysics(const FHitResult& Hit)
{
	Super::SetPostLandedPhysics(Hit);
	bDiving = false;

	// Land straight into a queued slide so no momentum is lost to a frame of ground friction.
	if (bWantsToSlide && IsMovingOnGround() && CanSlide())
	{
		EnterSlide();
		bWantsToSlide = false;
	}
}

void UZSMovementComponent::SetCustomMode(EZSCustomMovementMode Mode)
{
	SetMovementMode(MOVE_Custom, static_cast<uint8>(Mode));
}

void UZSMovementComponent::PhysCustom(float DeltaTime, int32 Iterations)
{
	switch (static_cast<EZSCustomMovementMode>(CustomMovementMode))
	{
	case EZSCustomMovementMode::Slide:   PhysSlide(DeltaTime, Iterations); break;
	case EZSCustomMovementMode::WallRun: PhysWallRun(DeltaTime, Iterations); break;
	case EZSCustomMovementMode::Mantle:  PhysMantle(DeltaTime, Iterations); break;
	default:
		UE_LOG(LogZS, Warning, TEXT("Unknown custom movement mode %d"), CustomMovementMode);
		SetMovementMode(MOVE_Walking);
		break;
	}

	Super::PhysCustom(DeltaTime, Iterations);
}

// =============================================================================================
// Slide
// =============================================================================================

bool UZSMovementComponent::CanSlide() const
{
	return CharacterOwner
		&& IsMovingOnGround()
		&& !IsSliding()
		&& GetHorizontalSpeed() >= SlideMinEnterSpeed;
}

void UZSMovementComponent::EnterSlide()
{
	bWantsToCrouch = true;
	bStandAfterSlide = false;
	if (!IsCrouching())
	{
		// Crouch while still walking so the capsule keeps its feet on the floor.
		Crouch(false);
	}

	FVector Dir = ZSMovement::Flatten(Velocity).GetSafeNormal();
	if (Dir.IsNearlyZero())
	{
		Dir = ZSMovement::Flatten(UpdatedComponent->GetForwardVector()).GetSafeNormal();
	}

	if (SlideBoostCooldownRemaining <= 0.f)
	{
		Velocity += Dir * SlideEnterBoost;
		SlideBoostCooldownRemaining = SlideBoostCooldown;
	}
	Velocity = Velocity.GetClampedToMaxSize(SlideMaxSpeed);

	SetCustomMode(EZSCustomMovementMode::Slide);
	UE_LOG(LogZS, Log, TEXT("Slide: in at %.0f cm/s."), GetHorizontalSpeed());
}

void UZSMovementComponent::ExitSlide(bool bStandUp)
{
	if (bStandUp)
	{
		bWantsToCrouch = false;
	}
	SetMovementMode(MOVE_Walking);
}

bool UZSMovementComponent::FindSlideSurface(FHitResult& OutHit) const
{
	if (!UpdatedComponent || !CharacterOwner)
	{
		return false;
	}

	const FVector Start = UpdatedComponent->GetComponentLocation();
	const FVector End = Start + FVector::DownVector * (GetCapsuleHalfHeight() + 30.f);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSSlideSurface), false, CharacterOwner);
	FCollisionResponseParams ResponseParams;
	UpdatedPrimitive->InitSweepCollisionParams(Params, ResponseParams);

	const bool bHit = GetWorld()->LineTraceSingleByChannel(OutHit, Start, End, UpdatedComponent->GetCollisionObjectType(), Params, ResponseParams);
	return bHit && IsWalkable(OutHit);
}

void UZSMovementComponent::PhysSlide(float DeltaTime, int32 Iterations)
{
	if (DeltaTime < MIN_TICK_TIME)
	{
		return;
	}

	FHitResult Surface;
	if (!FindSlideSurface(Surface))
	{
		// Slid off a ledge: keep momentum into the air, still crouched (slide can resume on landing) unless crouch was let go.
		if (bStandAfterSlide)
		{
			bWantsToCrouch = false;
		}
		SetMovementMode(MOVE_Falling);
		StartNewPhysics(DeltaTime, Iterations);
		return;
	}

	if (GetHorizontalSpeed() < SlideMinSpeed)
	{
		// A slide ends with you getting back up (unless crouch is still held down; the capsule only stands with head room).
		ExitSlide(!bCrouchHeld);
		StartNewPhysics(DeltaTime, Iterations);
		return;
	}

	const FVector Normal = Surface.ImpactNormal;

	// Gravity along the slope: downhill speeds up, uphill slows down.
	Velocity += FVector::VectorPlaneProject(FVector::DownVector * SlideGravityForce, Normal) * DeltaTime;

	// Steering: only the sideways part of the stick counts.
	const FVector Right = FVector::CrossProduct(FVector::UpVector, ZSMovement::Flatten(Velocity).GetSafeNormal());
	const float Steer = FVector::DotProduct(GetInputDirection2D(), Right);
	Velocity += Right * Steer * SlideSteerAcceleration * DeltaTime;

	// Friction and cap: light while fast (a glide), firmer as it slows (it settles rather than stops dead).
	const float SlideT = FMath::Clamp((SlideMaxSpeed - GetHorizontalSpeed()) / FMath::Max(SlideMaxSpeed - SlideMinSpeed, 1.f), 0.f, 1.f);
	Velocity -= Velocity * FMath::Min(SlideFriction * FMath::Lerp(0.7f, 1.5f, SlideT) * DeltaTime, 1.f);
	Velocity = FVector::VectorPlaneProject(Velocity, Normal).GetClampedToMaxSize(SlideMaxSpeed);

	// Move
	Iterations++;
	bJustTeleported = false;
	const FVector OldLocation = UpdatedComponent->GetComponentLocation();
	const FQuat Rotation = UpdatedComponent->GetComponentQuat();
	const FVector Delta = Velocity * DeltaTime;

	FHitResult Hit(1.f);
	SafeMoveUpdatedComponent(Delta, Rotation, true, Hit);
	if (Hit.Time < 1.f)
	{
		HandleImpact(Hit, DeltaTime, Delta);
		SlideAlongSurface(Delta, 1.f - Hit.Time, Hit.Normal, Hit, true);
	}

	// Keep glued to the ground over small crests.
	FHitResult After;
	if (FindSlideSurface(After))
	{
		const float Gap = After.Distance - GetCapsuleHalfHeight();
		if (Gap > 1.f)
		{
			FHitResult SnapHit;
			SafeMoveUpdatedComponent(FVector::DownVector * Gap, Rotation, true, SnapHit);
		}
	}

	if (!bJustTeleported)
	{
		Velocity = (UpdatedComponent->GetComponentLocation() - OldLocation) / DeltaTime;
	}
}

// =============================================================================================
// Wall-run
// =============================================================================================

bool UZSMovementComponent::IsWallRunnable(const FHitResult& Hit) const
{
	if (!Hit.bBlockingHit || IsWalkable(Hit))
	{
		return false;
	}
	if (Cast<APawn>(Hit.GetActor()))
	{
		return false;
	}
	const float MaxZ = FMath::Sin(FMath::DegreesToRadians(WallRunMaxWallAngle));
	return FMath::Abs(Hit.ImpactNormal.Z) <= MaxZ;
}

bool UZSMovementComponent::FindRunnableWall(EZSWallSide& OutSide, FHitResult& OutHit) const
{
	if (!UpdatedComponent || !CharacterOwner)
	{
		return false;
	}

	const FVector VelDir = ZSMovement::Flatten(Velocity).GetSafeNormal();
	if (VelDir.IsNearlyZero())
	{
		return false;
	}
	const FVector Right = FVector::CrossProduct(FVector::UpVector, VelDir);
	const FVector Start = UpdatedComponent->GetComponentLocation();
	const float Reach = GetCapsuleRadius() + WallRunTraceDistance;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSWallRun), false, CharacterOwner);
	FCollisionResponseParams ResponseParams;
	UpdatedPrimitive->InitSweepCollisionParams(Params, ResponseParams);
	const ECollisionChannel Channel = UpdatedComponent->GetCollisionObjectType();

	float BestDistance = TNumericLimits<float>::Max();
	bool bFound = false;

	for (const EZSWallSide Side : { EZSWallSide::Right, EZSWallSide::Left })
	{
		const FVector SideDir = Side == EZSWallSide::Right ? Right : -Right;
		const FVector Dirs[] = { SideDir, (SideDir + VelDir).GetSafeNormal() };
		for (const FVector& Dir : Dirs)
		{
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByChannel(Hit, Start, Start + Dir * Reach, Channel, Params, ResponseParams)
				&& IsWallRunnable(Hit)
				&& Hit.Distance < BestDistance)
			{
				BestDistance = Hit.Distance;
				OutHit = Hit;
				OutSide = Side;
				bFound = true;
			}
		}
	}
	return bFound;
}

bool UZSMovementComponent::TryStartWallRun()
{
	if (bSurvivalMoveset || !IsFalling() || !CharacterOwner)
	{
		return false;
	}
	if (GetHorizontalSpeed() < WallRunMinEnterSpeed || Velocity.Z < -700.f)
	{
		return false;
	}

	// Player must be pushing roughly along their direction of travel.
	const FVector VelDir = ZSMovement::Flatten(Velocity).GetSafeNormal();
	if (FVector::DotProduct(GetInputDirection2D(), VelDir) < 0.3f)
	{
		return false;
	}

	// Must be high enough above the ground.
	{
		const FVector Feet = UpdatedComponent->GetComponentLocation() - FVector::UpVector * GetCapsuleHalfHeight();
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSWallRunHeight), false, CharacterOwner);
		FHitResult GroundHit;
		if (GetWorld()->LineTraceSingleByChannel(GroundHit, Feet, Feet - FVector::UpVector * WallRunMinHeight, ECC_Visibility, Params))
		{
			return false;
		}
	}

	EZSWallSide Side = EZSWallSide::None;
	FHitResult WallHit;
	if (!FindRunnableWall(Side, WallHit))
	{
		return false;
	}

	const FVector Normal = ZSMovement::Flatten(WallHit.ImpactNormal).GetSafeNormal();

	// Running straight into a wall is a mantle/stop, not a wall-run.
	if (FVector::DotProduct(VelDir, -Normal) > 0.8f)
	{
		return false;
	}

	// Same-wall rule: no re-running the wall you just left until landing or cooldown.
	if (!LastWallRunNormal.IsNearlyZero()
		&& FVector::DotProduct(LastWallRunNormal, Normal) > 0.9f
		&& GetWorldTime() - LastWallRunEndTime < WallRunSameWallCooldown)
	{
		return false;
	}

	WallRunSide = Side;
	WallRunNormal = Normal;
	WallRunElapsed = 0.f;
	Velocity.Z = FMath::Clamp<FVector::FReal>(Velocity.Z, -50.f, WallRunMaxEnterZVelocity);
	SetCustomMode(EZSCustomMovementMode::WallRun);
	return true;
}

void UZSMovementComponent::ExitWallRun()
{
	LastWallRunNormal = WallRunNormal;
	LastWallRunEndTime = GetWorldTime();
	WallRunSide = EZSWallSide::None;
	SetMovementMode(MOVE_Falling);
}

void UZSMovementComponent::PhysWallRun(float DeltaTime, int32 Iterations)
{
	if (DeltaTime < MIN_TICK_TIME)
	{
		return;
	}

	WallRunElapsed += DeltaTime;

	// Re-acquire the wall on the side we are running.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSWallRunTick), false, CharacterOwner);
	FCollisionResponseParams ResponseParams;
	UpdatedPrimitive->InitSweepCollisionParams(Params, ResponseParams);
	const FVector Start = UpdatedComponent->GetComponentLocation();
	const FVector End = Start - WallRunNormal * (GetCapsuleRadius() + WallRunTraceDistance * 1.5f);

	FHitResult WallHit;
	const bool bHasWall = GetWorld()->LineTraceSingleByChannel(WallHit, Start, End, UpdatedComponent->GetCollisionObjectType(), Params, ResponseParams)
		&& IsWallRunnable(WallHit);

	const FVector InputDir = GetInputDirection2D();
	const FVector VelDir = ZSMovement::Flatten(Velocity).GetSafeNormal();
	const bool bPushingAlong = FVector::DotProduct(InputDir, VelDir) > 0.1f;

	if (!bHasWall || !bPushingAlong || WallRunElapsed > WallRunMaxDuration || GetHorizontalSpeed() < WallRunMinSpeed)
	{
		ExitWallRun();
		StartNewPhysics(DeltaTime, Iterations);
		return;
	}

	WallRunNormal = ZSMovement::Flatten(WallHit.ImpactNormal).GetSafeNormal();

	// Horizontal: along the wall, easing toward wall-run speed.
	FVector Along = ZSMovement::Flatten(FVector::VectorPlaneProject(Velocity, WallRunNormal)).GetSafeNormal();
	if (Along.IsNearlyZero())
	{
		ExitWallRun();
		StartNewPhysics(DeltaTime, Iterations);
		return;
	}
	const float Speed = FMath::FInterpTo(GetHorizontalSpeed(), WallRunSpeed, DeltaTime, 4.f);

	// Vertical: gravity ramps in over the run so it arcs downward.
	const float Alpha = FMath::Clamp(WallRunElapsed / FMath::Max(WallRunMaxDuration, KINDA_SMALL_NUMBER), 0.f, 1.f);
	const float GravScale = FMath::Lerp(WallRunGravityScaleStart, WallRunGravityScaleEnd, Alpha);
	const float NewZ = Velocity.Z + GetGravityZ() * GravScale * DeltaTime;

	Velocity = Along * Speed + FVector::UpVector * NewZ;

	Iterations++;
	bJustTeleported = false;
	const FVector OldLocation = UpdatedComponent->GetComponentLocation();
	const FQuat Rotation = UpdatedComponent->GetComponentQuat();
	const FVector Delta = Velocity * DeltaTime - WallRunNormal * 2.f; // slight stick into the wall

	FHitResult Hit(1.f);
	SafeMoveUpdatedComponent(Delta, Rotation, true, Hit);
	if (Hit.Time < 1.f)
	{
		HandleImpact(Hit, DeltaTime, Delta);
		SlideAlongSurface(Delta, 1.f - Hit.Time, Hit.Normal, Hit, true);
	}

	if (!bJustTeleported)
	{
		Velocity = (UpdatedComponent->GetComponentLocation() - OldLocation) / DeltaTime;
	}

	// Close to the floor while descending: drop out and let falling physics land us.
	if (Velocity.Z <= 0.f)
	{
		const FVector Feet = UpdatedComponent->GetComponentLocation() - FVector::UpVector * GetCapsuleHalfHeight();
		FHitResult FloorHit;
		if (GetWorld()->LineTraceSingleByChannel(FloorHit, Feet, Feet - FVector::UpVector * 10.f, UpdatedComponent->GetCollisionObjectType(), Params, ResponseParams)
			&& IsWalkable(FloorHit))
		{
			ExitWallRun();
		}
	}
}

// =============================================================================================
// Mantle
// =============================================================================================

bool UZSMovementComponent::IsReachableGround(const FVector& FeetPoint, float VerticalReach) const
{
	UWorld* World = GetWorld();
	if (!World || !bHasPlayAnchor || !World->GetAuthGameMode<AZSGameMode_Survival>())
	{
		return true;
	}
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	const ANavigationData* Data = Nav ? Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate) : nullptr;
	if (!Data)
	{
		return true;
	}
	FNavLocation Here;
	if (!Nav->ProjectPointToNavigation(FeetPoint, Here, FVector(70.f, 70.f, VerticalReach), Data))
	{
		return false;
	}
	const double Now = World->GetTimeSeconds();
	if (Now - ReachCacheTime > 20.0)
	{
		ReachCache.Reset();   // the NavMesh can change (doors, props)
		UnreachableUntil.Reset();
		ReachCacheTime = Now;
	}
	if (const bool* Known = ReachCache.Find(Here.NodeRef))
	{
		return *Known;
	}
	// A "no" is only trusted for 2 s (the NavMesh may still be building, or a door just opened).
	if (const double* NoUntil = UnreachableUntil.Find(Here.NodeRef); NoUntil && Now < *NoUntil)
	{
		return false;
	}
	FNavLocation Anchor;
	if (!Nav->ProjectPointToNavigation(PlayAnchor, Anchor, FVector(150.f, 150.f, 250.f), Data))
	{
		return true;
	}
	// The default 2048-node search gives up across a big map; a failed search must not read as "unreachable".
	FSharedNavQueryFilter Filter = Data->GetDefaultQueryFilter()->GetCopy();
	Filter->SetMaxSearchNodes(16384);
	FPathFindingQuery Query(GetOwner(), *Data, Here.Location, Anchor.Location, Filter);
	Query.SetAllowPartialPaths(false);
	const bool bOk = Nav->TestPathSync(Query, EPathFindingMode::Regular);
	if (bOk)
	{
		ReachCache.Add(Here.NodeRef, true);
	}
	else
	{
		UnreachableUntil.Add(Here.NodeRef, Now + 10.0);
	}
	return bOk;
}

bool UZSMovementComponent::TryStartMantle()
{
	if (!CharacterOwner || !UpdatedComponent || IsMantling())
	{
		return false;
	}
	if (!(IsMovingOnGround() || IsFalling() || IsWallRunning()))
	{
		return false;
	}

	const FVector Forward = ZSMovement::Flatten(UpdatedComponent->GetForwardVector()).GetSafeNormal();

	// Don't mantle if the player is pulling away.
	const FVector InputDir = GetInputDirection2D();
	if (!InputDir.IsNearlyZero() && FVector::DotProduct(InputDir, Forward) < 0.2f)
	{
		return false;
	}

	UWorld* World = GetWorld();
	const float Radius = GetCapsuleRadius();
	const float HalfHeight = GetCapsuleHalfHeight();
	const FVector Location = UpdatedComponent->GetComponentLocation();
	const float FeetZ = Location.Z - HalfHeight;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSMantle), false, CharacterOwner);
	FCollisionResponseParams ResponseParams;
	UpdatedPrimitive->InitSweepCollisionParams(Params, ResponseParams);
	const ECollisionChannel Channel = UpdatedComponent->GetCollisionObjectType();

	// 1) Find a wall in front, between the min and max mantle heights.
	FHitResult WallHit;
	bool bFoundWall = false;
	const float Reach = Radius + MantleReach;
	const int32 NumSamples = bVaultThinWalls ? 7 : 4;
	const float Lowest = bVaultThinWalls ? FMath::Min(MantleMinHeight, 36.f) : MantleMinHeight;   // (a knee-high wall is stepped over as well)
	for (int32 i = 0; i < NumSamples && !bFoundWall; ++i)
	{
		const float SampleHeight = FMath::Lerp(Lowest, MantleMaxHeight - 10.f, static_cast<float>(i) / (NumSamples - 1));
		const FVector Start(Location.X, Location.Y, FeetZ + SampleHeight);
		if (World->LineTraceSingleByChannel(WallHit, Start, Start + Forward * Reach, Channel, Params, ResponseParams)
			&& !IsWalkable(WallHit)
			&& !Cast<APawn>(WallHit.GetActor()))
		{
			bFoundWall = true;
		}
	}
	if (!bFoundWall)
	{
		return false;
	}

	const FVector WallNormal = ZSMovement::Flatten(WallHit.ImpactNormal).GetSafeNormal();
	if (WallNormal.IsNearlyZero() || FVector::DotProduct(Forward, -WallNormal) < 0.5f)
	{
		return false; // too glancing
	}
	const FVector IntoWall = -WallNormal;

	// A thin wall or barrier in the missions: over it in one movement, down on the far side. (Until 31 December only a top wide enough to
	// stand on was climbed, so the village's walls could not be crossed at all.)
	if (bVaultThinWalls && TryStartVault(WallHit.ImpactPoint, IntoWall, Channel, Params, ResponseParams))
	{
		return true;
	}

	// 2) Find the top surface just beyond the wall face.
	const FVector TopXY = WallHit.ImpactPoint + IntoWall * (Radius + 4.f);
	const FVector DownStart(TopXY.X, TopXY.Y, FeetZ + MantleMaxHeight + 5.f);
	const FVector DownEnd(TopXY.X, TopXY.Y, FeetZ + MantleMinHeight - 5.f);
	FHitResult TopHit;
	if (!World->LineTraceSingleByChannel(TopHit, DownStart, DownEnd, Channel, Params, ResponseParams)
		|| !IsWalkable(TopHit)
		|| TopHit.bStartPenetrating)
	{
		return false;
	}

	const float LedgeHeight = TopHit.ImpactPoint.Z - FeetZ;
	if (LedgeHeight < MantleMinHeight || LedgeHeight > MantleMaxHeight)
	{
		return false;
	}
	if (IsMovingOnGround() && LedgeHeight <= MaxStepHeight)
	{
		return false;
	}
	// No climbing onto car roofs, awnings or rooftops the zombies can't reach.
	if (!IsReachableGround(TopHit.ImpactPoint, 90.f))
	{
		return false;
	}

	// 3) Clearance: standing capsule first, crouched capsule as fallback.
	const ACharacter* DefaultCharacter = CharacterOwner->GetClass()->GetDefaultObject<ACharacter>();
	const float StandHalfHeight = DefaultCharacter->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float CrouchHalfHeight = GetCrouchedHalfHeight();

	auto Fits = [&](const FVector& Center, float TestHalfHeight)
	{
		return !World->OverlapBlockingTestByChannel(Center, FQuat::Identity, Channel,
			FCollisionShape::MakeCapsule(Radius, TestHalfHeight), Params, ResponseParams);
	};

	const float TopZ = TopHit.ImpactPoint.Z;
	const bool bStandFits = Fits(FVector(TopXY.X, TopXY.Y, TopZ + StandHalfHeight + 2.f), StandHalfHeight);
	const bool bCrouchFits = bStandFits || Fits(FVector(TopXY.X, TopXY.Y, TopZ + CrouchHalfHeight + 2.f), CrouchHalfHeight);
	if (!bCrouchFits)
	{
		return false;
	}

	if (!bStandFits && !IsCrouching())
	{
		bWantsToCrouch = true;
		Crouch(false);
	}

	// Vertical path above us must be clear too (low ceilings).
	const float CurrentHalfHeight = GetCapsuleHalfHeight();
	const FVector Target(TopXY.X, TopXY.Y, TopZ + CurrentHalfHeight + 2.f);
	const FVector RiseTop(Location.X, Location.Y, Target.Z);
	if (!Fits(RiseTop, CurrentHalfHeight))
	{
		return false;
	}

	if (IsWallRunning())
	{
		ExitWallRun();
	}
	if (IsSliding())
	{
		bWantsToCrouch = !bStandFits;
	}

	MantleStartLocation = UpdatedComponent->GetComponentLocation();
	MantleTargetLocation = Target;
	MantleForward = IntoWall;
	MantleElapsed = 0.f;
	const float HeightAlpha = FMath::GetRangePct(MantleMinHeight, MantleMaxHeight, LedgeHeight);
	MantleDuration = FMath::Lerp(MantleDurationLow, MantleDurationHigh, FMath::Clamp(HeightAlpha, 0.f, 1.f));
	DashTimeRemaining = 0.f;
	Velocity = FVector::ZeroVector;
	SetCustomMode(EZSCustomMovementMode::Mantle);
	return true;
}

bool UZSMovementComponent::TryStartVault(const FVector& Face, const FVector& Into, ECollisionChannel Channel, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response)
{
	UWorld* World = GetWorld();
	const float Radius = GetCapsuleRadius(), Half = GetCapsuleHalfHeight();
	const FVector Here = UpdatedComponent->GetComponentLocation();
	const float FeetZ = Here.Z - Half;
	// How high and how thick: the top felt along the way over it.
	constexpr float Step = 8.f, Thickest = 104.f;
	float TopZ = -BIG_NUMBER, Far = -1.f;
	for (float D = 3.f; D <= Thickest; D += Step)
	{
		const FVector At(Face.X + Into.X * D, Face.Y + Into.Y * D, 0.f);
		FHitResult Down;
		const bool bHit = World->LineTraceSingleByChannel(Down, FVector(At.X, At.Y, FeetZ + MantleMaxHeight + 5.f), FVector(At.X, At.Y, FeetZ + 24.f), Channel, Params, Response);
		if (bHit && Down.bStartPenetrating) { return false; }   // (taller than he can reach)
		if (!bHit || Down.ImpactPoint.Z < TopZ - 45.f)
		{
			if (TopZ > -BIG_NUMBER) { Far = D; break; }
			continue;
		}
		TopZ = FMath::Max(TopZ, float(Down.ImpactPoint.Z));
	}
	if (Far < 0.f || TopZ - FeetZ < 36.f) { return false; }
	// Somewhere to come down on the far side, room for him there, and nothing over the wall.
	const FVector Over(Face.X + Into.X * (Far + Radius + 6.f), Face.Y + Into.Y * (Far + Radius + 6.f), TopZ + Half + 4.f);
	FHitResult Ground;
	if (!World->LineTraceSingleByChannel(Ground, Over, FVector(Over.X, Over.Y, FeetZ - 320.f), Channel, Params, Response) || Ground.bStartPenetrating) { return false; }
	const FCollisionShape Body = FCollisionShape::MakeCapsule(Radius - 2.f, Half - 2.f);
	FHitResult Block;
	const FVector Up(Here.X, Here.Y, Over.Z);
	if (World->SweepSingleByChannel(Block, Here + FVector(0.f, 0.f, 4.f), Up, FQuat::Identity, Channel, Body, Params, Response)
		|| World->SweepSingleByChannel(Block, Up, Over, FQuat::Identity, Channel, Body, Params, Response)) { return false; }
	if (IsSliding()) { bWantsToCrouch = false; }
	MantleStartLocation = Here;
	MantleTargetLocation = Over;
	MantleForward = Into;
	MantleElapsed = 0.f;
	MantleDuration = FMath::Lerp(0.42f, 0.85f, FMath::Clamp(FMath::GetRangePct(MantleMinHeight, MantleMaxHeight, TopZ - FeetZ), 0.f, 1.f));
	DashTimeRemaining = 0.f;
	Velocity = FVector::ZeroVector;
	SetCustomMode(EZSCustomMovementMode::Mantle);
	UE_LOG(LogZS, Log, TEXT("Over a wall %.0f cm high and %.0f cm thick."), TopZ - FeetZ, Far);
	return true;
}

void UZSMovementComponent::PhysMantle(float DeltaTime, int32 Iterations)
{
	if (DeltaTime < MIN_TICK_TIME)
	{
		return;
	}

	MantleElapsed += DeltaTime;
	const float Alpha = FMath::Clamp(MantleElapsed / FMath::Max(MantleDuration, KINDA_SMALL_NUMBER), 0.f, 1.f);

	// Rise first (ease out), then pull forward over the lip (ease in/out).
	const float VertAlpha = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp(Alpha / 0.6f, 0.f, 1.f), 2.f);
	const float HorizAlpha = FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp((Alpha - 0.45f) / 0.55f, 0.f, 1.f), 2.f);

	FVector Desired;
	Desired.X = FMath::Lerp(MantleStartLocation.X, MantleTargetLocation.X, HorizAlpha);
	Desired.Y = FMath::Lerp(MantleStartLocation.Y, MantleTargetLocation.Y, HorizAlpha);
	Desired.Z = FMath::Lerp(MantleStartLocation.Z, MantleTargetLocation.Z, VertAlpha);

	const FVector Delta = Desired - UpdatedComponent->GetComponentLocation();
	FHitResult Hit;
	// Clearance was validated when the mantle started, so move without sweeping to avoid snagging the lip.
	SafeMoveUpdatedComponent(Delta, UpdatedComponent->GetComponentQuat(), false, Hit);
	Velocity = Delta / DeltaTime;

	if (Alpha >= 1.f)
	{
		SetMovementMode(MOVE_Walking);
		Velocity = MantleForward * MantleExitSpeed;
	}
}

// =============================================================================================
// Dash
// =============================================================================================

bool UZSMovementComponent::TryStartDash()
{
	if (DashCooldownRemaining > 0.f || IsMantling() || IsDashing() || !UpdatedComponent)
	{
		return false;
	}

	const bool bInAir = IsFalling() || IsWallRunning();
	if (bInAir && AirDashesRemaining <= 0)
	{
		return false;
	}

	FVector Dir = GetInputDirection2D();
	if (Dir.IsNearlyZero())
	{
		Dir = ZSMovement::Flatten(UpdatedComponent->GetForwardVector()).GetSafeNormal();
	}

	if (IsWallRunning())
	{
		ExitWallRun();
	}
	if (IsSliding())
	{
		ExitSlide(true);
	}

	DashDirection = Dir;
	Exertion = FMath::Min(1.f, Exertion + 0.07f);
	DashTimeRemaining = DashDuration;
	DashCooldownRemaining = DashCooldown;
	if (bInAir)
	{
		--AirDashesRemaining;
	}

	// The mission's roll (round 4): over the roll clip's whole length, as far as zs.Roll.Distance, the speed following the
	// clip's own root - instead of a 0.16 s burst with the animation playing on in place after it.
	if (bRaidAgilityApplied && !bInAir && CVarRollLegacy.GetValueOnGameThread() == 0)
	{
		static IConsoleVariable* RollTimeVar = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Roll.Time"));
		RollTotal = FMath::Clamp(RollTimeVar ? RollTimeVar->GetFloat() : 1.f, 0.4f, 2.f);
		RollElapsed = 0.f;
		RollDistance = FMath::Clamp(CVarRollDistance.GetValueOnGameThread(), 50.f, 800.f);
		// (The same pick of clip as the body's: the way he goes against the way he faces.)
		const FVector Local = UpdatedComponent->GetComponentTransform().InverseTransformVectorNoScale(Dir);
		const float A = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
		RollDir = FMath::Abs(A) <= 50.f ? 0 : (FMath::Abs(A) >= 130.f ? 3 : (A > 0.f ? 2 : 1));
		RollStart = UpdatedComponent->GetComponentLocation();
		RollLastLoc = RollStart;
		RollLastSpeed = 0.f;
		RollBlocked = 0.f;
		const float Recover = FMath::Clamp(CVarRollRecover.GetValueOnGameThread(), 0.3f, 1.f);
		DashTimeRemaining = RollTotal * Recover;
		DashCooldownRemaining = FMath::Max(DashCooldown, RollTotal * Recover + 0.35f);
		Velocity = FVector::UpVector * Velocity.Z;   // (TickDash, straight after, gives the first step's speed)
		++DashCount;
		OnDashStarted.Broadcast();
		UE_LOG(LogZS, Log, TEXT("Roll: %.0f cm over %.2f s (clip %d, %s curve)."), RollDistance, RollTotal, RollDir,
			RollProfiles[RollDir].Num() >= 4 && CVarRollUseClip.GetValueOnGameThread() != 0 ? TEXT("the clip's") : TEXT("the smooth"));
		return true;
	}

	Velocity = Dir * DashSpeed + FVector::UpVector * (bInAir ? 0.f : Velocity.Z);
	++DashCount;
	OnDashStarted.Broadcast();
	UE_LOG(LogZS, Log, TEXT("Dash: off at %.0f cm/s%s."), DashSpeed, bInAir ? TEXT(" (in the air)") : TEXT(""));
	return true;
}

void UZSMovementComponent::TickDash(float DeltaSeconds)
{
	if (RollTotal > 0.f)
	{
		// Held up by a wall (moved under a third of what the last step asked, for 0.15 s): the roll is over where it stands.
		if (UpdatedComponent)
		{
			const FVector Here = UpdatedComponent->GetComponentLocation();
			const float Moved = DeltaSeconds > KINDA_SMALL_NUMBER ? FVector::Dist2D(Here, RollLastLoc) / DeltaSeconds : 0.f;
			RollBlocked = (RollLastSpeed > 120.f && Moved < 0.35f * RollLastSpeed) ? RollBlocked + DeltaSeconds : 0.f;
			RollLastLoc = Here;
			if (RollBlocked > 0.15f)
			{
				UE_LOG(LogZS, Log, TEXT("Roll: held up by something after %.2f s, %.0f cm covered: ended there."), RollElapsed, FVector::Dist2D(RollStart, Here));
				RollTotal = 0.f;
				DashTimeRemaining = 0.f;
				Velocity = FVector::UpVector * Velocity.Z;
				return;
			}
		}
		RollElapsed += DeltaSeconds;
		const float U = FMath::Clamp(RollElapsed / RollTotal, 0.f, 1.f);
		const float U0 = FMath::Clamp((RollElapsed - DeltaSeconds) / RollTotal, 0.f, 1.f);
		// The stick bends the roll a little.
		const FVector In = GetInputDirection2D();
		const float SteerDeg = FMath::Clamp(CVarRollSteer.GetValueOnGameThread(), 0.f, 360.f) * DeltaSeconds;
		if (!In.IsNearlyZero() && SteerDeg > 0.f)
		{
			const float Delta = FMath::RadiansToDegrees(FMath::Atan2(FVector::CrossProduct(DashDirection, In).Z, FVector::DotProduct(DashDirection, In)));
			DashDirection = DashDirection.RotateAngleAxis(FMath::Clamp(Delta, -SteerDeg, SteerDeg), FVector::UpVector).GetSafeNormal2D();
		}
		// This step's share of the roll's ground, at this step's speed.
		const float Step = (RollShareAt(U) - RollShareAt(U0)) * RollDistance;
		const float Speed = DeltaSeconds > KINDA_SMALL_NUMBER ? Step / DeltaSeconds : 0.f;
		RollLastSpeed = Speed;
		Velocity = DashDirection * Speed + FVector::UpVector * Velocity.Z;
		const float Recover = FMath::Clamp(CVarRollRecover.GetValueOnGameThread(), 0.3f, 1.f);
		if (U >= Recover)
		{
			// The stick has him again: the speed he still has is braked like any other.
			UE_LOG(LogZS, Log, TEXT("Roll: control back after %.2f s, %.0f cm covered (%.0f cm/s still on)."), RollElapsed,
				FVector::Dist2D(RollStart, UpdatedComponent ? UpdatedComponent->GetComponentLocation() : RollStart), Speed);
			RollTotal = 0.f;
			DashTimeRemaining = 0.f;
		}
		else
		{
			DashTimeRemaining = (Recover - U) * RollTotal;
		}
		return;
	}
	if (DashTimeRemaining <= 0.f)
	{
		return;
	}

	DashTimeRemaining -= DeltaSeconds;
	if (DashTimeRemaining > 0.f)
	{
		// Hold dash velocity for its full duration (cancels friction and gravity in the air).
		const float Z = IsFalling() ? 0.f : Velocity.Z;
		Velocity = DashDirection * DashSpeed + FVector::UpVector * Z;
	}
	else
	{
		DashTimeRemaining = 0.f;
		const FVector Horizontal = ZSMovement::Flatten(Velocity).GetClampedToMaxSize(DashExitSpeed);
		Velocity = Horizontal + FVector::UpVector * Velocity.Z;
	}
}

// =============================================================================================
// Networking-ready saved moves
// =============================================================================================

void UZSMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bWantsToSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
	bWantsToDash = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;
}

FNetworkPredictionData_Client* UZSMovementComponent::GetPredictionData_Client() const
{
	if (ClientPredictionData == nullptr)
	{
		UZSMovementComponent* MutableThis = const_cast<UZSMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FZSNetworkPredictionData_Client(*this);
	}
	return ClientPredictionData;
}

void FZSSavedMove::Clear()
{
	Super::Clear();
	bSavedWantsToSprint = 0;
	bSavedWantsToDash = 0;
}

uint8 FZSSavedMove::GetCompressedFlags() const
{
	uint8 Result = Super::GetCompressedFlags();
	if (bSavedWantsToSprint)
	{
		Result |= FLAG_Custom_0;
	}
	if (bSavedWantsToDash)
	{
		Result |= FLAG_Custom_1;
	}
	return Result;
}

bool FZSSavedMove::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FZSSavedMove* Other = static_cast<const FZSSavedMove*>(NewMove.Get());
	if (bSavedWantsToSprint != Other->bSavedWantsToSprint || bSavedWantsToDash != Other->bSavedWantsToDash)
	{
		return false;
	}
	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

void FZSSavedMove::SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);
	if (const UZSMovementComponent* Move = Cast<UZSMovementComponent>(C->GetCharacterMovement()))
	{
		bSavedWantsToSprint = Move->bWantsToSprint;
		bSavedWantsToDash = Move->bWantsToDash;
	}
}

void FZSSavedMove::PrepMoveFor(ACharacter* C)
{
	Super::PrepMoveFor(C);
	if (UZSMovementComponent* Move = Cast<UZSMovementComponent>(C->GetCharacterMovement()))
	{
		Move->bWantsToSprint = bSavedWantsToSprint;
		Move->bWantsToDash = bSavedWantsToDash;
	}
}

FZSNetworkPredictionData_Client::FZSNetworkPredictionData_Client(const UCharacterMovementComponent& ClientMovement)
	: Super(ClientMovement)
{
}

FSavedMovePtr FZSNetworkPredictionData_Client::AllocateNewMove()
{
	return FSavedMovePtr(new FZSSavedMove());
}
