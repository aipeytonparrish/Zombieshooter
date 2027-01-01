#include "Player/ZSCameraComponent.h"
#include "Raid/ZSRaidTerrain.h"
#include "Player/ZSCoverComponent.h"
#include "Movement/ZSMovementComponent.h"
#include "Core/ZSGameUserSettings.h"
#include "Camera/CameraTypes.h"
#include "Player/ZSPlayerCharacter.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Weapons/ZSWeaponBase.h"
#include "HAL/IConsoleManager.h"

// Round 4 (20 Dec): the roll and the peek, calmer (the Division 2 camera: no FOV pop on a roll, almost no tilt on a peek).
static TAutoConsoleVariable<float> CVarRollFOVKick(TEXT("zs.Roll.FOVKick"), 1.5f,
	TEXT("The dodge roll: how much the view widens (degrees; the old quick dash took the full DashFOVKick, 12 - the pop read as fast and abrupt). Below 0 = the old kick."));
static TAutoConsoleVariable<float> CVarCoverCamRoll(TEXT("zs.Cover.CamRoll"), 3.f,
	TEXT("Cover: how far the view tilts stepping out round a high cover's edge (degrees; 8 before 20 Dec). Below 0 = the old 8."));
static TAutoConsoleVariable<float> CVarRaidCameraMotion(TEXT("zs.Raid.CameraMotion"), 0.72f,
	TEXT("Raid: how much the camera moves at all - head bob, sway, tilt, the kick of each shot, the body cam, hits and landings (1 = as it was; 0.72 = the default, 28% steadier). The lens look (grain, fringing, dark corners) is kept."));
static TAutoConsoleVariable<float> CVarRaidBodyCam(TEXT("zs.Raid.BodyCam"), 0.475f,
	TEXT("Raid: how much the camera moves like a body-worn camera - the wearer's breathing and weight shifts, each footfall, a roll into turns (0 = steady, 0.475 = the default (was 0.5), 1 = full). Also scaled by the camera-effects setting."));

// Round 6 (sights): the sight view's depth of field.
static TAutoConsoleVariable<float> CVarZSAimDOF(TEXT("zs.Aim.DOF"), 5.f,
	TEXT("Round 6: down real iron sights the eye focuses past the rear sight - how soft the rear sight is, as the blur's width in pixels on a 1920-wide screen (the receiver nearer the eye is softer, the front post and the target stay sharp; 0 = off, everything sharp as before). Live."));
static TAutoConsoleVariable<float> CVarZSAimDOFFocus(TEXT("zs.Aim.DOFFocus"), 40.f,
	TEXT("Round 6: the distance the eye focuses at down the sights, metres (anything past a few metres looks the same: the post and the target sharp)."));
static TAutoConsoleVariable<float> CVarZSAimDOFOptic(TEXT("zs.Aim.DOFOptic"), 0.f,
	TEXT("Round 6: the same soft focus on a mounted 3D scope's eyepiece housing, as a share of zs.Aim.DOF (0 = off: the picture in the glass is drawn over the housing and stays sharp either way)."));

UZSCameraComponent::UZSCameraComponent()
{
	bUsePawnControlRotation = true;
	FieldOfView = 90.f;
}

void UZSCameraComponent::AddLandingImpact(float FallSpeed)
{
	const float Dip = FMath::Min(FMath::Max(0.f, FallSpeed) * LandingDipPerSpeed, LandingDipMax) * MotionScale;
	// Push the spring downward; it settles back to zero on its own.
	DipVelocity -= Dip * 12.f;
}

void UZSCameraComponent::AddShotPunch(float Strength)
{
	Strength *= MotionScale;
	PunchVel.Pitch += Strength * FMath::FRandRange(18.f, 26.f);
	PunchVel.Yaw += Strength * FMath::FRandRange(-12.f, 12.f);
	PunchVel.Roll += Strength * FMath::FRandRange(-30.f, 30.f);
	PunchFOVVel += Strength * 30.f;
}

