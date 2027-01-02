#include "Seal/ZSSealTruck.h"
#include "Raid/ZSVoices.h"
#include "Seal/ZSSealMap.h"
#include "Seal/ZSSealDust.h"
#include "Seal/ZSSealHelo.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidGunFX.h"
#include "Weapons/ZSWeaponBase.h"
#include "Combat/ZSBlast.h"
#include "Combat/ZSTracerSubsystem.h"
#include "Animation/AnimSequence.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sound/SoundBase.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<float> CVarTruckHealth(TEXT("zs.Seal.TruckHealth"), 1500.f, TEXT("SEAL raid: what the armed pickup takes before it burns (a rifle round is about 35, a grenade under it 1000)."));
static TAutoConsoleVariable<float> CVarTruckGunHit(TEXT("zs.Seal.TruckGunHit"), 0.045f, TEXT("SEAL raid: the chance that one round of the pickup's gun finds its man (about what the machine-gunner it replaces does)."));
static TAutoConsoleVariable<float> CVarTruckVolume(TEXT("zs.Seal.TruckVolume"), 0.8f, TEXT("SEAL raid: the pickup's engine."));

namespace
{
	constexpr float AxleFront = 159.f, AxleBack = -116.4f, WheelY = 72.f, WheelZ = 35.6f, WheelR = 35.6f, BedFloor = 74.f, BoxHeight = 20.f, GunSwing = 34.f;
	const FVector GunPin(-83.f, 0.f, 195.f);
	const FVector GunMuzzle(102.f, 0.f, 33.f);
	// (Tools/Seal/truck_parts.py, handles(): the two upright grips behind the gun, about its pin.)
	const FVector HandleLeft(-60.f, -8.5f, 29.f), HandleRight(-60.f, 8.5f, 29.f);
	struct FPlace { FVector At; float Yaw; };
	// (On the tail: the feet of the sitting pose, its seat 42 cm over them, as on the helicopter's sill.)
	const FPlace Places[AZSSealTruck::SeatNum] = {
		{ FVector(-174.f, 0.f, BedFloor + BoxHeight), 0.f },
		{ FVector(-226.f, 36.f, BedFloor - 42.f), 180.f },
		{ FVector(-226.f, -36.f, BedFloor - 42.f), 180.f },
		{ FVector(18.f, -40.f, 20.f), -90.f },
		{ FVector(18.f, 40.f, 20.f), 90.f },
	};

