#include "Seal/ZSSealHelo.h"
#include "Raid/ZSVoices.h"
#include "Seal/ZSSealDust.h"
#include "Seal/ZSSealMap.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidGunFX.h"
#include "Core/ZSCharacterCatalog.h"
#include "Combat/ZSTracerSubsystem.h"
#include "Animation/AnimSequence.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sound/SoundAttenuation.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<float> CVarHeloDust(TEXT("zs.Seal.HeloDust"), 2.2f, TEXT("SEAL raid: how much dust the helicopter's wash throws up near the ground (0 = none)."));
static TAutoConsoleVariable<float> CVarHeloVolume(TEXT("zs.Seal.HeloVolume"), 0.85f, TEXT("SEAL raid: the helicopter's loudness."));
static TAutoConsoleVariable<float> CVarHeloEye(TEXT("zs.Seal.HeloEye"), -4.f, TEXT("SEAL raid: how far out of the door his eye is on the ride (cm from the seat)."));
static TAutoConsoleVariable<FString> CVarSeatEye(TEXT("zs.Seal.SeatEye"), TEXT("14:0:3"), TEXT("SEAL raid: your eyes in the helicopter's door, cm forward:right:up of where the head was (his own collar stood in the picture)."));
static TAutoConsoleVariable<FString> CVarHeloSeat(TEXT("zs.Seal.HeloSeat"), TEXT("0:0:0"), TEXT("SEAL raid, tests: moves every seated man in the helicopter, X:Y:Z cm in its own space."));

namespace
{
	const FVector HubAt(0.f, 0.f, 460.f);
	const FVector TailAt(-1028.f, 32.f, 416.f);
	const float CabinFloor = 102.f;
	const float ShaftSpeed = 258.f * 6.f;   // (degrees a second)

	struct FSeatPlace { FVector At; float Yaw; float Lift; };
	// (Feet of the sitting pose: its seat is 45 cm over them. On the door's edge that puts the feet out in the air.)
	const FSeatPlace Seats[AZSSealHelo::SeatNum] = {
		{ FVector(62.f, 108.f, CabinFloor - 42.f), 90.f, 0.f },
		{ FVector(-38.f, 108.f, CabinFloor - 42.f), 90.f, 0.f },
		{ FVector(10.f, -108.f, CabinFloor - 42.f), -90.f, 0.f },
		{ FVector(-92.f, -42.f, CabinFloor), 0.f, 0.f },
	};

	UStaticMesh* Piece(const TCHAR* Folder, const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/ZS_Imported/Seal/%s/%s.%s"), Folder, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

const TMap<FString, TArray<AZSSealHelo::FKey>>& AZSSealHelo::Flights()
{
	static TMap<FString, TArray<FKey>> All;
	if (All.Num() > 0)
	{
		return All;
	}
	FString Text;
	TSharedPtr<FJsonObject> Json;
	if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("ZS/Seal/flights.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Json) || !Json.IsValid())
	{
		UE_LOG(LogZS, Error, TEXT("Seal helicopter: Content/ZS/Seal/flights.json is missing or broken (Tools/Seal/flight.py)."));
		return All;
	}
	for (const auto& Pair : Json->Values)
	{
		TArray<FKey>& Out = All.Add(FString(*Pair.Key));
		for (const TSharedPtr<FJsonValue>& V : Pair.Value->AsArray())
		{
			const TArray<TSharedPtr<FJsonValue>>& N = V->AsArray();
			if (N.Num() < 5) { continue; }
			FKey K;
			K.T = float(N[0]->AsNumber());
			K.P = FVector(N[1]->AsNumber(), N[2]->AsNumber(), N[3]->AsNumber());
			K.Yaw = float(N[4]->AsNumber());
			K.bYaw = K.Yaw > -900.f;
			Out.Add(K);
		}
	}
	return All;
}

AZSSealHelo::AZSSealHelo()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	auto Make = [this](const TCHAR* Name, const TCHAR* Mesh, const FVector& At)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Root);
		C->SetRelativeLocation(At);
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		C->SetStaticMesh(Piece(TEXT("Helo"), Mesh));
		return C;
	};
	Body = Make(TEXT("Body"), TEXT("SM_helo_body"), FVector::ZeroVector);
	Rotor = Make(TEXT("Rotor"), TEXT("SM_helo_rotor"), HubAt);
	TailRotor = Make(TEXT("TailRotor"), TEXT("SM_helo_tailrotor"), TailAt);
	Disc = Make(TEXT("Disc"), TEXT("SM_helo_disc"), HubAt);
	Disc->SetCastShadow(false);
}

