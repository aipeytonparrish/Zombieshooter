#include "War/ZSWarAir.h"

#include "War/ZSGameMode_War.h"
#include "War/ZSWarTank.h"
#include "War/ZSWarSmoke.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSRaidSoldier.h"
#include "Combat/ZSBlast.h"
#include "Combat/ZSBloodSubsystem.h"
#include "Combat/ZSTracerSubsystem.h"
#include "Combat/ZSHealthComponent.h"
#include "Weapons/ZSWeaponTypes.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"
#include "Zombieshooter.h"

// ---- Settings ---------------------------------------------------------------------------------------------------------

static TAutoConsoleVariable<int32> CVarAir(TEXT("zs.War.Air"), 1,
	TEXT("1947: the air war over the town (fighters duelling overhead, the Reich's strafing and bomb runs on you, ours on them, flak). 0 = none (read when the mission starts; 0 later stops new planes and runs)."));
static TAutoConsoleVariable<int32> CVarAirDuel(TEXT("zs.War.Air.Duel"), 3,
	TEXT("1947 air war: fighters of each side duelling over the town, 300 to 600 m up (0 = none, at most 6). A downed one is replaced after 10 to 25 s. Live."));
static TAutoConsoleVariable<float> CVarAirRaidMin(TEXT("zs.War.Air.RaidMin"), 60.f,
	TEXT("1947 air war: the fewest seconds between the Reich's attack runs on where you are (strafing or bombs). Never during the lift-out."));
static TAutoConsoleVariable<float> CVarAirRaidMax(TEXT("zs.War.Air.RaidMax"), 120.f,
	TEXT("1947 air war: the most seconds between the Reich's attack runs on where you are."));
static TAutoConsoleVariable<float> CVarAirFirstRaid(TEXT("zs.War.Air.FirstRaid"), 55.f,
	TEXT("1947 air war: seconds after you land before the Reich's first attack run (0 = no attack runs on you at all)."));
static TAutoConsoleVariable<float> CVarAirOurs(TEXT("zs.War.Air.Ours"), 80.f,
	TEXT("1947 air war: about how many seconds between our fighters' strafing and bomb runs on the Reich's men and tanks (0 = none)."));
static TAutoConsoleVariable<float> CVarAirHealth(TEXT("zs.War.Air.Health"), 600.f,
	TEXT("1947 air war: what an attack run's fighter takes before it goes down (a rifle round is some 30 to 60, a squad man's hit 9). Duel fighters overhead: a sixth of it."));
static TAutoConsoleVariable<float> CVarAirStrafeDamage(TEXT("zs.War.Air.StrafeDamage"), 14.f,
	TEXT("1947 air war: damage of one strafing round landing within 1.6 m of a man."));
static TAutoConsoleVariable<float> CVarAirStrafeCap(TEXT("zs.War.Air.StrafeCap"), 60.f,
	TEXT("1947 air war: the most one strafing pass can take off you (standing in the line: dodgeable, not a sure death)."));
static TAutoConsoleVariable<float> CVarAirBombDamage(TEXT("zs.War.Air.BombDamage"), 220.f,
	TEXT("1947 air war: a bomb's damage at its centre (falling off to none at 11 m)."));
static TAutoConsoleVariable<float> CVarAirBombSafe(TEXT("zs.War.Air.BombSafe"), 16.f,
	TEXT("1947 air war: no bomb of the Reich's is aimed closer to you than this (metres, where you stood when it was called). You can still walk into one."));
static TAutoConsoleVariable<float> CVarAirSquadFire(TEXT("zs.War.Air.SquadFire"), 1.f,
	TEXT("1947 air war: how hard the men on the ground shoot at low planes of the other side (your squad at theirs, theirs at ours; 0 = not at all)."));
static TAutoConsoleVariable<float> CVarAirFlak(TEXT("zs.War.Air.Flak"), 1.f,
	TEXT("1947 air war: how often flak bursts in black puffs round the planes (0 = none). Live."));
static TAutoConsoleVariable<float> CVarAirHorizon(TEXT("zs.War.Air.Horizon"), 1.f,
	TEXT("1947 air war: how often guns flash low on the horizon (0 = none). Live."));
static TAutoConsoleVariable<int32> CVarAirDrones(TEXT("zs.War.Air.Drones"), 2,
	TEXT("1947 air war: drones of each side circling low over the street (the owner's Meshy drones; 0 = none, at most 6). Live."));
static TAutoConsoleVariable<float> CVarAirDroneHealth(TEXT("zs.War.Air.DroneHealth"), 120.f,
	TEXT("1947 air war: what a drone takes before it falls (two or three rifle hits)."));
static TAutoConsoleVariable<int32> CVarWarSky(TEXT("zs.War.Sky"), 1,
	TEXT("1947: 1 = the war-front sky (a lower, heavier broken cloud deck, darker cloud bases, smoky orange air low down under a greyer top); 0 = the sky as made. Live."));
static TAutoConsoleVariable<float> CVarWarSkyBase(TEXT("zs.War.Sky.Base"), 1.6f,
	TEXT("1947 war sky: the cloud deck's underside, km up (the engine's own 5)."));
static TAutoConsoleVariable<float> CVarWarSkyDepth(TEXT("zs.War.Sky.Depth"), 3.5f,
	TEXT("1947 war sky: the cloud deck's depth, km (the engine's own 10)."));
static TAutoConsoleVariable<float> CVarWarSkyStorm(TEXT("zs.War.Sky.Storm"), 0.5f,
	TEXT("1947 war sky: the cloud material's storm blend (StormClouds; 0 = fair-weather cloud)."));
static TAutoConsoleVariable<float> CVarWarSkyDark(TEXT("zs.War.Sky.Dark"), 0.6f,
	TEXT("1947 war sky: the clouds' albedo against the material's own (1 = as made; lower = darker, sootier)."));
static TAutoConsoleVariable<float> CVarWarSkyCover(TEXT("zs.War.Sky.Cover"), 0.15f,
	TEXT("1947 war sky: added to the cloud material's cover (Cloud_GlobalCoverage, its own -0.2: 0 = as made, 0.2 = twice the cloud, more = overcast)."));
static TAutoConsoleVariable<float> CVarWarSkyFogCut(TEXT("zs.War.Sky.FogCut"), 1500.f,
	TEXT("1947 war sky: the haze stops this many metres out, so the sky past the town glows through it (0 = the haze over all of it, as made). Keep it under the cloud deck's underside (zs.War.Sky.Base), or the deck shows a hazed circle with a hard edge. Dusk only (zs.War.Weather 0)."));
static TAutoConsoleVariable<float> CVarWarSkyFogMax(TEXT("zs.War.Sky.FogMax"), -1.f,
	TEXT("1947 war sky: the haze's most opacity (-1 = as made, 0.9)."));
static TAutoConsoleVariable<float> CVarWarSkySmoke(TEXT("zs.War.Sky.Smoke"), 1.f,
	TEXT("1947 war sky: the smoke in the air (the atmosphere's Mie haze thicker and orange, the Rayleigh blue weaker; 0 = clear air)."));
static TAutoConsoleVariable<float> CVarAirDuelKill(TEXT("zs.War.Air.DuelLethality"), 1.f,
	TEXT("1947 air war: how deadly the duellists' bursts are (1 = one goes down every half minute or so with three a side)."));

namespace
{
	const TCHAR* GPlaneUS = TEXT("/Game/ZS_Imported/Meshy/Props/SM_ZS_PlaneUS.SM_ZS_PlaneUS");
	const TCHAR* GPlaneDE = TEXT("/Game/ZS_Imported/Meshy/Planes/SM_ZS_PlaneDE.SM_ZS_PlaneDE");
	const TCHAR* GSoundPaths[] = {
		TEXT("/Game/RealWeaponSoundFX/WeaponMissileLauncher001/Combined_Cues/Cue_WpnMissileLauncherMissile_flyby.Cue_WpnMissileLauncherMissile_flyby"),
		TEXT("/Game/RealWeaponSoundFX/WeaponGutlingMiniGunG001/Combined_Cues/Cue_GutlingMiniGunG001_Shot_Single.Cue_GutlingMiniGunG001_Shot_Single"),
		TEXT("/Game/ZS/Audio/Distant/dist_gunfire_1.dist_gunfire_1"),
		TEXT("/Game/ZS/Audio/Distant/dist_boom.dist_boom"),
		TEXT("/Game/RealWeaponSoundFX/Bullet_Sound_FX/Combained_Cues/Cue_Bullet_whiz.Cue_Bullet_whiz"),
	};
	const TCHAR* GCrashFire = TEXT("/Game/RealisticFireFX/FX/Floor/NS_FireFloor_01.NS_FireFloor_01");
	const FLinearColor GBlue(0.35f, 0.65f, 1.f, 1.f);
	const FLinearColor GRed(1.f, 0.28f, 0.14f, 1.f);
	const float GGravity = 980.f;

	/** A sound at a place (or carried by Attach), heard out to Falloff. */
	UAudioComponent* AirSound(AActor* Owner, USoundBase* S, const FVector& At, float Volume, float Pitch, float Inner, float Falloff, USceneComponent* Attach = nullptr)
	{
		if (!S || !Owner)
		{
			return nullptr;
		}
		UAudioComponent* AC = NewObject<UAudioComponent>(Owner);
		AC->SetSound(S);
		AC->bAutoDestroy = true;
		AC->bOverrideAttenuation = true;
		FSoundAttenuationSettings& Att = AC->AttenuationOverrides;
		Att.bAttenuate = true;
		Att.bSpatialize = true;
		Att.AttenuationShape = EAttenuationShape::Sphere;
		Att.AttenuationShapeExtents = FVector(Inner, 0.f, 0.f);
		Att.FalloffDistance = Falloff;
		AC->SetVolumeMultiplier(Volume);
		AC->SetPitchMultiplier(Pitch);
		if (Attach)
		{
			AC->SetupAttachment(Attach);
		}
		else
		{
			AC->SetWorldLocation(At);
		}
		AC->RegisterComponent();
		if (!Attach)
		{
			AC->SetWorldLocation(At);
		}
		AC->Play();
		return AC;
	}

	void HitOnly(UPrimitiveComponent* C)
	{
		// (Only your rounds' channel: nothing walks into it, no camera or sight trace stops on it.)
		C->SetCollisionObjectType(ECC_WorldDynamic);
		C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		C->SetCollisionResponseToAllChannels(ECR_Ignore);
		C->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Block);
		C->SetGenerateOverlapEvents(false);
		C->SetCanEverAffectNavigation(false);
	}

	float Ground(const FVector& P) { return AZSRaidTerrain::HeightAt(P.X, P.Y); }

	/** Is a man of this team on the other side from a plane of this side? (The player's team is Seal, whichever side he is.) */
	bool IsFoe(EZSRaidTeam Team, bool bPlaneGerman, bool bPlayerGerman)
	{
		const bool bManGerman = (Team == EZSRaidTeam::Seal) == bPlayerGerman;
		return bManGerman != bPlaneGerman;
	}
}

// ---- One plane --------------------------------------------------------------------------------------------------------

AZSWarPlane::AZSWarPlane()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	// (Boxes round the fuselage and the wings, a little generous: at 60 m and 80 m a second a tight box was a lottery.)
	Body = CreateDefaultSubobject<UBoxComponent>(TEXT("Body"));
	Body->SetBoxExtent(FVector(560.f, 150.f, 150.f));
	HitOnly(Body);
	RootComponent = Body;
	Wings = CreateDefaultSubobject<UBoxComponent>(TEXT("Wings"));
	Wings->SetupAttachment(Body);
	Wings->SetBoxExtent(FVector(200.f, 640.f, 80.f));
	Wings->SetRelativeLocation(FVector(40.f, 0.f, -20.f));
	HitOnly(Wings);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Body);
	// (The Meshy fighters are modelled nose along +Y: Tools/Blender/prep_meshy_gun.py. Turned so the nose is the actor's +X.)
	Mesh->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->bCastDynamicShadow = true;
	SetCanBeDamaged(true);
	// Your rounds reach it (the weapon hurts what has health, or this tag).
	Tags.Add(TEXT("ZSShootable"));
}

void AZSWarPlane::Setup(AZSWarAir* InAir, bool bInGerman, float InHealth, float InSpeed, const FVector& InForward)
{
	Air = InAir;
	bGerman = bInGerman;
	MaxHealth = Health = FMath::Max(1.f, InHealth);
	Speed = WantSpeed = InSpeed;
	Forward = InForward.GetSafeNormal();
	if (Forward.IsNearlyZero())
	{
		Forward = FVector::ForwardVector;
	}
	if (InAir)
	{
		Mesh->SetStaticMesh(InAir->GetPlaneMesh(bGerman));
	}
	if (UMaterialInterface* M = Mesh->GetMaterial(0))
	{
		MID = UMaterialInstanceDynamic::Create(M, this);
		// (A little darker than the model's paint: against the bright haze the town's flyovers read as fog-coloured specks.)
		MID->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.38f, 0.38f, 0.41f));
		Mesh->SetMaterial(0, MID);
	}
	if (bGerman)
	{
		// The Reich's: a health component, so your rounds show the hit marker and the kill is counted as a kill.
		HealthComp = NewObject<UZSHealthComponent>(this, TEXT("Health"));
		HealthComp->MaxHealth = MaxHealth;
		HealthComp->RegisterComponent();
	}
	SetActorRotation(FRotationMatrix::MakeFromXZ(Forward, FVector::UpVector).Rotator());
}

FVector AZSWarPlane::GunPoint(float Side) const
{
	const FRotator R = GetActorRotation();
	return GetActorLocation() + R.RotateVector(FVector(220.f, 260.f * Side, -40.f));
}

