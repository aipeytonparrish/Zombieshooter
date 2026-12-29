#include "War/ZSWarLoot.h"
#include "Zombieshooter.h"
#include "War/ZSGameMode_War.h"
#include "War/ZSWar.h"
#include "War/ZSWarMarket.h"
#include "Raid/ZSRaidTerrain.h"
#include "Combat/ZSHealthComponent.h"
#include "Player/ZSPlayerCharacter.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NavigationSystem.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<float> CVarZSLootGlow(TEXT("zs.Loot.Glow"), 2.2f,
	TEXT("1947: how bright a loot pillar glows (its rarity's colour; the rarer, the brighter). Too bright and the bloom turns them all white."));

AZSWarLoot::AZSWarLoot()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Thing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Thing"));
	Thing->SetupAttachment(Root);
	Beam = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beam"));
	Beam->SetupAttachment(Root);
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Root);
	for (UStaticMeshComponent* M : { Thing.Get(), Beam.Get() })
	{
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetCanEverAffectNavigation(false);
	}
	Beam->SetCastShadow(false);
	Glow->SetIntensity(2500.f);
	Glow->SetAttenuationRadius(260.f);
	Glow->SetCastShadows(false);
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 40.f));
}

void AZSWarLoot::BeginPlay()
{
	Super::BeginPlay();
	const int32 Rarity = FMath::Clamp<int32>(Item.Tier, 0, ZSWarMarket::NumRarities - 1);
	const FLinearColor Col = ZSWarMarket::RarityColor(Rarity);
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Paint.M_ZS_Paint"), nullptr, LOAD_NoWarn | LOAD_Quiet);

	// Where it lies: on the ground under where he fell, and on the walkable ground if it came to rest off it (a corpse
	// against a wall or in a crate pile), so the hero can always walk over it.
	const FVector At = GetActorLocation();
	Ground = FVector(At.X, At.Y, AZSRaidTerrain::HeightAt(At.X, At.Y));
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSWarLoot), false);
	if (GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0.f, 0.f, 80.f), At - FVector(0.f, 0.f, 400.f), ECC_Visibility, Q))
	{
		Ground = Hit.ImpactPoint;
	}
	if (UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld()))
	{
		FNavLocation On;
		// (Wider the second time: a piece thrown off a tank into a house, or onto a big wreck, comes out to the nearest
		// walkable floor - a QA review, 20 Dec.)
		const bool bOn = Nav->ProjectPointToNavigation(Ground, On, FVector(250.f, 250.f, 200.f))
			|| Nav->ProjectPointToNavigation(Ground, On, FVector(700.f, 700.f, 300.f));
		if (bOn && FVector::Dist2D(On.Location, Ground) > 60.f)
		{
			Ground = On.Location;
			if (GetWorld()->LineTraceSingleByChannel(Hit, Ground + FVector(0.f, 0.f, 80.f), Ground - FVector(0.f, 0.f, 200.f), ECC_Visibility, Q))
			{
				Ground = Hit.ImpactPoint;
			}
		}
	}
	SetActorLocation(Ground);

	// The thing itself, its longest side the catalog's size.
	const ZSWarMarket::FLoot* Entry = ZSWarMarket::FindLoot(Item.Id);
	UStaticMesh* Mesh = Entry && Entry->Mesh ? LoadObject<UStaticMesh>(nullptr, Entry->Mesh, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	const float Size = Entry ? Entry->Size : 25.f;
	if (Mesh)
	{
		Thing->SetStaticMesh(Mesh);
		const FBox B = Mesh->GetBoundingBox();
		const float Longest = FMath::Max(1.f, B.GetSize().GetMax());
		const float S = Size / Longest;
		Thing->SetRelativeScale3D(FVector(S));
		Thing->SetRelativeLocation(FVector(0.f, 0.f, -B.Min.Z * S + 1.f));
	}
	else if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		// A gold bar: a painted block.
		Thing->SetStaticMesh(Cube);
		Thing->SetRelativeScale3D(FVector(0.22f, 0.1f, 0.07f));
		Thing->SetRelativeLocation(FVector(0.f, 0.f, 4.f));
		if (Paint)
		{
			UMaterialInstanceDynamic* Gold = UMaterialInstanceDynamic::Create(Paint, this);
			Gold->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.85f, 0.6f, 0.12f));
			Gold->SetScalarParameterValue(TEXT("Emissive"), 0.4f);
			Thing->SetMaterial(0, Gold);
		}
	}
	Thing->SetRelativeRotation(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f));

	// The pillar of light: taller the rarer, faint at the foot of a scrap tin, a gold column over a legendary.
	if (UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		BeamHeight = 110.f + 70.f * Rarity;
		Beam->SetStaticMesh(Cyl);
		const float Thick = 0.025f + 0.008f * Rarity;
		Beam->SetRelativeScale3D(FVector(Thick, Thick, BeamHeight / 100.f));
		Beam->SetRelativeLocation(FVector(0.f, 0.f, BeamHeight * 0.5f));
		if (Paint)
		{
			// (Saturated, and not too bright: at 8-30 the bloom washed every pillar to white and the rarity could not be told -
			// the first loot test, 20 Dec.)
			static const FLinearColor BeamCol[] = { FLinearColor(0.55f, 0.55f, 0.5f), FLinearColor(0.08f, 0.85f, 0.06f), FLinearColor(0.03f, 0.3f, 1.f),
				FLinearColor(0.55f, 0.06f, 1.f), FLinearColor(1.f, 0.42f, 0.01f) };
			UMaterialInstanceDynamic* Light = UMaterialInstanceDynamic::Create(Paint, this);
			Light->SetVectorParameterValue(TEXT("Color"), BeamCol[Rarity]);
			Light->SetScalarParameterValue(TEXT("Emissive"), CVarZSLootGlow.GetValueOnGameThread() * (1.f + 0.35f * Rarity));
			Beam->SetMaterial(0, Light);
		}
	}
	Glow->SetLightColor(Col);
	Glow->SetIntensity(1800.f + 900.f * Rarity);
	UE_LOG(LogZS, Log, TEXT("Loot: %s (%s, %d) dropped at %s."), *Item.Name, *ZSWarMarket::RarityName(Rarity), Item.Value, *Ground.ToCompactString());
}

