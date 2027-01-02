#include "Seal/ZSSealAnimal.h"

#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Weapons/ZSWeaponTypes.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Seal/ZSSealMap.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Zombieshooter.h"

namespace
{
	/** How fast its feet go back in the walk and the run as they were made (animals.py prints it), and how fast it goes. */
	struct FKind { const TCHAR* Name; float ClipWalk, ClipRun, Walk, Run, Turn; const TCHAR* Second; float High, Thick, Long; };      // (the last three: its barrel, for a round to meet)
	const FKind AnimalKinds[] = {
		{ TEXT("goat"), 25.f, 273.f, 42.f, 340.f, 150.f, TEXT("graze"), 46.f, 17.f, 46.f },
		{ TEXT("donkey"), 108.f, 0.f, 92.f, 190.f, 80.f, TEXT("graze"), 84.f, 26.f, 70.f },
		{ TEXT("dog"), 120.f, 506.f, 115.f, 560.f, 220.f, TEXT("sit"), 42.f, 14.f, 42.f },
		{ TEXT("hen"), 24.f, 110.f, 26.f, 230.f, 300.f, TEXT("graze"), 17.f, 10.f, 15.f },
	};
	const FKind& KindOf(FName N)
	{
		for (const FKind& K : AnimalKinds) { if (N == K.Name) { return K; } }
		return AnimalKinds[0];
	}
	UAnimSequence* Clip(FName Kind, const TCHAR* Move)
	{
		const FString N = FString::Printf(TEXT("A_ZS_Seal_%s_%s"), *Kind.ToString().ToLower(), Move);
		return LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/ZS_Imported/Seal/Animals/%s.%s"), *N, *N), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

void UZSSealAnimalAnim::GatherLayers(FZSAnimLayerArray& Out) const
{
	const AZSSealAnimal* Me = Cast<AZSSealAnimal>(GetOwningActor());
	for (int32 i = 0; Me && i < AZSSealAnimal::MoveNum; ++i)
	{
		if (Me->Clips[i] && Me->Weights[i] > 0.001f) { AddLayer(Out, Me->Clips[i], Me->Times[i], Me->Weights[i], true); }
	}
}

AZSSealAnimal::AZSSealAnimal()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCanEverAffectNavigation(false);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Body->bEnableUpdateRateOptimizations = true;
	Body->bPerBoneMotionBlur = false;
	Bulk = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Bulk"));
	Bulk->SetupAttachment(Body);
	Bulk->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Bulk->SetCollisionResponseToAllChannels(ECR_Ignore);
	Bulk->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Block);
	Bulk->SetGenerateOverlapEvents(false);
	Bulk->SetCanEverAffectNavigation(false);
}

void AZSSealAnimal::BeginPlay()
{
	Super::BeginPlay();
	const FKind& K = KindOf(Kind);
	const FString N = FString::Printf(TEXT("SK_ZS_Seal_Animal_%s"), K.Name);
	USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/ZS_Imported/Seal/Animals/%s.%s"), *N, *N), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh)
	{
		Destroy();
		return;
	}
	Body->SetSkeletalMeshAsset(Mesh);
	Body->SetAnimInstanceClass(UZSSealAnimalAnim::StaticClass());
	// (Along its back: it faces its own right, so that is its Y.)
	Bulk->SetCapsuleSize(K.Thick, K.Long);
	Bulk->SetRelativeLocationAndRotation(FVector(0.f, 0.f, K.High), FRotator(0.f, 0.f, 90.f));
	Clips[Stand] = Clip(Kind, TEXT("idle"));
	Clips[Graze] = Clip(Kind, K.Second);
	Clips[Walk] = Clip(Kind, TEXT("walk"));
	Clips[Run] = Clip(Kind, K.ClipRun > 0.f ? TEXT("run") : TEXT("walk"));
	for (int32 i = 0; i < MoveNum; ++i) { Times[i] = Clips[i] ? FMath::FRand() * Clips[i]->GetPlayLength() : 0.f; }
	if (Kind == TEXT("hen")) { Body->SetCullDistance(6500.f); }
	WantYaw = GetActorRotation().Yaw;
	Settle(true);
	Timer = FMath::FRandRange(0.5f, 9.f);
	bBell = FMath::RandBool();
	Note = FMath::FRandRange(0.82f, 1.2f);
	BellIn = FMath::FRandRange(0.f, 8.f);
	CallIn = FMath::FRandRange(4.f, 60.f);
	Stick(1.f);
}