void AZSSealHelo::BeginPlay()
{
	Super::BeginPlay();
	bHasBody = Body->GetStaticMesh() && Rotor->GetStaticMesh();
	if (!bHasBody)
	{
		UE_LOG(LogZS, Warning, TEXT("Seal helicopter: its model is not on this PC (Tools/Seal/import_seal.py)."));
		return;
	}
	// The door guns, and the crew: two up front, one at each gun.
	if (UStaticMesh* Mini = Piece(TEXT("Props"), TEXT("SM_helo_minigun")))
	{
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetCanEverAffectNavigation(false);
			C->SetStaticMesh(Mini);
			C->SetupAttachment(Root);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetRelativeLocationAndRotation(FVector(196.f, Side * 128.f, CabinFloor), FRotator(0.f, Side * 90.f + 90.f, 0.f));
			C->SetRelativeScale3D(FVector(0.85f));
			C->RegisterComponent();
			Fittings.Add(C);
			Guns.Add(C);
		}
	}
	// The cabin's lining, its floor and the pilots' panel (Tools/Seal/helo_cabin.py), and the bench along its rear wall.
	auto Fit = [this](UStaticMesh* Mesh, const FVector& At, float Yaw)
	{
		if (!Mesh) { return; }
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetCanEverAffectNavigation(false);
		C->SetStaticMesh(Mesh);
		C->SetupAttachment(Root);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetRelativeLocationAndRotation(At, FRotator(0.f, Yaw, 0.f));
		C->RegisterComponent();
		Fittings.Add(C);
	};
	Fit(Piece(TEXT("Helo"), TEXT("SM_helo_cabin")), FVector::ZeroVector, 0.f);
	Fit(Piece(TEXT("Props"), TEXT("SM_helo_seat")), FVector(-96.f, 0.f, CabinFloor), -90.f);
	USkeletalMesh* Crew = ZSCharacterCatalog::LoadBody(ZSCharacterCatalog::AircrewBody);
	UAnimSequence* Sit = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ZS_Imported/Animations/Seal/A_ZS_Seal_HeloSit.A_ZS_Seal_HeloSit"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Crew && Sit)
	{
		const FTransform Places[] = { FTransform(FRotator(0.f, 0.f, 0.f), FVector(330.f, 48.f, 126.f)), FTransform(FRotator(0.f, 0.f, 0.f), FVector(330.f, -48.f, 126.f)),
			FTransform(FRotator(0.f, 90.f, 0.f), FVector(196.f, 34.f, CabinFloor)), FTransform(FRotator(0.f, -90.f, 0.f), FVector(196.f, -34.f, CabinFloor)) };
		for (const FTransform& Where : Places)
		{
			USkeletalMeshComponent* M = NewObject<USkeletalMeshComponent>(this);
			M->SetSkeletalMesh(Crew);
			M->SetupAttachment(Root);
			M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			// (The skeleton looks along its +Y: a quarter turn back, as every body in the game.)
			M->SetRelativeLocationAndRotation(Where.GetLocation(), FRotator(0.f, Where.Rotator().Yaw - 90.f, 0.f));
			M->bForceMipStreaming = true;
			M->RegisterComponent();
			M->PlayAnimation(Sit, true);
			M->SetPosition(FMath::FRandRange(0.f, Sit->GetPlayLength()), false);
			M->SetPlayRate(FMath::FRandRange(0.8f, 1.05f));
			Fittings.Add(M);
		}
	}
	if (USoundBase* Loop = UZSVoices::Sound(TEXT("ZS_Helicopter"), TEXT("/Game/ZS/Audio/Expedition")))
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
		A.dBAttenuationAtMax = -42.f;
		A.AttenuationShapeExtents = FVector(1400.f);
		A.FalloffDistance = 90000.f;
		A.bAttenuateWithLPF = true;
		A.LPFRadiusMin = 6000.f;
		A.LPFRadiusMax = 80000.f;
		A.LPFFrequencyAtMin = 20000.f;
		A.LPFFrequencyAtMax = 900.f;
		Sound->RegisterComponent();
		Sound->SetVolumeMultiplier(CVarHeloVolume.GetValueOnGameThread());
		Sound->Play();
	}
	DustCloud = NewObject<UZSSealDust>(this);
	DustCloud->RegisterComponent();

}