	UStaticMesh* Part(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/ZS_Imported/Seal/Props/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	float Ground(const FVector& P) { return AZSSealMap::HeightAt(P.X, P.Y); }
}

AZSSealTruck::AZSSealTruck()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	Body->SetCanEverAffectNavigation(false);
	Gun = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Gun"));
	Gun->SetupAttachment(Root);
	Gun->SetRelativeLocation(GunPin);
	Gun->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AZSSealTruck::BeginPlay()
{
	Super::BeginPlay();
	Health = CVarTruckHealth.GetValueOnGameThread();
	Men.SetNum(SeatNum);
	UStaticMesh* B = Part(TEXT("SM_tech_body"));
	UStaticMesh* W = Part(TEXT("SM_tech_wheel"));
	UStaticMesh* G = Part(TEXT("SM_tech_gun"));
	bHasBody = B && W && G;
	if (!bHasBody) { return; }
	Body->SetStaticMesh(B);
	Gun->SetStaticMesh(G);
	for (int32 i = 0; i < 4; ++i)
	{
		// (Front left, front right, back left, back right. The one wheel was cut from the right side: the left ones are turned round.)
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(W);
		C->SetupAttachment(Root);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetRelativeLocation(FVector(i < 2 ? AxleFront : AxleBack, i % 2 == 0 ? -WheelY : WheelY, WheelZ));
		C->RegisterComponent();
		Wheels.Add(C);
	}
	if (UStaticMesh* Box = Part(TEXT("SM_crate_ammo")))
	{
		// (What he stands on, so that the handles are at his chest: a low box across the bed.)
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(Box);
		C->SetupAttachment(Root);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetRelativeLocation(FVector(Places[Gunner].At.X + 4.f, 0.f, BedFloor - 1.f));
		C->SetRelativeScale3D(FVector(0.62f, 1.42f, (BoxHeight + 1.f) / 55.f));
		C->RegisterComponent();
	}
	DustCloud = NewObject<UZSSealDust>(this);
	DustCloud->RegisterComponent();
	if (USoundBase* Loop = UZSVoices::Sound(TEXT("ZS_TruckEngine"), TEXT("/Game/ZS/Audio/Expedition")))
	{
		Sound = NewObject<UAudioComponent>(this);
		Sound->SetupAttachment(Root);
		Sound->SetSound(Loop);
		Sound->bAutoActivate = false;
		Sound->bAllowSpatialization = true;
		Sound->bOverrideAttenuation = true;
		FSoundAttenuationSettings& A = Sound->AttenuationOverrides;
		A.bAttenuate = true;
		A.bSpatialize = true;
		A.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		A.dBAttenuationAtMax = -46.f;
		A.AttenuationShapeExtents = FVector(500.f);
		A.FalloffDistance = 26000.f;
		A.bAttenuateWithLPF = true;
		A.LPFRadiusMin = 2500.f;
		A.LPFRadiusMax = 24000.f;
		A.LPFFrequencyAtMin = 16000.f;
		A.LPFFrequencyAtMax = 800.f;
		Sound->RegisterComponent();
		Sound->SetVolumeMultiplier(CVarTruckVolume.GetValueOnGameThread());
	}
}

bool AZSSealTruck::Drive(const TCHAR* Route, float CruiseSpeed)
{
	FString Text;
	TSharedPtr<FJsonObject> Json;
	const TArray<TSharedPtr<FJsonValue>>* Way = nullptr;
	if (!bHasBody || !FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("ZS/Seal/truck.json")))
		|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Json) || !Json.IsValid() || !Json->TryGetArrayField(FString(Route), Way) || Way->Num() < 3)
	{
		return false;
	}
	TArray<FVector2D> Points;
	for (const TSharedPtr<FJsonValue>& V : *Way)
	{
		const TArray<TSharedPtr<FJsonValue>>& P = V->AsArray();
		if (P.Num() < 2) { return false; }
		Points.Add(FVector2D(P[0]->AsNumber(), P[1]->AsNumber()));
	}
	return DriveAlong(Points, CruiseSpeed, false);
}

bool AZSSealTruck::DriveAlong(const TArray<FVector2D>& Way, float CruiseSpeed, bool bPaved)
{
	if (!bHasBody || Way.Num() < 3) { return false; }
	bOnStreet = bPaved;
	Path.Points.Reset();
	PathLength = 0.f;
	FVector Last = FVector::ZeroVector;
	for (const FVector2D& P : Way)
	{
		const FVector At(P, 0.0);
		PathLength += Path.Points.Num() ? FVector::Dist2D(Last, At) : 0.f;
		Path.AddPoint(PathLength, At);
		Last = At;
	}
	for (FInterpCurvePoint<FVector>& P : Path.Points) { P.InterpMode = CIM_CurveAuto; }
	Path.AutoSetTangents(0.f, false);
	Distance = 0.f;
	Cruise = Speed = CruiseSpeed;
	bRunning = true;
	Place(0.f, true);
	LastYaw = GetActorRotation().Yaw;
	if (Sound) { Sound->Play(); }
	UE_LOG(LogZS, Log, TEXT("Seal: the pickup sets off, %.0f m to go."), PathLength / 100.f);
	return true;
}