void AZSSealAnimal::Sound(const TCHAR* Which, int32 Num, float Volume, float PitchTo)
{
	// (Made in code: Tools/Audio/gen_herd.py.)
	const FString N = FString::Printf(TEXT("ZS_Herd%s%d"), Which, FMath::RandRange(0, Num - 1));
	USoundBase* Wave = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/ZS/Audio/Expedition/%s.%s"), *N, *N), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Wave) { return; }
	if (!Carry)
	{
		Carry = NewObject<USoundAttenuation>(this);
		FSoundAttenuationSettings& A = Carry->Attenuation;
		A.bAttenuate = true;
		A.bSpatialize = true;
		A.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		A.dBAttenuationAtMax = -40.f;
		A.AttenuationShapeExtents = FVector(180.f);
		A.FalloffDistance = 7000.f;
		A.bAttenuateWithLPF = true;
		A.LPFRadiusMin = 800.f;
		A.LPFRadiusMax = 7000.f;
		A.LPFFrequencyAtMin = 16000.f;
		A.LPFFrequencyAtMax = 2200.f;
	}
	UGameplayStatics::PlaySoundAtLocation(this, Wave, GetActorLocation() + FVector(0.f, 0.f, 55.f), FRotator::ZeroRotator, Volume, PitchTo * FMath::FRandRange(0.97f, 1.03f), 0.f, Carry);
}

void AZSSealAnimal::Voice(float Dt)
{
	const APawn* Man = UGameplayStatics::GetPlayerPawn(this, 0);
	BellIn -= Dt;
	CallIn -= Dt;
	if (!Man || FVector::DistSquared2D(Man->GetActorLocation(), GetActorLocation()) > FMath::Square(7000.f)) { return; }
	if (Kind == TEXT("goat"))
	{
		// (Every other goat wears a bell, each its own note: it rings with her steps, and now and then as she tears at the grass.)
		if (bBell && BellIn <= 0.f)
		{
			if (Move != Stand) { Sound(TEXT("Bell"), 5, Move == Run ? 0.55f : 0.34f, Note); }
			BellIn = Move == Run ? FMath::FRandRange(0.45f, 0.8f) : Move == Walk ? FMath::FRandRange(1.1f, 2.6f) : FMath::FRandRange(3.5f, 11.f);
		}
		if (CallIn <= 0.f)
		{
			Sound(TEXT("Bleat"), 4, 0.3f, FMath::Clamp(1.9f - GetActorScale3D().Z, 0.85f, 1.3f));
			CallIn = Afraid > 0.f ? FMath::FRandRange(5.f, 14.f) : FMath::FRandRange(25.f, 90.f);
		}
	}
	else if (Kind == TEXT("hen") && CallIn <= 0.f)
	{
		const bool bFlap = Move == Run;
		Sound(bFlap ? TEXT("Squawk") : TEXT("Hen"), bFlap ? 2 : 3, bFlap ? 0.42f : 0.16f, 1.f);
		CallIn = bFlap ? FMath::FRandRange(1.2f, 3.f) : FMath::FRandRange(8.f, 40.f);
	}
	else if (Kind == TEXT("dog") && CallIn <= 0.f)
	{
		const float D2 = FVector::DistSquared2D(Man->GetActorLocation(), GetActorLocation());
		if (Afraid > 0.f || D2 < FMath::Square(2200.f)) { Sound(TEXT("Bark"), 2, 0.55f, 1.f); }
		CallIn = FMath::FRandRange(6.f, 20.f);
	}
}

bool AZSSealAnimal::GoTo(const FVector& Where, bool bRun)
{
	const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(this, GetActorLocation() + FVector(0.f, 0.f, 40.f), Where);
	if (!Path || !Path->IsValid() || Path->PathPoints.Num() < 2) { return false; }
	Way = Path->PathPoints;
	Next = 1;
	Move = bRun ? Run : Walk;
	bWatches = false;
	return true;
}

void AZSSealAnimal::Settle(bool bCalm)
{
	Way.Reset();
	const bool bHeadDown = bCalm && FMath::FRand() < (Kind == TEXT("dog") ? 0.4f : 0.72f);
	Move = bHeadDown ? Graze : Stand;
	Timer = bHeadDown ? FMath::FRandRange(9.f, 26.f) : FMath::FRandRange(3.f, 9.f);
	if (Kind == TEXT("hen")) { Timer *= 0.45f; }   // (never at one thing for long)
}