bool AZSSealHelo::Fly(const TCHAR* Flight, float From)
{
	// (Each place has its own way in and out: hosp_pickup, hosp_home.)
	const TArray<FKey>* F = AZSSealMap::GetPlaceNow() >= 3 ? Flights().Find(FString(AZSSealMap::GetPlaceNow() == 3 ? TEXT("lake_") : TEXT("hosp_")) + Flight) : nullptr;
	if (!F) { F = Flights().Find(Flight); }
	if (!F || F->Num() < 2 || !bHasBody)
	{
		return false;
	}
	Keys = *F;
	FlightTime = From;
	bEndsDown = FCString::Stricmp(Flight, TEXT("in")) == 0 || FCString::Stricmp(Flight, TEXT("pickup")) == 0;
	bSnap = true;
	Heading = Keys[0].bYaw ? Keys[0].Yaw : float((At(From + 0.5f) - At(From)).Rotation().Yaw);
	SetActorHiddenInGame(false);
	// (It was faded out when it left: coming back for them it flew, landed and lifted off without a sound.)
	if (Sound && !Sound->IsPlaying()) { Sound->SetVolumeMultiplier(CVarHeloVolume.GetValueOnGameThread()); Sound->Play(); }
	Place(0.f);
	return true;
}

bool AZSSealHelo::FlyWing(const TCHAR* Flight)
{
	Wing = 0;
	if (!Fly(Flight)) { return false; }
	Wing = FCString::Stricmp(Flight, TEXT("in")) == 0 ? 1 : 2;
	WingCut = 0;
	bEndsDown = false;
	bHideWhenDone = true;
	FKey Last = Keys.Last();
	Last.T += Wing == 1 ? 24.f : 6.f;
	Keys.Add(Last);
	if (Sound) { Sound->SetVolumeMultiplier(CVarHeloVolume.GetValueOnGameThread() * 0.45f); }
	bSnap = true;
	Place(0.f);
	return true;
}

/** Where the wingman is from the first helicopter at that moment: ahead, right, up (cm). It changes places on the camera's cuts,
 *  where nobody sees it (AZSGameMode_Seal::TickIntro, TickOutro). */
FVector AZSSealHelo::WingOffset(float T) const
{
	const float Bob = FMath::Sin(T * 0.7f), Sway = FMath::Sin(T * 0.43f + 1.f);
	const FVector Loose(180.f * Sway, 220.f * Bob, 90.f * FMath::Sin(T * 0.9f));
	if (Wing == 1)
	{
		if (WingCut == 0) { return FVector(4200.f, -2600.f, 450.f) + Loose; }
		if (WingCut == 1) { return FVector(-4800.f, -3000.f, 350.f) + Loose; }
		const float Off = FMath::Max(0.f, T - 20.5f);   // (breaks away west, up over the ridge, to wait)
		return FVector(1500.f + 250.f * Off, 4700.f + 90.f * Off * Off, 150.f + 24.f * Off * Off) + Loose;
	}
	if (WingCut == 0)
	{
		const float Near = FMath::SmoothStep(2.f, 11.f, T);
		return FMath::Lerp(FVector(-9000.f, 24000.f, 5200.f), FVector(1300.f, 4600.f, 200.f), Near) + Loose;
	}
	return FVector(4600.f, -2300.f, 550.f) + Loose;
}

FVector AZSSealHelo::At(float T) const
{
	if (Wing == 0) { return OnPath(T); }
	// (The formation turns with the way the first one is going, not with every twitch of its nose; from the last bend on it keeps that way.)
	const float Tc = Wing == 1 ? FMath::Min(T, 23.f) : FMath::Max(T, 6.f);
	const FVector Way = OnPath(Tc + 1.5f) - OnPath(Tc - 1.5f);
	FVector P = OnPath(T) + FRotator(0.f, Way.Rotation().Yaw, 0.f).RotateVector(WingOffset(T));
	P.Z = FMath::Max(P.Z, double(AZSSealMap::HeightAt(P.X, P.Y)) + 2600.0);
	return P;
}

FVector AZSSealHelo::OnPath(float T) const
{
	const int32 N = Keys.Num();
	if (N == 0) { return GetActorLocation(); }
	if (T <= Keys[0].T) { return Keys[0].P; }
	if (T >= Keys[N - 1].T) { return Keys[N - 1].P; }
	int32 i = 0;
	while (i < N - 2 && Keys[i + 1].T < T) { ++i; }
	const float H = Keys[i + 1].T - Keys[i].T;
	auto Slope = [this, N](int32 K) -> FVector
	{
		if (K > 0 && K < N - 1) { return (Keys[K + 1].P - Keys[K - 1].P) / (Keys[K + 1].T - Keys[K - 1].T); }
		const int32 A = K == 0 ? 0 : N - 2;
		// (Coming to rest, or starting from it.)
		return FVector::Dist2D(Keys[A].P, Keys[A + 1].P) < 6000.0 ? FVector::ZeroVector : (Keys[A + 1].P - Keys[A].P) / (Keys[A + 1].T - Keys[A].T);
	};
	return FMath::CubicInterp(Keys[i].P, Slope(i) * H, Keys[i + 1].P, Slope(i + 1) * H, (T - Keys[i].T) / H);
}