void AZSSealTruck::Seat(AZSRaidSoldier* Who, int32 Where)
{
	if (!Who || !Men.IsValidIndex(Where)) { return; }
	const FPlace& S = Places[Where];
	UCapsuleComponent* Capsule = Who->GetCapsuleComponent();
	Who->GetCharacterMovement()->StopMovementImmediately();
	Who->GetCharacterMovement()->bWantsToCrouch = false;
	Who->UnCrouch();
	Who->GetCharacterMovement()->DisableMovement();
	Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Who->AttachToComponent(Root, FAttachmentTransformRules::KeepWorldTransform);
	Who->AddTickPrerequisiteActor(this);
	Who->SetActorRelativeLocation(S.At + FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight()));
	Who->SetActorRelativeRotation(FRotator(0.f, S.Yaw, 0.f));
	if (Where == Gunner) { Who->SetMount(Gun, HandleLeft, HandleRight); }
	else if (Where <= TailRight) { Who->SetMenuPose(5, FMath::FRand()); }
	else
	{
		// (In the cab, behind the glass: seen when he gets out.)
		Who->SetActorHiddenInGame(true);
		if (Who->GetGun()) { Who->GetGun()->SetActorHiddenInGame(true); }
		Who->GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Who->SetRiding(true);
	Men[Where] = Who;
	bOff[Where] = false;
	Turn[Where] = -1.f;
}

void AZSSealTruck::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bHasBody || DeltaSeconds <= 0.f) { return; }
	if (bRunning)
	{
		constexpr float Brake = 430.f, Accel = 260.f;
		const float Want = bWrecked ? 0.f : FMath::Min(Cruise, FMath::Sqrt(FMath::Max(2.f * Brake * (PathLength - Distance), 0.f)));
		Speed = Want > Speed ? FMath::Min(Speed + Accel * DeltaSeconds, Want) : FMath::Max(Speed - Brake * 1.3f * DeltaSeconds, Want);
		Distance = FMath::Min(Distance + (bWrecked ? Speed : FMath::Max(Speed, 25.f)) * DeltaSeconds, PathLength);
		if (Distance >= PathLength - 1.f || (bWrecked && Speed < 5.f))
		{
			Speed = 0.f;
			bRunning = false;
		}
		Place(DeltaSeconds, false);
		// (Whoever stands in its way is hit by it: it drove through him as if he were not there.)
		if (APawn* Him = UGameplayStatics::GetPlayerPawn(this, 0); Him && Speed > 250.f && GetWorld()->GetTimeSeconds() - RanOverAt > 1.5)
		{
			const FVector At = GetActorTransform().InverseTransformPosition(Him->GetActorLocation());
			if (At.X > 60.f && At.X < 285.f && FMath::Abs(At.Y) < 125.f && At.Z < 260.f)
			{
				RanOverAt = GetWorld()->GetTimeSeconds();
				FPointDamageEvent Ev;
				Ev.Damage = Speed * 0.11f;
				Ev.ShotDirection = GetActorForwardVector();
				Ev.HitInfo.ImpactPoint = Ev.HitInfo.Location = Him->GetActorLocation();
				AZSRaidSoldier* Wheelman = Men.IsValidIndex(CabLeft) ? Men[CabLeft].Get() : nullptr;
				Him->TakeDamage(Ev.Damage, Ev, Wheelman ? Wheelman->GetController() : nullptr, this);
				if (ACharacter* C = Cast<ACharacter>(Him)) { C->LaunchCharacter(GetActorRightVector() * (At.Y < 0.f ? -520.f : 520.f) + FVector(0.0, 0.0, 120.0), true, true); }
				UE_LOG(LogZS, Log, TEXT("Seal: the pickup runs into him at %.0f cm a second."), Speed);
			}
		}
	}
	else
	{
		// (Once it stands, the men's paths go round it. They did not know of it: three ran up against its back and stayed there, 1 Jan.)
		if (StoppedFor <= 1.f && StoppedFor + DeltaSeconds > 1.f) { Body->SetCanEverAffectNavigation(true); }
		StoppedFor += DeltaSeconds;
	}
	TurnWheels(DeltaSeconds);
	Dust(DeltaSeconds);
	if (Sound)
	{
		if (bWrecked) { if (Sound->IsPlaying()) { Sound->FadeOut(0.5f, 0.f); } }
		else
		{
			const float K = FMath::Clamp(Speed / 1400.f, 0.f, 1.f);
			Sound->SetPitchMultiplier(FMath::Lerp(0.5f, 1.12f, K));
			Sound->SetVolumeMultiplier(CVarTruckVolume.GetValueOnGameThread() * FMath::Lerp(0.45f, 1.f, K));
		}
	}
	TickGun(DeltaSeconds);
	TickMen(DeltaSeconds);
}

