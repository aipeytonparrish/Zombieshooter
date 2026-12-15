// Copyright Zombieshooter project.

#include "World/ZSCityLife.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Zombieshooter.h"

AZSCityLife::AZSCityLife()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;   // after the camera has moved this frame
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	auto MakeISM = [this](const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		C->SetupAttachment(RootComponent);
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		C->SetCastShadow(false);
		C->SetGenerateOverlapEvents(false);
		return C;
	};
	BirdMesh = MakeISM(TEXT("Birds"));
	ScrapMesh = MakeISM(TEXT("Litter"));
}

void AZSCityLife::Setup(bool bNight)
{
	bNightMode = bNight;
}

void AZSCityLife::BeginPlay()
{
	Super::BeginPlay();
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Paint.M_ZS_Paint"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Cube)
	{
		return;
	}
	auto Tint = [this, Paint](UInstancedStaticMeshComponent* C, const FLinearColor& Color, float Rough)
	{
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		if (Paint)
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Paint, this);
			M->SetVectorParameterValue(TEXT("Color"), Color);
			M->SetScalarParameterValue(TEXT("Roughness"), Rough);
			C->SetMaterial(0, M);
		}
	};
	Tint(BirdMesh, FLinearColor(0.012f, 0.012f, 0.014f), 0.7f);
	Tint(ScrapMesh, FLinearColor(0.42f, 0.39f, 0.33f), 0.9f);

	// ---- the far-off happenings (volume per kind: the siren and alarm are steady tones, the rest bursts)
	FarAttenuation = NewObject<USoundAttenuation>(this);
	FSoundAttenuationSettings& A = FarAttenuation->Attenuation;
	A.bAttenuate = true;
	A.bSpatialize = true;
	A.AttenuationShape = EAttenuationShape::Sphere;
	A.AttenuationShapeExtents = FVector(3000.f, 0.f, 0.f);
	A.FalloffDistance = 22000.f;
	A.DistanceAlgorithm = EAttenuationDistanceModel::Linear;
	A.bAttenuateWithLPF = true;
	A.LPFRadiusMin = 3000.f;
	A.LPFRadiusMax = 20000.f;
	A.LPFFrequencyAtMin = 20000.f;
	A.LPFFrequencyAtMax = 2600.f;
	auto Add = [this](const TCHAR* Name, float Volume, float Weight, float MinDist, float MaxDist, bool bDay)
	{
		const FString Path = FString::Printf(TEXT("%s.%s"), Name, *FPaths::GetBaseFilename(Name));
		USoundBase* S = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!S) { return; }
		KeepSounds.Add(S);
		// The kind: the name without its variant number (dist_siren_1 and _2 are one kind).
		FString K = FPaths::GetBaseFilename(Name);
		while (K.Len() > 1 && (FChar::IsDigit(K[K.Len() - 1]) || K[K.Len() - 1] == TEXT('_'))) { K.LeftChopInline(1); }
		FEvent E; E.Sound = S; E.Kind = FName(*K); E.Volume = Volume; E.Weight = Weight; E.MinDist = MinDist; E.MaxDist = MaxDist; E.bDay = bDay;
		Events.Add(E);
	};
	Add(TEXT("/Game/ZS/Audio/Distant/dist_siren_1"), 0.32f, 0.6f, 9000.f, 16000.f, false);
	Add(TEXT("/Game/ZS/Audio/Distant/dist_siren_2"), 0.32f, 0.6f, 9000.f, 16000.f, false);
	Add(TEXT("/Game/ZS/Audio/Distant/dist_caralarm_1"), 0.26f, 0.8f, 6000.f, 13000.f, false);
	Add(TEXT("/Game/ZS/Audio/Distant/dist_caralarm_2"), 0.26f, 0.8f, 6000.f, 13000.f, false);
	Add(TEXT("/Game/ZS/Audio/Distant/dist_gunfire_1"), 1.f, 1.f, 8000.f, 16000.f, false);
	Add(TEXT("/Game/ZS/Audio/Distant/dist_gunfire_2"), 1.f, 1.f, 8000.f, 16000.f, false);
	Add(TEXT("/Game/ZS/Audio/Distant/dist_gunfire_3"), 1.f, 1.f, 8000.f, 16000.f, false);
	Add(TEXT("/Game/ZS/Audio/Distant/dist_collapse_1"), 1.f, 0.6f, 7000.f, 15000.f, false);
	Add(TEXT("/Game/ZS/Audio/Distant/dist_collapse_2"), 1.f, 0.6f, 7000.f, 15000.f, false);
	Add(TEXT("/Game/ZS/Audio/Distant/dist_glass"), 0.8f, 1.f, 5000.f, 11000.f, false);
	Add(TEXT("/Game/ZS/Audio/Distant/dist_boom"), 1.f, 0.5f, 10000.f, 18000.f, false);
	Add(TEXT("/Game/ZS/Audio/Distant/dist_crows_1"), 0.7f, 1.2f, 3000.f, 7000.f, true);
	Add(TEXT("/Game/ZS/Audio/Distant/dist_crows_2"), 0.7f, 1.2f, 3000.f, 7000.f, true);
	// One of them, somewhere out there.
	// Beyond where the field's own zombies stand (so it's never mistaken for one about to charge), and quieter.
	Add(TEXT("/Game/ZS/Audio/ZombieVoices/ZV_Scream_1"), 0.45f, 0.6f, 9000.f, 16000.f, false);
	Add(TEXT("/Game/ZS/Audio/ZombieVoices/ZV_Scream_2"), 0.45f, 0.6f, 9000.f, 16000.f, false);
	Add(TEXT("/Game/ZS/Audio/ZombieVoices/ZV_Scream_3"), 0.45f, 0.6f, 9000.f, 16000.f, false);
	NextEventAt = GetWorld()->GetTimeSeconds() + FMath::FRandRange(9.f, 16.f);

	WindDir = FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector();
	GustPhase = FMath::FRandRange(0.f, 100.f);
	bReady = true;
	UE_LOG(LogZS, Log, TEXT("City life: %d far-off sounds, %s"), Events.Num(), bNightMode ? TEXT("night (crows roosting)") : TEXT("day"));
}