void AZSSealHelo::Place(float Dt)
{
	if (Wing != 0)
	{
		const int32 Cut = Wing == 1 ? (FlightTime < 4.2f ? 0 : (FlightTime < 8.6f ? 1 : 2)) : (FlightTime < 13.6f ? 0 : 1);
		if (Cut != WingCut) { WingCut = Cut; bSnap = true; }
	}
	const float D = 0.2f;
	const FVector P = At(FlightTime), B = At(FlightTime - D), F = At(FlightTime + D);
	Velocity = (F - B) / (2.f * D);
	const FVector Acc = (F - 2.f * P + B) / (D * D);
	const float End = GetFlightLength();
	// The heading: the way it is going, giving over to the keys' own as it slows.
	float Want = Heading;
	const float Speed = Velocity.Size2D();
	int32 i = 0;
	while (i < Keys.Num() - 2 && Keys[i + 1].T < FlightTime) { ++i; }
	if (Keys.Num() >= 2)
	{
		const float Course = Speed > 300.f ? float(Velocity.Rotation().Yaw) : Heading;
		const float Ya = Keys[i].bYaw && Wing == 0 ? Keys[i].Yaw : Course, Yb = Keys[i + 1].bYaw && Wing == 0 ? Keys[i + 1].Yaw : Course;
		const float S = FMath::SmoothStep(0.f, 1.f, FMath::Clamp((FlightTime - Keys[i].T) / FMath::Max(Keys[i + 1].T - Keys[i].T, 0.01f), 0.f, 1.f));
		Want = Ya + FMath::FindDeltaAngleDegrees(Ya, Yb) * S;
	}
	Heading = bSnap ? Want : Heading + FMath::FindDeltaAngleDegrees(Heading, Want) * FMath::Clamp(Dt * 2.2f, 0.f, 1.f);
	// The nose down to go, up to stop; banked into the turn; flat on the ground.
	const FRotator Facing(0.f, Heading, 0.f);
	const FVector Local = Facing.UnrotateVector(Acc), LocalV = Facing.UnrotateVector(Velocity);
	const float Height = P.Z - AZSSealMap::HeightAt(P.X, P.Y);
	const float Free = FMath::SmoothStep(10.f, 700.f, Height);
	const float Time = GetWorld()->GetTimeSeconds();
	FRotator Tilt;
	Tilt.Pitch = FMath::Clamp(float(-Local.X) / 981.f * 40.f - float(LocalV.X) / 6000.f * 5.f, -16.f, 15.f) * Free + 0.35f * Free * FMath::Sin(Time * 1.1f);
	Tilt.Roll = FMath::Clamp(float(Local.Y) / 981.f * 46.f, -32.f, 32.f) * Free + 0.6f * Free * FMath::Sin(Time * 0.8f + 1.f);
	Tilt.Yaw = Heading;
	const FQuat Q = Tilt.Quaternion();
	Attitude = bSnap ? Q : FQuat::Slerp(Attitude, Q, FMath::Clamp(Dt * 2.6f, 0.f, 1.f));
	bSnap = false;
	// (The airframe shivers with the rotor: a few millimetres.)
	const FVector Shiver = FVector(0.f, FMath::Sin(Time * 53.f), FMath::Sin(Time * 71.f)) * 0.25f;
	SetActorLocationAndRotation(P + Shiver, Attitude);
	if (bHideWhenDone && FlightTime >= End)
	{
		SetActorHiddenInGame(true);
		if (Sound) { Sound->FadeOut(1.5f, 0.f); }
		SetActorTickEnabled(false);
	}
}

