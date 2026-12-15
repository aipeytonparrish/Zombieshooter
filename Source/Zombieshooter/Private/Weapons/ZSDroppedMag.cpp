// Copyright Zombieshooter project.

#include "Weapons/ZSDroppedMag.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"

namespace
{
	/** The newest dropped mags in the world (older ones are cleared so a long fight doesn't pile them up). */
	TArray<TWeakObjectPtr<AZSDroppedMag>> GDroppedMags;
	constexpr int32 MaxDroppedMags = 10;
}

AZSDroppedMag::AZSDroppedMag()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<UBoxComponent>(TEXT("Body"));
	SetRootComponent(Body);
	Body->SetBoxExtent(FVector(2.f, 4.f, 8.f));
	Body->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
	Body->SetCollisionObjectType(ECC_PhysicsBody);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Body->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Body->SetNotifyRigidBodyCollision(true);
	Body->SetHiddenInGame(true);
	Body->SetCanEverAffectNavigation(false);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Body);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->bCastDynamicShadow = true;
	InitialLifeSpan = 25.f;
}

AZSDroppedMag* AZSDroppedMag::Drop(UWorld* World, UStaticMesh* InMesh, const TArray<UMaterialInterface*>& Materials, const FTransform& At,
	const FBox& LocalBounds, float InStartScale, const FVector& Velocity, UMaterialInterface* Overlay)
{
	if (!World || !InMesh || !LocalBounds.IsValid)
	{
		return nullptr;
	}
	GDroppedMags.RemoveAll([](const TWeakObjectPtr<AZSDroppedMag>& M) { return !M.IsValid(); });
	while (GDroppedMags.Num() >= MaxDroppedMags)
	{
		if (AZSDroppedMag* Old = GDroppedMags[0].Get()) { Old->Destroy(); }
		GDroppedMags.RemoveAt(0);
	}

	const FVector PartScale = At.GetScale3D().GetAbs();
	const float Start = FMath::Clamp(InStartScale, 0.2f, 1.f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AZSDroppedMag* M = World->SpawnActor<AZSDroppedMag>(AZSDroppedMag::StaticClass(), FTransform(At.GetRotation(), At.GetLocation(), FVector(Start)), Params);
	if (!M)
	{
		return nullptr;
	}
	M->StartScale = Start;
	M->Body->SetBoxExtent((LocalBounds.GetExtent() * PartScale).ComponentMax(FVector(0.6f)));
	M->Mesh->SetStaticMesh(InMesh);
	M->Mesh->SetRelativeTransform(FTransform(FQuat::Identity, -LocalBounds.GetCenter() * PartScale, PartScale));
	for (int32 i = 0; i < Materials.Num(); ++i)
	{
		if (Materials[i]) { M->Mesh->SetMaterial(i, Materials[i]); }
	}
	if (Overlay) { M->Mesh->SetOverlayMaterial(Overlay); }   // the gun's camo / forged finish
	M->Body->SetMassOverrideInKg(NAME_None, 0.45f, true);
	M->Body->SetAngularDamping(0.6f);
	M->Body->SetSimulatePhysics(true);
	M->Body->SetPhysicsLinearVelocity(Velocity);
	M->Body->SetPhysicsAngularVelocityInDegrees(FVector(FMath::FRandRange(-260.f, 260.f), FMath::FRandRange(-200.f, 200.f), FMath::FRandRange(-120.f, 120.f)));
	M->Body->OnComponentHit.AddDynamic(M, &AZSDroppedMag::OnBodyHit);
	M->DropSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/ZS/Audio/Weapons/ZS_Mag_Drop.ZS_Mag_Drop"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	GDroppedMags.Add(M);
	return M;
}

void AZSDroppedMag::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	// Grows from the view model's apparent size to its real size while it falls out of view.
	const float Grow = FMath::Clamp(Age / 0.35f, 0.f, 1.f);
	SetActorScale3D(FVector(FMath::Lerp(StartScale, 1.f, Grow)));
	if (Grow >= 1.f)
	{
		SetActorTickEnabled(false);   // full size: nothing left to do but lie there
	}
}

void AZSDroppedMag::OnBodyHit(UPrimitiveComponent* HitComp, AActor* Other, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	const float Speed = Body->GetPhysicsLinearVelocity().Size();
	if (Bounces >= 3 || Age - LastBounce < 0.12f || (Bounces > 0 && Speed < 60.f))
	{
		return;
	}
	LastBounce = Age;
	if (DropSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, DropSound, GetActorLocation(), Bounces == 0 ? 0.9f : 0.45f / Bounces, FMath::FRandRange(0.92f, 1.08f));
	}
	++Bounces;
}
