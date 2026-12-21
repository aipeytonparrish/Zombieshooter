#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ZSCoverComponent.generated.h"

class AZSPlayerCharacter;

UENUM()
enum class EZSCoverState : uint8
{
	None,
	Entering,   // sliding / running into the wall
	InCover,
	Vaulting,
};

/**
 * Snap-to-cover for the third-person player (the genre's defining move):
 *  - B (pad) / C, Ctrl or F (keyboard) near a waist-high or full-height wall snaps you to it; from a sprint you slide in.
 *  - In cover: move along the wall (stops at the edges), aim (LT) pops up over low cover or steps out round a high
 *    cover's edge, firing without aiming is blind fire, A vaults over low cover, LB rolls out, pushing away or B leaves.
 * Cover is found from the world's own collision (walls, sandbags, barriers, wrecks): no cover markers in the maps.
 */
UCLASS(ClassGroup = (ZS))
class ZOMBIESHOOTER_API UZSCoverComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UZSCoverComponent();

	/** Looks for cover in PreferredDir (else the camera's facing) and starts moving into it. False when there is none. */
	bool TryEnterCover(const FVector& PreferredDir);
	void ExitCover();
	/** Out of cover / out of a vault now, whatever state (death, respawn, teleports). */
	void ForceReset();
	/** Over low cover (A in cover). False when it's high cover or there's no room on the far side. */
	bool TryVault();

	/** Movement input while in cover (world space, unit-ish). Moves along the wall, or leaves when pushing away. */
	void HandleMoveInput(const FVector& WorldInput);

	bool IsInCover() const { return State == EZSCoverState::InCover || State == EZSCoverState::Entering; }
	bool IsSettled() const { return State == EZSCoverState::InCover; }
	bool IsVaulting() const { return State == EZSCoverState::Vaulting; }
	bool IsLowCover() const { return IsInCover() && bLow; }
	bool IsHighCover() const { return IsInCover() && !bLow; }
	/** Aiming out of cover (popped up over low cover / stepped round a high cover's edge). */
	bool IsPoppedOut() const { return IsInCover() && PopAlpha > 0.5f; }
	/** Firing from cover without aiming: the gun is held up over / round the cover. */
	bool IsBlindFiring() const { return IsSettled() && bBlindFire; }
	float GetPopAlpha() const { return PopAlpha; }
	FVector GetWallNormal() const { return WallNormal; }
	/** Along-the-wall direction: +1 right of the wall's facing, -1 left. Which edge a high-cover step-out uses. */
	float GetEdgeSide() const { return EdgeSide; }
	/** Along the wall the body faces (+1 the wall frame's right, -1 its left). */
	float GetFaceSide() const { return FaceSide; }
	bool IsAtEdge() const { return bAtLeftEdge || bAtRightEdge; }
	float GetCoverTopZ() const { return CoverTopZ; }

	/** Yaw the body should face while in cover and not aiming: side-on with the back to the wall, looking along it the
	 *  way you last moved (toward the edge you are at); zs.Cover.BackToWall 0 = square to the wall, as it was. */
	float GetFacingYaw() const;
	/** Degrees to lean the spine into the wall while settled in cover and not aiming (0 elsewhere). */
	float GetWallLean() const;
	/** Out of cover, a wall in reach ahead (where you are heading, or the camera's facing): for the on-screen prompt. */
	bool IsCoverInReach() const { return bCoverInReach; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---- Tuning ----
	UPROPERTY(EditAnywhere, Category = "ZS|Cover", meta = (ForceUnits = "cm")) float Reach = 190.f;
	UPROPERTY(EditAnywhere, Category = "ZS|Cover", meta = (ForceUnits = "cm")) float SprintReach = 480.f;
	/** Below this the wall is a step, not cover; up to HighCoverMin it's waist-high (crouch behind it). */
	UPROPERTY(EditAnywhere, Category = "ZS|Cover", meta = (ForceUnits = "cm")) float MinCoverHeight = 70.f;
	UPROPERTY(EditAnywhere, Category = "ZS|Cover", meta = (ForceUnits = "cm")) float HighCoverMin = 140.f;
	UPROPERTY(EditAnywhere, Category = "ZS|Cover", meta = (ForceUnits = "cm/s")) float EnterSpeed = 900.f;
	UPROPERTY(EditAnywhere, Category = "ZS|Cover") float AlongWallSpeedScale = 0.6f;
	UPROPERTY(EditAnywhere, Category = "ZS|Cover", meta = (ForceUnits = "cm")) float StepOutDistance = 62.f;
	UPROPERTY(EditAnywhere, Category = "ZS|Cover", meta = (ForceUnits = "s")) float VaultTime = 0.6f;

protected:
	virtual void BeginPlay() override;

private:
	AZSPlayerCharacter* GetChar() const;
	/** Probe for a wall from Origin (capsule centre height) along Dir; fills the cover's normal, top and height. */
	bool ProbeCover(const FVector& Origin, const FVector& Dir, float Distance, FVector& OutPoint, FVector& OutNormal, float& OutTopZ, bool& bOutLow) const;
	bool WallAt(const FVector& Origin, const FVector& IntoWall, float Distance, FHitResult& OutHit) const;
	void Settle();
	void UpdateInCover(float DeltaTime);
	void UpdateVault(float DeltaTime);
	void SetCrouched(bool bCrouch);
	float FeetZ() const;

	EZSCoverState State = EZSCoverState::None;
	bool bLow = true;
	FVector WallNormal = FVector::ForwardVector;
	FVector EnterTarget = FVector::ZeroVector;
	float EnterSpeedNow = 0.f;
	// Round 4: the eased way in (zs.Cover.Smooth) - from where he was, at the speed he was going, slowing to rest on the wall.
	FVector EnterStart = FVector::ZeroVector;
	float EnterT = 0.f;
	float EnterDur = 0.3f;
	float EnterM0 = 0.f;
	float StepOutVel = 0.f;
	/** Round 4, cover to cover: the cover he is running to (the cover button held in cover, the camera on it). */
	bool bC2C = false;
	FVector C2CTarget = FVector::ZeroVector;
	FVector C2CDir = FVector::ZeroVector;
	float C2CTime = 0.f;
	/** (Round its own cover's end first, when the straight way is blocked by it.) */
	bool bC2CVia = false;
	FVector C2CVia = FVector::ZeroVector;
	bool bNoExitPush = false;

public:
	/** Round 4: cover to cover - from cover, run to the cover the camera looks at (within zs.Cover.C2CRange) and take it.
	 *  False when there is none in view. */
	bool TryCoverToCover();
	bool IsMovingToCover() const { return bC2C; }
	/** 0..1 through the way in (1 once settled or out of cover). */
	float GetEnterAlpha() const { return State == EZSCoverState::Entering ? FMath::Clamp(EnterT / FMath::Max(EnterDur, 0.01f), 0.f, 1.f) : 1.f; }

private:
	void UpdateCoverToCover(float DeltaTime);
	float CoverTopZ = 0.f;
	float PopAlpha = 0.f;
	bool bBlindFire = false;
	bool bAtLeftEdge = false;
	bool bAtRightEdge = false;
	float EdgeSide = 1.f;
	/** Along the wall the body faces (+1 the wall frame's right, -1 its left): the way you last moved, or the edge. */
	float FaceSide = 1.f;
	bool bCoverInReach = false;
	float ReachProbeTimer = 0.f;
	float AwayTime = 0.f;
	float StepOut = 0.f;           // current lateral step-out (cm, + right)
	float ReprobeTimer = 0.f;
	FVector MoveIntent = FVector::ZeroVector;

	// Vault: scripted arc over the cover.
	FVector VaultStart = FVector::ZeroVector;
	FVector VaultEnd = FVector::ZeroVector;
	float VaultPeakZ = 0.f;
	float VaultTimeLeft = 0.f;

	// ---- Round 5 (motion-r5): the cover-to-cover marker and the turn round a corner ----
public:
	/** The small marker on the cover the cover button would run him to (settled in cover), or is running him to; the
	 *  raid HUD calls it once a frame (zs.Cover.C2CMarker). */
	void DrawCoverToCoverMarker(class UCanvas* Canvas, float Scale) const;
	/** True while he is going round a corner of his cover onto its next face. */
	bool IsTurningCorner() const { return bCornerPath && State == EZSCoverState::Entering; }
	/** Round a corner: the way the curve carries him (cm/s; the legs step it). Zero otherwise. */
	FVector GetCornerVelocity() const { return IsTurningCorner() ? CornerVel : FVector::ZeroVector; }
private:
	/** Where cover to cover would take him from here (the place by the next cover, the wall point the marker sits on,
	 *  round this cover's end first or not). bLog: say why not. */
	bool FindCoverToCover(FVector& OutTarget, FVector& OutMark, bool& bOutLow, bool& bOutVia, FVector& OutVia, bool bLog) const;
	/** At an edge, pushing on into it: round the corner onto the cover's next face (zs.Cover.Corner). */
	bool TryCornerTurn(float Side);
	bool bC2CPreview = false;
	FVector C2CMark = FVector::ZeroVector;
	float C2CPreviewTimer = 0.f;
	float C2CMarkAlpha = 0.f;
	float CornerHold = 0.f;
	/** The way in is a curve round a corner (start, this control point, the target). */
	bool bCornerPath = false;
	FVector EnterVia = FVector::ZeroVector;
	FVector CornerVel = FVector::ZeroVector;
	/** Round 5: round a corner, the stick still held the way it was (now straight off the new face) is not a pull away: it is
	 * ignored until it is let go or moved. */
	bool bCornerLatch = false;
	FVector CornerLatchDir = FVector::ZeroVector;
};