void AZSWarPlane::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);
	Life += Dt;
	if (bDown)
	{
		TickDown(Dt);
		return;
	}
	const FVector Old = Forward;
	if (bHasGoal)
	{
		FVector Want = (Goal - GetActorLocation()).GetSafeNormal();
		const float MaxZ = FMath::Sin(FMath::DegreesToRadians(MaxClimb));
		Want.Z = FMath::Clamp(Want.Z, -MaxZ, MaxZ);
		Want.Normalize();
		const float Ang = FMath::Acos(FMath::Clamp(FVector::DotProduct(Old, Want), -1.f, 1.f));
		const float Step = FMath::DegreesToRadians(TurnRate) * Dt;
		if (Ang > 1.e-4f)
		{
			Forward = Ang <= Step ? Want : FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Old, Want), Step / Ang).RotateVector(Old).GetSafeNormal();
		}
	}
	// Banked into the turn (a coordinated turn: tan bank = speed x turn rate / g).
	const float YawRate = Dt > 0.f ? FMath::FindDeltaAngleDegrees(Old.Rotation().Yaw, Forward.Rotation().Yaw) / Dt : 0.f;
	const float WantBank = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(Speed * 0.01f * FMath::DegreesToRadians(YawRate) / 9.81f)), -72.f, 72.f);
	Bank = FMath::FInterpTo(Bank, WantBank, Dt, 2.2f);
	Speed = FMath::FInterpTo(Speed, WantSpeed, Dt, 0.45f);
	FRotator R = FRotationMatrix::MakeFromXZ(Forward, FVector::UpVector).Rotator();
	R.Roll = Bank;
	SetActorLocationAndRotation(GetActorLocation() + Forward * Speed * Dt, R);
	if (Health < MaxHealth * 0.55f)
	{
		Smoke(Dt);
	}
	else if (AirRole == 0)
	{
		// The duellists up in the haze: a faint exhaust smudge behind each, so the turns of a fight read from the
		// ground (at 400 m a fighter is a speck; the haze takes the rest).
		SmokeIn -= Dt;
		if (SmokeIn <= 0.f)
		{
			SmokeIn = 0.12f;
			if (UZSBloodSubsystem* FX = GetWorld()->GetSubsystem<UZSBloodSubsystem>())
			{
				FX->SpawnSmoke(GetActorLocation() - Forward * 450.f, -Forward * 300.f + FVector(0.f, 0.f, 20.f), 140.f, 520.f, 2.4f,
					FLinearColor(0.16f, 0.16f, 0.17f), 0.3f);
			}
		}
	}
}

void AZSWarPlane::Smoke(float DeltaSeconds)
{
	SmokeIn -= DeltaSeconds;
	FireIn -= DeltaSeconds;
	UZSBloodSubsystem* FX = GetWorld()->GetSubsystem<UZSBloodSubsystem>();
	if (!FX)
	{
		return;
	}
	const FVector Nose = GetActorLocation() + Forward * 260.f;
	if (SmokeIn <= 0.f)
	{
		// Hit: a thin grey trail; going down: thick black smoke pouring out behind it.
		const float Hurt = 1.f - GetHealth01();
		SmokeIn = bDown ? 0.07f : FMath::Lerp(0.3f, 0.13f, Hurt);
		const FVector Drift = -Forward * 600.f + FVector(250.f, 180.f, 60.f);
		FX->SpawnSmoke(Nose - Forward * 300.f, Drift, bDown ? 260.f : 150.f, bDown ? FMath::FRandRange(1300.f, 1900.f) : 800.f, bDown ? 6.5f : 4.f,
			bDown ? FLinearColor(0.035f, 0.033f, 0.03f) : FLinearColor(0.2f, 0.2f, 0.2f), bDown ? 0.8f : 0.45f);
	}
	if (bDown && FireIn <= 0.f)
	{
		// The fire: flames licking back off the engine.
		FireIn = 0.16f;
		FX->SpawnBoltFlash(Nose, -Forward, FLinearColor(1.f, 0.42f, 0.1f), FMath::FRandRange(7.f, 11.f));
	}
}

float AZSWarPlane::TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bDown || Damage <= 0.f)
	{
		return 0.f;
	}
	const bool bYou = EventInstigator && EventInstigator->IsPlayerController();
	const bool bPlayerGerman = Air.IsValid() && Air->War.IsValid() && Air->War->GetSide() == EZSWarSide::Reich;
	if (AirRole == 4 && !bYou && !Cast<AZSWarPlane>(DamageCauser))
	{
		return 0.f;   // (a drone: the ground war's stray rounds and blasts pass it by - your rifle brings it down)
	}
	if (bYou && bGerman == bPlayerGerman)
	{
		return 0.f;   // (your rounds do nothing to your own side's planes)
	}
	// (The health component - on the Reich's - hears it through here: the weapon's hit marker and kill.)
	const float Taken = Super::TakeDamage(Damage, DamageEvent, EventInstigator, DamageCauser);
	Health = HealthComp ? HealthComp->GetHealth() : Health - Damage;
	if (bYou)
	{
		FromYou += Damage;
		++HitsFromYou;
	}
	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		// Sparks off the skin where it struck.
		const FPointDamageEvent& P = static_cast<const FPointDamageEvent&>(DamageEvent);
		if (UZSBloodSubsystem* FX = GetWorld()->GetSubsystem<UZSBloodSubsystem>(); FX && !P.HitInfo.ImpactPoint.IsNearlyZero())
		{
			FX->SpawnBodySparks(P.HitInfo.ImpactPoint, P.ShotDirection, FLinearColor(1.f, 0.72f, 0.35f), 2.2f);
		}
	}
	if (Health <= 0.f || (HealthComp && HealthComp->IsDead()))
	{
		GoDown(bYou ? 0 : (Cast<AZSRaidSoldier>(DamageCauser) ? 1 : (Cast<AZSWarPlane>(DamageCauser) ? 2 : 3)));
	}
	return Taken > 0.f ? Taken : Damage;
}

void AZSWarPlane::GoDown(int32 By)
{
	if (bDown)
	{
		return;
	}
	bDown = true;
	Health = 0.f;
	DownBy = By;
	DownAt = GetWorld()->GetTimeSeconds();
	SpinRate = (FMath::RandBool() ? 1.f : -1.f) * FMath::FRandRange(70.f, 170.f);
	// Where it comes down: ahead of it and out toward the edge of the town (240 to 340 m from the middle), never on you.
	const FVector At = GetActorLocation();
	const float Alt = At.Z - Ground(At);
	// (Ahead of it, and out toward the edge of the town: at least 240 m from the middle, never within 150 m of you.)
	FVector2D C = FVector2D(At) + FVector2D(Forward).GetSafeNormal() * FMath::Clamp(Alt * 0.6f, 8000.f, 30000.f);
	if (C.Size() < 24000.f)
	{
		C = (C.IsNearlyZero() ? FVector2D(1.f, 0.f) : C.GetSafeNormal()) * FMath::FRandRange(24000.f, 34000.f);
	}
	else if (C.Size() > 52000.f)
	{
		C = C.GetSafeNormal() * 52000.f;
	}
	if (const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		const FVector2D MeAt(Me->GetActorLocation());
		if (FVector2D::Distance(C, MeAt) < 15000.f)
		{
			C = MeAt + (C - MeAt).GetSafeNormal() * 15000.f;
		}
	}
	CrashAt = AZSRaidTerrain::OnGround(C);
	if (AirRole == 4)
	{
		CrashAt = AZSRaidTerrain::OnGround(FVector2D(At) + FVector2D(Forward).GetSafeNormal() * 600.f);
		SpinRate *= 2.f;
	}
	if (EngineSound)
	{
		EngineSound->FadeOut(1.5f, 0.f);
	}
	if (Air.IsValid())
	{
		Air->PlaneDown(this);
	}
}

void AZSWarPlane::TickDown(float DeltaSeconds)
{
	// Burning, rolling, the nose dropping: a falling spiral in toward where it will hit (aimed to the side of the point,
	// the more so the nearer, so it circles in), steeper at the end - some ten seconds from 400 m.
	const FVector At = GetActorLocation();
	const FVector2D Rel(CrashAt - At);
	const float Dist = Rel.Size();
	const float Off = FMath::GetMappedRangeValueClamped(FVector2D(4000.f, 25000.f), FVector2D(80.f, 15.f), Dist) * (SpinRate < 0.f ? -1.f : 1.f);
	const FVector2D Dir2 = Rel.GetSafeNormal().GetRotated(Off);
	const float Height = At.Z - Ground(At);
	FVector Want(Dir2.X, Dir2.Y, -FMath::GetMappedRangeValueClamped(FVector2D(5000.f, 35000.f), FVector2D(0.7f, 0.36f), Height));
	if (AirRole == 4)
	{
		Want = Forward.GetSafeNormal2D() * 0.35f - FVector::UpVector;   // (a drone: tumbling straight down)
	}
	Want.Normalize();
	const float Ang = FMath::Acos(FMath::Clamp(FVector::DotProduct(Forward, Want), -1.f, 1.f));
	const float Step = FMath::DegreesToRadians(60.f) * DeltaSeconds;
	if (Ang > 1.e-4f)
	{
		Forward = Ang <= Step ? Want : FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Forward, Want), Step / Ang).RotateVector(Forward).GetSafeNormal();
	}
	Speed = FMath::FInterpTo(Speed, AirRole == 4 ? 2600.f : 11500.f, DeltaSeconds, 0.4f);
	Spin += SpinRate * DeltaSeconds;
	FRotator R = FRotationMatrix::MakeFromXZ(Forward, FVector::UpVector).Rotator();
	R.Roll = Bank + Spin;
	const FVector Next = At + Forward * Speed * DeltaSeconds;
	SetActorLocationAndRotation(Next, R);
	Smoke(DeltaSeconds);
	const double Since = GetWorld()->GetTimeSeconds() - DownAt;
	if (Next.Z <= Ground(Next) + 150.f || Since > 35.0)
	{
		Crash();
	}
}

void AZSWarPlane::Crash()
{
	if (bCrashed)
	{
		return;
	}
	bCrashed = true;
	const FVector At = GetActorLocation();
	if (Air.IsValid())
	{
		Air->PlaneCrashed(this, AZSRaidTerrain::OnGround(FVector2D(At)));
	}
	Destroy();
}

// ---- The air war ------------------------------------------------------------------------------------------------------

AZSWarAir::AZSWarAir()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AZSWarAir::BeginPlay()
{
	Super::BeginPlay();
	Rng.Initialize(int32(FPlatformTime::Cycles() & 0x7fffffff));
}

void AZSWarAir::Start(AZSGameMode_War* InWar, TArray<TObjectPtr<UObject>>& Keep)
{
	if (!InWar || CVarAir.GetValueOnGameThread() == 0 || Get(InWar))
	{
		return;
	}
	UWorld* World = InWar->GetWorld();
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AZSWarAir* A = World ? World->SpawnActor<AZSWarAir>(AZSWarAir::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, P) : nullptr;
	if (!A)
	{
		return;
	}
	A->War = InWar;
	A->MeshUS = LoadObject<UStaticMesh>(nullptr, GPlaneUS, nullptr, LOAD_NoWarn | LOAD_Quiet);
	A->MeshDE = LoadObject<UStaticMesh>(nullptr, GPlaneDE, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!A->MeshDE)
	{
		A->MeshDE = A->MeshUS;   // (Tools/Import/import_planes.py not run: theirs wear ours)
	}
	// (The owner's Meshy drones, the German one's crosses painted out: Tools/Import/import_clean_textures.py.)
	A->DroneUS = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ZS_Imported/Meshy/Props/SM_ZS_USDrone.SM_ZS_USDrone"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	A->DroneDE = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ZS_Imported/Meshy/Props/SM_ZS_DEDrone.SM_ZS_DEDrone"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	for (UObject* O : { static_cast<UObject*>(A->DroneUS.Get()), static_cast<UObject*>(A->DroneDE.Get()) })
	{
		if (O)
		{
			Keep.Add(O);
		}
	}
	A->BombMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, A);
		M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.035f, 0.04f, 0.03f));
		A->BombMat = M;
	}
	for (const TCHAR* S : GSoundPaths)
	{
		A->Sounds.Add(LoadObject<USoundBase>(nullptr, S, nullptr, LOAD_NoWarn | LOAD_Quiet));
	}
	for (UObject* O : { static_cast<UObject*>(A->MeshUS.Get()), static_cast<UObject*>(A->MeshDE.Get()), static_cast<UObject*>(LoadObject<UNiagaraSystem>(nullptr, GCrashFire, nullptr, LOAD_NoWarn | LOAD_Quiet)) })
	{
		if (O)
		{
			Keep.Add(O);
		}
	}
	A->Rng.Initialize(int32(FPlatformTime::Cycles() & 0x7fffffff));
	A->FillDuels(true);
	UE_LOG(LogZS, Log, TEXT("War air: started - planes US %s, Reich %s; %d a side duelling; their runs on you every %.0f-%.0f s (first %.0f s after landing), ours every ~%.0f s."),
		A->MeshUS ? TEXT("ok") : TEXT("MISSING"), A->MeshDE && A->MeshDE != A->MeshUS ? TEXT("ok") : TEXT("MISSING (ours used)"), CVarAirDuel.GetValueOnGameThread(),
		CVarAirRaidMin.GetValueOnGameThread(), CVarAirRaidMax.GetValueOnGameThread(), CVarAirFirstRaid.GetValueOnGameThread(), CVarAirOurs.GetValueOnGameThread());
}

UStaticMesh* AZSWarAir::GetPlaneMesh(bool bGerman) const
{
	return bGerman ? MeshDE.Get() : MeshUS.Get();
}

AZSWarAir* AZSWarAir::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	TActorIterator<AZSWarAir> It(World);
	return It ? *It : nullptr;
}