void AZSSealTruck::Place(float Dt, bool bSnap)
{
	const FVector At = Path.Eval(Distance, FVector::ZeroVector);
	FVector Fwd = Path.EvalDerivative(FMath::Clamp(Distance, 1.f, FMath::Max(PathLength - 1.f, 1.f)), FVector::ForwardVector).GetSafeNormal2D();
	if (Fwd.IsNearlyZero()) { Fwd = GetActorForwardVector().GetSafeNormal2D(); }
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Fwd);
	const float Front = Ground(At + Fwd * AxleFront), Back = Ground(At + Fwd * AxleBack), L = Ground(At - Right * WheelY), R = Ground(At + Right * WheelY);
	const float T = GetWorld()->GetTimeSeconds(), Rough = FMath::Clamp(Speed / 1500.f, 0.f, 1.f);
	// (It rocks forward on its springs as it brakes.)
	const float Braking = bRunning && Speed < Cruise * 0.9f && PathLength - Distance < 2500.f ? FMath::Clamp(Speed / 400.f, 0.f, 1.f) : 0.f;
	const FRotator Want(FMath::RadiansToDegrees(FMath::Atan2(Front - Back, AxleFront - AxleBack)) + Rough * (0.8f * FMath::Sin(T * 7.3f) + 0.4f * FMath::Sin(T * 12.1f)) - 1.6f * Braking, Fwd.Rotation().Yaw,
		FMath::RadiansToDegrees(FMath::Atan2(L - R, WheelY * 2.f)) + Rough * 1.2f * FMath::Sin(T * 5.1f + 1.f));
	Lean = bSnap ? Want : FRotator(FMath::FInterpTo(Lean.Pitch, Want.Pitch, Dt, 7.f), Want.Yaw, FMath::FInterpTo(Lean.Roll, Want.Roll, Dt, 7.f));
	SetActorLocationAndRotation(FVector(At.X, At.Y, (Front + Back + L + R) * 0.25f + Rough * 2.2f * FMath::Sin(T * 9.7f)), Lean, false, nullptr, ETeleportType::TeleportPhysics);
}

void AZSSealTruck::TurnWheels(float Dt)
{
	WheelAngle = FMath::Fmod(WheelAngle + FMath::RadiansToDegrees(Speed * Dt / WheelR), 360.f);
	const float Yaw = GetActorRotation().Yaw, Rate = FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(LastYaw, Yaw)) / Dt;
	LastYaw = Yaw;
	const float Want = Speed > 60.f ? FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(Rate * (AxleFront - AxleBack) / Speed)), -28.f, 28.f) : Steer;
	Steer = FMath::FInterpTo(Steer, Want, Dt, 4.f);
	const FTransform Here = GetActorTransform();
	for (int32 i = 0; i < Wheels.Num(); ++i)
	{
		const FVector Rest(i < 2 ? AxleFront : AxleBack, i % 2 == 0 ? -WheelY : WheelY, WheelZ);
		const FVector P = Here.TransformPosition(Rest);
		Bounce[i] = FMath::FInterpTo(Bounce[i], FMath::Clamp(Ground(P) + WheelR - float(P.Z), -8.f, 8.f), Dt, 16.f);
		// (Forward roll carries the top of the wheel to +X: pitch down. On the left the wheel is turned round and rolls the other way in its own space.)
		const bool bLeft = i % 2 == 0;
		const FQuat Roll(FVector::RightVector, FMath::DegreesToRadians(WheelAngle));
		const FQuat Side(FVector::UpVector, bLeft ? PI : 0.f), Turned(FVector::UpVector, i < 2 ? FMath::DegreesToRadians(Steer) : 0.f);
		Wheels[i]->SetRelativeLocationAndRotation(Rest + FVector(0.f, 0.f, Bounce[i]), Turned * Roll * Side);
	}
}