void AZSSealHelo::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bHasBody) { return; }
	if (Keys.Num() > 0)
	{
		FlightTime += DeltaSeconds;
		Place(DeltaSeconds);
	}
	Spin = FMath::Fmod(Spin + ShaftSpeed * DeltaSeconds, 360.f);
	Rotor->SetRelativeRotation(FRotator(0.f, -Spin, 0.f));
	Disc->SetRelativeRotation(FRotator(0.f, -Spin, 0.f));
	TailRotor->SetRelativeRotation(FRotator(FMath::Fmod(Spin * 4.6f, 360.f), 0.f, 0.f));
	Dust(DeltaSeconds);
	if (bGunner) { TickGunner(DeltaSeconds); }
	// (Nobody walks through it while it stands there. Only he is kept out: the others have their ways round it, and it has no walls.)
	if (ACharacter* Him = IsDown() && !IsHidden() ? UGameplayStatics::GetPlayerCharacter(this, 0) : nullptr; Him && !Him->GetAttachParentActor() && Him->GetCharacterMovement()->MovementMode == MOVE_Walking)
	{
		FVector At = GetActorTransform().InverseTransformPosition(Him->GetActorLocation());
		struct FHull { float Back, Front, Half; };
		static const FHull Hulls[] = { { -400.f, 800.f, 135.f }, { -650.f, -400.f, 85.f }, { -980.f, -650.f, 45.f } };      // (measured on the mesh, below two metres: the first try was a third too small, and he stood with his eyes inside it)
		for (const FHull& H : Hulls)
		{
			const float R = Him->GetSimpleCollisionRadius();
			if (At.Z < -60.f || At.Z > 330.f || At.X < H.Back - R || At.X > H.Front + R || FMath::Abs(At.Y) > H.Half + R) { continue; }
			const float Side = H.Half + R - FMath::Abs(float(At.Y)), Nose = H.Front + R - float(At.X);
			FVector Out = At;
			if (Nose < Side) { Out.X = H.Front + R + 0.5f; } else { Out.Y = (At.Y < 0.f ? -1.f : 1.f) * (H.Half + R + 0.5f); }
			FVector To = GetActorTransform().TransformPosition(Out);
			To.Z = Him->GetActorLocation().Z;
			Him->SetActorLocation(To, true);
			break;
		}
	}
}

void AZSSealHelo::Dust(float Dt)
{
	const float Amount = CVarHeloDust.GetValueOnGameThread();
	if (Amount <= 0.f || !DustCloud || IsHidden()) { return; }
	const FVector P = GetActorLocation();
	const float Height = P.Z - AZSSealMap::SurfaceAt(P.X, P.Y);
	float Strong = 1.f - FMath::SmoothStep(300.f, 2600.f, Height);
	// (Standing on the ground with the blades flat it throws up much less: men have to see to get out.)
	if (IsDown()) { Strong *= 0.3f; }
	if (Strong <= 0.02f) { return; }
	DustTimer -= Dt;
	while (DustTimer <= 0.f)
	{
		DustTimer += FMath::Lerp(0.16f, 0.034f, Strong) / Amount;
		// (The wash hits the ground under it and rolls out: puffs in a ring that leans outward.)
		const float R = FMath::FRandRange(500.f, 1250.f + Height * 0.3f);
		const FVector Out = FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector();
		FVector G = P + Out * R;
		G.Z = AZSSealMap::SurfaceAt(G.X, G.Y) + 60.f;
		DustCloud->Puff(G, Out * FMath::FRandRange(700.f, 1500.f) * (0.4f + 0.6f * Strong) + FVector(0.f, 0.f, FMath::FRandRange(20.f, 160.f)), FMath::FRandRange(260.f, 420.f), FMath::FRandRange(1000.f, 1900.f),
			FMath::FRandRange(2.2f, 4.2f), FMath::FRandRange(0.9f, 1.7f) * (0.45f + 0.55f * Strong));
	}
}

static TAutoConsoleVariable<float> CVarCabinFill(TEXT("zs.Seal.CabinFill"), 6.5f, TEXT("SEAL raid: the daylight thrown back inside the helicopter's cabin (0 = none: the man beside you is a black shape)."));

void AZSSealHelo::SetInside(bool bNowInside)
{
	bInside = bNowInside;
	SetFill(bInside ? 1.5f : 0.f);
	if (Sound)
	{
		Sound->SetLowPassFilterEnabled(bInside);
		Sound->SetLowPassFilterFrequency(2600.f);
		Sound->AdjustVolume(0.4f, CVarHeloVolume.GetValueOnGameThread() * (bInside ? 0.62f : 1.f));
	}
}