FVector AZSWarAir::PlayerAt() const
{
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	return Me ? Me->GetActorLocation() : FVector::ZeroVector;
}

FVector AZSWarAir::DuelCentre() const
{
	// Over you, a little out toward their lines to the north (any further and the haze swallows them).
	const FVector Me = PlayerAt();
	return FVector(Me.X * 0.8f + 6000.f, Me.Y * 0.8f, 0.f);
}

bool AZSWarAir::MayRaid() const
{
	const AZSGameMode_War* W = War.Get();
	if (!W || W->IsLifting() || W->IsMissionOver() || CVarAirFirstRaid.GetValueOnGameThread() <= 0.f)
	{
		return false;
	}
	for (const FRunPlan& R : Runs)
	{
		if (!R.bDone && R.bGerman != (W->GetSide() == EZSWarSide::Reich))
		{
			return false;   // (one of theirs at a time)
		}
	}
	return true;
}

void AZSWarAir::Say(const FString& Line, int32 Priority)
{
	AZSGameMode_War* W = War.Get();
	if (!W)
	{
		return;
	}
	if (const AZSRaidSoldier* Who = W->NearestOfSquad(PlayerAt()))
	{
		W->Callout(Who, Line, Priority);
	}
}

FString AZSWarAir::FromWhere(const FVector& Dir) const
{
	// The way they come from, as a compass point (north is up the street, +X; east +Y).
	static const TCHAR* Names[] = { TEXT("north"), TEXT("north-east"), TEXT("east"), TEXT("south-east"), TEXT("south"), TEXT("south-west"), TEXT("west"), TEXT("north-west") };
	const float Yaw = FRotator::NormalizeAxis(Dir.Rotation().Yaw);
	const int32 I = (FMath::RoundToInt((Yaw < 0.f ? Yaw + 360.f : Yaw) / 45.f)) % 8;
	return Names[I];
}

AZSWarPlane* AZSWarAir::SpawnPlane(bool bGerman, const FVector& At, const FVector& Fwd, float InHealth, float InSpeed, uint8 InRole)
{
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AZSWarPlane* Plane = GetWorld()->SpawnActor<AZSWarPlane>(AZSWarPlane::StaticClass(), At, Fwd.Rotation(), P);
	if (!Plane)
	{
		return nullptr;
	}
	Plane->Setup(this, bGerman, InHealth, InSpeed, Fwd);
	Plane->AirRole = InRole;
	Plane->WeaveIn = Rng.FRandRange(0.5f, 2.f);
	// (Up high, the duellists' shadows fall nowhere near: only the low ones cast one.)
	Plane->Mesh->SetCastShadow(InRole != 0);
	if (InRole == 4)
	{
		// A drone: its own mesh (1.2 m across) with its own material, and one small box.
		if (UStaticMesh* DM = bGerman ? DroneDE.Get() : DroneUS.Get())
		{
			Plane->Mesh->EmptyOverrideMaterials();
			Plane->Mesh->SetStaticMesh(DM);
		}
		Plane->Body->SetBoxExtent(FVector(70.f, 70.f, 45.f));
		Plane->Wings->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Planes.Add(Plane);
	return Plane;
}

void AZSWarAir::FillDuels(bool bNow)
{
	const int32 Want = FMath::Clamp(CVarAirDuel.GetValueOnGameThread(), 0, 6);
	if (CVarAir.GetValueOnGameThread() == 0)
	{
		return;
	}
	const FVector C = DuelCentre();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const bool bGerman = Side == 1;
		int32 Have = 0;
		for (const AZSWarPlane* P : Planes)
		{
			Have += IsValid(P) && !P->IsDown() && P->AirRole == 0 && P->IsGerman() == bGerman;
		}
		// In pairs: a leader and his wingman a little behind and to one side.
		for (int32 Tries = 0; Have < Want && Tries < 12; ++Tries)
		{
			const float Ang = Rng.FRandRange(0.f, 360.f);
			const FVector Out = FRotator(0.f, Ang, 0.f).Vector();
			const float R = bNow ? Rng.FRandRange(10000.f, 45000.f) : Rng.FRandRange(80000.f, 100000.f);
			const float Alt = Rng.FRandRange(32000.f, 46000.f);
			FVector At = C + Out * R;
			At.Z = Ground(At) + Alt;
			const FVector Fwd = FRotator(Rng.FRandRange(-4.f, 4.f), Ang + 180.f + Rng.FRandRange(-50.f, 50.f), 0.f).Vector();
			const float Hp = CVarAirHealth.GetValueOnGameThread() / 6.f;
			if (SpawnPlane(bGerman, At, Fwd, Hp, Rng.FRandRange(11500.f, 13500.f), 0))
			{
				++Have;
			}
			if (Have < Want)
			{
				const FVector Wing = At - Fwd * 2500.f + FVector::CrossProduct(FVector::UpVector, Fwd).GetSafeNormal() * 2200.f * (Rng.FRand() < 0.5f ? 1.f : -1.f) + FVector(0.f, 0.f, 300.f);
				if (SpawnPlane(bGerman, Wing, Fwd, Hp, Rng.FRandRange(11500.f, 13500.f), 0))
				{
					++Have;
				}
			}
			if (!bNow)
			{
				UE_LOG(LogZS, Log, TEXT("War air: a fresh %s pair flies in from the %s."), bGerman ? TEXT("Reich") : TEXT("US"), *FromWhere(Out));
				break;   // (one pair at a time)
			}
		}
	}
}

void AZSWarAir::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);
	Planes.RemoveAll([](const TObjectPtr<AZSWarPlane>& P) { return !IsValid(P); });
	AZSGameMode_War* W = War.Get();
	if (!W)
	{
		return;
	}
	const bool bOn = CVarAir.GetValueOnGameThread() != 0;
	const double Now = GetWorld()->GetTimeSeconds();
	const AZSGameState_Raid* GS = W->GetGameState<AZSGameState_Raid>();
	if (LandedAt < 0.0 && GS && GS->bDismounted)
	{
		LandedAt = Now;
		NextRaid = CVarAirFirstRaid.GetValueOnGameThread();
		NextOurs = CVarAirOurs.GetValueOnGameThread() * 0.45f;
		UE_LOG(LogZS, Log, TEXT("War air: you are down - the Reich's first run in %.0f s, ours in %.0f s."), NextRaid, NextOurs);
	}
	NextFill -= Dt;
	if (bOn && NextFill <= 0.f)
	{
		NextFill = Rng.FRandRange(10.f, 25.f);
		FillDuels(false);
	}
	TickDuels(Dt);
	TickRuns(Dt);
	TickBombs(Dt);
	TickGroundFire(Dt);
	if (bOn)
	{
		TickSky(Dt);
	}
	TickLeaving(Dt);
	TickDrones(Dt);
	TickWarSky();
	if (bOn && LandedAt > 0.0)
	{
		if (MayRaid())
		{
			NextRaid -= Dt;
			if (NextRaid <= 0.f)
			{
				const bool bPlayerGerman = W->GetSide() == EZSWarSide::Reich;
				StartRun(Rng.FRand() < 0.55f ? ERun::Strafe : ERun::Bomb, !bPlayerGerman);
				NextRaid = Rng.FRandRange(CVarAirRaidMin.GetValueOnGameThread(), FMath::Max(CVarAirRaidMin.GetValueOnGameThread(), CVarAirRaidMax.GetValueOnGameThread()));
			}
		}
		const float Ours = CVarAirOurs.GetValueOnGameThread();
		if (Ours > 0.f && !W->IsLifting() && !W->IsMissionOver())
		{
			NextOurs -= Dt;
			if (NextOurs <= 0.f)
			{
				const bool bPlayerGerman = W->GetSide() == EZSWarSide::Reich;
				StartRun(Rng.FRand() < 0.5f ? ERun::Strafe : ERun::Bomb, bPlayerGerman);
				NextOurs = Ours * Rng.FRandRange(0.7f, 1.3f);
			}
		}
	}
}

// ---- The duels overhead -----------------------------------------------------------------------------------------------

void AZSWarAir::TickDuels(float DeltaSeconds)
{
	const FVector C = DuelCentre();
	const float Arena = 45000.f;
	const FVector Me = PlayerAt();
	// Now and then one of them is shot down: the next chaser with its prey well in front of it (within 600 m and 25
	// degrees) closes and fires a burst it will not come out of. (Left to the bursts' own odds, a fight of weaving
	// fighters went minutes without a loss.)
	const float Lethal = CVarAirDuelKill.GetValueOnGameThread();
	DuelKillIn -= DeltaSeconds * FMath::Max(0.f, Lethal);
	if (Lethal > 0.f && DuelKillIn <= 0.f)
	{
		DuelKillIn = 2.f;   // (nobody lined up: look again shortly)
		for (AZSWarPlane* P : Planes)
		{
			AZSWarPlane* Prey = IsValid(P) && !P->IsDown() && P->AirRole == 0 ? P->Prey.Get() : nullptr;
			if (Prey && !Prey->IsDown() && !Prey->bDoomed)
			{
				const FVector To = Prey->GetActorLocation() - P->GetActorLocation();
				if (To.SizeSquared() < FMath::Square(60000.f) && FVector::DotProduct(To.GetSafeNormal(), P->GetForward()) > 0.9f)
				{
					Prey->bDoomed = true;
					P->BurstLeft = Rng.FRandRange(1.2f, 1.8f);
					P->BurstCooldown = 0.f;
					P->NextRound = 0.f;
					DuelKillIn = Rng.FRandRange(25.f, 45.f);
					AirSound(this, Sounds[SGunFar], P->GetActorLocation(), 0.8f, Rng.FRandRange(1.15f, 1.35f), 5000.f, 90000.f);
					UE_LOG(LogZS, Log, TEXT("War air: a %s fighter gets on a %s one's tail %.0f m off and opens up."), P->IsGerman() ? TEXT("Reich") : TEXT("US"),
						Prey->IsGerman() ? TEXT("Reich") : TEXT("US"), To.Size() / 100.f);
					break;
				}
			}
		}
	}
	for (AZSWarPlane* P : Planes)
	{
		if (!IsValid(P) || P->IsDown() || P->AirRole != 0)
		{
			continue;
		}
		const FVector At = P->GetActorLocation();
		// Who it is after: the nearest of the other side up here (kept while he lives and is near).
		AZSWarPlane* Prey = P->Prey.Get();
		if (!Prey || Prey->IsDown() || FVector::DistSquared(Prey->GetActorLocation(), At) > FMath::Square(150000.f))
		{
			Prey = nullptr;
			float Best = FMath::Square(150000.f);
			for (AZSWarPlane* O : Planes)
			{
				if (IsValid(O) && !O->IsDown() && O->AirRole == 0 && O->IsGerman() != P->IsGerman())
				{
					const float D = FVector::DistSquared(O->GetActorLocation(), At);
					if (D < Best)
					{
						Best = D;
						Prey = O;
					}
				}
			}
			P->Prey = Prey;
		}
		// Is someone on his tail?
		bool bChased = false;
		for (AZSWarPlane* O : Planes)
		{
			if (IsValid(O) && !O->IsDown() && O->Prey.Get() == P)
			{
				const FVector Rel = At - O->GetActorLocation();
				if (Rel.SizeSquared() < FMath::Square(60000.f) && FVector::DotProduct(Rel.GetSafeNormal(), O->GetForward()) > 0.7f)
				{
					bChased = true;
					break;
				}
			}
		}
		FVector Goal;
		P->WeaveIn -= DeltaSeconds;
		if (P->WeaveIn <= 0.f)
		{
			P->WeaveIn = Rng.FRandRange(1.4f, 3.2f);
			P->WeaveYaw = (Rng.FRand() < 0.5f ? -1.f : 1.f) * Rng.FRandRange(35.f, 95.f);
			P->WeaveClimb = Rng.FRandRange(-14.f, 14.f);
		}
		if (bChased)
		{
			// Breaking hard one way, then the other, climbing and diving.
			Goal = At + FRotator(P->WeaveClimb, P->GetForward().Rotation().Yaw + P->WeaveYaw, 0.f).Vector() * 4000.f;
			P->WantSpeed = 14000.f;
		}
		else if (Prey)
		{
			// Pursuit: where he will be in a moment.
			Goal = Prey->GetActorLocation() + Prey->GetVelocity3() * 0.7f;
			P->WantSpeed = 13500.f;
		}
		else
		{
			// Nobody to fight: circling over the town.
			const FVector Rel = At - C;
			Goal = C + FRotator(0.f, 35.f, 0.f).RotateVector(FVector(Rel.X, Rel.Y, 0.f)) + FVector(0.f, 0.f, Ground(At) + 38000.f);
			P->WantSpeed = 12000.f;
		}
		// The arena: back toward the town if it strays; held 300 to 600 m up.
		const float Out = FVector::Dist2D(At, C);
		if (Out > Arena)
		{
			const float K = FMath::Clamp((Out - Arena) / 25000.f, 0.f, 1.f);
			Goal = FMath::Lerp(Goal, FVector(C.X, C.Y, Goal.Z), K);
		}
		const float G = Ground(At);
		const float Alt = At.Z - G;
		if (Alt < 32000.f)
		{
			Goal.Z = FMath::Max(Goal.Z, G + 38000.f + (32000.f - Alt));
		}
		else if (Alt > 48000.f)
		{
			Goal.Z = FMath::Min(Goal.Z, G + 40000.f);
		}
		Goal.Z = FMath::Clamp(Goal.Z, G + 30000.f, G + 50000.f);
		P->TurnRate = bChased ? 38.f : 32.f;
		P->MaxClimb = 22.f;
		P->SteerTo(Goal);
		TickPlaneGuns(P, DeltaSeconds);
		// Close overhead: you hear it go over.
		if (P->Life > 3.f && !P->EngineSound && FVector::DistSquared(At, Me) < FMath::Square(35000.f))
		{
			P->EngineSound = AirSound(P, Sounds[SRoar], At, 0.7f, Rng.FRandRange(0.5f, 0.62f), 9000.f, 50000.f, P->GetRootComponent());
		}
	}
}