void AZSCityLife::PlayEvent()
{
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Cam || Events.Num() == 0)
	{
		return;
	}
	const FName LastKind = Events.IsValidIndex(LastEvent) ? Events[LastEvent].Kind : NAME_None;
	auto Allowed = [this, LastKind](const FEvent& E) { return !(E.bDay && bNightMode) && E.Kind != LastKind; };   // never the same kind twice running
	float Total = 0.f;
	for (const FEvent& E : Events)
	{
		if (Allowed(E)) { Total += E.Weight; }
	}
	float Pick = FMath::FRandRange(0.f, Total);
	int32 Chosen = INDEX_NONE;
	for (int32 i = 0; i < Events.Num(); ++i)
	{
		if (!Allowed(Events[i])) { continue; }
		Pick -= Events[i].Weight;
		if (Pick <= 0.f) { Chosen = i; break; }
	}
	if (Chosen == INDEX_NONE)
	{
		return;
	}
	LastEvent = Chosen;
	const FEvent& E = Events[Chosen];
	const FVector Dir = FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector();
	const FVector At = Cam->GetCameraLocation() + Dir * FMath::FRandRange(E.MinDist, E.MaxDist) + FVector(0.f, 0.f, FMath::FRandRange(600.f, 2500.f));
	UGameplayStatics::PlaySoundAtLocation(this, E.Sound, At, E.Volume, FMath::FRandRange(0.93f, 1.05f), 0.f, FarAttenuation);
}

