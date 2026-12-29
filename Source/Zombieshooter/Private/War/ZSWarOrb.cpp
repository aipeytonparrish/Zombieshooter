#include "War/ZSWarOrb.h"
#include "Zombieshooter.h"
#include "War/ZSGameMode_War.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidTerrain.h"
#include "Combat/ZSHealthComponent.h"
#include "Player/ZSPlayerCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NavigationSystem.h"

AZSWarOrb::AZSWarOrb()
{
	PrimaryActorTick.bCanEverTick = true;
	Core = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Core"));
	SetRootComponent(Core);
	Halo = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Halo"));
	Halo->SetupAttachment(Core);
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Core);
	for (UStaticMeshComponent* M : { Core.Get(), Halo.Get() })
	{
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetCanEverAffectNavigation(false);
		M->SetCastShadow(false);
	}
	Glow->SetLightColor(FLinearColor(0.15f, 0.85f, 1.f));
	Glow->SetIntensity(9000.f);
	Glow->SetAttenuationRadius(520.f);
	Glow->SetCastShadows(false);
}

void AZSWarOrb::BeginPlay()
{
	Super::BeginPlay();
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Paint.M_ZS_Paint"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Sphere)
	{
		Core->SetStaticMesh(Sphere);
		Halo->SetStaticMesh(Sphere);
	}
	// The core small and white-hot cyan; round it a fainter, larger shell (the glow you see from across the street).
	Core->SetWorldScale3D(FVector(0.16f));
	Halo->SetRelativeScale3D(FVector(1.9f));
	if (Paint)
	{
		UMaterialInstanceDynamic* Hot = UMaterialInstanceDynamic::Create(Paint, this);
		Hot->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.35f, 0.95f, 1.f));
		Hot->SetScalarParameterValue(TEXT("Emissive"), 60.f);
		Core->SetMaterial(0, Hot);
		UMaterialInstanceDynamic* Soft = UMaterialInstanceDynamic::Create(Paint, this);
		Soft->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.05f, 0.55f, 0.9f));
		Soft->SetScalarParameterValue(TEXT("Emissive"), 6.f);
		Halo->SetMaterial(0, Soft);
	}
	if (bIntel)
	{
		// A leather case (its body, a flap, two buckles, a red wax seal), under a gold pillar.
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		Core->SetStaticMesh(nullptr);
		Halo->SetStaticMesh(nullptr);
		Core->SetWorldScale3D(FVector(1.f));
		auto Piece = [&](UStaticMesh* Mesh, const FVector& Where, const FVector& Size, const FLinearColor& Colour, float Emissive)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetStaticMesh(Mesh);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCanEverAffectNavigation(false);
			C->SetCastShadow(Emissive <= 0.f);
			C->SetupAttachment(Core);
			C->SetRelativeLocation(Where);
			C->SetRelativeScale3D(Size / 100.f);
			C->RegisterComponent();
			if (Paint)
			{
				UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Paint, this);
				M->SetVectorParameterValue(TEXT("Color"), Colour);
				M->SetScalarParameterValue(TEXT("Emissive"), Emissive);
				C->SetMaterial(0, M);
			}
		};
		const FLinearColor Leather(0.11f, 0.045f, 0.018f), Dark(0.05f, 0.02f, 0.01f), Brass(0.7f, 0.45f, 0.12f);
		Piece(Cube, FVector(0.f, 0.f, 0.f), FVector(9.f, 40.f, 28.f), Leather, 0.f);
		Piece(Cube, FVector(4.9f, 0.f, 6.f), FVector(1.4f, 41.f, 17.f), Dark, 0.f);
		Piece(Cube, FVector(5.9f, -12.f, -2.f), FVector(0.9f, 4.f, 5.f), Brass, 0.f);
		Piece(Cube, FVector(5.9f, 12.f, -2.f), FVector(0.9f, 4.f, 5.f), Brass, 0.f);
		Piece(Cube, FVector(0.f, 0.f, 16.5f), FVector(3.f, 14.f, 2.5f), Dark, 0.f);
		Piece(Cube, FVector(6.f, 0.f, 3.f), FVector(1.f, 6.f, 6.f), FLinearColor(0.8f, 0.02f, 0.02f), 0.6f);
		Piece(Cyl, FVector(0.f, 0.f, 230.f), FVector(6.f, 6.f, 400.f), FLinearColor(1.f, 0.5f, 0.05f), 5.f);
		Glow->SetLightColor(FLinearColor(1.f, 0.6f, 0.18f));
	}
	const FVector At = GetActorLocation();
	Rest = FVector(At.X, At.Y, FMath::Max(At.Z - 60.f, AZSRaidTerrain::HeightAt(At.X, At.Y)) + 55.f);
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSWarOrb), false);
	if (GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0.f, 0.f, 80.f), At - FVector(0.f, 0.f, 400.f), ECC_Visibility, Q))
	{
		Rest.Z = Hit.ImpactPoint.Z + 55.f;
	}
	// (Where a man can get to it: off the navigation mesh, onto the nearest of it within 2.5 m. A core that came to rest in a
	// gap the mesh left on open cobbles by a crate pile held a whole-mission test 2.5 m short of it for sixteen minutes:
	// the path ended at his feet. Nothing moves when it lies on the mesh already.)
	if (UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld()))
	{
		const FVector Base(Rest.X, Rest.Y, Rest.Z - 55.f);
		FNavLocation On;
		if (Nav->ProjectPointToNavigation(Base, On, FVector(250.f, 250.f, 200.f)) && FVector::Dist2D(On.Location, Base) > 60.f)
		{
			FVector Ground = On.Location;
			if (GetWorld()->LineTraceSingleByChannel(Hit, On.Location + FVector(0.f, 0.f, 80.f), On.Location - FVector(0.f, 0.f, 200.f), ECC_Visibility, Q))
			{
				Ground = Hit.ImpactPoint;
			}
			UE_LOG(LogZS, Log, TEXT("War: a codex orb off the walkable ground at %s; put %.1f m away, where it can be reached."), *Base.ToCompactString(), FVector::Dist2D(Ground, Base) / 100.f);
			Rest = FVector(Ground.X, Ground.Y, Ground.Z + 55.f);
		}
	}
	SetActorLocation(Rest);
}

