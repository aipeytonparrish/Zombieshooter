#include "Seal/ZSCityTaxi.h"

#include "Animation/AnimInstance.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidSoldier.h"
#include "Seal/ZSSealHelo.h"
#include "Seal/ZSSealMap.h"
#include "Sound/SoundBase.h"
#include "Raid/ZSVoices.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<float> CVarTaxiLight(TEXT("zs.City.TaxiLight"), 5.f, TEXT("PAPER KITE: the light inside the taxi (lumens)."));
static TAutoConsoleVariable<FString> CVarTaxiSeat(TEXT("zs.City.TaxiSeat"), TEXT(""), TEXT("PAPER KITE: dev, every seat in the taxi moved by \"x:y:z\" (cm)."));

namespace
{
	// (Where the man's feet are: the pose sits 42 cm over them. The floor is in the way of his boots, and nobody sees it.)
	const FVector SeatFeet[AZSCityTaxi::SeatNum] = { FVector(-8.f, -37.f, 4.f), FVector(-8.f, 37.f, 4.f), FVector(-94.f, 45.f, 4.f), FVector(-94.f, 0.f, 4.f), FVector(-94.f, -45.f, 4.f) };
	constexpr float SillY = 60.f, WheelR = 33.4f;
	const FVector WheelAt[4] = { FVector(146.7f, -74.f, 33.4f), FVector(146.7f, 74.f, 33.4f), FVector(-123.2f, -74.f, 33.4f), FVector(-123.2f, 74.f, 33.4f) };
	const FVector HingeAt[2] = { FVector(95.f, 80.f, 0.f), FVector(-12.6f, 80.f, 0.f) };
}

AZSCityTaxi::AZSCityTaxi()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

void AZSCityTaxi::BeginPlay()
{
	Super::BeginPlay();
	Hull = NewObject<USceneComponent>(this);
	Hull->SetMobility(EComponentMobility::Movable);
	Hull->SetupAttachment(Root);
	Hull->RegisterComponent();
	int32 Missing = 0;
	auto Part = [this, &Missing](const TCHAR* Name, USceneComponent* On, const FVector& At)
	{
		UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/ZS_Imported/City/Cars/Taxi/SM_taxi_%s.SM_taxi_%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		Missing += M ? 0 : 1;
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetMobility(EComponentMobility::Movable);
		C->SetCanEverAffectNavigation(false);
		C->SetStaticMesh(M);
		C->SetupAttachment(On);
		C->SetRelativeLocation(At);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->RegisterComponent();
		return C;
	};
	UStaticMeshComponent* Body = Part(TEXT("body"), Hull, FVector::ZeroVector);
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	Part(TEXT("inside"), Hull, FVector::ZeroVector);
	Doors = { Part(TEXT("door_f"), Hull, HingeAt[0]), Part(TEXT("door_r"), Hull, HingeAt[1]) };
	static const TCHAR* const WheelName[4] = { TEXT("wheel_0l"), TEXT("wheel_0r"), TEXT("wheel_1l"), TEXT("wheel_1r") };
	for (int32 i = 0; i < 4; ++i) { Wheels.Add(Part(WheelName[i], Root, WheelAt[i])); }
	bHasBody = Missing == 0;
	// (What the street throws in through the glass: without it the men inside are black shapes.)
	for (const FVector& At : { FVector(48.f, 0.f, 128.f), FVector(-72.f, 0.f, 133.f) })
	{
		UPointLightComponent* P = NewObject<UPointLightComponent>(this);
		P->SetMobility(EComponentMobility::Movable);
		P->SetupAttachment(Hull);
		P->SetRelativeLocation(At);
		P->SetIntensityUnits(ELightUnits::Lumens);
		P->SetIntensity(CVarTaxiLight.GetValueOnGameThread());
		P->SetAttenuationRadius(125.f);
		P->SetSourceRadius(22.f);
		P->SetSpecularScale(0.1f);
		P->SetLightColor(FLinearColor(0.82f, 0.9f, 1.f));
		P->SetCastShadows(false);
		P->RegisterComponent();
	}
	WasYaw = GetActorRotation().Yaw;
	if (USoundBase* S = UZSVoices::Sound(TEXT("ZS_CityCarEngine"), TEXT("/Game/ZS/Audio/Expedition")))
	{
		Engine = NewObject<UAudioComponent>(this);
		Engine->SetupAttachment(Root);
		Engine->bAllowSpatialization = false;
		Engine->bAutoActivate = false;
		Engine->SetSound(S);
		Engine->RegisterComponent();
		Engine->SetVolumeMultiplier(0.3f * UZSVoices::Ambience());
		Engine->Play();
	}
}

