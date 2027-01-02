#include "World/ZSGrenade.h"
#include "Seal/ZSStreetLife.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Zombies/ZSZombieBase.h"
#include "Combat/ZSBloodSubsystem.h"
#include "UI/ZSHUD.h"
#include "Engine/DamageEvents.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Combat/ZSBlast.h"

AZSGrenade::AZSGrenade()
{
	PrimaryActorTick.bCanEverTick = true;
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(7.f);
	Collision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Collision->SetCanEverAffectNavigation(false);
	RootComponent = Collision;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cyl(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cyl.Succeeded())
	{
		Mesh->SetStaticMesh(Cyl.Object);
		Mesh->SetRelativeScale3D(FVector(0.07f, 0.07f, 0.2f));   // a short pipe
		Mesh->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
	}

	Blink = CreateDefaultSubobject<UPointLightComponent>(TEXT("Blink"));
	Blink->SetupAttachment(Collision);
	Blink->SetIntensity(0.f);
	Blink->SetAttenuationRadius(160.f);
	Blink->SetLightColor(FLinearColor(1.f, 0.15f, 0.05f));
	Blink->SetCastShadows(false);
	Blink->SetVolumetricScatteringIntensity(0.05f);   // (a red wink in the haze, not a red cloud)

	Motion = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Motion"));
	Motion->UpdatedComponent = Collision;
	Motion->bShouldBounce = true;
	Motion->Bounciness = 0.3f;
	Motion->Friction = 0.55f;
	Motion->ProjectileGravityScale = 1.f;
	Motion->bAutoActivate = false;
	Motion->InitialSpeed = 0.f;
	Motion->MaxSpeed = 3000.f;
}

void AZSGrenade::Preload()
{
	// (Read from the disk before the first throw, not in the middle of it.)
	if (USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/ProFPSAnimationBundleV2/FirstPersonGrenadeAnimation/Meshes/Grenade/SKM_Grenade.SKM_Grenade"), nullptr, LOAD_NoWarn | LOAD_Quiet)) { M->AddToRoot(); }
}

void AZSGrenade::DressAsFrag()
{
	USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/ProFPSAnimationBundleV2/FirstPersonGrenadeAnimation/Meshes/Grenade/SKM_Grenade.SKM_Grenade"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!M) { return; }
	const FBoxSphereBounds B = M->GetBounds();
	const float Long = 2.f * B.BoxExtent.GetMax(), Size = 10.f / FMath::Max(Long, 0.01f);      // (ten centimeters from end to end, lever and all)
	Frag = NewObject<USkeletalMeshComponent>(this);
	Frag->SetupAttachment(Collision);
	Frag->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Frag->SetCanEverAffectNavigation(false);
	Frag->SetSkeletalMesh(M);
	Frag->SetRelativeScale3D(FVector(Size));
	Frag->SetRelativeLocation(FVector(-B.Origin * Size));
	Frag->RegisterComponent();
	Mesh->SetVisibility(false);
	Blink->SetVisibility(false);
	// (It tumbles as it flies and rolls where it falls.)
	Motion->bRotationFollowsVelocity = false;
	Motion->OnProjectileBounce.AddDynamic(this, &AZSGrenade::OnBounce);
	UE_LOG(LogTemp, Log, TEXT("Grenade: %s, %.1f cm long in the file, drawn at %.2f."), *M->GetName(), Long, Size);
}

void AZSGrenade::OnBounce(const FHitResult& Hit, const FVector& Velocity)
{
	if (++Bounces > 4 || Velocity.Size() < 60.f) { return; }
	static USoundBase* Clink = nullptr;
	if (!Clink)
	{
		Clink = LoadObject<USoundBase>(nullptr, TEXT("/Game/ZS/Audio/Weapons/ZS_Mag_Drop.ZS_Mag_Drop"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Clink) { Clink->AddToRoot(); }
	}
	if (Clink) { UGameplayStatics::PlaySoundAtLocation(this, Clink, Hit.ImpactPoint, FMath::Clamp(float(Velocity.Size()) / 700.f, 0.25f, 0.9f), FMath::FRandRange(0.72f, 0.84f)); }
}

void AZSGrenade::Launch(const FVector& Velocity, AController* By)
{
	if (GetWorld()->GetAuthGameMode<AZSGameMode_Raid>()) { DressAsFrag(); }
	Thrower = By;
	if (APawn* P = By ? By->GetPawn() : nullptr)
	{
		Collision->IgnoreActorWhenMoving(P, true);
	}
	if (UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Paint.M_ZS_Paint"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Paint, this);
		MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.08f, 0.09f, 0.07f));
		MID->SetScalarParameterValue(TEXT("Emissive"), 0.f);
		Mesh->SetMaterial(0, MID);
	}
	Motion->Velocity = Velocity;
	Motion->Activate(true);
	bLaunched = true;
}