void AZSWarAir::TickPlaneGuns(AZSWarPlane* P, float DeltaSeconds)
{
	AZSWarPlane* Prey = P->Prey.Get();
	P->BurstCooldown -= DeltaSeconds;
	const FVector At = P->GetActorLocation();
	FVector To = FVector::ZeroVector;
	float D = 1.e9f, Cos = -1.f;
	if (Prey && !Prey->IsDown())
	{
		To = Prey->GetActorLocation() - At;
		D = To.Size();
		Cos = FVector::DotProduct(To / FMath::Max(D, 1.f), P->GetForward());
		if (D < 45000.f && Cos > 0.992f && P->BurstCooldown <= 0.f && P->BurstLeft <= 0.f)
		{
			P->BurstLeft = Rng.FRandRange(0.7f, 1.5f);
			P->NextRound = 0.f;
			// (The rattle of it, far off: a third as loud at 400 m.)
			const float Far = FVector::Dist(At, PlayerAt());
			AirSound(this, Sounds[SGunFar], At, FMath::GetMappedRangeValueClamped(FVector2D(20000.f, 70000.f), FVector2D(0.9f, 0.3f), Far), Rng.FRandRange(1.15f, 1.35f), 5000.f, 90000.f);
		}
	}
	if (P->BurstLeft <= 0.f)
	{
		return;
	}
	P->BurstLeft -= DeltaSeconds;
	P->NextRound -= DeltaSeconds;
	UZSTracerSubsystem* Tracers = GetWorld()->GetSubsystem<UZSTracerSubsystem>();
	int32 Rounds = 0;
	while (P->NextRound <= 0.f && Rounds < 4)
	{
		P->NextRound += 0.085f;
		++Rounds;
		const float Side = (P->HitsFromYou + Rounds + int32(P->Life * 20.f)) % 2 ? 1.f : -1.f;
		const FVector Start = P->GunPoint(Side);
		FVector Aim = P->GetForward();
		if (Prey && ((D < 50000.f && Cos > 0.97f) || (Prey->bDoomed && Cos > 0.85f)))
		{
			Aim = (Prey->GetActorLocation() + Prey->GetVelocity3() * (D / 90000.f) - Start).GetSafeNormal();
		}
		const FVector Dir = (Aim + FMath::VRand() * 0.012f).GetSafeNormal();
		const float Len = Prey ? FMath::Min(D + 4000.f, 60000.f) : 40000.f;
		if (Tracers)
		{
			// (Thick enough to be seen 400 m off: thinner than a pixel otherwise.)
			Tracers->Fire(Start, Start + Dir * Len, false, 90000.f, 1500.f, P->IsGerman() ? GRed : GBlue, 40.f);
		}
		if (Prey && Prey->bDoomed && D < 65000.f && Cos > 0.85f)
		{
			UGameplayStatics::ApplyDamage(Prey, Prey->MaxHealth * 0.2f, nullptr, P, UDamageType::StaticClass());   // (the burst that gets him)
		}
		else if (Prey && D < 45000.f && Cos > 0.996f && Rng.FRand() < 0.22f * CVarAirDuelKill.GetValueOnGameThread())
		{
			UGameplayStatics::ApplyDamage(Prey, Rng.FRandRange(3.f, 7.f), nullptr, P, UDamageType::StaticClass());
		}
	}
	if (P->BurstLeft <= 0.f)
	{
		P->BurstCooldown = Rng.FRandRange(1.f, 2.6f);
	}
}

// ---- The attack runs --------------------------------------------------------------------------------------------------

bool AZSWarAir::StartRun(ERun Kind, bool bGerman)
{
	AZSGameMode_War* W = War.Get();
	if (!W)
	{
		return false;
	}
	const bool bPlayerGerman = W->GetSide() == EZSWarSide::Reich;
	const bool bOnYou = bGerman != bPlayerGerman;
	const FVector Me = PlayerAt();
	FVector Target = FVector::ZeroVector;
	FString What;
	if (bOnYou)
	{
		Target = AZSRaidTerrain::OnGround(FVector2D(Me));
		What = TEXT("on you");
	}
	else
	{
		// Ours: on their men or their tanks, well clear of you and yours, and near enough to be seen.
		float Best = -1.f;
		const TArray<TObjectPtr<AZSRaidSoldier>>& All = W->GetSoldiers();
		auto ClearOfOurs = [&](const FVector& P)
		{
			if (FVector::Dist2D(P, Me) < 4500.f || FVector::Dist2D(P, Me) > 26000.f)
			{
				return false;
			}
			for (const AZSRaidSoldier* S : All)
			{
				if (IsValid(S) && S->IsFit() && S->Team == EZSRaidTeam::Seal && FVector::Dist2D(S->GetActorLocation(), P) < 2500.f)
				{
					return false;
				}
			}
			return true;
		};
		for (TActorIterator<AZSWarTank> It(GetWorld()); It; ++It)
		{
			if (It->IsAlive() && It->Team == EZSRaidTeam::Hostile && ClearOfOurs(It->GetCentre()) && Best < 6.f)
			{
				Best = 6.f;
				Target = It->GetCentre();
				What = FString::Printf(TEXT("on their %s"), It->IsTiger() ? TEXT("Tiger") : TEXT("tank"));
			}
		}
		for (const AZSRaidSoldier* S : All)
		{
			if (!IsValid(S) || !S->IsFit() || S->Team != EZSRaidTeam::Hostile || !ClearOfOurs(S->GetActorLocation()))
			{
				continue;
			}
			int32 Near = 0;
			for (const AZSRaidSoldier* O : All)
			{
				Near += IsValid(O) && O->IsFit() && O->Team == EZSRaidTeam::Hostile && FVector::Dist2D(O->GetActorLocation(), S->GetActorLocation()) < 1500.f;
			}
			if (Near > Best)
			{
				Best = float(Near);
				Target = S->GetActorLocation();
				What = FString::Printf(TEXT("on %d of theirs"), Near);
			}
		}
		if (Best < 0.f)
		{
			UE_LOG(LogZS, Log, TEXT("War air: our %s run called off - nothing of theirs in the open, clear of you."), Kind == ERun::Strafe ? TEXT("strafing") : TEXT("bomb"));
			return false;
		}
		Target = AZSRaidTerrain::OnGround(FVector2D(Target));
	}
	FRunPlan R;
	R.Kind = Kind;
	R.bGerman = bGerman;
	R.What = What;
	// Theirs come in from the north (their side of the town), ours from the south; a quarter turn either way.
	const float Heading = (bGerman ? 180.f : 0.f) + Rng.FRandRange(-70.f, 70.f);
	R.Dir = FRotator(0.f, Heading, 0.f).Vector();
	const FVector Perp = FVector::CrossProduct(FVector::UpVector, R.Dir).GetSafeNormal();
	const float Speed = Kind == ERun::Strafe ? 8000.f : 8500.f;
	int32 N = 1;
	if (Kind == ERun::Strafe)
	{
		// The line the strikes walk: 120 m across where you are, 0 to 3.5 m to one side (stand still and it finds you).
		const float L = bOnYou ? Rng.FRandRange(-350.f, 350.f) : Rng.FRandRange(-250.f, 250.f);
		R.A = Target - R.Dir * 7000.f + Perp * L;
		R.B = Target + R.Dir * 5000.f + Perp * L;
		R.Alt = Rng.FRandRange(4200.f, 5500.f);
		R.Lead = 9.f;
		R.Passes = bOnYou ? 2 : 1;
		N = Rng.FRand() < 0.55f ? 2 : 1;
	}
	else
	{
		// Bombs: a stick of them along the track, off to one side of you (never within zs.War.Air.BombSafe of where you
		// stand), or on their men.
		R.Alt = Rng.FRandRange(9500.f, 12000.f);   // (95 to 120 m: low enough for your rifle - 150 m - as they pass over)
		R.Lead = 10.f;
		N = Rng.FRand() < 0.5f ? 3 : 2;
		const float Safe = FMath::Max(0.f, CVarAirBombSafe.GetValueOnGameThread()) * 100.f;
		const float Off = bOnYou ? (Rng.FRand() < 0.5f ? -1.f : 1.f) * (Safe + Rng.FRandRange(400.f, 1600.f)) : Rng.FRandRange(-300.f, 300.f);
		for (int32 i = 0; i < N; ++i)
		{
			for (int32 k = 0; k < 2; ++k)
			{
				const float Along = -2600.f + (i * 2 + k) * 1700.f + Rng.FRandRange(-300.f, 300.f);
				const float Across = Off + (bOnYou ? FMath::Sign(Off) : 1.f) * i * 900.f + Rng.FRandRange(-250.f, 250.f);
				FVector B = Target + R.Dir * Along + Perp * Across;
				if (bOnYou && FVector::Dist2D(B, Me) < Safe)
				{
					B = Me + (B - Me).GetSafeNormal2D() * Safe;
				}
				R.BombAt.Add(AZSRaidTerrain::OnGround(FVector2D(B)));
				R.Dropped.Add(false);
			}
		}
		R.A = Target - R.Dir * 2600.f + Perp * Off;
		R.B = Target + R.Dir * 4000.f + Perp * Off;
	}
	// The planes: on the line's far extension, high, coming in along it.
	const int32 Index = Runs.Num();
	for (int32 i = 0; i < N; ++i)
	{
		const float Back = Kind == ERun::Strafe ? 0.f : i * 1800.f;
		FVector At = R.A - R.Dir * (Speed * R.Lead + Back) + Perp * (Kind == ERun::Strafe ? i * 900.f : i * 900.f * (R.BombAt.Num() ? 1.f : 0.f));
		At.Z = Ground(R.A) + (Kind == ERun::Strafe ? 15000.f : R.Alt + 2000.f) + i * 300.f;
		const float Hp = CVarAirHealth.GetValueOnGameThread() * (Kind == ERun::Bomb ? 1.25f : 1.f);
		if (AZSWarPlane* P = SpawnPlane(bGerman, At, R.Dir, Hp, Speed, Kind == ERun::Strafe ? 1 : 2))
		{
			P->Run = Index;
			P->TurnRate = 34.f;
			P->MaxClimb = 26.f;
			R.Planes.Add(P);
			if (i == 0)
			{
				Focus = P;
			}
		}
	}
	if (R.Planes.IsEmpty())
	{
		return false;
	}
	LastTarget = Target;
	LastDir = R.Dir;
	const FString From = FromWhere(-R.Dir);
	if (bOnYou)
	{
		Say(Kind == ERun::Strafe ? FString::Printf(TEXT("Fighters low from the %s - strafing run! Get off the line!"), *From)
			: FString::Printf(TEXT("Bombers from the %s! Get to cover!"), *From), 5);
	}
	else
	{
		Say(Kind == ERun::Strafe ? TEXT("Our fighters are going in on the Reich line - stay clear!") : TEXT("Our bombers on the Reich positions - heads down!"), 3);
	}
	UE_LOG(LogZS, Log, TEXT("War air: %s %s run %s from the %s (%d planes), the line %.1f m from you, first %s in %.0f s."),
		bGerman ? TEXT("Reich") : TEXT("US"), Kind == ERun::Strafe ? TEXT("strafing") : TEXT("bomb"), *What, *From, R.Planes.Num(),
		FMath::PointDistToSegment(Me, R.A, R.B) / 100.f, Kind == ERun::Strafe ? TEXT("strikes") : TEXT("bombs"), R.Lead + (Kind == ERun::Bomb ? FMath::Sqrt(R.Alt / (0.5f * GGravity)) : 0.f));
	Runs.Add(MoveTemp(R));
	return true;
}

void AZSWarAir::TickRuns(float DeltaSeconds)
{
	for (FRunPlan& R : Runs)
	{
		if (!R.bDone)
		{
			TickRun(R, DeltaSeconds);
		}
	}
	// (Done runs whose planes are all gone are dropped; the index of a live one never moves while it flies.)
	bool bAllDone = true;
	for (const FRunPlan& R : Runs)
	{
		bAllDone &= R.bDone;
	}
	if (bAllDone && Runs.Num() > 0 && Bombs.IsEmpty())
	{
		Runs.Reset();
	}
}

