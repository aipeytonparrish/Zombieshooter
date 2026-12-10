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
	bool IsAtEdge() const { return bAtLeftEdge || bAtRightEdge; }
	float GetCoverTopZ() const { return CoverTopZ; }

	/** Yaw the body should face while in cover and not aiming. */
	float GetFacingYaw() const { return (-WallNormal).Rotation().Yaw; }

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
	float CoverTopZ = 0.f;
	float PopAlpha = 0.f;
	bool bBlindFire = false;
	bool bAtLeftEdge = false;
	bool bAtRightEdge = false;
	float EdgeSide = 1.f;
	float AwayTime = 0.f;
	float StepOut = 0.f;           // current lateral step-out (cm, + right)
	float ReprobeTimer = 0.f;
	FVector MoveIntent = FVector::ZeroVector;

	// Vault: scripted arc over the cover.
	FVector VaultStart = FVector::ZeroVector;
	FVector VaultEnd = FVector::ZeroVector;
	float VaultPeakZ = 0.f;
	float VaultTimeLeft = 0.f;
};