void AZSGrenade::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bLaunched)
	{
		return;
	}
	Age += DeltaSeconds;
	if (Frag && Motion->Velocity.Size() > 30.f)
	{
		AddActorWorldRotation(FQuat(FVector::CrossProduct(FVector::UpVector, Motion->Velocity.GetSafeNormal()).GetSafeNormal(1.e-4f, FVector::RightVector), DeltaSeconds * FMath::Min(Motion->Velocity.Size() / 110.f, 9.f)));
	}
	// Blinks faster as the fuse runs down.
	const float Rate = FMath::Lerp(3.f, 14.f, FMath::Clamp(Age / Fuse, 0.f, 1.f));
	Blink->SetIntensity(!Frag && FMath::Frac(Age * Rate) < 0.35f ? 900.f : 0.f);
	if (Age >= Fuse)
	{
		Explode();
	}
}

void AZSGrenade::Explode()
{
	const FVector C = GetActorLocation() + FVector(0.f, 0.f, 20.f);
	AController* By = Thrower.Get();
	UE_LOG(LogTemp, Log, TEXT("Pipe charge detonated at %s"), *C.ToCompactString());
	AZSZombieBase::AlertNoise(GetWorld(), C, 4500.f);
	// Fireball, smoke, dirt, the flash, a scorch, stones thrown, loose things knocked about, the camera rocked.
	ZSBlast::Explode(this, GetActorLocation() + FVector(0.f, 0.f, 8.f), ZSBlast::EKind::Grenade);
	if (USoundBase* S = LoadObject<USoundBase>(nullptr, TEXT("/Game/GunSoundsPackVol1/Bonus/cue/Explosion_Large_3-1_Cue.Explosion_Large_3-1_Cue"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		UGameplayStatics::PlaySoundAtLocation(this, S, C);
	}
	static const FName Limbs[] = { TEXT("thigh_l"), TEXT("thigh_r"), TEXT("upperarm_l"), TEXT("upperarm_r"), TEXT("calf_l"), TEXT("calf_r") };
	FCollisionQueryParams LOS(SCENE_QUERY_STAT(ZSGrenadeLOS), false, this);
	for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
	{
		if (It->IsDead())
		{
			continue;
		}
		const FVector To = It->GetActorLocation() - C;
		const float D = To.Size();
		if (D > Radius)
		{
			continue;
		}
		// Walls stop the blast.
		FHitResult Wall;
		LOS.ClearIgnoredSourceObjects();
		LOS.AddIgnoredActor(this);
		LOS.AddIgnoredActor(*It);
		if (GetWorld()->LineTraceSingleByChannel(Wall, C, It->GetActorLocation(), ECC_Visibility, LOS) && !Cast<APawn>(Wall.GetActor()))
		{
			continue;
		}
		const float Falloff = 1.f - FMath::Square(D / Radius) * 0.7f;
		FPointDamageEvent Ev;
		Ev.Damage = Damage * Falloff * (It->IsBoss() ? 0.3f : 1.f);
		Ev.ShotDirection = (To.GetSafeNormal() + FVector(0.f, 0.f, 0.6f)).GetSafeNormal();
		Ev.HitInfo.ImpactPoint = It->GetActorLocation();
		if (D < Radius * 0.55f)
		{
			Ev.HitInfo.BoneName = Limbs[FMath::RandRange(0, UE_ARRAY_COUNT(Limbs) - 1)];
		}
		It->TakeDamage(Ev.Damage, Ev, By, this);
	}
	// The raid's men (guards, partners, and you when it is theirs): the mission's own rules.
	AZSGameMode_Raid* Raid = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>();
	if (Raid)
	{
		Raid->GrenadeBlast(C, Radius, By, this);
		if (AZSStreetLife* Street = AZSStreetLife::Get(GetWorld())) { Street->Burst(C, Radius, By, this); }
	}
	// The thrower: it stings if you stand on it. (In the raid a grenade with nobody behind it was a guard's who has
	// since been shot: the mission has already dealt with what it does to you.)
	if (APawn* P = By ? By->GetPawn().Get() : (Raid ? nullptr : UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		const float D = FVector::Dist(P->GetActorLocation(), C);
		// (Not through a wall: everybody else in the blast was let off by one, and only he who threw it was not.)
		FHitResult Wall;
		FCollisionQueryParams WQ(SCENE_QUERY_STAT(ZSOwnBlast), false, this);
		WQ.AddIgnoredActor(P);
		const bool bBehind = Raid && GetWorld()->LineTraceSingleByChannel(Wall, C + FVector(0.f, 0.f, 30.f), P->GetActorLocation() + FVector(0.f, 0.f, 40.f), ECC_Visibility, WQ) && !Cast<APawn>(Wall.GetActor());
		if (D < Radius * 0.6f && !bBehind)
		{
			UGameplayStatics::ApplyDamage(P, (10.f + 35.f * (1.f - D / (Radius * 0.6f))) * (Raid ? 2.f : 1.f), nullptr, this, UDamageType::StaticClass());      // (in the raid as theirs does to him: at his feet, most of his life)
			AZSHUD::AddScreenBlood(P, 0.25f);
		}
	}
	if (UZSBloodSubsystem* Blood = Raid ? nullptr : GetWorld()->GetSubsystem<UZSBloodSubsystem>())
	{
		Blood->SpawnSplat(GetActorLocation() + FVector(0.f, 0.f, 2.f), FVector::UpVector, 110.f);
	}
	Destroy();
}
