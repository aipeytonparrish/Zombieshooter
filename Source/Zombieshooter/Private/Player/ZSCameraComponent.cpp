#include "Player/ZSCameraComponent.h"
#include "Player/ZSCoverComponent.h"
#include "Movement/ZSMovementComponent.h"
#include "Core/ZSGameUserSettings.h"
#include "Camera/CameraTypes.h"

UZSCameraComponent::UZSCameraComponent()
{
	bUsePawnControlRotation = true;
	FieldOfView = 90.f;
}

void UZSCameraComponent::AddLandingImpact(float FallSpeed)
{
	const float Dip = FMath::Min(FMath::Max(0.f, FallSpeed) * LandingDipPerSpeed, LandingDipMax);
	// Push the spring downward; it settles back to zero on its own.
	DipVelocity -= Dip * 12.f;
}

void UZSCameraComponent::AddShotPunch(float Strength)
{
	PunchVel.Pitch += Strength * FMath::FRandRange(18.f, 26.f);
	PunchVel.Yaw += Strength * FMath::FRandRange(-12.f, 12.f);
	PunchVel.Roll += Strength * FMath::FRandRange(-30.f, 30.f);
	PunchFOVVel += Strength * 30.f;
}

void UZSCameraComponent::AddKillPunch(bool bHeadshot)
{
	// About a 1-1.5 degree zoom-in on the shot-punch spring, gone in ~0.15 s.
	PunchFOVVel = FMath::Max(PunchFOVVel - (bHeadshot ? 90.f : 50.f), -140.f);   // a multi-kill doesn't stack
}