void AZSWarAir::TickDrones(float DeltaSeconds)
{
	// A few drones of each side circling low over the street, 25 to 45 m up: ours over you, theirs over their lines
	// 40 to 90 m ahead. Their circles follow you up the street. Shootable (the Reich's: two or three rifle hits);
	// a downed one is replaced in 20 to 40 s.
	const int32 Want = FMath::Clamp(CVarAirDrones.GetValueOnGameThread(), 0, 6);
	const FVector Me = PlayerAt();
	const bool bPlayerGerman = War.IsValid() && War->GetSide() == EZSWarSide::Reich;
	auto PickOrbit = [&](bool bTheirs)
	{
		const float Ahead = (bTheirs ? Rng.FRandRange(4000.f, 9000.f) : Rng.FRandRange(-1500.f, 2500.f)) * (bPlayerGerman ? -1.f : 1.f);
		return FVector(Me.X + Ahead, Me.Y + Rng.FRandRange(-3500.f, 3500.f), 0.f);
	};
	int32 Have[2] = { 0, 0 };
	for (AZSWarPlane* P : Planes)
	{
		if (!IsValid(P) || P->IsDown() || P->AirRole != 4)
		{
			continue;
		}
		Have[P->IsGerman() ? 1 : 0] += 1;
		if (FVector::Dist2D(P->Orbit, Me) > 14000.f)
		{
			P->Orbit = PickOrbit(P->IsGerman() != bPlayerGerman);
		}
		const FVector At = P->GetActorLocation();
		const FVector2D Rel(At.X - P->Orbit.X, At.Y - P->Orbit.Y);
		const FVector2D Round = (Rel.IsNearlyZero() ? FVector2D(1.f, 0.f) : Rel.GetSafeNormal()).GetRotated(35.f);
		const FVector2D Next = FVector2D(P->Orbit) + Round * P->OrbitR;
		P->SteerTo(FVector(Next.X, Next.Y, AZSRaidTerrain::HeightAt(Next.X, Next.Y) + P->OrbitAlt));
		P->WantSpeed = 1600.f;
		P->TurnRate = 70.f;
		P->MaxClimb = 35.f;
	}
	NextDrones -= DeltaSeconds;
	if (NextDrones > 0.f || CVarAir.GetValueOnGameThread() == 0 || Me.IsNearlyZero())
	{
		return;
	}
	NextDrones = Rng.FRandRange(20.f, 40.f);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const bool bG = Side == 1;
		for (int32 i = Have[Side]; i < Want; ++i)
		{
			const FVector O = PickOrbit(bG != bPlayerGerman);
			const FVector Out = FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f).Vector();
			FVector At = O + Out * 3000.f;
			At.Z = Ground(At) + 7000.f;   // (dropping in from 70 m)
			if (AZSWarPlane* D = SpawnPlane(bG, At, FVector::CrossProduct(FVector::UpVector, Out), CVarAirDroneHealth.GetValueOnGameThread(), 1600.f, 4))
			{
				D->Orbit = O;
				D->OrbitR = Rng.FRandRange(1800.f, 3500.f);
				D->OrbitAlt = Rng.FRandRange(2500.f, 4500.f);
			}
		}
	}
}

void AZSWarAir::TickLeaving(float DeltaSeconds)
{
	// Their run done: climbing away the way they were going; out of sight, out of the war.
	const FVector Me = PlayerAt();
	TArray<AZSWarPlane*, TInlineAllocator<8>> Gone;
	for (AZSWarPlane* P : Planes)
	{
		if (!IsValid(P) || P->IsDown() || P->AirRole != 3)
		{
			continue;
		}
		const FVector At = P->GetActorLocation();
		const FVector Fwd = P->GetForward().GetSafeNormal2D();
		P->SteerTo(At + (Fwd.IsNearlyZero() ? FVector::ForwardVector : Fwd) * 30000.f + FVector(0.f, 0.f, 8000.f));
		P->WantSpeed = 12500.f;
		P->MaxClimb = 18.f;
		if (P->Life > 90.f || FVector::Dist2D(At, Me) > 150000.f)
		{
			Gone.Add(P);
		}
	}
	for (AZSWarPlane* P : Gone)
	{
		P->Destroy();
	}
}

void AZSWarAir::TickRun(FRunPlan& R, float DeltaSeconds)
{
	R.Clock += DeltaSeconds;
	// The lift-out, the mission over, or a run gone on too long (90 s): its planes break off and leave, no more fire.
	const AZSGameMode_War* WM = War.Get();
	if (R.Clock > 90.f || !WM || WM->IsLifting() || WM->IsMissionOver())
	{
		for (const TWeakObjectPtr<AZSWarPlane>& WP : R.Planes)
		{
			if (AZSWarPlane* P = WP.Get(); IsValid(P) && !P->IsDown())
			{
				P->AirRole = 3;
			}
		}
		R.bDone = true;
		UE_LOG(LogZS, Log, TEXT("War air: %s run broken off (%s) - its planes leave."), R.bGerman ? TEXT("Reich") : TEXT("US"),
			R.Clock > 90.f ? TEXT("90 s up") : TEXT("lift-out or mission over"));
		return;
	}
	const FVector Perp = FVector::CrossProduct(FVector::UpVector, R.Dir).GetSafeNormal();
	const float LineLen = FVector::Dist2D(R.A, R.B);
	const FVector Me = PlayerAt();
	int32 Alive = 0;
	bool bLeaderSeen = false;
	for (int32 i = 0; i < R.Planes.Num(); ++i)
	{
		AZSWarPlane* P = R.Planes[i].Get();
		if (!IsValid(P) || P->IsDown())
		{
			continue;
		}
		++Alive;
		// (The leader: the first of them still flying the run - if the first is shot down, the next leads.)
		const bool bLead = !bLeaderSeen && P->AirRole != 3;
		bLeaderSeen |= bLead;
		const FVector At = P->GetActorLocation();
		const FVector LA = R.A + Perp * (R.Kind == ERun::Strafe ? i * 900.f : 0.f);
		const float S = FVector::DotProduct(At - LA, R.Dir);   // (how far along its line, from the line's start)
		const float G = Ground(LA);
		if (P->AirRole == 3)
		{
			continue;   // (leaving: TickLeaving)
		}
		if (R.Kind == ERun::Strafe && R.bTurning)
		{
			// Round again: a climbing turn back toward you; the next line is laid once the leader is pointed at you.
			const FVector Back = Me + FVector(0.f, 0.f, R.Alt + 9000.f) + Perp * (i * 900.f);
			P->SteerTo(Back);
			P->WantSpeed = 10000.f;
			if (bLead && FVector::DotProduct(P->GetForward().GetSafeNormal2D(), (Me - At).GetSafeNormal2D()) > 0.9f && FVector::Dist2D(Me, At) > 45000.f)
			{
				++R.Pass;
				R.bTurning = false;
				const FVector Target = AZSRaidTerrain::OnGround(FVector2D(Me));
				R.Dir = (Target - At).GetSafeNormal2D();
				const FVector NewPerp = FVector::CrossProduct(FVector::UpVector, R.Dir).GetSafeNormal();
				const float L = Rng.FRandRange(-350.f, 350.f);
				R.A = Target - R.Dir * 7000.f + NewPerp * L;
				R.B = Target + R.Dir * 5000.f + NewPerp * L;
				R.bScreamed = false;
				R.bFiring = false;
				R.ToYou = 0.f;
				LastTarget = Target;
				LastDir = R.Dir;
				Say(FString::Printf(TEXT("He's coming around - from the %s!"), *FromWhere(-R.Dir)), 5);
				UE_LOG(LogZS, Log, TEXT("War air: the strafing fighters come round for pass %d, from the %s, the line %.1f m from you."), R.Pass + 1,
					*FromWhere(-R.Dir), FMath::Abs(L) / 100.f);
				break;   // (the others follow on the new line next frame)
			}
			continue;
		}
		if (R.Kind == ERun::Strafe)
		{
			if (S < -30000.f)
			{
				P->SteerTo(LA + R.Dir * (S + 15000.f) + FVector(0.f, 0.f, G - LA.Z + R.Alt + 6000.f));
			}
			else if (S < LineLen + 2500.f)
			{
				// Down onto the line and along it, low.
				P->SteerTo(LA + R.Dir * (S + 6000.f) + FVector(0.f, 0.f, G - LA.Z + R.Alt));
			}
			else
			{
				P->SteerTo(At + R.Dir * 20000.f + FVector(0.f, 0.f, 9000.f));   // (pulling up and away)
			}
			P->WantSpeed = S < LineLen ? 8000.f : 11000.f;
			// The scream as it dives in.
			if (!R.bScreamed && bLead && S > -38000.f)
			{
				R.bScreamed = true;
				P->EngineSound = AirSound(P, Sounds[SRoar], At, 1.8f, 0.95f, 12000.f, 70000.f, P->GetRootComponent());
			}
			// The guns: the rounds land some 70 m ahead of it, walking along the line at its speed.
			const float StrikeS = S + 7000.f;
			const bool bOnLine = FVector::DotProduct(P->GetForward().GetSafeNormal2D(), R.Dir) > 0.85f;
			if (StrikeS >= 0.f && StrikeS <= LineLen && S > -12000.f && bOnLine)
			{
				if (!R.bFiring)
				{
					R.bFiring = true;
					UE_LOG(LogZS, Log, TEXT("War air: %s strafing - strikes walking along the line, %.1f m from you."), R.bGerman ? TEXT("Reich") : TEXT("US"),
						FMath::PointDistToSegment(Me, R.A, R.B) / 100.f);
				}
				P->NextRound -= DeltaSeconds;
				int32 Rounds = 0;
				while (P->NextRound <= 0.f && Rounds < 4)
				{
					P->NextRound += 0.055f;
					++Rounds;
					R.Side = -R.Side;
					const FVector On = LA + R.Dir * (StrikeS + Rng.FRandRange(-250.f, 250.f)) + Perp * (R.Side * 160.f + Rng.FRandRange(-70.f, 70.f));
					Strike(R, P, AZSRaidTerrain::OnGround(FVector2D(On)));
				}
			}
			else if (S > LineLen + 30000.f)
			{
				// Past it and climbing: round again for another pass, or away.
				if (R.Pass + 1 < R.Passes)
				{
					if (bLead)
					{
						R.bTurning = true;
					}
				}
				else
				{
					P->AirRole = 3;
				}
			}
		}
		else
		{
			// The bomb run: level along the track, letting each bomb go so it falls where it was meant to.
			P->SteerTo(LA + R.Dir * (S + 20000.f) + FVector(0.f, 0.f, G - LA.Z + R.Alt));
			P->WantSpeed = 8500.f;
			if (!R.bScreamed && bLead && S > -62000.f)
			{
				R.bScreamed = true;
				P->EngineSound = AirSound(P, Sounds[SRoar], At, 1.6f, 0.75f, 12000.f, 80000.f, P->GetRootComponent());
			}
			bool bLeft = false;
			for (int32 k = 0; k < 2; ++k)
			{
				const int32 B = i * 2 + k;
				if (!R.BombAt.IsValidIndex(B) || R.Dropped[B])
				{
					continue;
				}
				bLeft = true;
				const FVector To = R.BombAt[B];
				const float H = FMath::Max(At.Z - To.Z, 500.f);
				const float Fall = FMath::Sqrt(H / (0.5f * GGravity));
				const float Release = FVector::DotProduct(To - LA, R.Dir) - P->GetSpeed() * Fall;
				if (S >= Release)
				{
					R.Dropped[B] = true;
					FBomb Bomb;
					Bomb.From = At - FVector(0.f, 0.f, 120.f);
					Bomb.To = To;
					Bomb.Fall = Fall;
					Bomb.bGerman = R.bGerman;
					if (BombMesh)
					{
						UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
						M->SetStaticMesh(BombMesh);
						M->SetMobility(EComponentMobility::Movable);
						M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
						M->SetCanEverAffectNavigation(false);
						M->SetWorldScale3D(FVector(2.f, 0.5f, 0.5f));   // (a 500 kg bomb: 2 m by half a metre)
						if (BombMat)
						{
							M->SetMaterial(0, BombMat);
						}
						M->SetWorldLocationAndRotation(Bomb.From, P->GetForward().Rotation());
						M->RegisterComponent();
						Bomb.Mesh = M;
					}
					Bombs.Add(Bomb);
					UE_LOG(LogZS, Log, TEXT("War air: bomb away - falling %.1f s from %.0f m onto (%.0f, %.0f), %.0f m from you."), Fall, H / 100.f, To.X / 100.f, To.Y / 100.f,
						FVector::Dist2D(To, Me) / 100.f);
				}
			}
			if (!bLeft && S > LineLen + 15000.f)
			{
				P->AirRole = 3;
			}
		}
	}
	if (Alive == 0 && R.Clock > 1.f)
	{
		bool bBombsLeft = false;
		for (const FBomb& B : Bombs)
		{
			bBombsLeft |= B.bGerman == R.bGerman;
		}
		R.bDone = !bBombsLeft;
	}
	else
	{
		bool bAllGone = true;
		for (const TWeakObjectPtr<AZSWarPlane>& WP : R.Planes)
		{
			bAllGone &= !WP.IsValid() || WP->AirRole == 3 || WP->IsDown();
		}
		if (bAllGone && R.Clock > 1.f)
		{
			R.bDone = true;
		}
	}
}