void AZSCityTaxi::LetGo()
{
	if (bLetGo) { return; }
	bLetGo = true;
	WasAt = GetActorLocation();
	if (!Engine) { return; }
	// (It sounded inside his head, as loud as on the back seat, for the rest of the mission.)
	Engine->Stop();
	Engine->bAllowSpatialization = true;
	Engine->bOverrideAttenuation = true;
	FSoundAttenuationSettings& A = Engine->AttenuationOverrides;
	A.bAttenuate = A.bSpatialize = true;
	A.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
	A.dBAttenuationAtMax = -50.f;
	A.AttenuationShapeExtents = FVector(250.f);
	A.FalloffDistance = 4200.f;
	Engine->Play();
}

void AZSCityTaxi::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!Hull || Dt <= 0.f) { return; }
	if (bLetGo)
	{
		const FVector At = GetActorLocation();
		const float V = float(FVector::Dist2D(At, WasAt)) / Dt;
		WasAt = At;
		if (V < 3000.f) { Speed = FMath::FInterpTo(Speed, V, Dt, 12.f); }
	}
	Roll = FMath::Fmod(Roll + FMath::RadiansToDegrees(Speed * Dt / WheelR), 360.f);
	const float Yaw = GetActorRotation().Yaw, Turn = FMath::FindDeltaAngleDegrees(WasYaw, Yaw) / Dt;
	WasYaw = Yaw;
	// (A soft old car: it leans out of a bend, its nose goes down as it brakes, and the road shakes it a little.)
	const float K = 1.f - FMath::Exp(-Dt * 5.f), Push = (Speed - WasSpeed) / Dt;
	WasSpeed = Speed;
	Dive += (FMath::Clamp(Push / 260.f, -1.6f, 1.2f) - Dive) * K;
	Bank += (FMath::Clamp(-Turn * Speed / 9000.f, -2.2f, 2.2f) - Bank) * K;
	const float T = GetWorld()->GetTimeSeconds(), Shake = FMath::Clamp(Speed / 700.f, 0.f, 1.f);
	Hull->SetRelativeLocationAndRotation(FVector(0.f, 0.f, Shake * (0.5f * FMath::Sin(T * 13.f) + 0.35f * FMath::Sin(T * 21.3f))), FRotator(Dive + 0.12f * Shake * FMath::Sin(T * 9.1f), 0.f, Bank + 0.16f * Shake * FMath::Sin(T * 7.3f)));
	for (int32 i = 0; i < Wheels.Num(); ++i) { if (Wheels[i]) { Wheels[i]->SetRelativeRotation(FRotator(-Roll, i < 2 ? FMath::Clamp(Turn * 0.35f, -22.f, 22.f) : 0.f, 0.f)); } }
	for (int32 i = 0; i < Doors.Num(); ++i)
	{
		Door[i] = FMath::FInterpConstantTo(Door[i], bDoorsOpen ? 1.f : 0.f, Dt, bDoorsOpen ? 2.3f : 3.2f);
		if (Doors[i]) { Doors[i]->SetRelativeRotation(FRotator(0.f, -64.f * FMath::SmoothStep(0.f, 1.f, Door[i]), 0.f)); }
	}
	if (Engine) { Engine->SetPitchMultiplier(0.72f + 0.5f * FMath::Clamp(Speed / 900.f, 0.f, 1.f)); }
}

