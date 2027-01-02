#include "Seal/ZSSealRocket.h"

#include "Combat/ZSBlast.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidSoldier.h"
#include "Seal/ZSSealDust.h"
#include "Weapons/ZSWeaponBase.h"
#include "Zombieshooter.h"
#include "Raid/ZSRaidTerrain.h"

static TAutoConsoleVariable<FString> CVarSealRocket(TEXT("zs.Seal.Rocket"), TEXT("62 125 430"),
	TEXT("SEAL raid: an RPG round's speed as it leaves the tube and at its fastest (m/s; a real one is quicker - this one can be seen coming), and its blast's reach (cm)."));

namespace
{
	FVector RocketNumbers()
	{
		TArray<FString> N;
		CVarSealRocket.GetValueOnGameThread().ParseIntoArrayWS(N);
		return FVector(N.Num() > 0 ? FCString::Atof(*N[0]) : 62.f, N.Num() > 1 ? FCString::Atof(*N[1]) : 125.f, N.Num() > 2 ? FCString::Atof(*N[2]) : 430.f);
	}

	UStaticMeshComponent* Shape(AActor* Owner, USceneComponent* Parent, const TCHAR* Which, const FVector& At, const FVector& Size, const FRotator& Turn, const FLinearColor& Colour)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Which, Which)));
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetupAttachment(Parent);
		C->SetRelativeTransform(FTransform(Turn, At, Size));
		C->RegisterComponent();
		if (UMaterialInstanceDynamic* M = C->CreateDynamicMaterialInstance(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"))))
		{
			M->SetVectorParameterValue(TEXT("Color"), Colour);
		}
		return C;
	}
}

// ---- Smoke ------------------------------------------------------------------------------------------------------

AZSSealSmoke::AZSSealSmoke()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Cloud = CreateDefaultSubobject<UZSSealDust>(TEXT("Cloud"));
	Cloud->SetupAttachment(RootComponent);
	Can = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Can"));
	Can->SetupAttachment(RootComponent);
	Can->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Can->SetVisibility(false);
}

void AZSSealSmoke::SetColour(const FLinearColor& Colour)
{
	if (UMaterialInstanceDynamic* M = Cloud->CreateDynamicMaterialInstance(0)) { M->SetVectorParameterValue(TEXT("Colour"), AZSRaidTerrain::IsSealNight() ? Colour * 0.035f : Colour); }   // (it carries its own light: violet fire in the dark)
}

AZSSealSmoke* AZSSealSmoke::Marker(UWorld* World, const FVector& At, const FLinearColor& Colour, float Seconds)
{
	if (!World) { return nullptr; }
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AZSSealSmoke* S = World->SpawnActor<AZSSealSmoke>(At, FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), SP);
	if (!S) { return nullptr; }
	S->SetColour(Colour);
	S->BurnUntil = World->GetTimeSeconds() + Seconds;
	S->Can->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	S->Can->SetRelativeTransform(FTransform(FRotator(90.f, 0.f, 0.f), FVector(0.f, 0.f, 3.f), FVector(0.06f, 0.06f, 0.14f)));
	if (UMaterialInstanceDynamic* M = S->Can->CreateDynamicMaterialInstance(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"))))
	{
		M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.10f, 0.11f, 0.08f));
	}
	S->Can->SetVisibility(true);
	return S;
}

void AZSSealSmoke::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (BurnUntil < 0.0) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now > BurnUntil) { Finish(14.f); return; }
	Timer -= DeltaSeconds;
	if (Timer > 0.f) { return; }
	Timer = 0.13f;
	// (Out of the can fast and thick, then away on the wind down the valley.)
	const FVector Wind(-95.f, 70.f, 0.f);
	Cloud->Puff(GetActorLocation() + FVector(FMath::FRandRange(-8.f, 8.f), FMath::FRandRange(-8.f, 8.f), 14.f),
		FVector(FMath::FRandRange(-45.f, 45.f), FMath::FRandRange(-45.f, 45.f), FMath::FRandRange(170.f, 260.f)) + Wind * FMath::FRandRange(0.8f, 1.6f), 38.f, FMath::FRandRange(230.f, 400.f), FMath::FRandRange(3.8f, 5.6f), 0.8f);
}

// ---- The rocket -------------------------------------------------------------------------------------------------

AZSSealRocket::AZSSealRocket()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Root);
	Glow->SetRelativeLocation(FVector(-55.f, 0.f, 0.f));
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(900.f);
	Glow->SetLightColor(FLinearColor(1.f, 0.55f, 0.22f));
	Glow->SetAttenuationRadius(900.f);
	Glow->SetCastShadows(false);
	InitialLifeSpan = 9.f;
}