void AZSWarAir::Strike(FRunPlan& R, AZSWarPlane* From, const FVector& At)
{
	UWorld* World = GetWorld();
	AZSGameMode_War* W = War.Get();
	const FVector Start = From->GunPoint(R.Side);
	const FVector Dir = (At - Start).GetSafeNormal();
	// The round, from the gun: a roof or a wall in the way takes it (cover works).
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSWarAirStrike), false, From);
	FHitResult Hit;
	const bool bHit = World->LineTraceSingleByChannel(Hit, Start, At + Dir * 300.f, ECC_Visibility, Q);
	const FVector P = bHit ? FVector(Hit.ImpactPoint) : At;
	static int32 Count = 0;
	++Count;
	if (UZSBloodSubsystem* FX = World->GetSubsystem<UZSBloodSubsystem>())
	{
		if (bHit)
		{
			FX->SpawnImpact(Hit, Dir, Count % 3 == 0);
		}
		// A tall spout of dust and grit (a 13 mm round, not a rifle's), a spark, and a dust cloud that hangs three
		// seconds: the line seen walking across the ground, and left lying there after it.
		FX->SpawnDust(P + FVector(0.f, 0.f, 20.f), FVector(FMath::FRandRange(-90.f, 90.f), FMath::FRandRange(-90.f, 90.f), FMath::FRandRange(450.f, 750.f)), 5.f);
		FX->SpawnDust(P + FVector(0.f, 0.f, 10.f), FVector(FMath::FRandRange(-160.f, 160.f), FMath::FRandRange(-160.f, 160.f), FMath::FRandRange(150.f, 300.f)), 3.5f);
		FX->SpawnSmoke(P + FVector(0.f, 0.f, 50.f), FVector(FMath::FRandRange(-30.f, 30.f), FMath::FRandRange(-30.f, 30.f), 90.f), 130.f, FMath::FRandRange(520.f, 760.f),
			FMath::FRandRange(3.f, 4.2f), FLinearColor(0.3f, 0.26f, 0.21f), 0.8f);
		FX->SpawnBoltFlash(P + FVector(0.f, 0.f, 15.f), FVector::UpVector, FLinearColor(1.f, 0.7f, 0.4f), 2.5f);
	}
	if (Count % 2 == 0)
	{
		if (UZSTracerSubsystem* Tracers = World->GetSubsystem<UZSTracerSubsystem>())
		{
			Tracers->Fire(Start, P, false, 70000.f, 900.f, From->IsGerman() ? GRed : GBlue, 8.f);
		}
	}
	if (Count % 2 == 1 && Sounds[SGun])
	{
		AirSound(this, Sounds[SGun], Start, 1.3f, Rng.FRandRange(0.7f, 0.8f), 3000.f, 45000.f);
	}
	// Who it hits: the other side's men within 1.6 m (and you, if it is theirs: capped a pass, so it hurts but is not a
	// sure death).
	const float Dmg = CVarAirStrafeDamage.GetValueOnGameThread();
	if (Dmg <= 0.f || !W)
	{
		return;
	}
	const bool bPlayerGerman = W->GetSide() == EZSWarSide::Reich;
	if (APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0); Me && From->IsGerman() != bPlayerGerman)
	{
		const FVector M = Me->GetActorLocation();
		const float Cap = CVarAirStrafeCap.GetValueOnGameThread();
		if (FVector::Dist2D(M, P) < 160.f && FMath::Abs(M.Z - P.Z) < 260.f && R.ToYou < Cap)
		{
			const float D = FMath::Min(Dmg, Cap - R.ToYou);
			R.ToYou += D;
			FHitResult H;
			H.ImpactPoint = M;
			H.Location = M;
			UGameplayStatics::ApplyPointDamage(Me, D, Dir, H, nullptr, From, UDamageType::StaticClass());
			UE_LOG(LogZS, Log, TEXT("War air: a strafing round hit you (%.0f, %.0f this pass)."), D, R.ToYou);
		}
	}
	for (AZSRaidSoldier* S : W->GetSoldiers())
	{
		if (IsValid(S) && S->IsFit() && IsFoe(S->Team, From->IsGerman(), bPlayerGerman))
		{
			const FVector M = S->GetActorLocation();
			if (FVector::Dist2D(M, P) < 160.f && FMath::Abs(M.Z - P.Z) < 260.f)
			{
				FHitResult H;
				H.ImpactPoint = M;
				H.Location = M;
				UGameplayStatics::ApplyPointDamage(S, Dmg * 1.6f, Dir, H, nullptr, From, UDamageType::StaticClass());
			}
		}
	}
}

void AZSWarAir::TickBombs(float DeltaSeconds)
{
	for (int32 i = Bombs.Num() - 1; i >= 0; --i)
	{
		FBomb& B = Bombs[i];
		B.T += DeltaSeconds;
		const float A = FMath::Clamp(B.T / FMath::Max(B.Fall, 0.1f), 0.f, 1.f);
		// Carried on by the plane's speed, falling faster and faster, nose tipping down.
		const FVector Flat = FMath::Lerp(B.From, B.To, A);
		const float Z = FMath::Max(B.From.Z - 0.5f * GGravity * B.T * B.T, B.To.Z);
		const FVector Pos(Flat.X, Flat.Y, Z);
		const FVector Vel = (B.To - B.From) / FMath::Max(B.Fall, 0.1f) * FVector(1.f, 1.f, 0.f) - FVector(0.f, 0.f, GGravity * B.T);
		if (UStaticMeshComponent* M = B.Mesh.Get())
		{
			M->SetWorldLocationAndRotation(Pos, Vel.Rotation());
			if (!B.bWhistle && B.T > B.Fall - 3.2f)
			{
				B.bWhistle = true;
				AirSound(this, Sounds[SWhistle], Pos, 1.4f, 0.32f, 4000.f, 30000.f, M);
			}
		}
		if (B.T >= B.Fall)
		{
			if (UStaticMeshComponent* M = B.Mesh.Get())
			{
				M->DestroyComponent();
			}
			const FVector To = B.To;
			const bool bG = B.bGerman;
			Bombs.RemoveAtSwap(i);
			BombBlast(To, bG);
		}
	}
}

void AZSWarAir::BombBlast(const FVector& At, bool bGerman)
{
	LastBlast = At;
	ZSBlast::Explode(this, At, ZSBlast::EKind::Heavy);
	AZSGameMode_War* W = War.Get();
	const float Full = CVarAirBombDamage.GetValueOnGameThread();
	const float Reach = 1100.f;
	const FVector Me = PlayerAt();
	UE_LOG(LogZS, Log, TEXT("War air: %s bomb burst at (%.0f, %.0f), %.0f m from you."), bGerman ? TEXT("Reich") : TEXT("US"), At.X / 100.f, At.Y / 100.f, FVector::Dist(At, Me) / 100.f);
	if (!W || Full <= 0.f)
	{
		return;
	}
	const bool bPlayerGerman = W->GetSide() == EZSWarSide::Reich;
	if (APawn* P = UGameplayStatics::GetPlayerPawn(this, 0); P && bGerman != bPlayerGerman)
	{
		const float D = FVector::Dist(P->GetActorLocation(), At);
		if (D < Reach)
		{
			UGameplayStatics::ApplyDamage(P, Full * FMath::Pow(1.f - D / Reach, 1.4f), nullptr, this, UDamageType::StaticClass());
		}
	}
	for (AZSRaidSoldier* S : W->GetSoldiers())
	{
		if (IsValid(S) && S->IsFit() && IsFoe(S->Team, bGerman, bPlayerGerman))
		{
			const float D = FVector::Dist(S->GetActorLocation(), At);
			if (D < Reach)
			{
				UGameplayStatics::ApplyDamage(S, Full * 1.2f * FMath::Pow(1.f - D / Reach, 1.2f), nullptr, this, UDamageType::StaticClass());
			}
		}
	}
	for (AZSWarTank* T : W->GetTanks())
	{
		if (IsValid(T) && T->IsAlive() && IsFoe(T->Team, bGerman, bPlayerGerman))
		{
			const float D = T->DistanceTo(At);
			if (D < 1500.f)
			{
				T->TakeBlast(D, 1500.f, true);
				UE_LOG(LogZS, Log, TEXT("War air: the bomb caught %s %.1f m off (armour %.0f%% left)."), *T->GetTankName().ToString(), D / 100.f, T->GetHealth01() * 100.f);
			}
		}
	}
}

// ---- Fire from the ground ---------------------------------------------------------------------------------------------

void AZSWarAir::TickGroundFire(float DeltaSeconds)
{
	GroundFireIn -= DeltaSeconds;
	const float K = CVarAirSquadFire.GetValueOnGameThread();
	AZSGameMode_War* W = War.Get();
	if (GroundFireIn > 0.f || K <= 0.f || !W)
	{
		return;
	}
	GroundFireIn = 0.12f;
	const bool bPlayerGerman = W->GetSide() == EZSWarSide::Reich;
	UZSTracerSubsystem* Tracers = GetWorld()->GetSubsystem<UZSTracerSubsystem>();
	UZSBloodSubsystem* FX = GetWorld()->GetSubsystem<UZSBloodSubsystem>();
	int32 Shots = 0;   // (at most eight rounds a tick: a crowd under a plane is not a hundred tracers and gunshots)
	for (AZSWarPlane* P : Planes)
	{
		if (!IsValid(P) || P->IsDown() || P->AirRole == 0 || P->AirRole == 4)
		{
			continue;
		}
		const FVector At = P->GetActorLocation();
		if (At.Z - Ground(At) > 26000.f)
		{
			continue;
		}
		// The men of the other side within 220 m put rounds up at it: tracer climbing after it, a share of them hitting.
		for (AZSRaidSoldier* S : W->GetSoldiers())
		{
			if (!IsValid(S) || !S->IsFit() || !IsFoe(S->Team, P->IsGerman(), bPlayerGerman))
			{
				continue;
			}
			const FVector From = S->GetActorLocation() + FVector(0.f, 0.f, 55.f);
			const float D = FVector::Dist(From, At);
			if (D > 22000.f || Rng.FRand() > 0.33f || ++Shots > 8)
			{
				continue;
			}
			const FVector Aim = (At + P->GetVelocity3() * (D / 80000.f) - From).GetSafeNormal();
			const FVector Dir = (Aim + FMath::VRand() * 0.03f).GetSafeNormal();
			const bool bUS = (S->Team == EZSRaidTeam::Seal) != bPlayerGerman;
			if (Tracers)
			{
				Tracers->Fire(From + Dir * 60.f, From + Dir * (D + 3000.f), false, 75000.f, 450.f, bUS ? GBlue : GRed, 3.f);
			}
			if (FX)
			{
				FX->SpawnBoltFlash(From + Dir * 50.f, Dir, bUS ? GBlue : GRed, 1.f);
			}
			if (Rng.FRand() < 0.2f)
			{
				W->AudioGunshot(From, false, false, 1.f);
			}
			if (Rng.FRand() < 0.24f * FMath::Clamp(1.4f - D / 22000.f, 0.4f, 1.f))
			{
				UGameplayStatics::ApplyDamage(P, 9.f * K, S->GetController(), S, UDamageType::StaticClass());
			}
		}
	}
}

// ---- Downed planes ----------------------------------------------------------------------------------------------------

void AZSWarAir::PlaneDown(AZSWarPlane* Plane)
{
	if (!Plane)
	{
		return;
	}
	if (Plane->AirRole == 4)
	{
		UE_LOG(LogZS, Log, TEXT("War air: %s drone shot down (by %s)."), Plane->IsGerman() ? TEXT("Reich") : TEXT("US"), Plane->DownBy == 0 ? TEXT("you") : TEXT("other fire"));
		if (Plane->DownBy == 0 && War.IsValid() && Plane->IsGerman() != (War->GetSide() == EZSWarSide::Reich))
		{
			Say(TEXT("Drone down!"), 2);
		}
		return;
	}
	const int32 By = FMath::Clamp(Plane->DownBy, 0, 3);
	++Downs[By];
	static const TCHAR* ByName[] = { TEXT("you"), TEXT("rifles on the ground"), TEXT("a fighter"), TEXT("flak") };
	AZSGameMode_War* W = War.Get();
	const bool bPlayerGerman = W && W->GetSide() == EZSWarSide::Reich;
	const bool bTheirs = Plane->IsGerman() != bPlayerGerman;
	const FVector At = Plane->GetActorLocation();
	UE_LOG(LogZS, Log, TEXT("War air: %s %s shot down by %s at %.0f m up, %.0f m from you (your rounds: %d hits, %.0f) - down so far: you %d, squad %d, fighters %d, flak %d."),
		Plane->IsGerman() ? TEXT("Reich") : TEXT("US"), Plane->AirRole == 0 ? TEXT("duel fighter") : (Plane->AirRole == 2 ? TEXT("bomber") : TEXT("attack fighter")), ByName[By],
		(At.Z - Ground(At)) / 100.f, FVector::Dist(At, PlayerAt()) / 100.f, Plane->HitsFromYou, Plane->FromYou, Downs[0], Downs[1], Downs[2], Downs[3]);
	if (bTheirs && By == 0)
	{
		// Yours: it counts as one of your kills.
		if (W)
		{
			if (AZSGameState_Raid* GS = W->GetGameState<AZSGameState_Raid>())
			{
				GS->WarKills += 1;
			}
		}
		Say(TEXT("You got him! He's going down!"), 4);
	}
	else if (bTheirs && By == 1)
	{
		Say(TEXT("Got him - fighter down!"), 3);
	}
	else if (!bTheirs && Plane->AirRole != 0)
	{
		Say(TEXT("They got one of ours!"), 2);
	}
}