void AZSWarLoot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (bTaken)
	{
		// Up in a flash: the pillar shrinks into the ground in a quarter of a second.
		const float T = FMath::Clamp((Age - TakenAt) / 0.25f, 0.f, 1.f);
		Beam->SetRelativeScale3D(FVector(Beam->GetRelativeScale3D().X, Beam->GetRelativeScale3D().Y, FMath::Max(0.01f, BeamHeight / 100.f * (1.f - T))));
		Beam->SetRelativeLocation(FVector(0.f, 0.f, BeamHeight * 0.5f * (1.f - T)));
		Glow->SetIntensity(Glow->Intensity * (1.f - T));
		Thing->SetVisibility(false);
		if (T >= 1.f)
		{
			Destroy();
		}
		return;
	}
	// The pillar breathes, so the eye catches it.
	// (28 December: and it thins as he comes near. It is there to be found from across the square; at his feet, in first
	// person, three of them stood like pillars of white fire between him and the fight.)
	float Near = 1.f;
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		Near = FMath::Clamp(FVector::Dist2D(Cam->GetCameraLocation(), Ground) / 1400.f, 0.14f, 1.f);
	}
	const float Thick = (0.025f + 0.008f * Item.Tier) * Near;
	Beam->SetRelativeScale3D(FVector(Thick, Thick, BeamHeight / 100.f));
	Glow->SetIntensity((1800.f + 900.f * Item.Tier) * (0.8f + 0.2f * FMath::Sin(Age * 3.f)) * FMath::Lerp(0.35f, 1.f, Near));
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
	// Only the hero picks it up (the squad leaves the loot to him).
	const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!Me || !Me->GetHealthComponent() || Me->GetHealthComponent()->IsDead())
	{
		return;
	}
	const FZSWarState* State = ZSWar::State(this);
	const float Reach = State ? ZSWarMarket::LootReach(*State) : 190.f;
	if (FVector::DistSquared2D(Me->GetActorLocation(), Ground) < FMath::Square(Reach) && FMath::Abs(Me->GetActorLocation().Z - Ground.Z) < 220.f)
	{
		bTaken = true;
		TakenAt = Age;
		War->LootTaken(this);
	}
}