void AZSSealAnimal::Bolt(const FVector& From)
{
	const FVector At = GetActorLocation();
	const FVector Off = (At - From).GetSafeNormal2D();
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	Afraid = FMath::FRandRange(14.f, 30.f);
	CallIn = FMath::Min(CallIn, FMath::FRandRange(0.2f, 5.f));
	for (int32 i = 0; Nav && i < 6; ++i)
	{
		// (Away from it, and never far from where it belongs: it is the village's.)
		const FVector To = At + Off.RotateAngleAxis(FMath::FRandRange(-35.f, 35.f) * (1 + i), FVector::UpVector) * FMath::FRandRange(900.f, 2000.f);
		FNavLocation On;
		if (FVector2D::Distance(FVector2D(To), Place) < Stray + 2200.f && Nav->ProjectPointToNavigation(FVector(To.X, To.Y, AZSSealMap::HeightAt(To.X, To.Y)), On, FVector(200.f, 200.f, 200.f)) && GoTo(On.Location, true)) { return; }
	}
	Settle(false);
}

void AZSSealAnimal::Stick(float DeltaSeconds)
{
	FVector At = GetActorLocation();
	const FVector Fwd = FRotator(0.f, WantYaw, 0.f).Vector();
	const float Half = Kind == TEXT("donkey") ? 48.f : Kind == TEXT("hen") ? 9.f : 32.f;
	const float Front = AZSSealMap::HeightAt(At.X + Fwd.X * Half, At.Y + Fwd.Y * Half), Back = AZSSealMap::HeightAt(At.X - Fwd.X * Half, At.Y - Fwd.Y * Half);
	At.Z = (Front + Back) * 0.5f;
	Pitch = FMath::FInterpTo(Pitch, FMath::RadiansToDegrees(FMath::Atan2(Front - Back, 2.f * Half)), DeltaSeconds, 8.f);
	// (The body faces its own right, as the men's do.)
	SetActorLocationAndRotation(At, FQuat(FRotator(Pitch, WantYaw, 0.f)) * FQuat(FRotator(0.f, -90.f, 0.f)));
}

void AZSSealAnimal::Struck(const FVector& Dir)
{
	if (IsDown()) { return; }
	DownFor = 0.f;
	Stood = GetActorLocation();
	// (Over, away from the shot; from straight ahead or behind, either way.)
	const float Push = FVector::DotProduct(Dir, FRotationMatrix(FRotator(0.f, WantYaw, 0.f)).GetScaledAxis(EAxis::Y));
	DownSide = FMath::Abs(Push) > 0.15f ? FMath::Sign(Push) : (FMath::RandBool() ? 1.f : -1.f);
	Way.Reset();
	Bulk->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Kind == TEXT("goat")) { Sound(TEXT("Bleat"), 4, 0.5f, 1.25f); }
	else if (Kind == TEXT("hen")) { Sound(TEXT("Squawk"), 2, 0.5f, 1.1f); }
	else if (Kind == TEXT("dog")) { Sound(TEXT("Bark"), 2, 0.4f, 1.35f); }
	UE_LOG(LogZS, Log, TEXT("Seal: a %s is shot and goes down."), KindOf(Kind).Name);
}

void AZSSealAnimal::Fall(float Dt)
{
	const FKind& K = KindOf(Kind);
	const float Takes = 0.62f * FMath::Sqrt(K.High / 46.f);
	if (DownFor > Takes + 0.6f) { SetActorTickEnabled(false); return; }
	DownFor += Dt;
	// The legs fold as in a stride, and do not straighten; the run that was in it carries it a little way.
	for (int32 i = 0; i < MoveNum; ++i) { Weights[i] = FMath::FInterpConstantTo(Weights[i], i == Run ? 1.f : 0.f, Dt, 3.5f); }
	if (Clips[Run]) { Times[Run] = FMath::Fmod(Times[Run] + Dt * FMath::Max(0.f, 1.f - DownFor / Takes), Clips[Run]->GetPlayLength()); }
	Speed = FMath::FInterpTo(Speed, 0.f, Dt, 5.f);
	Stood += FRotator(0.f, WantYaw, 0.f).Vector() * Speed * Dt;
	SetActorLocation(Stood);
	Stick(Dt);
	// Falling things start slowly and land fast, with one small rebound.
	const float T = FMath::Clamp(DownFor / Takes, 0.f, 1.f), After = FMath::Max(0.f, DownFor - Takes);
	const float Over = T * T * 84.f - (After > 0.f ? 7.f * FMath::Sin(FMath::Min(After / 0.28f, 1.f) * UE_PI) : 0.f);
	const float Size = GetActorScale3D().Z, Angle = FMath::DegreesToRadians(Over);
	// (Turned about its feet it would lie half in the ground: its side comes to rest on it, over where it stood.)
	FVector At = GetActorLocation();
	At += FRotationMatrix(FRotator(0.f, WantYaw, 0.f)).GetScaledAxis(EAxis::Y) * (-DownSide * FMath::Sin(Angle) * K.High * 0.55f * Size);
	At.Z += FMath::Sin(Angle) * K.Thick * 0.85f * Size;
	SetActorLocationAndRotation(At, FQuat(FRotator(Pitch, WantYaw, DownSide * Over)) * FQuat(FRotator(0.f, -90.f, 0.f)));
}