void AZSWarAir::PlaneCrashed(AZSWarPlane* Plane, const FVector& At)
{
	if (Plane && Plane->AirRole == 4)
	{
		// A drone: sparks, dust and a puff of black smoke where it falls - no blast (it may come down beside you).
		if (UZSBloodSubsystem* FX = GetWorld()->GetSubsystem<UZSBloodSubsystem>())
		{
			FX->SpawnBodySparks(At + FVector(0.f, 0.f, 30.f), FVector::UpVector, FLinearColor(1.f, 0.6f, 0.25f), 3.f);
			FX->SpawnDust(At, FVector(0.f, 0.f, 300.f), 2.f);
			FX->SpawnSmoke(At + FVector(0.f, 0.f, 40.f), FVector(0.f, 0.f, 90.f), 80.f, 260.f, 3.f, FLinearColor(0.05f, 0.05f, 0.05f), 0.7f);
		}
		AirSound(this, Sounds[SGun], At, 0.8f, 0.6f, 1500.f, 9000.f);
		UE_LOG(LogZS, Log, TEXT("War air: %s drone fell at (%.0f, %.0f), %.0f m from you."), Plane->IsGerman() ? TEXT("Reich") : TEXT("US"), At.X / 100.f, At.Y / 100.f,
			FVector::Dist(At, PlayerAt()) / 100.f);
		return;
	}
	LastCrash = At;
	ZSBlast::Explode(this, At, ZSBlast::EKind::Heavy);
	const FVector Me = PlayerAt();
	const float D = FVector::Dist(At, Me);
	AirSound(this, Sounds[SBoom], At, FMath::GetMappedRangeValueClamped(FVector2D(5000.f, 40000.f), FVector2D(1.6f, 0.7f), D), 0.7f, 8000.f, 90000.f);
	// The wreck burning, and a column of black smoke over it (the first eight: the sky does not fill up).
	if (Crashes < 8)
	{
		++Crashes;
		for (TActorIterator<AZSWarSmoke> It(GetWorld()); It; ++It)
		{
			It->AddPlume(At + FVector(0.f, 0.f, 80.f), Rng.FRandRange(9000.f, 14000.f), 450.f, 0.85f, true, 18);
			break;
		}
		if (UNiagaraSystem* Fire = LoadObject<UNiagaraSystem>(nullptr, GCrashFire, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			if (UNiagaraComponent* C = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Fire, At, FRotator::ZeroRotator, FVector(2.2f), true, true, ENCPoolMethod::None))
			{
				C->SetAllowScalability(false);
			}
		}
	}
	// The other side's men close by when it hits, the nearer the worse (never yours: your squad and our sections are spared).
	if (AZSGameMode_War* W = War.Get())
	{
		for (AZSRaidSoldier* S : W->GetSoldiers())
		{
			if (!IsValid(S) || !S->IsFit() || S->Team == EZSRaidTeam::Seal)
			{
				continue;
			}
			const float SD = FVector::Dist(S->GetActorLocation(), At);
			if (SD < 900.f)
			{
				UGameplayStatics::ApplyDamage(S, 150.f * (1.f - 0.7f * SD / 900.f), nullptr, this, UDamageType::StaticClass());
			}
		}
	}
	UE_LOG(LogZS, Log, TEXT("War air: %s %s crashed at (%.0f, %.0f), %.0f m from you - blast, fire and smoke."), Plane && Plane->IsGerman() ? TEXT("Reich") : TEXT("US"),
		Plane && Plane->AirRole == 0 ? TEXT("duel fighter") : TEXT("attack plane"), At.X / 100.f, At.Y / 100.f, D / 100.f);
}

// ---- The sky of a battle ----------------------------------------------------------------------------------------------

void AZSWarAir::TickSky(float DeltaSeconds)
{
	UZSBloodSubsystem* FX = GetWorld()->GetSubsystem<UZSBloodSubsystem>();
	if (!FX)
	{
		return;
	}
	const FVector Me = PlayerAt();
	if (!bColumns && GetWorld()->GetTimeSeconds() > 45.0 && CVarAirHorizon.GetValueOnGameThread() > 0.f)
	{
		// The war past the town, 45 s in: three tall columns of black smoke on the horizon, 600 to 850 m out (the
		// town's own smoke is all within its walls), one each to the north-west, north and north-east.
		bColumns = true;
		int32 Added = 0;
		for (TActorIterator<AZSWarSmoke> It(GetWorld()); It; ++It)
		{
			for (int32 i = 0; i < 3; ++i)
			{
				const float Bearing = -55.f + i * 55.f + Rng.FRandRange(-15.f, 15.f);
				const FVector2D At = FVector2D(FRotator(0.f, Bearing, 0.f).Vector()) * Rng.FRandRange(60000.f, 85000.f);
				It->AddPlume(AZSRaidTerrain::OnGround(At), Rng.FRandRange(26000.f, 38000.f), 1800.f, 0.9f, false, 22);
				++Added;
			}
			break;
		}
		UE_LOG(LogZS, Log, TEXT("War air: %d columns of smoke on the horizon."), Added);
	}
	const float Flak = CVarAirFlak.GetValueOnGameThread();
	NextFlak -= DeltaSeconds * Flak;
	if (Flak > 0.f && NextFlak <= 0.f)
	{
		NextFlak = Rng.FRandRange(0.35f, 0.95f);
		// Flak bursting round the planes up high: a flash, then a black puff that hangs and spreads.
		TArray<AZSWarPlane*, TInlineAllocator<16>> High;
		for (AZSWarPlane* P : Planes)
		{
			if (IsValid(P) && !P->IsDown() && P->GetActorLocation().Z - Ground(P->GetActorLocation()) > 15000.f)
			{
				High.Add(P);
			}
		}
		FVector C;
		AZSWarPlane* Near = nullptr;
		if (High.Num())
		{
			Near = High[Rng.RandRange(0, High.Num() - 1)];
			C = Near->GetActorLocation() + Near->GetVelocity3() * Rng.FRandRange(0.3f, 1.4f) + FMath::VRand() * Rng.FRandRange(3000.f, 12000.f);
		}
		else
		{
			C = DuelCentre() + FMath::VRand() * 30000.f;
			C.Z = Ground(C) + Rng.FRandRange(30000.f, 55000.f);
		}
		const int32 N = Rng.RandRange(2, 4);
		for (int32 k = 0; k < N; ++k)
		{
			const FVector At = C + FMath::VRand() * Rng.FRandRange(0.f, 1400.f);
			FX->SpawnSmoke(At, FVector(120.f, 90.f, 20.f) + FMath::VRand() * 40.f, 250.f, Rng.FRandRange(900.f, 1600.f), Rng.FRandRange(7.f, 11.f),
				FLinearColor(0.03f, 0.03f, 0.03f), 0.85f);
		}
		FX->SpawnBoltFlash(C, FMath::VRand(), FLinearColor(1.f, 0.55f, 0.22f), Rng.FRandRange(14.f, 22.f));
		if (Rng.FRand() < 0.35f)
		{
			AirSound(this, Sounds[SBoom], C, 0.35f, Rng.FRandRange(1.3f, 1.6f), 6000.f, 90000.f);
		}
		if (Near && FVector::Dist(C, Near->GetActorLocation()) < 4000.f && Rng.FRand() < 0.2f)
		{
			UGameplayStatics::ApplyDamage(Near, Rng.FRandRange(4.f, 9.f), nullptr, nullptr, UDamageType::StaticClass());
		}
	}
	// Guns flashing low on the horizon: the war past the town.
	const float Horizon = CVarAirHorizon.GetValueOnGameThread();
	NextHorizon -= DeltaSeconds;
	if (Horizon > 0.f && NextHorizon <= 0.f)
	{
		NextHorizon = Rng.FRandRange(0.6f, 2.4f) / Horizon;
		float Bearing = Rng.FRand() < 0.7f ? Rng.FRandRange(-75.f, 75.f) : Rng.FRandRange(0.f, 360.f);
		if (!AZSRaidTerrain::ToSunDir.IsNearlyZero() && FMath::Abs(FMath::FindDeltaAngleDegrees(AZSRaidTerrain::ToSunDir.Rotation().Yaw, Bearing)) < 20.f)
		{
			Bearing += 40.f;   // (not lost in the sun's glare)
		}
		const FVector At0 = Me + FRotator(0.f, Bearing, 0.f).Vector() * Rng.FRandRange(52000.f, 90000.f);
		const int32 N = Rng.RandRange(1, 3);
		for (int32 k = 0; k < N; ++k)
		{
			FVector At = At0 + FVector(Rng.FRandRange(-4000.f, 4000.f), Rng.FRandRange(-4000.f, 4000.f), 0.f);
			At.Z = Ground(At) + Rng.FRandRange(1500.f, 4000.f);
			FX->SpawnBoltFlash(At, FVector(0.f, 0.f, 1.f), FLinearColor(1.f, 0.6f, 0.28f), Rng.FRandRange(55.f, 95.f));
		}
	}
}

// ---- Tests ------------------------------------------------------------------------------------------------------------

void AZSWarAir::DevCommand(const UObject* WorldContext, const FString& Kind, float A)
{
	AZSWarAir* Air = Get(WorldContext);
	if (!Air)
	{
		UE_LOG(LogZS, Warning, TEXT("War air: not running (zs.War.Air 0, or not the war)."));
		return;
	}
	const AZSGameMode_War* W = Air->War.Get();
	const bool bPlayerGerman = W && W->GetSide() == EZSWarSide::Reich;
	const FString K = Kind.ToLower();
	auto Nearest = [&](bool bTheirsOnly) -> AZSWarPlane*
	{
		if (AZSWarPlane* F = Air->Focus.Get(); IsValid(F) && !F->bCrashed && (!bTheirsOnly || F->IsGerman() != bPlayerGerman) && (!bTheirsOnly || !F->IsDown()))
		{
			return F;
		}
		AZSWarPlane* Best = nullptr;
		float BestD = 1.e20f;
		for (AZSWarPlane* P : Air->Planes)
		{
			if (IsValid(P) && P->AirRole != 4 && (!bTheirsOnly || (P->IsGerman() != bPlayerGerman && !P->IsDown())))
			{
				const float D = FVector::DistSquared(P->GetActorLocation(), Air->PlayerAt());
				if (D < BestD)
				{
					BestD = D;
					Best = P;
				}
			}
		}
		return Best;
	};
	if (K == TEXT("1") || K == TEXT("strafe"))
	{
		Air->StartRun(ERun::Strafe, !bPlayerGerman);
	}
	else if (K == TEXT("2") || K == TEXT("bomb"))
	{
		Air->StartRun(ERun::Bomb, !bPlayerGerman);
	}
	else if (K == TEXT("3") || K == TEXT("ourstrafe"))
	{
		Air->StartRun(ERun::Strafe, bPlayerGerman);
	}
	else if (K == TEXT("4") || K == TEXT("ourbomb"))
	{
		Air->StartRun(ERun::Bomb, bPlayerGerman);
	}
	else if (K == TEXT("5") || K == TEXT("duel"))
	{
		// A pair of each side tangling right in front of you, 300 m up.
		const APlayerController* PC = UGameplayStatics::GetPlayerController(Air, 0);
		const FVector Fwd = PC ? PC->GetControlRotation().Vector().GetSafeNormal2D() : FVector::ForwardVector;
		const FVector C = Air->PlayerAt() + Fwd * 30000.f;
		for (int32 i = 0; i < 4; ++i)
		{
			const bool bG = i % 2 == 1;
			FVector At = C + FRotator(0.f, i * 90.f, 0.f).Vector() * 9000.f;
			At.Z = Ground(At) + 30000.f + i * 1500.f;
			if (AZSWarPlane* P = Air->SpawnPlane(bG, At, FRotator(0.f, i * 90.f + 100.f, 0.f).Vector(), CVarAirHealth.GetValueOnGameThread() / 6.f, 12500.f, 0))
			{
				if (i == 1)
				{
					Air->Focus = P;
				}
			}
		}
		UE_LOG(LogZS, Log, TEXT("War air: a duel of two pairs put in front of you, 300 m up."));
	}
	else if (K == TEXT("6") || K == TEXT("down"))
	{
		if (AZSWarPlane* P = Nearest(true))
		{
			Air->Focus = P;
			UGameplayStatics::ApplyDamage(P, 1.e6f, nullptr, nullptr, UDamageType::StaticClass());
		}
	}
	else if (K == TEXT("shoot"))
	{
		// "ZSWarAir shoot N": N rifle rounds (45 each) from your camera at the nearest of theirs, as your gun's would (your kill).
		APlayerController* PC = UGameplayStatics::GetPlayerController(Air, 0);
		AZSWarPlane* P = Nearest(true);
		if (PC && PC->PlayerCameraManager && P)
		{
			Air->Focus = P;
			const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
			{
				// (Would your gun's own trace reach it? The weapon channel, from your eye to it.)
				FHitResult T;
				FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSWarAirShootTest), false, PC->GetPawn());
				const bool bAny = Air->GetWorld()->LineTraceSingleByChannel(T, Eye, P->GetActorLocation(), ZS_TRACE_WEAPON, Q);
				UE_LOG(LogZS, Log, TEXT("War air: your gun's trace to it (%.0f m) %s."), FVector::Dist(Eye, P->GetActorLocation()) / 100.f,
					!bAny ? TEXT("reaches nothing (the box missed)") : (T.GetActor() == P ? TEXT("hits the plane") : *FString::Printf(TEXT("is stopped by %s"), *GetNameSafe(T.GetActor()))));
			}
			const int32 N =FMath::Clamp(FMath::RoundToInt(A > 0.f ? A : 10.f), 1, 200);
			for (int32 i = 0; i < N && IsValid(P) && !P->IsDown(); ++i)
			{
				const FVector Point = P->GetActorLocation() + FMath::VRand() * 150.f;
				const FVector Dir = (Point - Eye).GetSafeNormal();
				FHitResult H;
				H.ImpactPoint = Point;
				H.Location = Point;
				H.ImpactNormal = -Dir;
				H.TraceStart = Eye;
				H.TraceEnd = Point;
				UGameplayStatics::ApplyPointDamage(P, 45.f, Dir, H, PC, PC->GetPawn(), UDamageType::StaticClass());
			}
			UE_LOG(LogZS, Log, TEXT("War air: %d test rounds at the %s plane %.0f m off - its health %.0f%%."), N, P->IsGerman() ? TEXT("Reich") : TEXT("US"),
				FVector::Dist(P->GetActorLocation(), Eye) / 100.f, P->GetHealth01() * 100.f);
		}
	}
	else if (K == TEXT("7") || K == TEXT("look"))
	{
		APlayerController* PC = UGameplayStatics::GetPlayerController(Air, 0);
		if (AZSWarPlane* P = Nearest(false); PC && PC->PlayerCameraManager && P)
		{
			PC->SetControlRotation((P->GetActorLocation() - PC->PlayerCameraManager->GetCameraLocation()).Rotation());
		}
	}
	else if (K == TEXT("lookat") || K == TEXT("lookcrash") || K == TEXT("lookbomb") || K == TEXT("lookline"))
	{
		// The camera onto where the last run is aimed, the last crash, or the first bomb falling (else the last burst);
		// A: metres above it.
		APlayerController* PC = UGameplayStatics::GetPlayerController(Air, 0);
		FVector At = K == TEXT("lookat") ? Air->LastTarget : (K == TEXT("lookcrash") ? Air->LastCrash : Air->LastBlast);
		if (K == TEXT("lookline"))
		{
			At = Air->LastTarget - Air->LastDir * 4000.f;   // (40 m up the line, toward where they come from)
		}
		if (K == TEXT("lookbomb"))
		{
			for (const FBomb& B : Air->Bombs)
			{
				if (const UStaticMeshComponent* M = B.Mesh.Get())
				{
					At = M->GetComponentLocation();
					break;
				}
			}
		}
		if (PC && PC->PlayerCameraManager && !At.IsNearlyZero())
		{
			PC->SetControlRotation((At + FVector(0.f, 0.f, A * 100.f) - PC->PlayerCameraManager->GetCameraLocation()).Rotation());
		}
	}
	else if (K == TEXT("clear"))
	{
		// Every plane and bomb gone at once (with zs.War.Air 0: the sky as it was before the air war).
		for (AZSWarPlane* P : Air->Planes)
		{
			if (IsValid(P))
			{
				P->Destroy();
			}
		}
		for (FBomb& B : Air->Bombs)
		{
			if (UStaticMeshComponent* M = B.Mesh.Get())
			{
				M->DestroyComponent();
			}
		}
		Air->Planes.Reset();
		Air->Bombs.Reset();
		Air->Runs.Reset();
		UE_LOG(LogZS, Log, TEXT("War air: cleared."));
	}
	else if (K == TEXT("drones"))
	{
		Air->NextDrones = 0.f;   // (the drones up now)
	}
	else if (K == TEXT("lookdrone"))
	{
		// The camera onto the nearest drone (A: 1 = theirs only).
		APlayerController* PC = UGameplayStatics::GetPlayerController(Air, 0);
		const AZSWarPlane* Best = nullptr;
		float BestD = 1.e20f;
		for (const AZSWarPlane* P : Air->Planes)
		{
			if (IsValid(P) && P->AirRole == 4 && !P->IsDown() && (A < 0.5f || P->IsGerman() != bPlayerGerman))
			{
				const float D = FVector::DistSquared(P->GetActorLocation(), Air->PlayerAt());
				if (D < BestD)
				{
					BestD = D;
					Best = P;
				}
			}
		}
		if (PC && PC->PlayerCameraManager && Best)
		{
			PC->SetControlRotation((Best->GetActorLocation() - PC->PlayerCameraManager->GetCameraLocation()).Rotation());
		}
	}
	else if (K == TEXT("fill"))
	{
		Air->FillDuels(true);
		UE_LOG(LogZS, Log, TEXT("War air: the duels filled - %d planes up."), Air->Planes.Num());
	}
	else if (K == TEXT("raid"))
	{
		// "ZSWarAir raid S": their next run on you in S seconds.
		Air->NextRaid = FMath::Max(0.f, A);
		Air->LandedAt = Air->LandedAt > 0.0 ? Air->LandedAt : Air->GetWorld()->GetTimeSeconds();
	}
	else
	{
		int32 Up = 0, Low = 0, Drones = 0;
		for (const AZSWarPlane* P : Air->Planes)
		{
			if (IsValid(P) && !P->IsDown())
			{
				(P->AirRole == 0 ? Up : (P->AirRole == 4 ? Drones : Low)) += 1;
			}
		}
		UE_LOG(LogZS, Log, TEXT("War air: status - %d duelling, %d on runs, %d drones, %d bombs falling; down: you %d, squad %d, fighters %d, flak %d; %d crashes; next raid in %.0f s."),
			Up, Low, Drones, Air->Bombs.Num(), Air->Downs[0], Air->Downs[1], Air->Downs[2], Air->Downs[3], Air->Crashes, Air->NextRaid);
	}
}