void AZSSealTruck::Dust(float Dt)
{
	if (!DustCloud) { return; }
	if (bWrecked && Smoke > 0.f)
	{
		// Black smoke off the engine, thinning over a minute and a half.
		Smoke -= Dt;
		DustTimer -= Dt;
		if (DustTimer <= 0.f)
		{
			DustTimer = 0.22f;
			DustCloud->Puff(GetActorTransform().TransformPosition(FVector(150.f, FMath::FRandRange(-40.f, 40.f), 110.f)), FVector(FMath::FRandRange(-30.f, 90.f), FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(160.f, 260.f)), 90.f, 620.f, 5.f, 0.9f * FMath::Clamp(Smoke / 30.f, 0.f, 1.f));
		}
		return;
	}
	const float K = FMath::Clamp(Speed / 1300.f, 0.f, 1.f);
	if (K < 0.12f || bOnStreet) { return; }
	DustTimer -= Dt;
	while (DustTimer <= 0.f)
	{
		DustTimer += FMath::Lerp(0.2f, 0.05f, K);
		const int32 W = 2 + FMath::RandRange(0, 1);
		FVector P = GetActorTransform().TransformPosition(FVector(AxleBack - 45.f, W == 2 ? -WheelY : WheelY, 0.f));
		P.Z = Ground(P) + 25.f;
		DustCloud->Puff(P, -GetActorForwardVector() * Speed * 0.18f + FVector(FMath::FRandRange(-70.f, 70.f), FMath::FRandRange(-70.f, 70.f), FMath::FRandRange(40.f, 120.f)), FMath::FRandRange(70.f, 130.f), FMath::FRandRange(450.f, 850.f),
			FMath::FRandRange(2.4f, 4.5f), FMath::FRandRange(0.35f, 0.8f) * (0.4f + 0.6f * K));
	}
}