bool AZSCityLife::PlaceFlock(FFlock& Flock, const FVector& Around, bool bBehind)
{
	UWorld* World = GetWorld();
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const FVector View = Cam ? Cam->GetCameraRotation().Vector().GetSafeNormal2D() : FVector::ForwardVector;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSCityLife), false);
	for (int32 Try = 0; Try < 12; ++Try)
	{
		FVector Dir = FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector();
		if (bBehind && FVector::DotProduct(Dir, View) > -0.2f) { continue; }   // re-homed where the player isn't looking
		if (!bBehind && FVector::DotProduct(Dir, View) < -0.3f && Try < 8) { continue; }   // at first mostly in view
		const FVector C2 = Around + Dir * FMath::FRandRange(5000.f, 12000.f);
		const float R = FMath::FRandRange(900.f, 2200.f);
		// Above whatever stands under the circle (the ruins' tops), so they don't fly through a tower.
		float Top = -1e9f;
		for (int32 k = 0; k < 6; ++k)
		{
			const FVector P = C2 + FRotator(0.f, k * 60.f, 0.f).Vector() * R;
			FHitResult H;
			if (World->LineTraceSingleByChannel(H, FVector(P.X, P.Y, Around.Z + 30000.f), FVector(P.X, P.Y, Around.Z - 20000.f), ECC_Visibility, Params))
			{
				Top = FMath::Max(Top, H.ImpactPoint.Z);
			}
		}
		if (Top < -1e8f || Top > Around.Z + 5000.f)
		{
			continue;   // over nothing, or over a tower too tall to see them above
		}
		Flock.Center = FVector(C2.X, C2.Y, Top + FMath::FRandRange(700.f, 1500.f));
		const int32 N = FMath::RandRange(5, 9);
		Flock.Birds.SetNum(N);
		for (FBird& B : Flock.Birds)
		{
			B.Center = Flock.Center + FVector(FMath::FRandRange(-300.f, 300.f), FMath::FRandRange(-300.f, 300.f), FMath::FRandRange(-250.f, 250.f));
			B.Radius = R * FMath::FRandRange(0.75f, 1.25f);
			B.Angle = FMath::FRandRange(0.f, UE_TWO_PI);
			B.Speed = (B.Radius > 0.f ? FMath::FRandRange(700.f, 1000.f) / B.Radius : 0.5f);   // ~8 m/s along the circle
			B.Bob = FMath::FRandRange(0.f, UE_TWO_PI);
			B.Flap = FMath::FRandRange(0.f, UE_TWO_PI);
			B.FlapRate = FMath::FRandRange(8.f, 11.f);
			B.Glide = FMath::FRandRange(0.f, 3.f);
		}
		return true;
	}
	return false;
}

void AZSCityLife::TickBirds(float DeltaSeconds, const FVector& Viewer, const FVector& ViewDir)
{
	if (bNightMode)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (Flocks.Num() == 0)
	{
		Flocks.SetNum(4);
		for (FFlock& F : Flocks)
		{
			if (!PlaceFlock(F, Viewer, false)) { F.RetryAt = Now + FMath::FRandRange(1.5f, 3.f); }
		}
	}
	TArray<FTransform> Xf;
	Xf.Reserve(64 * 3);
	for (FFlock& F : Flocks)
	{
		// Re-homed when far off (a failed try waits a moment: no traces every frame).
		if ((F.Birds.Num() == 0 || FVector::Dist2D(F.Center, Viewer) > 18000.f) && Now >= F.RetryAt
			&& !PlaceFlock(F, Viewer, true))
		{
			F.RetryAt = Now + FMath::FRandRange(1.5f, 3.f);
		}
		for (FBird& B : F.Birds)
		{
			B.Angle += B.Speed * DeltaSeconds;
			B.Bob += DeltaSeconds * 0.7f;
			// Bursts of flapping between glides.
			B.Glide -= DeltaSeconds;
			if (B.Glide < -1.6f) { B.Glide = FMath::FRandRange(1.f, 3.5f); }
			const bool bFlapping = B.Glide < 0.f;
			B.Flap += DeltaSeconds * B.FlapRate * (bFlapping ? 1.f : 0.f);
			const float Wing = bFlapping ? FMath::DegreesToRadians(28.f) * FMath::Sin(B.Flap) : FMath::DegreesToRadians(6.f);
			const FVector Pos = B.Center + FVector(FMath::Cos(B.Angle), FMath::Sin(B.Angle), 0.f) * B.Radius + FVector(0.f, 0.f, 140.f * FMath::Sin(B.Bob));
			const float Heading = FMath::RadiansToDegrees(B.Angle) + 90.f;
			const FQuat Body = FRotator(0.f, Heading, 18.f).Quaternion();   // banked into the turn (the centre is on its right)
			// Crow-sized (about 0.9 m across the wings): big enough to read as birds at 40-100 m.
			Xf.Add(FTransform(Body, Pos, FVector(0.34f, 0.10f, 0.085f)));
			for (const float Side : { 1.f, -1.f })
			{
				const FVector Tip(0.f, Side * FMath::Cos(Wing), FMath::Sin(Wing));
				const FQuat WingRot = Body * FRotationMatrix::MakeFromXY(FVector::ForwardVector, Tip * Side).ToQuat();
				const FVector Hinge = Body.RotateVector(FVector(0.f, Side * 4.f, 0.f));
				Xf.Add(FTransform(WingRot, Pos + Hinge + Body.RotateVector(Tip * 21.f), FVector(0.18f, 0.42f, 0.015f)));
			}
		}
	}
	if (BirdMesh->GetInstanceCount() != Xf.Num())
	{
		BirdMesh->ClearInstances();
		BirdMesh->AddInstances(Xf, false, true);
	}
	else
	{
		BirdMesh->BatchUpdateInstancesTransforms(0, Xf, true, true, true);
	}
}