void UZSCameraComponent::AddKillPunch(bool bHeadshot)
{
	// About a 1-1.5 degree zoom-in on the shot-punch spring, gone in ~0.15 s.
	PunchFOVVel = FMath::Max(PunchFOVVel - (bHeadshot ? 90.f : 50.f) * MotionScale, -140.f);   // a multi-kill doesn't stack
}

void UZSCameraComponent::UpdateFeel(float DeltaTime, const UZSMovementComponent* Movement)
{
	{
		// Shot punch springs: stiff and well damped, so each shot is a sharp jolt that's gone in ~0.1 s.
		// (Stepped in pieces of at most 1/120 s, and a long frame counted as a tenth of a second at most: integrated in one
		// step, a 0.6 s hitch - a load, a screenshot - right after the slide's dip blew the spring up and turned the view
		// upside down.)
		const float K = 520.f, D = 38.f;
		const float Total = FMath::Min(DeltaTime, 0.1f);
		const int32 Steps = FMath::Max(1, FMath::CeilToInt(Total * 120.f));
		const float H = Total / Steps;
		auto Spring = [H, K, D](double& X, double& V) { V += (-K * X - D * V) * H; X += V * H; };
		float FX = PunchFOV, FV = PunchFOVVel;
		for (int32 S = 0; S < Steps; ++S)
		{
			Spring(Punch.Pitch, PunchVel.Pitch);
			Spring(Punch.Yaw, PunchVel.Yaw);
			Spring(Punch.Roll, PunchVel.Roll);
			FV += (-K * FX - D * FV) * H;
			FX += FV * H;
		}
		Punch.Pitch = FMath::Clamp(Punch.Pitch, -20.0, 20.0);
		Punch.Yaw = FMath::Clamp(Punch.Yaw, -20.0, 20.0);
		Punch.Roll = FMath::Clamp(Punch.Roll, -20.0, 20.0);
		PunchFOV = FMath::Clamp(FX, -20.f, 20.f);
		PunchFOVVel = FV;
	}
	const UZSGameUserSettings* Settings = UZSGameUserSettings::Get();
	// The SEAL mission scales every movement of the camera at once (zs.Raid.CameraMotion); the lens look is not motion.
	{
		const AZSPlayerCharacter* MotionChar = Cast<AZSPlayerCharacter>(GetOwner());
		MotionScale = MotionChar && MotionChar->IsRaid() ? FMath::Clamp(CVarRaidCameraMotion.GetValueOnGameThread(), 0.f, 1.5f) : 1.f;
	}
	const float EffectScale = FMath::Clamp(Settings->CameraEffectsScale, 0.f, 1.f) * MotionScale;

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
			TargetRoll = CoverComp->GetEdgeSide() * (CVarCoverCamRoll.GetValueOnGameThread() >= 0.f ? CVarCoverCamRoll.GetValueOnGameThread() : CoverLeanRoll) * CoverComp->GetPopAlpha();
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
		if (Movement->IsDashing())      TargetFOVKick = FMath::Max(TargetFOVKick, Movement->IsRollScripted() && CVarRollFOVKick.GetValueOnGameThread() >= 0.f ? CVarRollFOVKick.GetValueOnGameThread() : DashFOVKick);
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
	{
		// (Stepped like the punch above, so a long frame cannot blow it up.)
		const float Total = FMath::Min(DeltaTime, 0.1f);
		const int32 Steps = FMath::Max(1, FMath::CeilToInt(Total * 120.f));
		const float H = Total / Steps;
		for (int32 S = 0; S < Steps; ++S)
		{
			DipVelocity += (-LandingSpringStiffness * DipOffset - LandingSpringDamping * DipVelocity) * H;
			DipOffset += DipVelocity * H;
		}
	}
	DipOffset = FMath::Clamp(DipOffset, -LandingDipMax * 1.5f, LandingDipMax);

	// Winded: the view rises and falls with the breath, deeper and quicker the harder you have run.
	BreathPhase = FMath::Fmod(BreathPhase + DeltaTime * 2.f * PI * FMath::Lerp(0.28f, 0.75f, ExertionAlpha), 2.f * PI);
	const float BreathZ = Settings->bHeadBob ? FMath::Sin(BreathPhase) * FMath::Lerp(0.15f, 1.5f, ExertionAlpha) * EffectScale * (1.f - 0.6f * BobWeight) : 0.f;

	FeelOffset = FVector(0.f, BobY, BobZ + BreathZ + DipOffset * EffectScale);

	// The SEAL mission's lean tilts the picture the way the body tips (zero in every other mode).
	if (const AZSPlayerCharacter* LeanChar = Cast<AZSPlayerCharacter>(GetOwner()))
	{
		TargetRoll += LeanChar->GetLeanCameraRoll();
	}

	// ---- Tilt and FOV ----
	CurrentRoll = FMath::FInterpTo(CurrentRoll, TargetRoll * EffectScale, DeltaTime, TiltInterpSpeed);
	CurrentFOVKick = FMath::FInterpTo(CurrentFOVKick, TargetFOVKick * EffectScale, DeltaTime, FOVInterpSpeed);

	UpdateBodyCam(DeltaTime, Movement, Speed2D, EffectScale, Settings->bHeadBob);

	SetFieldOfView((Settings->FieldOfView + BaseFOVOffset + CurrentFOVKick * (1.f - ADSAlpha)) * ADSFOVMultiplier);
}