void AZSSealTruck::TickGun(float Dt)
{
	AZSRaidSoldier* Man = Men[Gunner];
	Kick = FMath::FInterpTo(Kick, 0.f, Dt, 18.f);
	const bool bManned = Man && !bOff[Gunner] && !bLeaving && Man->IsFit() && !bWrecked;
	if (Man && !bOff[Gunner] && !bLeaving && !Man->IsFit())
	{
		// Shot off the gun: it swings down, and stays there.
		Man->SetMount(nullptr, FVector::ZeroVector, FVector::ZeroVector);
		bOff[Gunner] = true;
		UE_LOG(LogZS, Log, TEXT("Seal: the man on the pickup's gun is down."));
	}
	AZSGameMode_Raid* Raid = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>();
	const FVector Pin = GetActorTransform().TransformPosition(GunPin);
	APawn* Mark = nullptr;
	float Near = FMath::Square(17000.f);
	if (bManned && Raid)
	{
		// Whoever of the team he can see, nearest first.
		auto Look = [&](APawn* P)
		{
			if (!P) { return; }
			const FVector To = P->GetActorLocation() - Pin;
			const FVector Local = GetActorTransform().InverseTransformVectorNoScale(To);
			if (To.SizeSquared() > Near || FMath::Abs(Local.Rotation().Yaw) > GunSwing + 3.f) { return; }
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSSealTruckGun), false, this);
			Q.AddIgnoredActor(P);
			Q.AddIgnoredActor(Man);
			if (GetWorld()->LineTraceSingleByChannel(Hit, Pin + FVector(0.f, 0.f, 45.f), P->GetActorLocation() + FVector(0.f, 0.f, 45.f), ECC_Visibility, Q) && !Cast<APawn>(Hit.GetActor())) { return; }
			Near = To.SizeSquared();
			Mark = P;
		};
		if (Enemy.IsValid()) { Look(Enemy.Get()); }
		for (AZSRaidSoldier* S : Raid->GetSoldiers()) { if (IsValid(S) && S->Team == EZSRaidTeam::Seal && S->IsFit()) { Look(S); } }
	}
	SeenFor = Mark ? SeenFor + Dt : 0.f;
	float WantYaw = bManned ? 6.f * FMath::Sin(GetWorld()->GetTimeSeconds() * 0.5f) : GunYaw, WantPitch = bManned ? -1.f : 14.f;
	if (Mark)
	{
		const FRotator To = GetActorTransform().InverseTransformVectorNoScale(Mark->GetActorLocation() - Pin).Rotation();
		WantYaw = FMath::Clamp(To.Yaw, -GunSwing, GunSwing);
		WantPitch = FMath::Clamp(To.Pitch, -12.f, 18.f);
	}
	GunYaw = FMath::FInterpConstantTo(GunYaw, WantYaw, Dt, 55.f);
	GunPitch = FMath::FInterpConstantTo(GunPitch, WantPitch, Dt, 30.f);
	const FQuat GunQ = FRotator(GunPitch, GunYaw, 0.f).Quaternion();
	Gun->SetRelativeLocationAndRotation(GunPin - GunQ.GetForwardVector() * Kick, GunQ);
	if (!bManned) { return; }
	// He goes round the post with it, always behind the handles.
	const FVector Feet = FVector(GunPin.X, GunPin.Y, Places[Gunner].At.Z) + FRotator(0.f, GunYaw, 0.f).RotateVector(FVector(Places[Gunner].At.X - GunPin.X, 0.f, 0.f));
	Man->SetActorRelativeLocation(Feet + FVector(0.f, 0.f, Man->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	Man->SetActorRelativeRotation(FRotator(0.f, GunYaw, 0.f));

	GunTimer -= Dt;
	if (!Mark || SeenFor < 0.8f || GunTimer > 0.f || FMath::Abs(FMath::FindDeltaAngleDegrees(GunYaw, WantYaw)) > 5.f) { return; }
	if (Burst <= 0) { Burst = FMath::RandRange(7, 13); }
	--Burst;
	// (Ten rounds a second and a long breath: a heavy gun on a loose mount.)
	GunTimer = Burst > 0 ? 0.1f : FMath::FRandRange(2.2f, 3.8f);
	Kick = 3.5f;
	const FVector Muzzle = Gun->GetComponentTransform().TransformPosition(GunMuzzle);
	const bool bFinds = FMath::FRand() < CVarTruckGunHit.GetValueOnGameThread() * (Speed > 100.f ? 0.4f : 1.f);
	const float Off = FMath::Sqrt(Near) * FMath::Tan(FMath::DegreesToRadians(FMath::FRandRange(0.3f, 1.7f)));
	const FVector Aim = Mark->GetActorLocation() + FVector(0.f, 0.f, 20.f) + (bFinds ? FVector::ZeroVector : FVector(FMath::VRand() * FMath::Max(Off, 70.f)));
	const FVector Dir = (Aim - Muzzle).GetSafeNormal();
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSSealTruckShot), false, this);
	Q.AddIgnoredActor(Man);
	const FVector End = Muzzle + Dir * 24000.f;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Muzzle, End, ECC_Visibility, Q);
	if (UZSTracerSubsystem* T = GetWorld()->GetSubsystem<UZSTracerSubsystem>(); T && Burst % 3 == 0) { T->Fire(Muzzle, bHit ? Hit.ImpactPoint : End, false, 32000.f, 190.f); }
	ZSRaidGunFX::Muzzle(this, EZSWeaponClass::LMG, Muzzle, Dir, Gun, 1.5f);
	ZSRaidGunFX::PlayRecordedShot(this, EZSWeaponClass::LMG, TEXT("SF_PKM"), Muzzle, false, false, 1.f);
	if (bFinds && (!bHit || Hit.GetActor() == Mark || Cast<APawn>(Hit.GetActor())))
	{
		UGameplayStatics::ApplyPointDamage(Mark, Man->ShotDamage, Dir, Hit, Man->GetController(), Man, UDamageType::StaticClass());
	}
	else if (bHit) { ZSRaidGunFX::Impact(this, Hit, Dir, 1.6f); }
}