bool AZSCityLife::PlaceScrap(FScrap& S, const FVector& Around, float MinR, float MaxR, bool bUpwind)
{
	UWorld* World = GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSCityLife), false);
	for (int32 Try = 0; Try < 6; ++Try)
	{
		float Yaw = FMath::FRandRange(0.f, 360.f);
		if (bUpwind) { Yaw = (-WindDir).Rotation().Yaw + FMath::FRandRange(-70.f, 70.f); }
		const FVector P = Around + FRotator(0.f, Yaw, 0.f).Vector() * FMath::FRandRange(MinR, MaxR);
		FHitResult H;
		// Street level near the player (not a roof): the ground within a few metres of their own height.
		if (!World->LineTraceSingleByChannel(H, FVector(P.X, P.Y, Around.Z + 250.f), FVector(P.X, P.Y, Around.Z - 600.f), ECC_Visibility, Params)
			|| H.ImpactNormal.Z < 0.8f || H.bStartPenetrating)
		{
			continue;
		}
		S.Scale = FMath::FRandRange(0.7f, 1.3f);
		S.Pos = H.ImpactPoint + FVector(0.f, 0.f, 0.5f);
		S.Ground = H.ImpactPoint.Z;
		S.Rot = FRotator(FMath::FRandRange(-4.f, 4.f), FMath::FRandRange(0.f, 360.f), FMath::FRandRange(-4.f, 4.f));
		S.Vel = FVector::ZeroVector;
		S.bAir = false;
		S.bParked = false;
		return true;
	}
	return false;
}