void AZSSealAnimal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);
	if (IsDown()) { Fall(Dt); return; }
	const FKind& K = KindOf(Kind);
	const FVector At = GetActorLocation();
	Timer -= Dt;
	Afraid -= Dt;
	LookIn -= Dt;
	if (LookIn <= 0.f)
	{
		LookIn = FMath::FRandRange(0.15f, 0.3f);
		const AZSGameMode_Raid* Mode = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>();
		const APawn* Man = UGameplayStatics::GetPlayerPawn(this, 0);
		const FVector2D Off = Man ? FVector2D(At) - FVector2D(Man->GetActorLocation()) : FVector2D(1.e6, 0.0);
		if (Mode && Mode->LastShotTime > HeardAt)
		{
			HeardAt = Mode->LastShotTime;
			// (Shots a long way off only bring its head up.)
			const float Far = FVector::Dist2D(Mode->LastShotFrom, At);
			if (Far < 5500.f && Move != Run && Afraid < 8.f) { Bolt(Mode->LastShotFrom); }
			else if (Far < 14000.f && (Move == Graze || Move == Walk)) { Settle(false); Timer = FMath::FRandRange(5.f, 11.f); }
		}
		else if (Off.SizeSquared() < FMath::Square(Kind == TEXT("donkey") ? 110.f : Kind == TEXT("hen") ? 260.f : 190.f) && Move != Run && Move != Walk)
		{
			// A man right on top of it: out of his way.
			const FVector Aside = At + FVector(Off.GetSafeNormal().GetRotated(FMath::FRandRange(-50.f, 50.f)), 0.f) * FMath::FRandRange(250.f, 450.f);
			const bool bQuick = Man->GetVelocity().Size2D() > 260.f && Kind != TEXT("donkey");
			if (!GoTo(FVector(Aside.X, Aside.Y, AZSSealMap::HeightAt(Aside.X, Aside.Y)), bQuick)) { Settle(true); }
		}
		else if (Kind == TEXT("dog") && Move != Run && Off.SizeSquared() < FMath::Square(1300.f))
		{
			// The dog watches whoever comes.
			Way.Reset();
			Move = Stand;
			Timer = FMath::Max(Timer, 2.f);
			WatchYaw = FRotationMatrix::MakeFromX(-FVector(Off, 0.f)).Rotator().Yaw;
			bWatches = true;
		}
	}
	if (Move == Stand || Move == Graze)
	{
		if (Timer <= 0.f)
		{
			const FVector2D To = Place + FMath::RandPointInCircle(Stray);
			if (Afraid > 0.f || FMath::FRand() < 0.45f || !GoTo(FVector(To, AZSSealMap::HeightAt(To.X, To.Y)), false)) { Settle(Afraid <= 0.f); }
		}
		// (Round after him in one movement: it went in jerks of 38 degrees, five times a second.)
		if (bWatches) { WantYaw = FMath::FixedTurn(WantYaw, WatchYaw, 130.f * Dt); }
		Speed = FMath::FInterpTo(Speed, 0.f, Dt, 7.f);
	}
	else
	{
		while (Way.IsValidIndex(Next) && FVector::DistSquared2D(Way[Next], At) < FMath::Square(Move == Run ? 60.f : 28.f)) { ++Next; }
		if (!Way.IsValidIndex(Next)) { Settle(Afraid <= 0.f); }
		else
		{
			const float To = FRotationMatrix::MakeFromX((Way[Next] - At).GetSafeNormal2D()).Rotator().Yaw;
			WantYaw = FMath::FixedTurn(WantYaw, To, K.Turn * (Move == Run ? 1.8f : 1.f) * Dt);
			// (Turning, it slows: nothing goes sideways.)
			const float Facing = FMath::Max(FMath::Cos(FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(WantYaw, To))), 0.12f);
			Speed = FMath::FInterpTo(Speed, (Move == Run ? K.Run : K.Walk) * GetActorScale3D().Z * Facing, Dt, 4.f);
		}
	}
	if (Speed > 1.f) { AddActorWorldOffset(FRotator(0.f, WantYaw, 0.f).Vector() * Speed * Dt); }
	Stick(Dt);
	Voice(Dt);
	const float Size = GetActorScale3D().Z;
	for (int32 i = 0; i < MoveNum; ++i)
	{
		Weights[i] = FMath::FInterpConstantTo(Weights[i], i == Move ? 1.f : 0.f, Dt, i == Graze || Move == Graze ? 1.1f : 3.2f);
		if (!Clips[i]) { continue; }
		const float Made = (i == Run && K.ClipRun > 0.f ? K.ClipRun : K.ClipWalk) * Size;
		const float Rate = i == Walk || i == Run ? FMath::Clamp(Speed / Made, 0.25f, 2.2f) : 1.f;
		Times[i] = FMath::Fmod(Times[i] + Dt * Rate, Clips[i]->GetPlayLength());
	}
}