bool AZSSealTruck::ClimbDown(AZSRaidSoldier* Who, int32 Where, float T)
{
	if (T < 0.f) { return false; }
	const FPlace& S = Places[Where];
	const FTransform Here = GetActorTransform();
	const float Half = Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), Yaw = GetActorRotation().Yaw + S.Yaw;
	const FVector Out = FRotator(0.f, S.Yaw, 0.f).Vector();
	if (Where >= CabLeft)
	{
		// Out of the door, sideways, a step down to the ground.
		const float K = FMath::SmoothStep(0.f, 0.7f, T);
		if (Who->IsHidden() && T > 0.08f)
		{
			Who->SetActorHiddenInGame(false);
			if (Who->GetGun()) { Who->GetGun()->SetActorHiddenInGame(false); }
			Who->GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		}
		FVector Feet = Here.TransformPosition(S.At + Out * 110.f * K);
		Feet.Z = FMath::Lerp(Feet.Z, double(Ground(Feet)), double(K));
		Who->SetActorLocationAndRotation(Feet + FVector(0.f, 0.f, Half), FRotator(0.f, Yaw, 0.f));
		if (T < 0.7f) { return false; }
		AZSSealHelo::Unseat(Who, Feet, Yaw);
		return true;
	}
	// The tail: the same filmed push off the edge as out of the helicopter's door, from half the height.
	constexpr float FilmFrom = 1.1f, Push = 0.3f, Air = 0.42f, Length = 1.35f;
	if (Who->GetMenuPose() != 6) { Who->SetMenuPose(6, FilmFrom); }
	const FVector From = Here.TransformPosition(S.At);
	FVector To = Here.TransformPosition(FVector(S.At.X, S.At.Y, 0.f) + Out * 45.f);
	To.Z = Ground(To);
	const float K = FMath::Clamp((T - Push) / Air, 0.f, 1.f);
	FVector Feet = FMath::Lerp(From, To, K);
	Feet.Z = FMath::Lerp(From.Z, To.Z, K * K);
	Who->SetActorLocationAndRotation(Feet + FVector(0.f, 0.f, Half), FRotator(0.f, Yaw, 0.f));
	if (T < Length) { return false; }
	const FVector Hips = Who->GetMesh()->GetBoneLocation(TEXT("pelvis"));
	To.X = Hips.X;
	To.Y = Hips.Y;
	To.Z = Ground(To);
	AZSSealHelo::Unseat(Who, To, Yaw);
	return true;
}

bool AZSSealTruck::GunnerDown()
{
	AZSRaidSoldier* S = Men.IsValidIndex(Gunner) ? Men[Gunner] : nullptr;
	if (!S || bOff[Gunner] || !S->IsFit() || bRunning || bWrecked) { return false; }
	S->SetMount(nullptr, FVector::ZeroVector, FVector::ZeroVector);
	bLeaving = true;
	LeaveFor = 0.f;
	return true;
}