AZSSealRocket* AZSSealRocket::Launch(AZSRaidSoldier* By, const FVector& From, const FVector& At)
{
	UWorld* World = By ? By->GetWorld() : nullptr;
	if (!World) { return nullptr; }
	const FVector Dir = (At - From).GetSafeNormal();
	FActorSpawnParameters SP;
	SP.Owner = By;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AZSSealRocket* R = World->SpawnActor<AZSSealRocket>(From, Dir.Rotation(), SP);
	if (!R) { return nullptr; }
	R->Shooter = By;
	R->Velocity = Dir * RocketNumbers().X * 100.f;
	R->LastPuff = From;
	const FLinearColor Olive(0.07f, 0.08f, 0.045f), Steel(0.09f, 0.09f, 0.085f);
	Shape(R, R->Root, TEXT("Cone"), FVector(16.f, 0.f, 0.f), FVector(0.088f, 0.088f, 0.2f), FRotator(-90.f, 0.f, 0.f), Olive);
	Shape(R, R->Root, TEXT("Cone"), FVector(-2.f, 0.f, 0.f), FVector(0.088f, 0.088f, 0.16f), FRotator(90.f, 0.f, 0.f), Olive);
	Shape(R, R->Root, TEXT("Cylinder"), FVector(-26.f, 0.f, 0.f), FVector(0.04f, 0.04f, 0.42f), FRotator(90.f, 0.f, 0.f), Steel);
	R->Wake = World->SpawnActor<AZSSealSmoke>(From, FRotator::ZeroRotator, SP);
	if (R->Wake)
	{
		R->Wake->SetColour(FLinearColor(0.56f, 0.55f, 0.53f));
		// (The back blast: a gust of dirt and smoke thrown out behind the tube, and it hangs where he stood.)
		for (int32 i = 0; i < 9; ++i)
		{
			R->Wake->GetCloud()->Puff(From - Dir * FMath::FRandRange(110.f, 210.f), -Dir * FMath::FRandRange(300.f, 1100.f) + FMath::VRand() * 130.f, 40.f, FMath::FRandRange(220.f, 420.f), FMath::FRandRange(2.2f, 4.f), 0.5f);
		}
	}
	UE_LOG(LogZS, Log, TEXT("Seal: a rocket from %s at %s, %.0f m."), *From.ToCompactString(), *At.ToCompactString(), FVector::Dist(From, At) / 100.f);
	return R;
}

void AZSSealRocket::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bBurst) { return; }
	const FVector N = RocketNumbers();
	const float Speed = FMath::Min(Velocity.Size() + 9000.f * DeltaSeconds, N.Y * 100.f);
	Velocity = Velocity.GetSafeNormal() * Speed + FVector(0.f, 0.f, Flown > 6000.f ? -160.f * DeltaSeconds : 0.f);
	const FVector From = GetActorLocation(), To = From + Velocity * DeltaSeconds;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSSealRocket), true, this);
	if (AZSRaidSoldier* S = Shooter.Get())
	{
		Q.AddIgnoredActor(S);
		if (AZSWeaponBase* G = S->GetGun()) { Q.AddIgnoredActor(G); }
	}
	FHitResult Hit;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Q) || GetWorld()->SweepSingleByObjectType(Hit, From, To, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(12.f), Q);
	const FVector End = bHit ? Hit.ImpactPoint : To;
	if (Wake)
	{
		const FVector Dir = Velocity.GetSafeNormal();
		for (float D = FVector::Dist(LastPuff, End); D > 85.f; D -= 85.f)
		{
			LastPuff += Dir * 85.f;
			Wake->GetCloud()->Puff(LastPuff + FMath::VRand() * 5.f, Dir * 60.f + FMath::VRand() * 26.f, 16.f, FMath::FRandRange(80.f, 135.f), FMath::FRandRange(1.5f, 2.6f), 0.55f);
		}
	}
	Flown += FVector::Dist(From, End);
	SetActorLocationAndRotation(End, Velocity.Rotation() + FRotator(0.f, 0.f, Flown * 0.4f));
	if (bHit) { Burst(Hit.ImpactPoint + Hit.ImpactNormal * 20.f); }
	else if (Flown > 40000.f) { Burst(End); }
}

void AZSSealRocket::Burst(const FVector& At)
{
	bBurst = true;
	if (Wake) { Wake->Finish(5.f); }
	ZSBlast::Explode(this, At, ZSBlast::EKind::Shell);
	if (AZSGameMode_Raid* Raid = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>())
	{
		AZSRaidSoldier* S = Shooter.Get();
		Raid->GrenadeBlast(At, FMath::Clamp(RocketNumbers().Z, 100.f, 1200.f), S ? S->GetController() : nullptr, this);
	}
	Destroy();
}