void AZSSealHelo::SetFill(float Share, bool bFromOutside)
{
	if (!CabinFill)
	{
		// (No shadows, no highlights: what the floor and the walls would throw back.)
		CabinFill = NewObject<UPointLightComponent>(this);
		CabinFill->SetMobility(EComponentMobility::Movable);
		CabinFill->SetupAttachment(Root);
		CabinFill->SetRelativeLocation(FVector(70.f, 0.f, CabinFloor + 95.f));
		CabinFill->SetUseInverseSquaredFalloff(false);
		CabinFill->SetLightFalloffExponent(1.2f);
		CabinFill->IntensityUnits = ELightUnits::Unitless;
		CabinFill->SetAttenuationRadius(430.f);
		CabinFill->SetSourceRadius(50.f);
		CabinFill->SetSpecularScale(0.f);
		CabinFill->SetLightColor(FLinearColor(1.f, 0.93f, 0.84f));
		CabinFill->SetCastShadows(false);
		CabinFill->RegisterComponent();
	}
	CabinFill->SetIntensity(FMath::Max(0.f, CVarCabinFill.GetValueOnGameThread() * Share));
	CabinFill->SetVisibility(Share > 0.f);
	// (For the shot into the door it stands outside it: faces are lit from where they look.)
	CabinFill->SetRelativeLocation(bFromOutside ? FVector(60.f, 250.f, CabinFloor + 130.f) : FVector(40.f, 0.f, CabinFloor + 95.f));
}

FVector AZSSealHelo::GetSeatEye(int32 Where) const
{
	const FSeatPlace& S = Seats[FMath::Clamp(Where, 0, SeatNum - 1)];
	TArray<FString> E;
	CVarSeatEye.GetValueOnGameThread().ParseIntoArray(E, TEXT(":"));
	const FVector Lean(E.Num() == 3 ? FCString::Atof(*E[0]) : 0.f, E.Num() == 3 ? FCString::Atof(*E[1]) : 0.f, E.Num() == 3 ? FCString::Atof(*E[2]) : 0.f);
	return S.At + FRotator(0.f, S.Yaw, 0.f).RotateVector(FVector(CVarHeloEye.GetValueOnGameThread(), 0.f, 122.f)) + FRotator(0.f, S.Yaw, 0.f).RotateVector(Lean);   // (14 cm out he was leaning out of the door: no door in his picture)
}

float AZSSealHelo::GetSeatYaw(int32 Where) const
{
	return Seats[FMath::Clamp(Where, 0, SeatNum - 1)].Yaw;
}

FVector AZSSealHelo::GetDoor() const
{
	FVector P = GetActorTransform().TransformPosition(FVector(20.f, 210.f, 0.f));
	P.Z = AZSSealMap::HeightAt(P.X, P.Y);
	return P;
}

void AZSSealHelo::Seat(AZSRaidSoldier* Who, int32 Where)
{
	if (!Who) { return; }
	const FSeatPlace& S = Seats[FMath::Clamp(Where, 0, SeatNum - 1)];
	UCapsuleComponent* Capsule = Who->GetCapsuleComponent();
	if (AActor* Was = Who->GetAttachParentActor()) { Who->RemoveTickPrerequisiteActor(Was); }
	Who->GetCharacterMovement()->StopMovementImmediately();
	Who->GetCharacterMovement()->bWantsToCrouch = false;
	Who->UnCrouch();
	Who->GetCharacterMovement()->DisableMovement();
	Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Who->AttachToComponent(Root, FAttachmentTransformRules::KeepWorldTransform);
	Who->AddTickPrerequisiteActor(this);
	TArray<FString> N;
	CVarHeloSeat.GetValueOnGameThread().Replace(TEXT(","), TEXT(":")).ParseIntoArray(N, TEXT(":"));
	const FVector Off = N.Num() >= 3 ? FVector(FCString::Atof(*N[0]), FCString::Atof(*N[1]), FCString::Atof(*N[2])) : FVector::ZeroVector;
	Who->SetActorRelativeLocation(S.At + Off + FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight()));
	Who->SetActorRelativeRotation(FRotator(0.f, S.Yaw, 0.f));
	Who->SetMenuPose(5, FMath::FRand());
	Who->SetRiding(true);
}

void AZSSealHelo::Unseat(AZSRaidSoldier* Who, const FVector& Feet, float Yaw)
{
	if (!Who) { return; }
	UCapsuleComponent* Capsule = Who->GetCapsuleComponent();
	if (AActor* Was = Who->GetAttachParentActor()) { Who->RemoveTickPrerequisiteActor(Was); }
	Who->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Capsule->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Who->SetActorLocationAndRotation(Feet + FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight() + 4.f), FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	Who->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Who->SetMenuPose(0);
	Who->SetRiding(false);
}