void AZSSealTruck::TickMen(float Dt)
{
	if (GunnerWaits > 0.f && !bLeaving && !bRunning && Men.IsValidIndex(Gunner) && Men[Gunner] && !bOff[Gunner])
	{
		IdleFor = Men[Gunner]->SeesTarget() ? 0.f : IdleFor + Dt;
		if (IdleFor > GunnerWaits && GunnerDown()) { UE_LOG(LogZS, Log, TEXT("Seal: the gunner leaves his gun and gets down.")); }
	}
	if (bLeaving)
	{
		AZSRaidSoldier* S = Men[Gunner];
		LeaveFor += Dt;
		if (!S || !S->IsFit()) { bLeaving = false; bOff[Gunner] = true; }
		else if (ClimbDown(S, TailLeft, LeaveFor)) { bLeaving = false; bOff[Gunner] = true; if (OnDown) { OnDown(S, TailRight); } }
	}
	static const float After[SeatNum] = { 0.f, 0.15f, 0.75f, 0.5f, 0.2f };
	for (int32 i = TailLeft; i < SeatNum; ++i)
	{
		AZSRaidSoldier* S = Men[i];
		if (!S || bOff[i]) { continue; }
		if (!S->IsFit())
		{
			bOff[i] = true;   // (shot where he sat: he falls from there)
			S->SetActorHiddenInGame(false);
			continue;
		}
		if (bRunning) { continue; }
		Turn[i] = StoppedFor - After[i];
		if (ClimbDown(S, i, Turn[i]))
		{
			bOff[i] = true;
			if (OnDown) { OnDown(S, i); }
		}
	}
}

float AZSSealTruck::TakeDamage(float Damage, const FDamageEvent& Event, AController* By, AActor* Causer)
{
	if (bWrecked || !bHasBody) { return 0.f; }
	const AZSRaidSoldier* Theirs = By ? Cast<AZSRaidSoldier>(By->GetPawn()) : nullptr;
	if (Theirs && Theirs->Team == EZSRaidTeam::Hostile) { return 0.f; }
	Health -= Damage;
	if (Health <= 0.f) { Wreck(By); }
	return Damage;
}

void AZSSealTruck::Wreck(AController* By)
{
	bWrecked = true;
	Smoke = 95.f;
	const FVector Hood = GetActorTransform().TransformPosition(FVector(150.f, 0.f, 95.f));
	ZSBlast::Explode(this, Hood, ZSBlast::EKind::Shell);
	if (AZSBlastFire* Fire = GetWorld()->SpawnActor<AZSBlastFire>(AZSBlastFire::StaticClass(), FTransform(Hood)))
	{
		Fire->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
		Fire->Light(1.7f, 85.f);
	}
	// Burnt black where it stands.
	TArray<UStaticMeshComponent*> Parts = { Body, Gun };
	for (UStaticMeshComponent* W : Wheels) { Parts.Add(W); }
	for (UStaticMeshComponent* C : Parts)
	{
		if (UMaterialInstanceDynamic* M = C->CreateDynamicMaterialInstance(0))
		{
			M->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.09f, 0.08f, 0.075f));
			M->SetScalarParameterValue(TEXT("Saturation"), 0.25f);
		}
	}
	// Whoever is still on it: the gunner does not get off; the others are thrown clear of nothing, they are simply out and hurt.
	for (int32 i = 0; i < SeatNum; ++i)
	{
		AZSRaidSoldier* S = Men[i];
		if (!S || bOff[i] || !S->IsFit()) { continue; }
		FPointDamageEvent Ev;
		Ev.Damage = i == Gunner ? 900.f : 70.f;
		Ev.ShotDirection = -GetActorForwardVector();
		Ev.HitInfo.ImpactPoint = Ev.HitInfo.Location = S->GetChestLocation();
		if (i >= CabLeft)
		{
			S->SetActorHiddenInGame(false);
			if (S->GetGun()) { S->GetGun()->SetActorHiddenInGame(false); }
			S->GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		}
		if (i == Gunner) { S->SetMount(nullptr, FVector::ZeroVector, FVector::ZeroVector); bOff[i] = true; }
		S->TakeDamage(Ev.Damage, Ev, By, this);      // (the men on it fell to whoever set it on fire: they counted for nobody)
	}
	UE_LOG(LogZS, Log, TEXT("Seal: the pickup burns, %.0f m short of its stop."), GetDistanceLeft() / 100.f);
}