void AZSWarOrb::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (bTaken)
	{
		// Gone up in a flicker: shrinks and brightens for a quarter of a second.
		const float T = FMath::Clamp((Age - TakenAt) / 0.25f, 0.f, 1.f);
		SetActorScale3D(FVector((bIntel ? 1.f : 0.16f) * FMath::Max(0.01f, 1.f - T)));
		Glow->SetIntensity(9000.f * (1.f + 3.f * (1.f - T)) * (1.f - T));
		if (T >= 1.f)
		{
			Destroy();
		}
		return;
	}
	// Turning and breathing a hand's height off the ground.
	SetActorLocationAndRotation(Rest + FVector(0.f, 0.f, 8.f * FMath::Sin(Age * 2.2f)), FRotator(0.f, Age * 70.f, 0.f));
	const float Pulse = 0.75f + 0.25f * FMath::Sin(Age * 4.4f);
	Glow->SetIntensity(9000.f * Pulse);
	CheckIn -= DeltaSeconds;
	if (CheckIn > 0.f)
	{
		return;
	}
	CheckIn = 0.1f;
	AZSGameMode_War* War = GetWorld()->GetAuthGameMode<AZSGameMode_War>();
	if (!War || War->IsMissionOver())
	{
		return;
	}
	// The player walks over it, or one of his squad does.
	bool bByYou = false, bTake = false;
	if (const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
		Me && Me->GetHealthComponent() && !Me->GetHealthComponent()->IsDead() && FVector::DistSquared2D(Me->GetActorLocation(), Rest) < FMath::Square(170.f)
		&& FMath::Abs(Me->GetActorLocation().Z - Rest.Z) < 200.f)
	{
		bTake = bByYou = true;
	}
	if (!bTake && !bIntel)
	{
		for (const AZSRaidSoldier* S : War->GetSquad())
		{
			if (IsValid(S) && S->IsFit() && FVector::DistSquared2D(S->GetActorLocation(), Rest) < FMath::Square(130.f) && FMath::Abs(S->GetActorLocation().Z - Rest.Z) < 200.f)
			{
				bTake = true;
				break;
			}
		}
	}
	if (bTake)
	{
		bTaken = true;
		TakenAt = Age;
		War->OrbTaken(this, bByYou);
	}
}