void UZSCameraComponent::AddBodyCamJolt(float Strength)
{
	if (BodyCamAmount <= 0.f)
	{
		return;
	}
	const float S = FMath::Clamp(Strength, 0.f, 2.f) * BodyCamAmount * 2.f;
	BodyCamJoltVel += FVector(FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-70.f, 70.f)) * S;
}

void UZSCameraComponent::UpdateBodyCam(float DeltaTime, const UZSMovementComponent* Movement, float Speed2D, float EffectScale, bool bHeadBob)
{
	// Only the SEAL mission wears the camera on the body; everywhere else this layer is exactly zero.
	const AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetOwner());
	const float Want = Char && Char->IsRaid() ? FMath::Clamp(CVarRaidBodyCam.GetValueOnGameThread(), 0.f, 1.f) * EffectScale : 0.f;
	BodyCamAmount = Want;
	if (Want <= 0.f || DeltaTime <= 0.f)
	{
		BodyCamRot = FRotator::ZeroRotator;
		BodyCamOffset = FVector::ZeroVector;
		BodyCamJolt = BodyCamJoltVel = FVector::ZeroVector;
		BodyCamTurnRoll = BodyCamTurnLag = BodyCamMove = 0.f;
		BodyCamLastYaw = GetComponentRotation().Yaw;
		bBodyCamStarted = false;
		return;
	}
	if (!bBodyCamStarted)
	{
		// First frame: no yaw rate yet.
		bBodyCamStarted = true;
		BodyCamLastYaw = GetComponentRotation().Yaw;
	}
	// 0.5 (the owner's "half body cam") is the reference strength: the figures below are what 0.5 gives.
	const float K = Want * 2.f;
	BodyCamTime += DeltaTime;
	const float T = BodyCamTime;
	// 0 standing, 1 at a jog, ~1.5 at a sprint.
	const float JogSpeed = Movement ? FMath::Max(Movement->JogSpeed, 1.f) : 400.f;
	BodyCamMove = FMath::FInterpTo(BodyCamMove, FMath::Clamp(Speed2D / JogSpeed, 0.f, 1.6f), DeltaTime, 5.f);
	// Aiming braces the body: the frame steadies (the sights must stay usable), but never goes dead still.
	const float Steady = FMath::Lerp(1.f, 0.3f, ADSAlpha);

	// 1. The wearer: breathing and small weight shifts. Slow, always there, stronger on the move.
	//    (PerlinNoise1D mostly stays within +-0.5 and never passes +-1, so these are about half a degree of pitch /
	//    yaw and one of roll at a jog - twice that at the very worst - and a little over half that standing still.)
	const float Drift = (0.6f + 0.4f * BodyCamMove) * Steady;
	const float Pitch = (FMath::PerlinNoise1D(T * 0.55f + 11.3f) * 0.9f + FMath::PerlinNoise1D(T * 1.9f + 3.1f) * 0.3f) * Drift;
	const float Yaw = (FMath::PerlinNoise1D(T * 0.47f + 27.9f) * 1.0f + FMath::PerlinNoise1D(T * 2.3f + 41.7f) * 0.3f) * Drift;
	float Roll = (FMath::PerlinNoise1D(T * 0.4f + 57.1f) * 1.8f + FMath::PerlinNoise1D(T * 1.7f + 63.3f) * 0.6f) * Drift;

	// 2. Footfalls: the chest drops a touch on each step and rocks side to side (the head-bob phase is the stride).
	const float Stride = bHeadBob ? BobWeight * FMath::Lerp(1.f, 1.45f, FMath::Clamp((BodyCamMove - 1.f) * 2.f, 0.f, 1.f)) * Steady : 0.f;
	const float StepZ = -FMath::Abs(FMath::Sin(BobPhase)) * 1.7f * Stride;
	const float StepY = FMath::Sin(BobPhase) * 1.2f * Stride;
	Roll += FMath::Sin(BobPhase) * 0.75f * Stride;
	const float StepPitch = FMath::Sin(BobPhase * 2.f + 0.6f) * 0.22f * Stride;

	// 3. Turning: the frame rolls into the turn and trails it a little, then catches up.
	const float YawNow = GetComponentRotation().Yaw;
	const float YawRate = FMath::FindDeltaAngleDegrees(BodyCamLastYaw, YawNow) / DeltaTime;
	BodyCamLastYaw = YawNow;
	BodyCamTurnRoll = FMath::FInterpTo(BodyCamTurnRoll, FMath::Clamp(YawRate * 0.011f, -2.0f, 2.0f), DeltaTime, 6.f);
	BodyCamTurnLag = FMath::FInterpTo(BodyCamTurnLag, FMath::Clamp(-YawRate * 0.005f, -0.9f, 0.9f) * Steady, DeltaTime, 9.f);

	// 4. Jolts (hits taken): a stiff, well damped spring.
	{
		// (Explicit integration: a long frame is stepped as a short one so the spring cannot blow up.)
		const float Stiff = 260.f, Damp = 22.f, Dt = FMath::Min(DeltaTime, 1.f / 30.f);
		BodyCamJoltVel += (-Stiff * BodyCamJolt - Damp * BodyCamJoltVel) * Dt;
		BodyCamJoltVel = BodyCamJoltVel.BoundToCube(400.f);
		BodyCamJolt += BodyCamJoltVel * Dt;
		BodyCamJolt = BodyCamJolt.BoundToCube(6.f);
	}

	// Through a scope the reticle is fixed to the middle of the picture, so the picture must be the aim: the layer
	// fades out as the scoped view comes in.
	// (Down the iron sights as well: the front sight is the reticle.)
	const UZSWeaponComponent* SightWC = Char->GetWeaponComponent();
	const bool bOnSights = SightWC && SightWC->GetSightAlpha() > 0.5f;
	BodyCamUnscoped = FMath::FInterpTo(BodyCamUnscoped, Char->IsScopedFirstPerson() || bOnSights ? 0.f : 1.f, DeltaTime, 14.f);
	const float U = BodyCamUnscoped;
	BodyCamRot = FRotator(
		(Pitch + StepPitch) * K + BodyCamJolt.X,
		(Yaw + BodyCamTurnLag) * K + BodyCamJolt.Y,
		(Roll + BodyCamTurnRoll) * K + BodyCamJolt.Z) * U;
	BodyCamOffset = FVector(0.f, StepY * K, StepZ * K) * U;
}