FVector AZSCityTaxi::SeatAt(int32 Where)
{
	TArray<FString> N;
	CVarTaxiSeat.GetValueOnGameThread().ParseIntoArray(N, TEXT(":"));
	const FVector Off = N.Num() >= 3 ? FVector(FCString::Atof(*N[0]), FCString::Atof(*N[1]), FCString::Atof(*N[2])) : FVector::ZeroVector;
	return SeatFeet[FMath::Clamp(Where, 0, SeatNum - 1)] + Off;
}

void AZSCityTaxi::Seat(AZSRaidSoldier* Who, int32 Where)
{
	if (!Who || !Hull) { return; }
	UCapsuleComponent* Capsule = Who->GetCapsuleComponent();
	Who->GetCharacterMovement()->StopMovementImmediately();
	Who->GetCharacterMovement()->bWantsToCrouch = false;
	Who->UnCrouch();
	Who->GetCharacterMovement()->DisableMovement();
	Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Who->AttachToComponent(Hull, FAttachmentTransformRules::KeepWorldTransform);
	Who->AddTickPrerequisiteActor(this);
	Who->SetActorRelativeLocation(SeatAt(Where) + FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight()));
	Who->SetActorRelativeRotation(FRotator::ZeroRotator);
	Who->SetSitUp(true);
	Who->SetMenuPose(5, FMath::FRand());
	Who->SetRiding(true);
}

FVector AZSCityTaxi::GetSeatEye(int32 Where) const
{
	return (Hull ? Hull->GetComponentTransform() : GetActorTransform()).TransformPosition(SeatAt(Where) + FVector(14.f, 0.f, 121.f));
}

bool AZSCityTaxi::GetOut(AZSRaidSoldier* Who, int32 Where, float T)
{
	if (!Who || Who->GetAttachParentActor() != this) { return true; }
	if (T < 0.f) { return false; }
	// Along the seat to the door, round to the kerb; then the same film as out of the helicopter: pushes off, and his boots take him.
	const FVector At = SeatAt(Where);
	const float Slide = 0.45f + 0.3f * FMath::Clamp((45.f - float(At.Y)) / 90.f, 0.f, 1.f);
	constexpr float FilmFrom = 1.1f, Push = 0.3f, Air = 0.5f, Length = 1.35f;
	const float Half = Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FTransform Here = GetActorTransform();
	const float K = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(T / Slide, 0.f, 1.f)), Yaw = GetActorRotation().Yaw + 90.f * K;
	const FVector Sill(At.X, SillY, At.Z + 3.f);
	FVector Feet = Here.TransformPosition(FMath::Lerp(At, Sill, K));
	const float F = T - Slide;
	if (F > 0.f)
	{
		if (Who->GetMenuPose() != 6) { Who->SetMenuPose(6, FilmFrom); }
		FVector To = Here.TransformPosition(FVector(Sill.X, Sill.Y + 40.f, 0.f));
		To.Z = AZSSealMap::HeightAt(To.X, To.Y);
		const float A = FMath::Clamp((F - Push) / Air, 0.f, 1.f);
		const FVector From = Here.TransformPosition(Sill);
		Feet = FMath::Lerp(From, To, A);
	}
	Who->SetActorLocationAndRotation(Feet + FVector(0.f, 0.f, Half), FRotator(0.f, Yaw, 0.f));
	if (F < Length) { return false; }
	// (He stands up where the film has brought him.)
	FVector To = Who->GetMesh()->GetBoneLocation(TEXT("pelvis"));
	To.Z = AZSSealMap::HeightAt(To.X, To.Y);
	AZSSealHelo::Unseat(Who, To, Yaw);
	return true;
}