// ---- The vultures ---------------------------------------------------------------------------------------------------

AZSSealBirds::AZSSealBirds()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AZSSealBirds::BeginPlay()
{
	Super::BeginPlay();
	UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ZS_Imported/Seal/Props/SM_vulture.SM_vulture"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Shape) { Destroy(); return; }
	// (Two lots of them: over the fields' far side, and over the ground beyond the compound; each lot turns one way, as they do.)
	struct FLot { FVector2D Mid; float High, Round; int32 Num; float Way; };
	static const FLot Lots[] = { { FVector2D(-7500.f, 8500.f), 3000.f, 2700.f, 4, 1.f }, { FVector2D(11000.f, 11500.f), 2600.f, 2500.f, 3, -1.f } };
	for (const FLot& L : Lots)
	{
		for (int32 i = 0; i < L.Num; ++i)
		{
			FBird& B = Birds.AddDefaulted_GetRef();
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetMobility(EComponentMobility::Movable);
			C->SetCanEverAffectNavigation(false);
			C->SetStaticMesh(Shape);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(false);
			C->SetupAttachment(GetRootComponent());
			C->RegisterComponent();
			C->SetWorldScale3D(FVector(FMath::FRandRange(0.9f, 1.12f)));
			B.Mesh = C;
			B.Mid = FVector(L.Mid + FMath::RandPointInCircle(900.f), AZSSealMap::HeightAt(L.Mid.X, L.Mid.Y) + L.High + i * 420.f + FMath::FRandRange(-200.f, 200.f));
			B.Round = L.Round * FMath::FRandRange(0.7f, 1.25f);
			B.Speed = FMath::FRandRange(920.f, 1150.f);
			B.Way = L.Way;
			B.At = FMath::FRandRange(0.f, UE_TWO_PI);
			B.Phase = FMath::FRandRange(0.f, UE_TWO_PI);
		}
	}
}

void AZSSealBirds::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Now = GetWorld()->GetTimeSeconds();
	for (FBird& B : Birds)
	{
		if (!B.Mesh) { continue; }
		// (The circle breathes and climbs a little; the bank and the head follow it, with a small rock of the wings.)
		const float Round = B.Round * (1.f + 0.12f * FMath::Sin(Now * 0.11f + B.Phase));
		B.At += B.Way * B.Speed / Round * DeltaSeconds;
		const FVector Out(FMath::Cos(B.At), FMath::Sin(B.At), 0.f);
		const FVector Where = B.Mid + Out * Round + FVector(0.f, 0.f, 260.f * FMath::Sin(Now * 0.07f + B.Phase * 2.f));
		const float Yaw = FMath::RadiansToDegrees(B.At) + 90.f * B.Way;
		const float Bank = FMath::RadiansToDegrees(FMath::Atan(B.Speed * B.Speed / (981.f * Round))) + 3.f * FMath::Sin(Now * 0.9f + B.Phase);
		// (Made with its nose up and facing its own side.)
		B.Mesh->SetWorldLocationAndRotation(Where, FRotator(-26.f, Yaw, B.Way * Bank).Quaternion() * FQuat(FRotator(0.f, -90.f, 0.f)));
	}
}