void UZSCameraComponent::GetCameraView(float DeltaTime, FMinimalViewInfo& DesiredView)
{
	Super::GetCameraView(DeltaTime, DesiredView);

	// Offsets are applied in yaw-only space so bob doesn't swing with pitch.
	const FRotator YawOnly(0.f, DesiredView.Rotation.Yaw, 0.f);
	DesiredView.Location += YawOnly.RotateVector(FVector(0.f, FeelOffset.Y, 0.f)) + FVector(0.f, 0.f, FeelOffset.Z);
	DesiredView.Rotation.Roll += CurrentRoll;
	if (const AZSPlayerCharacter* FallChar = Cast<AZSPlayerCharacter>(GetOwner()))
	{
		DesiredView.Rotation.Roll += FallChar->GetDeathViewRoll();
	}
	DesiredView.Rotation += Punch;
	DesiredView.FOV += PunchFOV * FMath::Min(1.f, ADSFOVMultiplier);   // (in a scope a degree is a tenth of the picture)
	if (BodyCamAmount > 0.f)
	{
		DesiredView.Location += YawOnly.RotateVector(FVector(0.f, BodyCamOffset.Y, 0.f)) + FVector(0.f, 0.f, BodyCamOffset.Z);
		DesiredView.Rotation += BodyCamRot;
		// The lens of a small worn camera: grain, colour fringing toward the edges, darker corners. (From the body cam's
		// own strength: the steadier camera keeps the look.)
		const float K = BodyCamAmount * 2.f / FMath::Max(MotionScale, 0.25f);
		FPostProcessSettings& PP = DesiredView.PostProcessSettings;
		DesiredView.PostProcessBlendWeight = 1.f;
		PP.bOverride_FilmGrainIntensity = true;
		PP.FilmGrainIntensity = FMath::Min(0.32f * K, 0.7f) * FMath::Lerp(0.15f, 1.f, BodyCamUnscoped);   // (gunplay r4: a clean picture through the glass)
		// (1.1 per unit: two reviews running saw rainbow edges on the towers, the rifles and the windows - a little less.)
		// (0.75 per unit, up to 1.8: a third review still saw strong rainbow edges at the screen's sides - about half.)
		// (0.4 per unit, up to 0.9: a fourth review called the fringe on a tank at the frame's side "a broken render" -
		// down to a trace; then half again, still split at the frame's sides at 1080p.)
		// (0.06 per unit, up to 0.15: a fifth review still saw lights at the frame's side split into rainbow rays - a trace.)
		PP.SceneFringeIntensity = FMath::Max(PP.bOverride_SceneFringeIntensity ? PP.SceneFringeIntensity : 0.f, FMath::Min(0.02f * K, 0.05f));
		PP.bOverride_SceneFringeIntensity = true;
		// (Never less than what low health / aiming / dread already asked for.)
		PP.VignetteIntensity = FMath::Max(PP.bOverride_VignetteIntensity ? PP.VignetteIntensity : 0.f, FMath::Min(0.42f + 0.16f * K, 0.8f) * (AZSRaidTerrain::IsSealTheatre() ? 0.3f : 1.f));
		PP.bOverride_VignetteIntensity = true;
	}
	// The sight view: the eye goes from over the shoulder down onto the gun's own sights (the gun is placed there by the
	// weapon component, pointing where the view looks).
	if (const AZSPlayerCharacter* SightChar = Cast<AZSPlayerCharacter>(GetOwner()))
	{
		const UZSWeaponComponent* WC = SightChar->GetWeaponComponent();
		FVector Eye;
		// (First person: the gun comes to the eye, not the eye to the gun; only the soft focus below is the same.)
		const bool bFPSights = WC && WC->UsesFPSights();
		if (WC && WC->GetSightAlpha() > 0.f && (bFPSights || WC->GetSightEye(Eye)))
		{
			const float A = WC->GetSightAlpha();
			const float E = A * A * (3.f - 2.f * A);
			if (!bFPSights)
			{
				// (The bob and the tilt stay, less: a held rifle still moves with the breath, but the sights must stay usable.)
				DesiredView.Location = FMath::Lerp(DesiredView.Location, Eye + (DesiredView.Location - GetComponentLocation()) * 0.35f, E);
				DesiredView.Rotation.Roll = FMath::Lerp(DesiredView.Rotation.Roll, DesiredView.Rotation.Roll * 0.3f, E);
			}
			// Round 6 (zs.Aim.DOF): the eye focuses past the rear sight. A real lens's depth of field, set from how soft the
			// rear sight should be: the rear sight a hand's width from the eye is a soft ring, the receiver under it softer
			// still, the front post (four to five times further off) and the target sharp. The blur's width on screen for a
			// thing D from the eye, focused far, is SensorWidth / (4 tan^2(FOV / 2) x Fstop x D): the sensor width is solved
			// from the blur wanted at the rear sight, so it holds at any field of view and any screen.
			const AZSWeaponBase* Gun = WC->GetCurrentWeapon();
			const float BlurPx = CVarZSAimDOF.GetValueOnGameThread();
			if (Gun && BlurPx > 0.f && (Gun->Stats.bIronSights || (Gun->Stats.OpticPower > 0.f && !ZSScopeIsView() && !Gun->Stats.bSightScope && CVarZSAimDOFOptic.GetValueOnGameThread() > 0.f)))
			{
				const bool bOptic = !Gun->Stats.bIronSights;
				// (cm from the eye to the rear sight / the scope's eyepiece)
				// (In first person the arms and the gun are drawn squashed toward the lens: the rear sight's depth is too.)
				const float Near = FMath::Max(bOptic ? FMath::Abs(Gun->Stats.OpticEyepiece.X - Gun->Stats.SightViewEye.X) : FVector::Dist(Gun->Stats.IronRear, Gun->Stats.SightViewEye), 4.f)
					* (bFPSights && bEnableFirstPersonScale ? FMath::Clamp(FirstPersonScale, 0.05f, 1.f) : 1.f);
				const float Want = FMath::Clamp(BlurPx * (bOptic ? CVarZSAimDOFOptic.GetValueOnGameThread() : 1.f), 0.f, 60.f) / 1920.f * E;
				const float Fstop = 4.f;
				const float TanHalf = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(DesiredView.FOV, 10.f, 150.f) * 0.5f));
				FPostProcessSettings& PP = DesiredView.PostProcessSettings;
				DesiredView.PostProcessBlendWeight = 1.f;
				PP.bOverride_DepthOfFieldFstop = true;
				PP.DepthOfFieldFstop = Fstop;
				PP.bOverride_DepthOfFieldMinFstop = true;
				PP.DepthOfFieldMinFstop = 0.f;   // (a round blur, not the blades' polygon)
				PP.bOverride_DepthOfFieldSensorWidth = true;
				PP.DepthOfFieldSensorWidth = FMath::Max(Want * 4.f * TanHalf * TanHalf * Fstop * Near * 10.f, 0.1f);   // (mm)
				PP.bOverride_DepthOfFieldFocalDistance = true;
				PP.DepthOfFieldFocalDistance = FMath::Clamp(CVarZSAimDOFFocus.GetValueOnGameThread(), 1.f, 1000.f) * 100.f;
			}
		}
	}
	if (ShotAlpha > 0.f)
	{
		// A set shot (the confirm): eased in from wherever the shoulder camera was, still breathing a little.
		DesiredView.Location = FMath::Lerp(DesiredView.Location, ShotPos, ShotAlpha);
		DesiredView.Rotation = FQuat::Slerp(DesiredView.Rotation.Quaternion(), ShotRot.Quaternion(), ShotAlpha).Rotator() + BodyCamRot * (0.4f * ShotAlpha);
	}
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
	ADSFOVMultiplier = FMath::Clamp(Multiplier, 0.05f, 1.f);
	ADSAlpha = FMath::Clamp(InADSAlpha, 0.f, 1.f);
}