bool AZSSealHelo::ClimbIn(AZSRaidSoldier* Who, int32 Where, float T)
{
	if (!Who || !Who->IsFit()) { return true; }
	constexpr float FilmFrom = 0.85f, FilmTo = 3.75f, Up0 = 2.15f, Up1 = 2.95f;
	const FSeatPlace& S = Seats[FMath::Clamp(Where, 0, SeatNum - 1)];
	if (T < 0.f) { return false; }
	if (Who->GetMenuPose() != 7)
	{
		UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ZS_Imported/Animations/Seal/A_ZS_Seal_HeloIn.A_ZS_Seal_HeloIn"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		const int32 Pelvis = Clip && Clip->GetSkeleton() ? Clip->GetSkeleton()->GetReferenceSkeleton().FindBoneIndex(TEXT("pelvis")) : INDEX_NONE;
		if (Pelvis == INDEX_NONE) { Seat(Who, Where); return true; }
		// Where the film has his hips by the time he sits: the door's edge has to be there.
		FTransform Root0, Hip;
		const FAnimExtractContext Ctx(double(FilmTo), false);
		Clip->GetBoneTransform(Root0, FSkeletonPoseBoneIndex(0), Ctx, false);
		Clip->GetBoneTransform(Hip, FSkeletonPoseBoneIndex(Pelvis), Ctx, false);
		const FVector Own = Who->GetMesh()->GetRelativeTransform().TransformPosition((Hip * Root0).GetLocation());
		ClimbOff = FVector(Own.X, Own.Y, 0.f);
		Who->GetCharacterMovement()->StopMovementImmediately();
		Who->GetCharacterMovement()->DisableMovement();
		Who->UnCrouch();
		Who->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Who->SetRiding(true);
		Who->SetMenuPose(7, FilmFrom);
		UE_LOG(LogZS, Log, TEXT("Seal: %s climbs aboard (his hips end %s from where he starts)."), *Who->CallSign.ToString(), *Own.ToCompactString());
	}
	const float Film = FilmFrom + T;
	const float Yaw = GetActorRotation().Yaw + S.Yaw + 180.f;   // (he runs in, then turns and sits facing out)
	const FTransform Here = GetActorTransform();
	FVector Sit = Here.TransformPosition(S.At + FRotator(0.f, S.Yaw, 0.f).RotateVector(FVector(-8.f, 0.f, 0.f)));
	FVector P = Sit - FRotator(0.f, Yaw, 0.f).RotateVector(ClimbOff);
	const float Ground = AZSSealMap::HeightAt(P.X, P.Y);
	P.Z = FMath::Lerp(Ground, float(Sit.Z), FMath::SmoothStep(Up0, Up1, Film));
	Who->SetActorLocationAndRotation(P + FVector(0.f, 0.f, Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), FRotator(0.f, Yaw, 0.f));
	if (Film < FilmTo) { return false; }
	Seat(Who, Where);
	return true;
}

bool AZSSealHelo::ClimbOut(AZSRaidSoldier* Who, int32 Where, float T)
{
	if (!Who || !Who->GetAttachParentActor()) { return true; }
	if (T < 0.f) { return false; }
	// (The film from just before he pushes off: 0.3 s of that, half a second in the air, half a second low as his boots land.)
	constexpr float FilmFrom = 1.1f, Push = 0.3f, Air = 0.5f, Length = 1.35f;
	if (Who->GetMenuPose() != 6) { Who->SetMenuPose(6, FilmFrom); }
	FSeatPlace S = Seats[FMath::Clamp(Where, 0, SeatNum - 1)];
	if (Where == Bench) { S = { FVector(-105.f, 108.f, CabinFloor - 42.f), 90.f, 0.f }; }   // (he comes across the cabin to the same door)
	const FTransform At = GetActorTransform();
	const FVector Out = FRotator(0.f, S.Yaw, 0.f).RotateVector(FVector::ForwardVector);
	const FVector From = At.TransformPosition(S.At);
	FVector To = At.TransformPosition(FVector(S.At.X, S.At.Y, 0.f) + Out * 45.f);   // (the film itself carries him the rest)
	To.Z = AZSSealMap::HeightAt(To.X, To.Y);
	const float K = FMath::Clamp((T - Push) / Air, 0.f, 1.f);
	FVector Feet = FMath::Lerp(From, To, K);
	Feet.Z = FMath::Lerp(From.Z, To.Z, K * K);   // (he falls, he is not lowered)
	const float Half = Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Yaw = GetActorRotation().Yaw + S.Yaw;
	Who->SetActorLocationAndRotation(Feet + FVector(0.f, 0.f, Half), FRotator(0.f, Yaw, 0.f));
	if (T < Length) { return false; }
	// He stands up where the film has brought him, not where he sat.
	const FVector Hips = Who->GetMesh()->GetBoneLocation(TEXT("pelvis"));
	To.X = Hips.X;
	To.Y = Hips.Y;
	To.Z = AZSSealMap::HeightAt(To.X, To.Y);
	Unseat(Who, To, Yaw);
	return true;
}

