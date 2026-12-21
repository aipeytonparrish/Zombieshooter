#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraComponent.h"
#include "ZSCameraComponent.generated.h"

class UZSMovementComponent;

/**
 * First-person camera with movement feel layered on top of the control rotation:
 * head bob, slide / wall-run tilt, strafe lean, landing dip, and FOV kicks for sprint / slide / dash / wall-run.
 *
 * Effects are computed in UpdateFeel() (called from the character's Tick) and applied in GetCameraView(),
 * which runs after the controller has updated its rotation for the frame, so mouse aim never lags.
 * Base FOV and the head-bob toggle come from UZSGameUserSettings.
 *
 * Milestone 9 adds the over-the-shoulder mode on top of this component.
 */
UCLASS(ClassGroup = (Camera), meta = (BlueprintSpawnableComponent))
class ZOMBIESHOOTER_API UZSCameraComponent : public UCameraComponent
{
	GENERATED_BODY()

public:
	UZSCameraComponent();

	/** Advance all camera-feel effects. */
	void UpdateFeel(float DeltaTime, const UZSMovementComponent* Movement);

	/** Kick the landing dip. FallSpeed is the (positive) downward speed at impact. */
	void AddLandingImpact(float FallSpeed);

	/** Camera-only kick from a shot (the gun stays put, so it reads as the gun bucking): ~0.3 pistol .. 1.2 heavy. */
	void AddShotPunch(float Strength);
	/** Kill confirm: a quick zoom-in punch (no pitch). */
	void AddKillPunch(bool bHeadshot);

	virtual void GetCameraView(float DeltaTime, FMinimalViewInfo& DesiredView) override;

	/** The bob / roll offset GetCameraView applies to the view, expressed in this component's local space.
	 *  First-person view models apply it too so they stay locked to the view. */
	FTransform GetViewFeelLocalTransform() const;

	/** ADS zoom: final FOV = (settings FOV + kicks) * Multiplier. FOV kicks fade out while aiming. */
	void SetADSFOVMultiplier(float Multiplier, float ADSAlpha);

	/** The SEAL mission's body-worn-camera feel now in effect (0 = none; zs.Raid.BodyCam x the camera-effects setting). */
	float GetBodyCamAmount() const { return BodyCamAmount; }
	/** A jolt through the body cam (a hit taken, a blast near by): Strength about 0.3 - 1.5. */
	void AddBodyCamJolt(float Strength);

	// ---- Tuning ----

	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera|HeadBob", meta = (ForceUnits = "cm"))
	float BobVerticalAmplitude = 1.1f;

	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera|HeadBob", meta = (ForceUnits = "cm"))
	float BobHorizontalAmplitude = 0.7f;

	/** Bob cycles per second at jog speed and at sprint speed. */
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera|HeadBob")
	float BobFrequencyJog = 1.7f;

	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera|HeadBob")
	float BobFrequencySprint = 2.3f;

	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera|HeadBob")
	float BobSprintAmplitudeScale = 1.6f;

	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera|Tilt", meta = (ForceUnits = "deg"))
	float SlideTilt = 6.f;

	/** Lean (degrees of roll) while peeking round the edge of high cover. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ZS|Camera|Feel")
	float CoverLeanRoll = 8.f;


	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera|Tilt", meta = (ForceUnits = "deg"))
	float WallRunTilt = 12.f;

	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera|Tilt", meta = (ForceUnits = "deg"))
	float StrafeTilt = 1.2f;

	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera|Tilt")
	float TiltInterpSpeed = 8.f;

	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera|Landing", meta = (ForceUnits = "cm"))
	float LandingDipMax = 9.f;

	/** cm of dip per cm/s of fall speed. */
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera|Landing")
	float LandingDipPerSpeed = 0.008f;

	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera|Landing")
	float LandingSpringStiffness = 170.f;

	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera|Landing")
	float LandingSpringDamping = 18.f;

	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera|FOV", meta = (ForceUnits = "deg"))
	float SprintFOVKick = 5.f;
	/** Extra on top of the sprint kick while tactical sprinting. */
	float TacSprintFOVKick = 3.5f;
	float TacAlpha = 0.f;
	float ExertionAlpha = 0.f;
	float BreathPhase = 0.f;

	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera|FOV", meta = (ForceUnits = "deg"))
	float SlideFOVKick = 11.f;

	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera|FOV", meta = (ForceUnits = "deg"))
	float WallRunFOVKick = 6.f;

	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera|FOV", meta = (ForceUnits = "deg"))
	float DashFOVKick = 12.f;

	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera|FOV")
	float FOVInterpSpeed = 9.f;

	/** Added to the settings FOV (third person reads better a little narrower than first person). */
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Camera|FOV", meta = (ForceUnits = "deg"))
	float BaseFOVOffset = 0.f;

	/** A fixed cinematic shot the view blends to (Alpha 0..1): the mission's confirm over the Broker. */
	void SetShotOverride(const FVector& InPos, const FRotator& InRot, float InAlpha) { ShotPos = InPos; ShotRot = InRot; ShotAlpha = InAlpha; }

private:
	FVector ShotPos = FVector::ZeroVector;
	FRotator ShotRot = FRotator::ZeroRotator;
	float ShotAlpha = 0.f;
	float BobPhase = 0.f;
	float BobWeight = 0.f;
	float CurrentRoll = 0.f;
	float CurrentFOVKick = 0.f;
	float DipOffset = 0.f;
	float DipVelocity = 0.f;
	bool bWasSliding = false;

	/** Camera-space additive offset: Y = right, Z = up. */
	FVector FeelOffset = FVector::ZeroVector;

	float ADSFOVMultiplier = 1.f;
	float ADSAlpha = 0.f;
	FRotator Punch = FRotator::ZeroRotator;
	FRotator PunchVel = FRotator::ZeroRotator;
	float PunchFOV = 0.f;
	float PunchFOVVel = 0.f;

	// ---- Body cam (the SEAL mission only) ----
	void UpdateBodyCam(float DeltaTime, const UZSMovementComponent* Movement, float Speed2D, float EffectScale, bool bHeadBob);
	float BodyCamAmount = 0.f;
	/** The SEAL mission's scale on every camera movement (zs.Raid.CameraMotion); 1 elsewhere. */
	float MotionScale = 1.f;
	float BodyCamTime = 0.f;
	/** Added to the view's rotation / position (yaw-only space: X forward, Y right, Z up). */
	FRotator BodyCamRot = FRotator::ZeroRotator;
	FVector BodyCamOffset = FVector::ZeroVector;
	float BodyCamLastYaw = 0.f;
	float BodyCamTurnRoll = 0.f;
	float BodyCamTurnLag = 0.f;
	float BodyCamMove = 0.f;
	/** 1 normally, 0 looking through a scope (the layer is off there). */
	float BodyCamUnscoped = 1.f;
	bool bBodyCamStarted = false;
	/** Jolt spring (pitch, yaw, roll in degrees). */
	FVector BodyCamJolt = FVector::ZeroVector;
	FVector BodyCamJoltVel = FVector::ZeroVector;
};
