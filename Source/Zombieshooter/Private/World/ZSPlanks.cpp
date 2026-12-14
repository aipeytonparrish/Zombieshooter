#include "World/ZSPlanks.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/BoxComponent.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Weapons/ZSWeaponTypes.h"

bool ZSPlanks::MakePlank(UStaticMeshComponent* Board, float Length, float Height, float Thickness, const FVector& Loc, const FRotator& Rot, FRandomStream& Rand)
{
	// Narrow boards only (18-22 cm wide, 6-9 cm thick): the 300 cm ones for wide openings, the 160 cm ones for windows.
	static TArray<TWeakObjectPtr<UStaticMesh>> Long, Short;
	static bool bLoaded = false;
	// After a map change in a packaged or -game run the meshes may have been collected: reload before picking.
	auto AnyStale = [](const TArray<TWeakObjectPtr<UStaticMesh>>& Pool)
	{
		return Pool.ContainsByPredicate([](const TWeakObjectPtr<UStaticMesh>& M) { return !M.IsValid(); });
	};
	if (!bLoaded || AnyStale(Long) || AnyStale(Short))
	{
		bLoaded = true;
		Long.Reset();
		Short.Reset();
		for (const int32 i : { 2, 3, 4, 5, 6, 7 })
		{
			const FString Path = FString::Printf(TEXT("/Game/PostApocalypticPack/Models/Other/SM_plank%d.SM_plank%d"), i, i);
			if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				(i <= 4 ? Long : Short).Add(M);
			}
		}
	}
	const TArray<TWeakObjectPtr<UStaticMesh>>& Pool = (Length > 190.f && Long.Num()) || !Short.Num() ? Long : Short;
	if (!Board || !Pool.Num())
	{
		return false;
	}
	UStaticMesh* Mesh = Pool[Rand.RandRange(0, Pool.Num() - 1)].Get();
	if (!Mesh)
	{
		return false;
	}
	const FBox Box = Mesh->GetBoundingBox();
	const FVector Size = Box.GetSize();
	if (Size.X < 1.f || Size.Y < 1.f || Size.Z < 0.5f)
	{
		return false;
	}
	// The plank lies along its X, width on Y, thickness on Z; the board wants length on Y, height on Z, thickness on X.
	const FVector Scale(Length / Size.X, Height / Size.Y, FMath::Clamp(Thickness / Size.Z, 0.4f, 1.5f));
	static const FQuat Base = FRotationMatrix::MakeFromXY(FVector(0.f, 1.f, 0.f), FVector(0.f, 0.f, 1.f)).ToQuat();
	// A random half-turn about the length so neighbouring boards don't show the same grain and knots.
	const FQuat Flip = Rand.FRand() < 0.5f ? FQuat::Identity : FQuat(FVector(1.f, 0.f, 0.f), PI);
	const FQuat Q = Rot.Quaternion() * Base * Flip;
	Board->SetStaticMesh(Mesh);
	Board->SetRelativeScale3D(Scale);
	Board->SetRelativeLocationAndRotation(Loc - Q.RotateVector(Box.GetCenter() * Scale), Q);
	return true;
}

void ZSPlanks::Fling(AActor* Owner, UStaticMeshComponent* Board, const FVector& Velocity, const FVector& AngularDegrees, float LifeSeconds)
{
	UWorld* World = Owner ? Owner->GetWorld() : nullptr;
	if (!World || !Board || !Board->GetStaticMesh())
	{
		return;
	}
	const FTransform Xf = Board->GetComponentTransform();
	const FBox LocalBox = Board->GetStaticMesh()->GetBoundingBox();
	UBoxComponent* Body = NewObject<UBoxComponent>(Owner, NAME_None, RF_Transient);
	Body->SetBoxExtent((LocalBox.GetExtent() * Xf.GetScale3D().GetAbs()).ComponentMax(FVector(1.5f)), false);
	Body->SetWorldLocationAndRotation(Xf.TransformPosition(LocalBox.GetCenter()), Xf.GetRotation());
	Body->SetCollisionProfileName(TEXT("PhysicsActor"));
	Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Body->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Ignore);
	Body->SetCanEverAffectNavigation(false);
	Body->RegisterComponent();
	UStaticMeshComponent* Copy = NewObject<UStaticMeshComponent>(Owner, NAME_None, RF_Transient);
	Copy->SetStaticMesh(Board->GetStaticMesh());
	for (int32 i = 0; i < Board->GetNumMaterials(); ++i)
	{
		Copy->SetMaterial(i, Board->GetMaterial(i));
	}
	Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Copy->SetCanEverAffectNavigation(false);
	Copy->SetupAttachment(Body);
	Copy->SetWorldTransform(Xf);
	Copy->RegisterComponent();
	Body->SetSimulatePhysics(true);
	Body->SetMassOverrideInKg(NAME_None, 4.f, true);
	Body->SetPhysicsLinearVelocity(Velocity);
	Body->SetPhysicsAngularVelocityInDegrees(AngularDegrees);
	TWeakObjectPtr<UBoxComponent> WeakBody = Body;
	TWeakObjectPtr<UStaticMeshComponent> WeakCopy = Copy;
	FTimerHandle H;
	World->GetTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(Owner, [WeakBody, WeakCopy]()
	{
		if (WeakCopy.IsValid()) { WeakCopy->DestroyComponent(); }
		if (WeakBody.IsValid()) { WeakBody->DestroyComponent(); }
	}), LifeSeconds, false);
}