void AZSSealHelo::SetGunner(bool bFire, AZSGameMode_Raid* InRaid)
{
	if (bGunner && !bFire) { UE_LOG(LogZS, Log, TEXT("Helo: the door gun is done: %d men down, %d rounds that had a man stopped by a wall."), GunnerKills, GunnerStopped); }
	bGunner = bFire;
	Raid = InRaid;
}

void AZSSealHelo::TickGunner(float Dt)
{
	// Bursts from the right door's gun at whoever is nearest the pickup and in its sight: most go wide, some do not.
	GunnerTimer -= Dt;
	if (GunnerTimer > 0.f || !Raid.IsValid() || Guns.Num() < 2) { return; }
	if (GunnerBurst <= 0 && bBothDoors) { GunnerSide = -GunnerSide; }      // (the one and then the other)
	const FVector Muzzle = GetActorTransform().TransformPosition(FVector(196.f, 235.f * GunnerSide, 200.f));
	if (GunnerBurst <= 0)
	{
		GunnerAt = nullptr;
		float Best = FMath::Square(11000.f);
		const FVector Side = GetActorRightVector() * GunnerSide;
		for (AZSRaidSoldier* S : Raid->GetSoldiers())
		{
			if (!IsValid(S) || S->Team != EZSRaidTeam::Hostile || !S->IsFit()) { continue; }
			const FVector To = S->GetActorLocation() - Muzzle;
			if (To.SizeSquared() > Best || FVector::DotProduct(To.GetSafeNormal(), Side) < 0.3f || (OnlyThese.Num() > 0 && !OnlyThese.Contains(S))) { continue; }
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSSealGunner), false, this);
			Q.AddIgnoredActor(S);
			if (GetWorld()->LineTraceSingleByChannel(Hit, Muzzle, S->GetActorLocation() + FVector(0.f, 0.f, 40.f), ECC_Visibility, Q)) { continue; }
			Best = To.SizeSquared();
			GunnerAt = S;
		}
		if (!GunnerAt.IsValid()) { GunnerTimer = 0.6f; return; }
		GunnerBurst = FMath::RandRange(16, 30);
	}
	AZSRaidSoldier* S = GunnerAt.Get();
	--GunnerBurst;
	GunnerTimer = GunnerBurst > 0 ? 0.05f : FMath::FRandRange(1.4f, 2.6f);
	if (!S || !S->IsFit()) { GunnerBurst = 0; GunnerTimer = 0.8f; return; }
	const FVector Aim = S->GetActorLocation() + FMath::VRand() * FMath::FRandRange(40.f, 170.f);
	const FVector Dir = (Aim - Muzzle).GetSafeNormal();
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSSealGunnerShot), false, this);
	const FVector End = Muzzle + Dir * 15000.f;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Muzzle, End, ECC_Visibility, Q);
	if (UZSTracerSubsystem* T = GetWorld()->GetSubsystem<UZSTracerSubsystem>(); T && GunnerBurst % 2 == 0) { T->Fire(Muzzle, bHit ? Hit.ImpactPoint : End, false, 32000.f, 160.f); }
	ZSRaidGunFX::Muzzle(this, EZSWeaponClass::LMG, Muzzle, Dir);
	ZSRaidGunFX::PlayRecordedShot(this, EZSWeaponClass::LMG, TEXT("SF_LMG"), Muzzle, false, false, 0.8f);
	if (bHit) { ZSRaidGunFX::Impact(this, Hit, Dir); }
	// (Not through a wall he has got behind since the burst began.)
	if (FMath::FRand() < (OnlyThese.Num() > 0 ? 0.13f : 0.05f))
	{
		if (bHit && Hit.GetActor() != S && Hit.Distance <= FVector::Dist(Muzzle, S->GetActorLocation()) - 60.f) { ++GunnerStopped; return; }
		FPointDamageEvent Ev(70.f, Hit, Dir, nullptr);
		S->TakeDamage(70.f, Ev, nullptr, this);
		GunnerKills += S->IsFit() ? 0 : 1;
	}
}