void AZSCityLife::TickLitter(float DeltaSeconds, const FVector& Viewer)
{
	UWorld* World = GetWorld();
	const FVector Feet = Viewer - FVector(0.f, 0.f, 160.f);
	const float Now = World->GetTimeSeconds();
	if (Scraps.Num() == 0)
	{
		Scraps.SetNum(34);
		for (FScrap& S : Scraps)
		{
			if (!PlaceScrap(S, Feet, 300.f, 2200.f, false)) { S.RetryAt = Now + FMath::FRandRange(1.f, 2.f); }
		}
	}
	// The wind's gusts: two slow waves, strong now and then.
	GustPhase += DeltaSeconds;
	const float Gust = FMath::Max(0.f, 0.62f * FMath::Sin(GustPhase * 0.31f) + 0.45f * FMath::Sin(GustPhase * 0.83f + 1.3f));
	WindDir = FRotator(0.f, WindDir.Rotation().Yaw + DeltaSeconds * 1.5f * FMath::Sin(GustPhase * 0.05f), 0.f).Vector();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSCityLife), false);
	TArray<FTransform> Xf;
	Xf.Reserve(Scraps.Num());
	for (FScrap& S : Scraps)
	{
		if ((S.bParked || FVector::Dist2D(S.Pos, Feet) > 2800.f || FMath::Abs(S.Pos.Z - Feet.Z) > 1500.f) && Now >= S.RetryAt
			&& !PlaceScrap(S, Feet, 1200.f, 2400.f, true))
		{
			// Nowhere to put it (a roof): parked, unseen, at the player's feet; tried again in a second or two.
			S.bParked = true;
			S.RetryAt = Now + FMath::FRandRange(1.f, 2.f);
		}
		if (S.bParked)
		{
			S.Pos = Feet;
			Xf.Add(FTransform(FQuat::Identity, Feet, FVector(0.001f)));
			continue;
		}
		if (!S.bAir)
		{
			// A gust picks it up.
			if (Gust > 0.5f && FMath::FRand() < DeltaSeconds * (Gust - 0.4f) * 1.6f)
			{
				S.bAir = true;
				S.Vel = WindDir * FMath::FRandRange(250.f, 520.f) * Gust + FVector(0.f, 0.f, FMath::FRandRange(120.f, 300.f));
				S.Spin = FRotator(FMath::FRandRange(-500.f, 500.f), FMath::FRandRange(-200.f, 200.f), FMath::FRandRange(-600.f, 600.f));
			}
		}
		else
		{
			// Flutters: drags towards the wind's speed, falls slowly, tumbles.
			const FVector Target = WindDir * 420.f * Gust;
			S.Vel.X = FMath::FInterpTo(S.Vel.X, Target.X, DeltaSeconds, 1.5f);
			S.Vel.Y = FMath::FInterpTo(S.Vel.Y, Target.Y, DeltaSeconds, 1.5f);
			S.Vel.Z = FMath::Max(S.Vel.Z - 420.f * DeltaSeconds, -150.f);
			const FVector Next = S.Pos + S.Vel * DeltaSeconds;
			FHitResult H;
			if (World->LineTraceSingleByChannel(H, S.Pos + FVector(0.f, 0.f, 20.f), Next - FVector(0.f, 0.f, 3.f), ECC_Visibility, Params))
			{
				if (H.ImpactNormal.Z > 0.6f)
				{
					// Down again, flat.
					S.Pos = H.ImpactPoint + FVector(0.f, 0.f, 0.5f);
					S.Ground = H.ImpactPoint.Z;
					S.Rot = FRotator(FMath::FRandRange(-5.f, 5.f), S.Rot.Yaw, FMath::FRandRange(-5.f, 5.f));
					S.bAir = false;
				}
				else
				{
					S.Vel = FVector::VectorPlaneProject(S.Vel, H.ImpactNormal) * 0.3f;   // against a wall: slides and drops
					S.Pos = H.ImpactPoint + H.ImpactNormal * 2.f;
				}
			}
			else
			{
				S.Pos = Next;
				S.Rot += S.Spin * DeltaSeconds;
			}
		}
		Xf.Add(FTransform(S.Rot, S.Pos, FVector(0.24f, 0.18f, 0.004f) * S.Scale));
	}
	if (ScrapMesh->GetInstanceCount() != Xf.Num())
	{
		ScrapMesh->ClearInstances();
		ScrapMesh->AddInstances(Xf, false, true);
	}
	else
	{
		ScrapMesh->BatchUpdateInstancesTransforms(0, Xf, true, true, true);
	}
}

bool AZSCityLife::GetNearestCrow(const FVector& From, FVector& Out) const
{
	float Best = 1e12f;
	for (const FFlock& F : Flocks)
	{
		for (const FBird& B : F.Birds)
		{
			const FVector P = B.Center + FVector(FMath::Cos(B.Angle), FMath::Sin(B.Angle), 0.f) * B.Radius;
			if (FVector::DistSquared(P, From) < Best) { Best = FVector::DistSquared(P, From); Out = P; }
		}
	}
	return Best < 1e12f;
}

void AZSCityLife::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!bReady || !Cam)
	{
		return;
	}
	const FVector Viewer = Cam->GetCameraLocation();
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextEventAt)
	{
		PlayEvent();
		NextEventAt = Now + FMath::FRandRange(14.f, 32.f);
	}
	TickBirds(DeltaSeconds, Viewer, Cam->GetCameraRotation().Vector());
	TickLitter(DeltaSeconds, Viewer);
	if (Now >= NextReportAt)
	{
		NextReportAt = Now + 15.f;
		float NearBird = 1e9f, NearScrap = 1e9f;
		int32 NumBirds = 0, Air = 0, Placed = 0;
		for (const FFlock& F : Flocks) { NumBirds += F.Birds.Num(); NearBird = FMath::Min(NearBird, FVector::Dist(F.Center, Viewer)); }
		for (const FScrap& S : Scraps) { if (!S.bParked) { ++Placed; Air += S.bAir; NearScrap = FMath::Min(NearScrap, FVector::Dist(S.Pos, Viewer)); } }
		UE_LOG(LogZS, Log, TEXT("City life: %d crows in %d flocks (nearest flock %.0f m), %d of %d scraps placed (%d in the air, nearest %.1f m)"),
			NumBirds, Flocks.Num(), NearBird / 100.f, Placed, Scraps.Num(), Air, NearScrap / 100.f);
	}
}