void AZSWarAir::TickWarSky()
{
	// The sky over a front: the terrain's own volumetric clouds (the engine's simple cloud material) brought down to a
	// heavier, darker, broken deck 1.6 to 5 km up that the haze no longer swallows, and the air between thick with
	// smoke - orange low down toward the sun, a greyer blue overhead. Only the terrain's own components are changed,
	// and only these settings (the light, fog colours and weathers stay the terrain's: AZSRaidTerrain::ApplyLight).
	if (!bSkyFound)
	{
		bSkyFound = true;
		for (TActorIterator<AZSRaidTerrain> It(GetWorld()); It; ++It)
		{
			SkyClouds = It->FindComponentByClass<UVolumetricCloudComponent>();
			SkyAtmos = It->FindComponentByClass<USkyAtmosphereComponent>();
			SkyHaze = It->FindComponentByClass<UExponentialHeightFogComponent>();
			break;
		}
		if (UVolumetricCloudComponent* C = SkyClouds.Get())
		{
			OrigBase = C->LayerBottomAltitude;
			OrigDepth = C->LayerHeight;
			CloudBase = C->Material.LoadSynchronous();
			if (CloudBase)
			{
				CloudMID = UMaterialInstanceDynamic::Create(CloudBase, this);
				// (Tests: what the cloud material offers, so its settings can be tuned by name.)
				TArray<FMaterialParameterInfo> Infos;
				TArray<FGuid> Ids;
				FString List;
				CloudBase->GetAllScalarParameterInfo(Infos, Ids);
				for (const FMaterialParameterInfo& I : Infos)
				{
					float V = 0.f;
					CloudBase->GetScalarParameterValue(I, V);
					List += FString::Printf(TEXT(" %s=%.3g;"), *I.Name.ToString(), V);
				}
				Infos.Reset();
				Ids.Reset();
				CloudBase->GetAllVectorParameterInfo(Infos, Ids);
				for (const FMaterialParameterInfo& I : Infos)
				{
					FLinearColor V;
					CloudBase->GetVectorParameterValue(I, V);
					List += FString::Printf(TEXT(" %s=(%.3g,%.3g,%.3g,%.3g);"), *I.Name.ToString(), V.R, V.G, V.B, V.A);
				}
				UE_LOG(LogZS, Log, TEXT("War sky: the cloud material %s (deck %.1f-%.1f km) offers:%s"), *CloudBase->GetName(), OrigBase, OrigBase + OrigDepth, *List);
			}
		}
		if (USkyAtmosphereComponent* S = SkyAtmos.Get())
		{
			OrigMieScale = S->MieScatteringScale;
			OrigMieAbsScale = S->MieAbsorptionScale;
			OrigRayScale = S->RayleighScatteringScale;
			OrigMie = S->MieScattering;
			OrigMieAbs = S->MieAbsorption;
		}
		if (const UExponentialHeightFogComponent* H = SkyHaze.Get())
		{
			OrigFogMax = H->FogMaxOpacity;
			OrigFogCut = H->FogCutoffDistance;
		}
		if (!SkyClouds.IsValid() && !SkyAtmos.IsValid())
		{
			UE_LOG(LogZS, Log, TEXT("War sky: no terrain sky found - left as it is."));
		}
	}
	const float Now[10] = { float(CVarWarSky.GetValueOnGameThread() != 0), CVarWarSkyBase.GetValueOnGameThread(), CVarWarSkyDepth.GetValueOnGameThread(),
		CVarWarSkyStorm.GetValueOnGameThread(), CVarWarSkyDark.GetValueOnGameThread(), CVarWarSkyCover.GetValueOnGameThread(),
		CVarWarSkySmoke.GetValueOnGameThread(), CVarWarSkyFogCut.GetValueOnGameThread(), CVarWarSkyFogMax.GetValueOnGameThread(), float(AZSRaidTerrain::GetWarWeather()) };
	if (FMemory::Memcmp(Now, SkyWas, sizeof(Now)) == 0)
	{
		return;
	}
	FMemory::Memcpy(SkyWas, Now, sizeof(Now));
	const bool bWarSky = Now[0] > 0.5f;
	if (UVolumetricCloudComponent* C = SkyClouds.Get())
	{
		C->SetLayerBottomAltitude(bWarSky ? FMath::Clamp(Now[1], 0.3f, 12.f) : OrigBase);
		C->SetLayerHeight(bWarSky ? FMath::Clamp(Now[2], 0.3f, 15.f) : OrigDepth);
		if (CloudMID && CloudBase)
		{
			// Each setting scales the material's own value, scalar or vector (a vector's colour channels only).
			auto Scale = [this](const TCHAR* Name, float Mul)
			{
				float S = 0.f;
				FLinearColor V;
				if (CloudBase->GetVectorParameterValue(FHashedMaterialParameterInfo(FName(Name)), V))
				{
					CloudMID->SetVectorParameterValue(FName(Name), FLinearColor(V.R * Mul, V.G * Mul, V.B * Mul, V.A));
				}
				else if (CloudBase->GetScalarParameterValue(FHashedMaterialParameterInfo(FName(Name)), S))
				{
					CloudMID->SetScalarParameterValue(FName(Name), S * Mul);
				}
			};
			Scale(TEXT("Cloud_AlbedoColor"), FMath::Clamp(Now[4], 0.05f, 2.f));
			float Cover = -0.2f;
			CloudBase->GetScalarParameterValue(FHashedMaterialParameterInfo(FName(TEXT("Cloud_GlobalCoverage"))), Cover);
			CloudMID->SetScalarParameterValue(TEXT("Cloud_GlobalCoverage"), Cover + FMath::Clamp(Now[5], -1.f, 1.f));
			CloudMID->SetScalarParameterValue(TEXT("StormClouds"), FMath::Clamp(Now[3], 0.f, 1.f));
			C->SetMaterial(bWarSky ? static_cast<UMaterialInterface*>(CloudMID) : CloudBase.Get());
		}
	}
	if (USkyAtmosphereComponent* S = SkyAtmos.Get())
	{
		const float Smoke = bWarSky ? FMath::Clamp(Now[6], 0.f, 3.f) : 0.f;
		S->SetMieScatteringScale(OrigMieScale * (1.f + 1.6f * Smoke));
		S->SetMieScattering(FMath::Lerp(OrigMie, FLinearColor(1.f, 0.78f, 0.58f), FMath::Min(Smoke, 1.f)));
		S->SetMieAbsorptionScale(OrigMieAbsScale * (1.f + 2.5f * Smoke));
		S->SetMieAbsorption(FMath::Lerp(OrigMieAbs, FLinearColor(0.55f, 0.65f, 0.85f), FMath::Min(Smoke, 1.f)));
		S->SetRayleighScatteringScale(OrigRayScale * FMath::Max(0.4f, 1.f - 0.3f * Smoke));
	}
	if (UExponentialHeightFogComponent* H = SkyHaze.Get())
	{
		// (The haze over the town as it is; past the cut-off the sky and its clouds show clear of it.)
		// (Tried at dusk only: rain and night keep the haze over the whole sky. Under the deck's underside, so no hard edge.)
		const float Cut = FMath::Min(Now[7] * 100.f, FMath::Clamp(Now[1], 0.3f, 12.f) * 100000.f * 0.94f);
		H->SetFogCutoffDistance(bWarSky && Now[7] > 0.f && Now[9] < 0.5f ? Cut : OrigFogCut);
		H->SetFogMaxOpacity(bWarSky && Now[8] >= 0.f ? FMath::Clamp(Now[8], 0.f, 1.f) : OrigFogMax);
	}
	UE_LOG(LogZS, Log, TEXT("War sky: %s - deck %.1f-%.1f km, storm %.2f, albedo x%.2f, cover %+.2f, smoke %.2f, haze cut %.0f m, haze max %.2f."),
		bWarSky ? TEXT("the war-front sky") : TEXT("the sky as made"), bWarSky ? Now[1] : OrigBase, bWarSky ? Now[1] + Now[2] : OrigBase + OrigDepth,
		Now[3], Now[4], Now[5], bWarSky ? Now[6] : 0.f, bWarSky ? Now[7] : OrigFogCut / 100.f, bWarSky && Now[8] >= 0.f ? Now[8] : OrigFogMax);
}

void AZSWarAir::SetCloudParam(const FString& Name, float Value)
{
	if (!CloudMID || !CloudBase)
	{
		UE_LOG(LogZS, Log, TEXT("War sky: no cloud material to set %s on."), *Name);
		return;
	}
	FLinearColor V;
	if (CloudBase->GetVectorParameterValue(FHashedMaterialParameterInfo(FName(*Name)), V))
	{
		CloudMID->SetVectorParameterValue(FName(*Name), FLinearColor(Value, Value, Value, V.A));
	}
	else
	{
		CloudMID->SetScalarParameterValue(FName(*Name), Value);
	}
	if (UVolumetricCloudComponent* C = SkyClouds.Get())
	{
		C->SetMaterial(CloudMID);
	}
	UE_LOG(LogZS, Log, TEXT("War sky: cloud %s set to %.3g."), *Name, Value);
}

static FAutoConsoleCommandWithWorldAndArgs GZSWarAirCmd(TEXT("ZSWarAir"),
	TEXT("Tests: ZSWarAir <kind> [A] - strafe | bomb (the Reich's run on you now), ourstrafe | ourbomb, duel (two pairs in front of you), down (the nearest of theirs shot down), shoot N (N rifle rounds at it, yours), look (the camera onto the nearest plane), lookat | lookcrash | lookbomb [m] (onto the last run's target, the last crash, a falling bomb), raid S (their next run in S s), clear, fill, status."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (Args.Num() >= 3 && Args[0] == TEXT("skyparam"))
		{
			// (Tests: "ZSWarAir skyparam <cloud material parameter> <value>".)
			if (AZSWarAir* Air = AZSWarAir::Get(World))
			{
				Air->SetCloudParam(Args[1], FCString::Atof(*Args[2]));
			}
			return;
		}
		AZSWarAir::DevCommand(World, Args.Num() > 0 ? Args[0] : FString(TEXT("status")), Args.Num() > 1 ? FCString::Atof(*Args[1]) : 0.f);
	}));