void UZSCameraComponent::UpdateFeel(float DeltaTime, const UZSMovementComponent* Movement)
{
	{
		// Shot punch springs: stiff and well damped, so each shot is a sharp jolt that's gone in ~0.1 s.
		const float K = 520.f, D = 38.f;
		auto Spring = [DeltaTime, K, D](double& X, double& V) { V += (-K * X - D * V) * DeltaTime; X += V * DeltaTime; };
		Spring(Punch.Pitch, PunchVel.Pitch);
		Spring(Punch.Yaw, PunchVel.Yaw);
		Spring(Punch.Roll, PunchVel.Roll);
		float FX = PunchFOV, FV = PunchFOVVel;
		FV += (-K * FX - D * FV) * DeltaTime;
		FX += FV * DeltaTime;
		PunchFOV = FX;
		PunchFOVVel = FV;
	}
	const UZSGameUserSettings* Settings = UZSGameUserSettings::Get();
	const float EffectScale = FMath::Clamp(Settings->CameraEffectsScale, 0.f, 1.f);

	float TargetRoll = 0.f;
	float TargetFOVKick = 0.f;
	float BobTarget = 0.f;
	float Speed2D = 0.f;
	float SprintAlpha = 0.f;

	if (Movement)
	{
		Speed2D = Movement->Velocity.Size2D();
		const bool bGrounded = Movement->MovementMode == MOVE_Walking;
		const bool bSprinting = Movement->IsSprinting();
		SprintAlpha = bSprinting ? 1.f : 0.f;
		TacAlpha = FMath::FInterpTo(TacAlpha, bSprinting && Movement->IsTacSprinting() ? 1.f : 0.f, DeltaTime, 7.f);
		ExertionAlpha = Movement->GetExertion();

		// Head bob only while walking on the ground at speed.
		if (bGrounded && Speed2D > 60.f)
		{
			BobTarget = FMath::Clamp(Speed2D / FMath::Max(Movement->JogSpeed, 1.f), 0.f, 1.f);
		}

		// Tilt
		if (Movement->IsSliding())
		{
			TargetRoll = -SlideTilt;
		}
		else if (Movement->IsWallRunning())
		{
			// Lean away from the wall.
			TargetRoll = Movement->GetWallRunSide() == EZSWallSide::Right ? -WallRunTilt : WallRunTilt;
		}
		else if (const UZSCoverComponent* CoverComp = GetOwner() ? GetOwner()->FindComponentByClass<UZSCoverComponent>() : nullptr;
			CoverComp && CoverComp->IsInCover() && CoverComp->IsHighCover())
		{
			// Peeking round the edge of high cover leans the view out that way (and back in when you let go).
			TargetRoll = CoverComp->GetEdgeSide() * CoverLeanRoll * CoverComp->GetPopAlpha();
		}
		else if (const AActor* Owner = GetOwner())
		{
			const float Strafe = FVector::DotProduct(Movement->Velocity, Owner->GetActorRightVector()) / FMath::Max(Movement->SprintSpeed, 1.f);
			TargetRoll = FMath::Clamp(Strafe, -1.f, 1.f) * StrafeTilt;
		}

		// Dropping into a slide sinks the view and nods it forward; standing back up pushes it up a touch.
		const bool bSlidingNow = Movement->IsSliding();
		if (bSlidingNow != bWasSliding)
		{
			// Soft: the eye-height spring already carries the drop and the rise; these only add weight to them.
			if (bSlidingNow)
			{
				DipVelocity -= 80.f * EffectScale;
				PunchVel.Pitch -= 9.f * EffectScale;
			}
			else
			{
				DipVelocity += 30.f * EffectScale;
				PunchVel.Pitch += 3.f * EffectScale;
			}
			bWasSliding = bSlidingNow;
		}

		// FOV kick (largest active effect wins)
		if (bSprinting)                 TargetFOVKick = FMath::Max(TargetFOVKick, SprintFOVKick + (Movement->IsTacSprinting() ? TacSprintFOVKick : 0.f));
		if (Movement->IsSliding())      TargetFOVKick = FMath::Max(TargetFOVKick, SlideFOVKick);
		if (Movement->IsWallRunning())  TargetFOVKick = FMath::Max(TargetFOVKick, WallRunFOVKick);
		if (Movement->IsDashing())      TargetFOVKick = FMath::Max(TargetFOVKick, DashFOVKick);
	}

	// ---- Head bob ----
	if (!Settings->bHeadBob)
	{
		BobTarget = 0.f;
	}
	BobWeight = FMath::FInterpTo(BobWeight, BobTarget, DeltaTime, 6.f);
	// Steps come a little slower at a slower game pace (cadence changes less than speed).
	const float Frequency = FMath::Lerp(BobFrequencyJog, BobFrequencySprint, SprintAlpha) * FMath::Lerp(1.f, ZSGamePace(), 0.5f);
	BobPhase = FMath::Fmod(BobPhase + DeltaTime * Frequency * 2.f * PI, 2.f * PI);
	const float AmpScale = FMath::Lerp(1.f, BobSprintAmplitudeScale, SprintAlpha) * (1.f + 0.3f * TacAlpha) * BobWeight * EffectScale;
	const float BobZ = FMath::Sin(BobPhase * 2.f) * BobVerticalAmplitude * AmpScale;
	const float BobY = FMath::Sin(BobPhase) * BobHorizontalAmplitude * AmpScale;

	// ---- Landing dip (damped spring) ----
	const float SpringAccel = -LandingSpringStiffness * DipOffset - LandingSpringDamping * DipVelocity;
	DipVelocity += SpringAccel * DeltaTime;
	DipOffset += DipVelocity * DeltaTime;
	DipOffset = FMath::Clamp(DipOffset, -LandingDipMax * 1.5f, LandingDipMax);

	// Winded: the view rises and falls with the breath, deeper and quicker the harder you have run.
	BreathPhase = FMath::Fmod(BreathPhase + DeltaTime * 2.f * PI * FMath::Lerp(0.28f, 0.75f, ExertionAlpha), 2.f * PI);
	const float BreathZ = Settings->bHeadBob ? FMath::Sin(BreathPhase) * FMath::Lerp(0.15f, 1.5f, ExertionAlpha) * EffectScale * (1.f - 0.6f * BobWeight) : 0.f;

	FeelOffset = FVector(0.f, BobY, BobZ + BreathZ + DipOffset * EffectScale);

	// ---- Tilt and FOV ----
	CurrentRoll = FMath::FInterpTo(CurrentRoll, TargetRoll * EffectScale, DeltaTime, TiltInterpSpeed);
	CurrentFOVKick = FMath::FInterpTo(CurrentFOVKick, TargetFOVKick * EffectScale, DeltaTime, FOVInterpSpeed);

	SetFieldOfView((Settings->FieldOfView + BaseFOVOffset + CurrentFOVKick * (1.f - ADSAlpha)) * ADSFOVMultiplier);
}

void UZSCameraComponent::GetCameraView(float DeltaTime, FMinimalViewInfo& DesiredView)
{
	Super::GetCameraView(DeltaTime, DesiredView);

	// Offsets are applied in yaw-only space so bob doesn't swing with pitch.
	const FRotator YawOnly(0.f, DesiredView.Rotation.Yaw, 0.f);
	DesiredView.Location += YawOnly.RotateVector(FVector(0.f, FeelOffset.Y, 0.f)) + FVector(0.f, 0.f, FeelOffset.Z);
	DesiredView.Rotation.Roll += CurrentRoll;
	DesiredView.Rotation += Punch;
	DesiredView.FOV += PunchFOV;
}

FTransform UZSCameraComponent::GetViewFeelLocalTransform() const
{
	const FRotator ViewRotation = GetComponentRotation();
	const FRotator YawOnly(0.f, ViewRotation.Yaw, 0.f);
	const FVector WorldOffset = YawOnly.RotateVector(FVector(0.f, FeelOffset.Y, 0.f)) + FVector(0.f, 0.f, FeelOffset.Z);
	return FTransform(FRotator(0.f, 0.f, CurrentRoll), ViewRotation.UnrotateVector(WorldOffset));
}

void UZSCameraComponent::SetADSFOVMultiplier(float Multiplier, float InADSAlpha)
{
	ADSFOVMultiplier = FMath::Clamp(Multiplier, 0.2f, 1.f);
	ADSAlpha = FMath::Clamp(InADSAlpha, 0.f, 1.f);
}
